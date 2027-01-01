/*
 * The station's commands for the remote control over its USB-C console. The reader of lines, the step that runs in
 * the LVGL task what touches LVGL (AGENTS.md: work runs on the task that owns it) and the pointer behind a tap are the
 * unit's too (components/rc_core). A tap is a finger of its own, which the page sees as a touch, never as a key.
 */
#include <dirent.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bsp/esp-bsp.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "rc_lvgl.h"
#include "rc_net.h"
#include "rc_pointer.h"
#include "rc_serial.h"
#include "rc_snap.h"
#include "firmware_check.h"
#include "st_air.h"
#include "st_board.h"
#include "st_busy.h"
#include "st_started.h"
#include "st_holds.h"
#include "st_c6.h"
#include "st_kestrel.h"
#include "st_keyboard.h"
#include "st_gnss.h"
#include "st_motion.h"
#include "st_touch.h"
#include "st_nav.h"
#include "st_link.h"
#include "st_platform.h"
#include "st_remote.h"
#include "st_theme.h"
#include "st_ui.h"
#include "st_xero.h"

#define LVGL_WAIT_MS 3000

/* The command being run: where its reply goes, and its lines before the reply (a snap's). One command at a time */
static char *s_reply;
static size_t s_reply_size;
static rc_line_fn s_write;
static void *s_write_ctx;

/* Runs job(arg) in the LVGL task and waits for it; false when LVGL does not take it in time */
static bool in_lvgl(void (*job)(void *arg), void *arg) {
    return rc_lvgl_run(job, arg, LVGL_WAIT_MS) == RC_LVGL_RAN;
}

#define TAG "remote"

/* ---- the reply ---------------------------------------------------------------------------------------------------- */

static void reply(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void reply(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_reply, s_reply_size, fmt, ap);
    va_end(ap);
}

/* ---- state ---------------------------------------------------------------------------------------------------------- */

typedef struct {
    char page[40];
    const char *busy;                       /* what keeps it from going dark (st_busy) */
    unsigned untouched_s;
} state_t;

static void state_job(void *arg) {
    state_t *s = arg;
    int a = 0;
    const st_page_t *p = st_nav_current(&a);
    snprintf(s->page, sizeof s->page, "%s/%d", p ? p->name : "-", a);
    s->busy = st_busy();
    s->untouched_s = lv_display_get_inactive_time(NULL) / 1000;
}

static void cmd_state(void) {
    state_t s = {.page = "-"};
    if (lv_display_get_default() && !in_lvgl(state_job, &s)) {
        snprintf(s.page, sizeof s.page, "busy");
    }
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    char c6[48];
    st_c6_status(c6, sizeof c6);
    DIR *card = opendir(st_platform_card());
    if (card) {
        closedir(card);
    }
    reply("@ok station rot=%d page=%s version=%s chip=v%d.%d screen=%s card=%s int_free=%u psram_free=%u up_s=%" PRId64
          " reset=%s c6=%s busy=%s untouched_s=%u",
          st_platform_upside_down() ? 3 : 1, s.page, esp_app_get_description()->version, chip.revision / 100, chip.revision % 100,
          lv_display_get_default() ? "yes" : "no", card ? "yes" : "no",
          (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
          esp_timer_get_time() / 1000000, st_started_reason(), c6, s.busy ? s.busy : "no", s.untouched_s);
}

/* ---- snap ----------------------------------------------------------------------------------------------------------- */

static uint16_t *s_snap;                    /* the copy, the screen's size; its memory kept */
static bool s_snapped;

static void snap_line(const char *line, void *ctx) {
    (void)ctx;
    if (s_write) {
        s_write(line, s_write_ctx);
    }
}

/* What the panel shows, from its own memory: not a fresh drawing of the page, which hid what drawing it in parts did */
static void snap_job(void *arg) {
    (void)arg;
    lv_refr_now(NULL);
    s_snap = s_snap ? s_snap : st_platform_big((size_t)ST_W * ST_H * 2);
    s_snapped = s_snap && st_platform_shown(s_snap);
}

/* The copy stays until the next snap, so a line the PC lost can be asked for again (`snap line <i>`): the station's
 * USB console loses a packet now and then, which on a screen of some MB leaves no copy whole */
static void cmd_snap(void) {
    s_snapped = false;
    if (!lv_display_get_default() || !in_lvgl(snap_job, NULL)) {
        reply("@err busy");
        return;
    }
    if (!s_snapped) {
        reply("@err nomem");
        return;
    }
    uint32_t lines = rc_snap_print((const uint8_t *)s_snap, ST_W, ST_H, ST_W * 2, snap_line, NULL);
    reply("@ok snap %d %d lines=%" PRIu32, ST_W, ST_H, lines);
}

static void cmd_snap_line(uint32_t index) {
    if (!s_snapped) {
        reply("@err no snap");
    } else if (!rc_snap_print_line((const uint8_t *)s_snap, ST_W, ST_H, ST_W * 2, index, snap_line, NULL)) {
        reply("@err no such line");
    } else {
        reply("@ok snap line %" PRIu32, index);
    }
}

/* ---- tap: a finger of its own --------------------------------------------------------------------------------------- */

/* The point is on the screen as the station draws it (1280 x 720) */
static void cmd_tap(int x, int y, int ms) {
    if (x < 0 || y < 0 || x >= ST_W || y >= ST_H || ms < 20 || ms > 3000) {
        reply("@err args");
        return;
    }
    if (!lv_display_get_default() || !lvgl_port_lock(LVGL_WAIT_MS)) {
        reply("@err busy");
        return;
    }
    const rc_point_t points[] = {
        {.x = x, .y = y, .pressed = true, .hold_ms = (uint32_t)ms},
        {.x = x, .y = y, .pressed = false, .hold_ms = 0},
    };
    bool finger = rc_pointer_create() != NULL;
    if (finger) {
        rc_pointer_start(points, 2);
    }
    lvgl_port_unlock();
    if (!finger) {
        reply("@err nomem");
    } else if (!rc_pointer_wait((uint32_t)ms)) {
        reply("@err busy");
    } else {
        reply("@ok tap %d %d %d", x, y, ms);
    }
}

/* ---- key, open, rot ------------------------------------------------------------------------------------------------- */

static void key_job(void *arg) {
    st_nav_key(*(uint32_t *)arg);
}

/* A finger drawn from one point to another in `ms`, as a hand scrolls a list: a press, six steps, a release */
static void cmd_swipe(int x0, int y0, int x1, int y1, int ms) {
    if (x0 < 0 || y0 < 0 || x0 >= ST_W || y0 >= ST_H || x1 < 0 || y1 < 0 || x1 >= ST_W || y1 >= ST_H || ms < 60 ||
        ms > 3000) {
        reply("@err args");
        return;
    }
    if (!lv_display_get_default() || !lvgl_port_lock(LVGL_WAIT_MS)) {
        reply("@err busy");
        return;
    }
    rc_point_t points[RC_POINTER_QUEUE_LEN];
    const int steps = RC_POINTER_QUEUE_LEN - 2;
    points[0] = (rc_point_t){.x = x0, .y = y0, .pressed = true, .hold_ms = (uint32_t)(ms / (steps + 1))};
    for (int i = 1; i <= steps; i++) {
        points[i] = (rc_point_t){.x = x0 + (x1 - x0) * i / steps, .y = y0 + (y1 - y0) * i / steps, .pressed = true,
                                 .hold_ms = (uint32_t)(ms / (steps + 1))};
    }
    points[steps + 1] = (rc_point_t){.x = x1, .y = y1, .pressed = false, .hold_ms = 0};
    bool finger = rc_pointer_create() != NULL;
    if (finger) {
        rc_pointer_start(points, RC_POINTER_QUEUE_LEN);
    }
    lvgl_port_unlock();
    if (!finger) {
        reply("@err nomem");
    } else if (!rc_pointer_wait((uint32_t)ms)) {
        reply("@err busy");
    } else {
        reply("@ok swipe %d %d %d %d %d", x0, y0, x1, y1, ms);
    }
}

/* ---- perf: the time the screen takes to draw, frame by frame -------------------------------------------------------- */

/* From `perf start` to `perf`: each refresh that drew something, its whole time (drawn and on the panel), the time in
 * the flush callback (a part handed to the PPA), and the time LVGL waited for the PPA to give a buffer back */
typedef struct {
    int64_t refr_at, flush_at, wait_at, since;
    bool drew;
    uint32_t frames, flushes;
    int64_t total_us, max_us, flush_us, wait_us;
    uint32_t marked;                            /* areas marked to draw again, and the largest of them */
    int32_t largest;
    lv_area_t largest_area;
} perf_t;
static perf_t s_perf;
static bool s_perf_on;

static void perf_event(lv_event_t *e) {
    int64_t now = esp_timer_get_time();
    switch (lv_event_get_code(e)) {
    case LV_EVENT_REFR_START: s_perf.refr_at = now; s_perf.drew = false; break;
    case LV_EVENT_RENDER_START: s_perf.drew = true; break;
    case LV_EVENT_FLUSH_START: s_perf.flush_at = now; s_perf.flushes++; break;
    case LV_EVENT_FLUSH_FINISH: s_perf.flush_us += now - s_perf.flush_at; break;
    case LV_EVENT_FLUSH_WAIT_START: s_perf.wait_at = now; break;
    case LV_EVENT_FLUSH_WAIT_FINISH: s_perf.wait_us += now - s_perf.wait_at; break;
    case LV_EVENT_INVALIDATE_AREA: {             /* what was marked to draw again: how many, and the largest */
        const lv_area_t *a = lv_event_get_param(e);
        int32_t size = lv_area_get_size(a);
        s_perf.marked++;
        if (size > s_perf.largest) {
            s_perf.largest = size;
            s_perf.largest_area = *a;
        }
        break;
    }
    case LV_EVENT_REFR_READY:
        if (s_perf.drew) {
            int64_t t = now - s_perf.refr_at;
            s_perf.frames++;
            s_perf.total_us += t;
            s_perf.max_us = t > s_perf.max_us ? t : s_perf.max_us;
        }
        break;
    default: break;
    }
}

static void cmd_perf(bool start) {
    lv_display_t *d = lv_display_get_default();
    if (!d || !lvgl_port_lock(LVGL_WAIT_MS)) {
        reply("@err busy");
        return;
    }
    if (start) {
        if (!s_perf_on) {
            lv_display_add_event_cb(d, perf_event, LV_EVENT_ALL, NULL);
            s_perf_on = true;
        }
        memset(&s_perf, 0, sizeof s_perf);
        s_perf.since = esp_timer_get_time();
        lvgl_port_unlock();
        reply("@ok perf started");
        return;
    }
    perf_t p = s_perf;
    if (s_perf_on) {
        lv_display_remove_event_cb_with_user_data(d, perf_event, NULL);
        s_perf_on = false;
    }
    lvgl_port_unlock();
    uint32_t n = p.frames ? p.frames : 1;
    reply("@ok perf s=%.1f frames=%" PRIu32 " frame_ms=%.1f max_ms=%.1f flushes=%" PRIu32 " flush_ms=%.1f wait_ms=%.1f "
          "build_ms=%" PRIu32 " marked=%" PRIu32 " largest=%d,%d-%d,%d",
          (double)(esp_timer_get_time() - p.since) / 1e6, p.frames, (double)p.total_us / n / 1000.0,
          (double)p.max_us / 1000.0, p.flushes, (double)p.flush_us / n / 1000.0, (double)p.wait_us / n / 1000.0,
          st_nav_build_ms(), p.marked, (int)p.largest_area.x1, (int)p.largest_area.y1, (int)p.largest_area.x2,
          (int)p.largest_area.y2);
}

static void cmd_key(const char *name) {
    static const struct {
        const char *name;
        uint32_t key;
    } NAMED[] = {{"up", LV_KEY_UP}, {"down", LV_KEY_DOWN}, {"left", LV_KEY_LEFT}, {"right", LV_KEY_RIGHT},
                 {"enter", LV_KEY_ENTER}, {"esc", LV_KEY_ESC}, {"tab", LV_KEY_NEXT}, {"back", LV_KEY_BACKSPACE}, {"del", LV_KEY_DEL},
                 {"space", ' '}};
    uint32_t key = 0;
    for (size_t i = 0; i < sizeof NAMED / sizeof NAMED[0]; i++) {
        key = strcmp(name, NAMED[i].name) == 0 ? NAMED[i].key : key;
    }
    if (!key && strlen(name) == 1) {
        key = (uint8_t)name[0];
    }
    if (!key) {
        reply("@err args");
        return;
    }
    if (lv_display_get_default() && in_lvgl(key_job, &key)) {
        reply("@ok key %s", name);
    } else {
        reply("@err busy");
    }
}

typedef struct {
    const char *path;
    bool ok;
} open_t;

static void open_job(void *arg) {
    open_t *o = arg;
    o->ok = st_nav_open(o->path);
}

static void cmd_open(const char *path) {
    open_t o = {.path = path};
    if (!lv_display_get_default() || !in_lvgl(open_job, &o)) {
        reply("@err busy");
        return;
    }
    reply(o.ok ? "@ok open %s" : "@err no_page %s", path);
}

static void sleep_job(void *arg) {
    (void)arg;
    if (st_nav_current(NULL)) {                 /* not while the station starts: its pages catch the touch */
        st_ui_sleep();
    }
}

/* The middle of the page is touched, on whatever is there: it must not be pressed */
#define SLEEP_STEP_MS 25
static void cmd_sleep(int touch_ms) {
    if (!lv_display_get_default() || !in_lvgl(sleep_job, NULL)) {
        reply("@err busy");
        return;
    }
    size_t n = (size_t)snprintf(s_reply, s_reply_size, "@ok sleep light=");
    const int end = touch_ms < 0 ? 800 : touch_ms + 500;
    TickType_t last = xTaskGetTickCount();
    for (int at = 0; at <= end; at += SLEEP_STEP_MS) {
        if (n + 8 < s_reply_size) {
            n += (size_t)snprintf(s_reply + n, s_reply_size - n, "%s%d", at ? "," : "", st_board_light());
        }
        if (touch_ms >= 0 && at / SLEEP_STEP_MS == touch_ms / SLEEP_STEP_MS) {
            st_touch_inject(true, ST_W / 2, ST_H / 2);
        } else if (touch_ms >= 0 && at / SLEEP_STEP_MS == touch_ms / SLEEP_STEP_MS + 4) {
            st_touch_inject(false, ST_W / 2, ST_H / 2);
        }
        vTaskDelayUntil(&last, pdMS_TO_TICKS(SLEEP_STEP_MS));
    }
}

static void rot_job(void *arg) {
    st_platform_set_upside_down(*(int *)arg == 3);
    st_nav_refresh();
}

static void cmd_rot(int r) {
    if (r != 1 && r != 3) {
        reply("@err args (1: 90 degrees, 3: 270)");
    } else if (!in_lvgl(rot_job, &r)) {
        reply("@err busy");
    } else {
        reply("@ok rot=%d", r);
    }
}

/* ---- ls --------------------------------------------------------------------------------------------------------- */

static void cmd_ls(const char *sub) {
    char path[160];
    snprintf(path, sizeof path, "%s%s%s", st_platform_card(), sub[0] ? "/" : "", sub);
    DIR *dir = opendir(path);
    if (!dir) {
        reply("@err no_dir %s", path);
        return;
    }
    int n = snprintf(s_reply, s_reply_size, "@ok ls %s:", path);
    struct dirent *e;
    while ((e = readdir(dir)) != NULL && n < (int)s_reply_size - 64) {
        n += snprintf(s_reply + n, s_reply_size - n, " %s%s", e->d_name, e->d_type == DT_DIR ? "/" : "");
    }
    closedir(dir);
    if (e) {
        snprintf(s_reply + n, s_reply_size - n, " ...");
    }
}

/* ---- the station's own hardware and its Kestrel ---------------------------------------------------------------- */

static void cmd_power(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "fast") == 0) {
        st_platform_set_fast_charge(atoi(argv[2]) != 0);
    } else if (argc == 3 && strcmp(argv[1], "usb") == 0) {
        st_platform_set_usb_out(atoi(argv[2]) != 0);
    } else if (argc == 2 && strcmp(argv[1], "regs") == 0) {
        char regs[200];
        st_platform_power_regs(regs, sizeof regs);
        reply("@ok power regs %s", regs);
        return;
    } else if (argc == 3 && strcmp(argv[1], "pretend") == 0) {
        st_platform_power_pretend(strcmp(argv[2], "off") == 0 ? -1 : atoi(argv[2]));
        vTaskDelay(pdMS_TO_TICKS(1500));        /* read again meanwhile */
    } else if (argc != 1) {
        reply("@err power [fast 0|1 | usb 0|1 | regs | pretend <percent>|off]");
        return;
    }
    st_power_t p = st_platform_power();
    reply("@ok power known=%d percent=%d pack_mv=%d current_ma=%d charging=%d on_battery=%d fast=%d usb_out=%d", p.known,
          p.percent, p.pack_mv, p.current_ma, p.charging, p.on_battery, p.fast_charge, p.usb_out);
}

static void cmd_motion(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "cal") == 0 && !st_platform_motion_calibrate()) {
        reply("@err motion no_sensor");
        return;
    }
    char raw[280];
    st_board_motion_raw(raw, sizeof raw);
    reply("@ok motion %s", raw);
}

static void cmd_compass(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "pretend") == 0) {
        if (strcmp(argv[2], "off") == 0) {
            st_motion_ask(ST_MOTION_PRETEND_OFF);
        } else {
            st_motion_pretend(atof(argv[2]));
        }
        vTaskDelay(pdMS_TO_TICKS(1200));        /* its first second */
    } else if (argc != 1) {
        reply("@err compass [pretend <deg>|off]");
        return;
    }
    char raw[320];
    st_board_compass_raw(raw, sizeof raw);
    reply("@ok compass %s", raw);
}

static void cmd_gnss(int argc, char **argv) {
    if (argc == 2 && (strcmp(argv[1], "on") == 0 || strcmp(argv[1], "off") == 0)) {
        st_platform_set_gnss(strcmp(argv[1], "on") == 0);
        vTaskDelay(pdMS_TO_TICKS(1500));        /* its first messages */
    } else if (argc != 1) {
        reply("@err gnss [on|off]");
        return;
    }
    char raw[480];
    st_gnss_raw(raw, sizeof raw);
    reply("@ok gnss %s", raw);
}

static void cmd_time(int argc, char **argv) {
    int y, mo, d, h, mi;
    if (argc == 4 && strcmp(argv[1], "set") == 0) {
        if (sscanf(argv[2], "%d-%d-%d", &y, &mo, &d) != 3 || sscanf(argv[3], "%d:%d", &h, &mi) != 2 ||
            !st_platform_set_time(y, mo, d, h, mi, "typed")) {
            reply("@err time set YYYY-MM-DD HH:MM (local)");
            return;
        }
    } else if (argc != 1) {
        reply("@err time [set YYYY-MM-DD HH:MM]");
        return;
    }
    char date[11], clock[8], from[16];
    st_platform_date(date);
    st_platform_clock(clock);
    st_platform_time_source(from);
    reply("@ok time date=%s clock=%s from=%s", date[0] ? date : "-", clock[0] ? clock : "-", from[0] ? from : "-");
}

static void cmd_kestrel(int argc, char **argv) {
    bool ok = true;
    if (argc == 2 && strcmp(argv[1], "find") == 0) {
        ok = st_kestrel_search();
    } else if (argc == 3 && strcmp(argv[1], "pick") == 0) {
        ok = st_kestrel_pick(atoi(argv[2]));
    } else if (argc == 2 && strcmp(argv[1], "guns") == 0) {
        ok = st_kestrel_read_guns();
    } else if (argc == 2 && strcmp(argv[1], "receive") == 0) {
        ok = st_kestrel_receive();
    } else if (argc == 2 && strcmp(argv[1], "stop") == 0) {
        st_kestrel_stop();
    } else if (argc != 1) {
        reply("@err kestrel [find | pick <i> | guns | receive | stop]");
        return;
    }
    st_kestrel_status_t k;
    st_kestrel_status(&k);
    int n = snprintf(s_reply, s_reply_size, "%s kestrel state=%d kestrel=%s found=%d guns=%d read=%d selected=%d "
                     "all=%d received=%" PRIu32 " msg=%s", ok ? "@ok" : "@err", (int)k.state,
                     k.kestrel[0] ? k.kestrel : "-", k.found, k.guns, k.read, k.selected, k.all, k.received, k.message);
    for (int i = 0; i < k.found && n < (int)s_reply_size - 32; i++) {
        n += snprintf(s_reply + n, s_reply_size - n, " %d=%s", i, k.found_names[i]);
    }
    for (int i = 0; i < k.guns && n < (int)s_reply_size - 64; i++) {
        st_gun_t g;
        if (st_kestrel_gun(i, &g)) {
            n += snprintf(s_reply + n, s_reply_size - n, " g%d=%s", i, g.v.name);
        }
    }
}

/* How it stands; or one of the sessions read, as the station has it */
static void cmd_xero(int argc, char **argv) {
    static const char *const STATES[] = {"idle", "looking", "reading", "pairing", "number", "done", "failed"};
    static const char *const WHY[] = {"-", "silent", "lost", "forgotten", "refused", "radio"};
    static ST_LARGE xero_session_t v;
    if (argc == 2) {
        if (st_xero_session(atoi(argv[1]), &v)) {
            reply("@ok xero %d when=%" PRId64 " shots=%d average=%.4f sd=%.4f slowest=%.3f fastest=%.3f sure=%.3f", atoi(argv[1]),
                  v.when, v.shots, v.average, v.sd, v.slowest, v.fastest, v.sure);
        } else {
            reply("@err xero [i]: no such session read");
        }
        return;
    }
    st_xero_status_t x;
    st_xero_status(&x);
    reply("@ok xero state=%s why=%s paired=%s listed=%d read=%d sessions=%d", STATES[x.state], WHY[x.why],
          !x.paired ? "no" : x.paired_on[0] ? x.paired_on : "yes", x.listed, x.read, x.sessions);
}

static void cmd_weather(int argc, char **argv) {
    if (argc == 2 && (strcmp(argv[1], "kestrel") == 0 || strcmp(argv[1], "hand") == 0)) {
        st_platform_set_weather_source(strcmp(argv[1], "kestrel") == 0);
    } else if (argc == 7 && strcmp(argv[1], "pretend") == 0) {
        st_air_pretend(atof(argv[2]), atof(argv[3]), atof(argv[4]), atof(argv[5]), atof(argv[6]));
    } else if (argc != 1) {
        reply("@err weather [kestrel | hand | pretend <C> <hPa> <wind> <gust> <from deg>]");
        return;
    }
    static const char *const NAMES[ST_W_N] = {"temp", "hpa", "humidity", "lat"};
    st_weather_t x = st_platform_weather();
    st_wind_t w = st_platform_wind();
    int n = snprintf(s_reply, s_reply_size, "@ok weather from=%s age_s=%d link=%d", x.kestrel ? "kestrel" : "hand",
                     x.age_s, (int)st_platform_link(ST_LINK_KESTREL));
    for (int i = 0; i < ST_W_N && n < (int)s_reply_size - 32; i++) {
        char v[24] = "-";
        if (x.known[i]) {
            snprintf(v, sizeof v, "%.1f%s", x.value[i], x.by_hand[i] ? "(hand)" : x.by_module[i] ? "(module)" : "");
        }
        n += snprintf(s_reply + n, s_reply_size - n, " %s=%s", NAMES[i], v);
    }
    if (n < (int)s_reply_size - 120) {
        snprintf(s_reply + n, s_reply_size - n, " wind=%s%.1f/%.1f from=%.0f readings=%d line=%.0f state=%s",
                 w.known ? "" : "none ", w.speed_ms, w.gust_ms, w.from_deg, w.readings, w.has_line ? w.line_deg : -1,
                 x.state[0] ? x.state : "-");
    }
}

/* ---- Wi-Fi and the update, in the unit's words (rc_run.py reads both) -------------------------------------------- */

/* In the LVGL task, as the pages read them. The networks as counts: their names are on the screen, and a neighbour's has
 * no place in a log */
static void wifi_reply(void *arg) {
    (void)arg;
    static ST_LARGE st_network_t nets[ST_NETWORKS_MAX];
    char of[33];
    const st_wifi_t w = st_platform_wifi();
    const int n = st_platform_networks(nets, ST_NETWORKS_MAX);
    int heard = 0, known = 0;
    for (int i = 0; i < n; i++) {
        heard += nets[i].strength > 0;
        known += nets[i].known;
    }
    reply("@ok wifi=%s on=%d rests=%d set_up=%d host=%s.local address=%s setup=%s heard=%d known=%d strength=%d join=%d", w.state,
          w.on, w.rests, w.set_up, w.host[0] ? w.host : "-", w.address[0] ? w.address : "-", w.setup_name[0] ? w.setup_name : "-",
          heard, known, n > 0 ? nets[0].strength : 0, (int)st_platform_network_joining(of));
}

/* One shot's holds with the rifle and the weather in use, signed as the unit's `solve` says them (up and right negative),
 * to a thousandth: the two devices compared. How long it took, the resolver alone (us=), when it was not already kept */
static struct {
    double range_m, inclination_deg, wind_ms, gust_ms, from_deg;
} s_shot;

static void holds_reply(void *arg) {
    (void)arg;
    st_hold_t h = {0};
    const int64_t t = esp_timer_get_time();
    const bool has = st_holds_for(s_shot.range_m, s_shot.inclination_deg, s_shot.wind_ms, s_shot.gust_ms, s_shot.from_deg, &h);
    const int us = (int)(esp_timer_get_time() - t);
    if (!has) {
        reply("@ok holds none rifle=%d air=%d", st_holds_present(), st_holds_air());
        return;
    }
    reply("@ok holds elevation=%.3f wind=%.3f gust=%.3f us=%d", -h.drop, h.right ? -h.wind : h.wind,
          h.gust_right ? -h.gust : h.gust, us);
}

static void cmd_holds(int argc, char **argv) {
    if (argc < 2 || argc > 6) {
        reply("@err holds <range m> [inclination deg [wind m/s [gust m/s [from deg]]]]");
        return;
    }
    memset(&s_shot, 0, sizeof s_shot);
    double *to[] = {&s_shot.range_m, &s_shot.inclination_deg, &s_shot.wind_ms, &s_shot.gust_ms, &s_shot.from_deg};
    for (int i = 1; i < argc; i++) {
        *to[i - 1] = atof(argv[i]);
    }
    if (!in_lvgl(holds_reply, NULL)) {
        reply("@err busy");
    }
}

static void unused_job(void *arg) {
    st_ui_wifi_unused((int)(intptr_t)arg);
}

static void cmd_wifi(int argc, char **argv) {
    if (argc == 2 && (strcmp(argv[1], "on") == 0 || strcmp(argv[1], "off") == 0)) {
        st_platform_wifi_on(strcmp(argv[1], "on") == 0);
    } else if (argc == 3 && strcmp(argv[1], "unused") == 0) {
        in_lvgl(unused_job, (void *)(intptr_t)atoi(argv[2]));
    } else if (argc != 1) {
        reply("@err wifi [on | off | unused <seconds>]");
        return;
    }
    if (!in_lvgl(wifi_reply, NULL)) {
        reply("@err busy");
    }
}

static void cmd_ota(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "check") == 0) {
        st_platform_update_check();
    } else if (argc == 2 && strcmp(argv[1], "install") == 0) {
        st_platform_update_install();
    } else if (argc != 1) {
        reply("@err ota [check | install]");
        return;
    }
    st_update_t u = st_platform_update();
    char ver[40];
    st_platform_version(ver);
    reply("@ok ota state=%s step=%s read=%d size=%d version=%s err=%s critical=%d running=%s pending=%d", u.state,
          u.step[0] ? u.step : "-", u.read, u.size, u.version[0] ? u.version : "-", u.error[0] ? u.error : "-",
          u.critical, ver, firmware_check_pending());
}

/* ---- the reader -------------------------------------------------------------------------------------------------- */

static void reboot_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(200));             /* the reply out first */
    st_platform_restart();
}

static void loader_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(200));
    st_platform_open_apps();
}

static void off_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(200));
    if (!st_board_off_and_on()) {
        ESP_LOGE(TAG, "not switched off: the clock, which would switch it on again, does not answer");
    }
    vTaskDelete(NULL);
}

static bool execute(const char *command, char *out, size_t out_size, rc_line_fn write, void *write_ctx) {
    char line[RC_LINE_MAX + 1];                 /* cut into words in place */
    snprintf(line, sizeof line, "%s", command);
    s_reply = out;
    s_reply_size = out_size;
    s_write = write;
    s_write_ctx = write_ctx;
    char *argv[8] = {0};
    int argc = 0;
    for (char *t = strtok(line, " "); t && argc < 8; t = strtok(NULL, " ")) {
        argv[argc++] = t;
    }
    if (argc == 0) {
        reply("@err empty");
    } else if (strcmp(argv[0], "help") == 0) {
        reply("@ok help state snap tap swipe perf key open rot sleep ls lastreset reboot off hang power motion compass gnss time beep kestrel xero "
              "weather holds link keyboard touch wifi agents ota loader (the list of applications: to load another)");
    } else if (strcmp(argv[0], "state") == 0) {
        cmd_state();
    } else if (strcmp(argv[0], "snap") == 0 && argc == 3 && strcmp(argv[1], "line") == 0) {
        cmd_snap_line((uint32_t)strtoul(argv[2], NULL, 10));
    } else if (strcmp(argv[0], "snap") == 0) {
        cmd_snap();
    } else if (strcmp(argv[0], "tap") == 0 && argc >= 3) {
        cmd_tap(atoi(argv[1]), atoi(argv[2]), argc >= 4 ? atoi(argv[3]) : 100);
    } else if (strcmp(argv[0], "perf") == 0) {
        cmd_perf(argc == 2 && strcmp(argv[1], "start") == 0);
    } else if (strcmp(argv[0], "swipe") == 0 && argc == 6) {
        cmd_swipe(atoi(argv[1]), atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]));
    } else if (strcmp(argv[0], "key") == 0 && argc == 2) {
        cmd_key(argv[1]);
    } else if (strcmp(argv[0], "open") == 0 && argc == 2) {
        cmd_open(argv[1]);
    } else if (strcmp(argv[0], "rot") == 0 && argc == 2) {
        cmd_rot(atoi(argv[1]));
    } else if (strcmp(argv[0], "sleep") == 0) {
        cmd_sleep(argc >= 2 ? atoi(argv[1]) : -1);
    } else if (strcmp(argv[0], "ls") == 0) {
        cmd_ls(argc >= 2 ? argv[1] : "");
    } else if (strcmp(argv[0], "power") == 0) {
        cmd_power(argc, argv);
    } else if (strcmp(argv[0], "motion") == 0) {
        cmd_motion(argc, argv);
    } else if (strcmp(argv[0], "gnss") == 0) {
        cmd_gnss(argc, argv);
    } else if (strcmp(argv[0], "compass") == 0) {
        cmd_compass(argc, argv);
    } else if (strcmp(argv[0], "time") == 0) {
        cmd_time(argc, argv);
    } else if (strcmp(argv[0], "beep") == 0) {
        st_platform_beep(argc >= 2 ? atoi(argv[1]) : 2000, argc >= 3 ? atoi(argv[2]) : 150);
        reply("@ok beep");
    } else if (strcmp(argv[0], "kestrel") == 0) {
        cmd_kestrel(argc, argv);
    } else if (strcmp(argv[0], "xero") == 0) {
        cmd_xero(argc, argv);
    } else if (strcmp(argv[0], "weather") == 0) {
        cmd_weather(argc, argv);
    } else if (strcmp(argv[0], "wifi") == 0) {
        cmd_wifi(argc, argv);
    } else if (strcmp(argv[0], "link") == 0) {
        if (argc == 3 && strcmp(argv[1], "ask") == 0) {
            st_platform_rifle_ask(argv[2]);
        } else if (argc == 2 && strcmp(argv[1], "forget") == 0) {
            st_platform_rifle_forget();
        } else if (argc == 3 && strcmp(argv[1], "look") == 0) {
            st_platform_rifles_look(atoi(argv[2]) != 0);
        }
        char s[360];
        st_link_state(s, sizeof s);
        reply("@ok link %s", s);
    } else if (strcmp(argv[0], "agents") == 0) {
        if (argc == 2) {
            st_platform_set_agents(strcmp(argv[1], "on") == 0);
        }
        reply("@ok agents %s", st_platform_agents() ? "on" : "off");
    } else if (strcmp(argv[0], "holds") == 0) {
        cmd_holds(argc, argv);
    } else if (strcmp(argv[0], "ota") == 0) {
        cmd_ota(argc, argv);
    } else if (strcmp(argv[0], "keyboard") == 0) {
        char s[160];
        st_keyboard_status(s, sizeof s);
        reply("@ok keyboard %s", s);
    } else if (strcmp(argv[0], "touch") == 0 && argc == 6 && strcmp(argv[1], "burst") == 0) {
        /* n quick taps at x y, each held ms and ms apart, queued as the touch task queues a finger's: none lost */
        int x = atoi(argv[2]), y = atoi(argv[3]), n = atoi(argv[4]), ms = atoi(argv[5]);
        n = n < 1 ? 1 : n > 50 ? 50 : n;
        ms = ms < 1 ? 1 : ms > 500 ? 500 : ms;
        for (int i = 0; i < n; i++) {
            st_touch_inject(true, x, y);
            vTaskDelay(pdMS_TO_TICKS(ms));
            st_touch_inject(false, x, y);
            vTaskDelay(pdMS_TO_TICKS(ms));
        }
        char s[160];
        st_touch_status(s, sizeof s);
        reply("@ok touch %s", s);
    } else if (strcmp(argv[0], "touch") == 0) {
        char s[160];
        st_touch_status(s, sizeof s);
        reply("@ok touch %s", s);
    } else if (strcmp(argv[0], "lastreset") == 0) {
        reply("@ok lastreset %s uptime_s=%" PRId64, st_started_line(), esp_timer_get_time() / 1000000);
    } else if (strcmp(argv[0], "hang") == 0) {
        /* the screen's lock taken and never given back, as a frozen screen: the task watchdog must restart the station */
        reply(lvgl_port_lock(LVGL_WAIT_MS) ? "@ok hang" : "@err busy");
    } else if (strcmp(argv[0], "off") == 0) {
        reply("@ok off");
        xTaskCreate(off_task, "off", 4096, NULL, 5, NULL);
    } else if (strcmp(argv[0], "loader") == 0) {
        char names[8];
        if (st_platform_apps(names, sizeof names) < 0) {
            reply("@err no loader in the flash");
            return false;
        }
        reply("@ok loader: it starts now, and answers on the USB port and on Wi-Fi (its help says what it does)");
        xTaskCreate(loader_task, "loader", 4096, NULL, 5, NULL);
    } else if (strcmp(argv[0], "reboot") == 0) {
        reply("@ok reboot");
        xTaskCreate(reboot_task, "reboot", 4096, NULL, 5, NULL);
    } else {
        reply("@err unknown %s: help says what there is", argv[0]);
    }
    return strncmp(out, "@ok", 3) == 0;
}

/* The two readers, the console's and the network's, one at a time: they share the reply */
static SemaphoreHandle_t s_one;

static bool execute_one(const char *command, char *out, size_t out_size, rc_line_fn write, void *write_ctx) {
    xSemaphoreTake(s_one, portMAX_DELAY);
    const bool ok = execute(command, out, out_size, write, write_ctx);
    xSemaphoreGive(s_one);
    return ok;
}

static const rc_net_config_t NET = {
    .execute = execute_one,
    .stack_size = 8192,
    .stack_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT,
    .last_reset = st_started_line,
};

static const rc_serial_config_t READER = {
    .execute = execute_one,
    .stack_size = 8192,
    .stack_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT,
    .priority = 2,
    .read_wait_ms = 1000,
};

void st_remote_start(void) {
    s_one = xSemaphoreCreateMutex();
    if (!s_one || rc_serial_start(&READER) != ESP_OK) {
        ESP_LOGE(TAG, "no remote control: no memory");
    }
}

void st_remote_start_net(void) {
    if (s_one && rc_net_init(&NET) == ESP_OK) {
        rc_net_set_enabled(st_platform_remote());
    }
}
