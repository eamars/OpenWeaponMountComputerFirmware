/*
 * The timer's commands for the remote control over its USB-C console. The reader of lines, the step that runs in the
 * LVGL task what touches LVGL (AGENTS.md: work runs on the task that owns it) and the pointer behind a tap are the
 * unit's and the station's too (components/rc_core).
 */
#include "tm_remote.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_core_dump.h"
#include "esp_heap_caps.h"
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
#include "tm_audio.h"
#include "tm_board.h"
#include "tm_display.h"
#include "tm_face.h"
#include "tm_ui.h"
#include "her_view.h"
#include "tm_network.h"
#include "firmware_check.h"
#include "ota_update.h"
#include "tm_platform.h"
#include "tm_settings.h"

#define LVGL_WAIT_MS 3000

/* The command being run: where its reply goes, and its lines before the reply (a snap's). One command at a time,
 * over USB or Wi-Fi: execute() holds s_one while it runs */
static SemaphoreHandle_t s_one;
static char *s_reply;
static size_t s_reply_size;
static rc_line_fn s_write;
static void *s_write_ctx;

static bool in_lvgl(void (*job)(void *arg), void *arg) {
    return rc_lvgl_run(job, arg, LVGL_WAIT_MS) == RC_LVGL_RAN;
}

static void reply(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void reply(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_reply, s_reply_size, fmt, ap);
    va_end(ap);
}

/* ---- state, lastreset ----------------------------------------------------------------------------------------------- */

static const char *reset_name(esp_reset_reason_t r) {
    switch (r) {
    case ESP_RST_POWERON: return "POWERON";
    case ESP_RST_SW: return "SW";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_USB: return "USB";
    case ESP_RST_JTAG: return "JTAG";
    case ESP_RST_EXT: return "EXT";
    default: return "OTHER";
    }
}

static void cmd_state(void) {
    tm_board_power_t p = tm_board_power();
    tm_display_state_t d = tm_display_state();
    tm_audio_state_t a = tm_audio_state();
    reply("@ok timer version=%s screen=%s touch=%s touches=%" PRIu32 " audio=%s pmic=%s expander=%s battery_mv=%u "
          "vin_mv=%u charging=%d yellow=%d blue=%d int_free=%u psram_free=%u up_s=%" PRId64 " reset=%s wifi=%s rc_wifi=%d dark=%d",
          esp_app_get_description()->version, d.panel ? "yes" : "no", d.touch, d.touches, a.up ? "yes" : "no",
          p.pmic ? "yes" : "no", p.expander ? "yes" : "no", p.battery_mv, p.vin_mv, p.charging,
          tm_board_button_down(TM_BUTTON_ID_YELLOW), tm_board_button_down(TM_BUTTON_ID_BLUE),
          (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
          esp_timer_get_time() / 1000000, reset_name(esp_reset_reason()), tm_network().state, tm_network_remote(), tm_ui_dark());
}

static void cmd_lastreset(void) {
    int n = snprintf(s_reply, s_reply_size, "@ok lastreset reason=%s uptime_s=%" PRId64, reset_name(esp_reset_reason()),
                     esp_timer_get_time() / 1000000);
    esp_core_dump_summary_t *d = malloc(sizeof *d);
    if (d && esp_core_dump_image_check() == ESP_OK && esp_core_dump_get_summary(d) == ESP_OK) {
        n += snprintf(s_reply + n, s_reply_size - n, " dump=yes task=%s pc=0x%08" PRIx32 " bt=", d->exc_task,
                      d->exc_pc);
        for (uint32_t i = 0; i < d->exc_bt_info.depth && i < 16 && n < (int)s_reply_size - 12; i++) {
            n += snprintf(s_reply + n, s_reply_size - n, "%s0x%08" PRIx32, i ? "," : "", d->exc_bt_info.bt[i]);
        }
    } else {
        snprintf(s_reply + n, s_reply_size - n, " dump=no");
    }
    free(d);
}

/* ---- snap, tap ------------------------------------------------------------------------------------------------------ */

static lv_draw_buf_t *s_snap;

static void snap_line(const char *line, void *ctx) {
    (void)ctx;
    if (s_write) {
        s_write(line, s_write_ctx);
    }
}

static void snap_job(void *arg) {
    (void)arg;
    lv_obj_update_layout(lv_screen_active());
    s_snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
}

/* The copy stays until the next snap, so a line the PC lost can be asked for again (`snap line <i>`), as the station's */
static void cmd_snap(void) {
    if (s_snap) {
        lv_draw_buf_destroy(s_snap);
        s_snap = NULL;
    }
    if (!lv_display_get_default() || !in_lvgl(snap_job, NULL)) {
        reply("@err busy");
        return;
    }
    if (!s_snap) {
        reply("@err nomem");
        return;
    }
    uint32_t w = s_snap->header.w, h = s_snap->header.h;
    uint32_t lines = rc_snap_print(s_snap->data, w, h, s_snap->header.stride, snap_line, NULL);
    reply("@ok snap %" PRIu32 " %" PRIu32 " lines=%" PRIu32, w, h, lines);
}

static void cmd_snap_line(uint32_t index) {
    if (!s_snap) {
        reply("@err no snap");
    } else if (!rc_snap_print_line(s_snap->data, s_snap->header.w, s_snap->header.h, s_snap->header.stride, index,
                                   snap_line, NULL)) {
        reply("@err no such line");
    } else {
        reply("@ok snap line %" PRIu32, index);
    }
}

/* The point is on the frame as LVGL draws it (tm_screen.h) */
#define TAP_WAIT_MAX_MS 1500

static void cmd_tap(int x, int y, int ms) {
    if (x < 0 || y < 0 || x >= TM_SCREEN_W || y >= TM_SCREEN_H || ms < 20 || ms > 3000) {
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
    if (finger && ms > TAP_WAIT_MAX_MS) {               /* as the unit's: a snap can then see the button held */
        lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);
        reply("@ok tap held");
        return;
    }
    if (!finger) {
        reply("@err nomem");
    } else if (!rc_pointer_wait((uint32_t)ms)) {
        reply("@err busy");
    } else {
        reply("@ok tap %d %d %d", x, y, ms);
    }
}

/* A finger drawn up or down across the round's middle, as a list is moved */
static void cmd_swipe(const char *dir) {
    int sign = strcmp(dir, "up") == 0 ? -1 : strcmp(dir, "down") == 0 ? 1 : 0;
    if (!sign) {
        reply("@err swipe <up|down>");
        return;
    }
    if (!lv_display_get_default() || !lvgl_port_lock(LVGL_WAIT_MS)) {
        reply("@err busy");
        return;
    }
    rc_point_t points[RC_POINTER_QUEUE_LEN];
    const int steps = RC_POINTER_QUEUE_LEN - 2, cx = TM_ROUND_X + TM_ROUND_R, cy = TM_ROUND_Y + TM_ROUND_R;
    for (int i = 0; i <= steps; i++) {
        points[i] = (rc_point_t){.x = cx, .y = cy - sign * 90 + sign * 180 * i / steps, .pressed = true, .hold_ms = 20};
    }
    points[steps + 1] = points[steps];
    points[steps + 1].pressed = false;
    points[steps + 1].hold_ms = 0;
    bool finger = rc_pointer_create() != NULL;
    if (finger) {
        rc_pointer_start(points, (size_t)steps + 2);
    }
    lvgl_port_unlock();
    if (!finger) {
        reply("@err nomem");
    } else if (!rc_pointer_wait((uint32_t)(steps + 1) * 20)) {
        reply("@err busy");
    } else {
        reply("@ok swipe %s", dir);
    }
}

/* ---- how the screen is drawn ---------------------------------------------------------------------------------------- */

static bool s_perf_full;
static tm_display_timing_t s_perf;

static void perf_reply(bool full);

static void perf_job(void *arg) {
    (void)arg;
    s_perf = tm_display_take_timing(s_perf_full);
}

/* The refreshes over s seconds: as the screen draws itself, or with the whole screen drawn every frame (full) */
static void cmd_perf(int seconds, bool full) {
    if (seconds < 1 || seconds > 30) {
        reply("@err perf <s 1-30> [full]");
        return;
    }
    s_perf_full = full;
    if (!lv_display_get_default() || !in_lvgl(perf_job, NULL)) {
        reply("@err busy");
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(seconds * 1000));
    s_perf_full = false;
    if (!in_lvgl(perf_job, NULL)) {
        reply("@err busy");
        return;
    }
    perf_reply(full);
}

/* A window open across other commands (a swipe): `perf start`, then `perf take` */
static void cmd_perf_window(bool start) {
    s_perf_full = false;
    if (!lv_display_get_default() || !in_lvgl(perf_job, NULL)) {
        reply("@err busy");
    } else if (start) {
        reply("@ok perf started");
    } else {
        perf_reply(false);
    }
}

static void perf_reply(bool full) {
    reply("@ok perf full=%d frames=%" PRIu32 " fps=%.1f refresh_avg_ms=%.1f refresh_max_ms=%.1f", full,
          s_perf.frames, s_perf.window_ms ? s_perf.frames * 1000.0f / s_perf.window_ms : 0.0f,
          s_perf.avg_us / 1000.0f, s_perf.max_us / 1000.0f);
}

/* What each part of the screen costs: the whole screen drawn now (lv_refr_now), then once with each part of the round
 * hidden, its cost the difference */
static char s_parts[512];

static uint32_t draw_whole_us(void) {
    lv_obj_invalidate(lv_screen_active());
    int64_t t0 = esp_timer_get_time();
    lv_refr_now(NULL);
    return (uint32_t)(esp_timer_get_time() - t0);
}

static void parts_job(void *arg) {
    (void)arg;
    lv_obj_t *round = lv_obj_get_child(lv_screen_active(), 0);
    uint32_t whole = draw_whole_us();
    size_t len = (size_t)snprintf(s_parts, sizeof s_parts, "whole_ms=%.1f", whole / 1000.0f);
    uint32_t n = round ? lv_obj_get_child_count(round) : 0;
    for (uint32_t i = 0; i < n && len < sizeof s_parts - 48; i++) {
        lv_obj_t *o = lv_obj_get_child(round, (int32_t)i);
        if (lv_obj_is_hidden(o)) {
            continue;
        }
        lv_obj_set_hidden(o, true);
        uint32_t without = draw_whole_us();
        lv_obj_set_hidden(o, false);
        len += (size_t)snprintf(s_parts + len, sizeof s_parts - len, " %s%" PRIu32 "=%.1f",
                                lv_obj_check_type(o, &lv_arclabel_class) ? "arclabel" :
                                lv_obj_check_type(o, &lv_arc_class) ? "arc" :
                                lv_obj_check_type(o, &lv_label_class) ? "label" : "obj", i,
                                ((int32_t)whole - (int32_t)without) / 1000.0f);
    }
    draw_whole_us();
}

/* ---- her face ---------------------------------------------------------------------------------------------------- */

static struct {
    int argc;
    char *const *argv;
    bool ok;
} s_her_cmd;

static void her_job(void *arg) {
    (void)arg;
    int argc = s_her_cmd.argc;
    char *const *argv = s_her_cmd.argv;
    s_her_cmd.ok = true;
    if (argc >= 2 && strcmp(argv[1], "on") == 0) {
        tm_ui_her(true, argc >= 3 ? (uint8_t)atoi(argv[2]) : 128);
    } else if (argc == 2 && strcmp(argv[1], "off") == 0) {
        tm_ui_her(false, 0);
    } else if (argc == 3 && strcmp(argv[1], "face") == 0) {
        s_her_cmd.ok = her_view_express(argv[2]);
    } else if (argc != 1) {
        s_her_cmd.ok = false;
    }
}

/* her: who, and what composing her has cost since last asked; her on [dim] | off | face <expression> */
static void cmd_her(int argc, char *const *argv) {
    s_her_cmd.argc = argc;
    s_her_cmd.argv = argv;
    if (!lv_display_get_default() || !in_lvgl(her_job, NULL)) {
        reply("@err busy");
        return;
    }
    if (!s_her_cmd.ok) {
        reply("@err her [on [dim 0-255] | off | face <expression>]");
        return;
    }
    uint32_t frames, mean_us, max_us, area;
    her_view_stats(&frames, &mean_us, &max_us, &area);
    reply("@ok her girl=%s present=%d shown=%d frames=%" PRIu32 " compose_mean_ms=%.1f compose_max_ms=%.1f area_pct=%"
          PRIu32, her_name(), her_present(), her_view_shown(), frames, mean_us / 1000.0f, max_us / 1000.0f, area);
}

/* ---- the board ------------------------------------------------------------------------------------------------------ */

static void cmd_power(void) {
    tm_board_power_t p = tm_board_power();
    reply("@ok power pmic=%d battery_mv=%u vin_mv=%u charging=%d", p.pmic, p.battery_mv, p.vin_mv, p.charging);
}

static void cmd_reg(const char *chip, const char *hex) {
    bool ioe = strcmp(chip, "ioe") == 0;
    if (!ioe && strcmp(chip, "pm") != 0) {
        reply("@err reg <pm|ioe> <hex>");
        return;
    }
    unsigned r = (unsigned)strtoul(hex, NULL, 16);
    uint8_t v = 0;
    esp_err_t err = tm_board_reg_read(ioe, (uint8_t)r, &v);
    if (err != ESP_OK) {
        reply("@err reg %s 0x%02X %s", chip, r, esp_err_to_name(err));
        return;
    }
    reply("@ok reg %s 0x%02X=0x%02X", chip, r, v);
}

static void cmd_audio(void) {
    tm_audio_state_t a = tm_audio_state();
    reply("@ok audio up=%d listening=%d left_ms=%" PRIu32 " line_db=%.1f sounds=%" PRIu32 " floor_db=%.1f peak_db=%.1f "
          "vol=%d gain_db=%.1f samples=%" PRIu64 " lost_ms=%" PRIu32 " fetch_max_ms=%.1f", a.up, a.listening, a.listen_left_ms, a.line_db, a.sounds, a.floor_db,
          a.peak_db, a.out_volume, a.in_gain_db, a.samples, a.lost_ms,
          tm_audio_fetch_max_us() / 1000.0f);
}

/* ---- the face ------------------------------------------------------------------------------------------------------- */

static void face_job(void *arg) {
    tm_face_show(*(bool *)arg);
}

static void cmd_face(bool face) {
    if (!lv_display_get_default() || !in_lvgl(face_job, &face)) {
        reply("@err busy");
        return;
    }
    reply("@ok %s", face ? "face" : "check");
}

/* ---- the run ------------------------------------------------------------------------------------------------------- */

typedef struct {
    bool shown;
    tm_run_t run;
} run_copy_t;

static run_copy_t s_run_copy;           /* one command at a time (s_one) */

static void run_copy_job(void *arg) {
    (void)arg;
    s_run_copy.shown = tm_face_shown();
    s_run_copy.run = *tm_run_get();
}

/* The run as it stands: its state and each shot's time from the beep (PRS: +hit, +late) */
static void cmd_run(void) {
    if (!lv_display_get_default() || !in_lvgl(run_copy_job, NULL)) {
        reply("@err busy");
        return;
    }
    static const char *STATES[] = {"ready", "standby", "running", "armed"};
    const tm_run_t *r = &s_run_copy.run;
    size_t len = (size_t)snprintf(s_reply, s_reply_size,
                                  "@ok run face=%d timer=%s state=%s string=%" PRIu32 " result=%d kept=%d cut_short=%d"
                                  " shots=%" PRIu32 " elapsed_ms=%" PRIu32 " stage_ms=%" PRIu32 " at_ms=",
                                  s_run_copy.shown, r->timer == TM_TIMER_PRS ? "prs" : "ipsc", STATES[r->state],
                                  r->string_no, r->has_result, r->kept, r->cut_short, r->shots, r->elapsed_ms,
                                  tm_settings()->prs_stage_ms);
    for (uint32_t i = 0; i < r->shots && len + 24 < s_reply_size; i++) {
        len += (size_t)snprintf(s_reply + len, s_reply_size - len, "%s%" PRIu32 "%s%s%s", i ? "," : "",
                                r->shot[i].at_ms, r->shot[i].hit ? "+hit" : "", r->shot[i].late ? "+late" : "",
                                r->shot[i].out ? "+out" : "");
    }
    if (r->shots == 0) {
        snprintf(s_reply + len, s_reply_size - len, "-");
    }
}

static void timer_job(void *arg) {
    tm_run_set_timer(*(tm_timer_t *)arg);
}

/* The timer in use, as its menu will choose it: only in Ready */
static void cmd_timer(int argc, char **argv) {
    tm_timer_t t = TM_TIMER_IPSC;
    if (argc != 2 || (strcmp(argv[1], "prs") != 0 && strcmp(argv[1], "ipsc") != 0)) {
        reply("@err timer <ipsc|prs>");
        return;
    }
    t = strcmp(argv[1], "prs") == 0 ? TM_TIMER_PRS : TM_TIMER_IPSC;
    if (!lv_display_get_default() || !in_lvgl(timer_job, &t) || !in_lvgl(run_copy_job, NULL)) {
        reply("@err busy");
        return;
    }
    if (s_run_copy.run.timer != t) {
        reply("@err timer: changed only in Ready");
        return;
    }
    reply("@ok timer %s", argv[1]);
}

typedef struct {
    uint8_t gun;
    int8_t line_db;             /* 0: the gun's own */
    bool line, apart;           /* what is asked: the gun alone, its line too, or the least time apart */
    uint8_t apart_no;
} gun_ask_t;

static void gun_job(void *arg) {
    const gun_ask_t *a = arg;
    tm_settings_t st = *tm_settings();
    if (a->apart) {
        st.apart = a->apart_no;
        tm_settings_set(&st);
        return;
    }
    st.gun = a->gun;
    if (a->line) {
        st.line_db[a->gun] = a->line_db;
    }
    tm_settings_set(&st);
    tm_platform_shot_line(tm_gun_line_db((tm_gun_t)st.gun));
}

static void skin_job(void *arg) {
    tm_settings_t st = *tm_settings();
    st.skin = *(uint8_t *)arg;
    tm_settings_set(&st);
}

/* skin: the one worn, and which can be; skin <0-2> wears another (0 Standard, 1 Claude, 2 DeepSeek) and restarts */
static void cmd_skin(int argc, char **argv) {
    uint8_t skin = argc == 2 ? (uint8_t)atoi(argv[1]) : tm_settings()->skin;
    if (skin >= TM_SKINS || !tm_platform_has_skin(skin)) {
        reply("@err skin <0-2>, its face in the flash");
        return;
    }
    if (argc == 2 && (!lv_display_get_default() || !in_lvgl(skin_job, &skin))) {
        reply("@err busy");
        return;
    }
    reply("@ok skin %u claude=%d deepseek=%d", skin, tm_platform_has_skin(TM_SKIN_CLAUDE),
          tm_platform_has_skin(TM_SKIN_DEEPSEEK));
    if (argc == 2) {
        tm_platform_reboot();
    }
}

/* gun: the Microphone page's choice, and its line; gun <0-2> changes it (0 unsuppressed, 1 suppressed, 2 suppressed .22) */
/* gun [0-2 [line dBFS]]: which gun, and its line (0: its own); gun apart <0-3>: the least time between two shots */
static void cmd_gun(int argc, char **argv) {
    gun_ask_t a = {0};
    if (argc == 3 && strcmp(argv[1], "apart") == 0) {
        a.apart = true;
        a.apart_no = (uint8_t)atoi(argv[2]);
    } else if (argc >= 2) {
        const int gun = atoi(argv[1]), line = argc >= 3 ? atoi(argv[2]) : 0;
        a = (gun_ask_t){.gun = (uint8_t)gun, .line = argc >= 3, .line_db = (int8_t)line};
        if (gun < 0 || gun >= TM_GUNS || (line && (line < TM_LINE_MIN_DB || line > TM_LINE_MAX_DB))) {
            a.gun = TM_GUNS;
        }
    }
    if (a.gun >= TM_GUNS || a.apart_no >= TM_APARTS) {
        reply("@err gun [<0-2> [<line dBFS, 0 its own>]] | apart <0-3>");
        return;
    }
    if (argc >= 2 && (!lv_display_get_default() || !in_lvgl(gun_job, &a))) {
        reply("@err busy");
        return;
    }
    const tm_settings_t *st = tm_settings();
    reply("@ok gun %u line=%.0f dBFS own=%.0f apart_ms=%" PRIu32, st->gun, tm_gun_line_db((tm_gun_t)st->gun),
          tm_gun_own_line_db((tm_gun_t)st->gun), tm_apart_ms(st->apart));
}

/* Start a string whose shots the timer plays itself: clicks at every multiple of every_ms from the beep */
static void cmd_drill(int argc, char **argv) {
    uint32_t clicks = argc >= 2 ? (uint32_t)strtoul(argv[1], NULL, 10) : 5;
    uint32_t every = argc >= 3 ? (uint32_t)strtoul(argv[2], NULL, 10) : 1000;
    if (!lv_display_get_default() || !in_lvgl(run_copy_job, NULL)) {
        reply("@err busy");
        return;
    }
    if (!s_run_copy.shown || s_run_copy.run.state != TM_STATE_READY) {
        reply("@err drill: the face in Ready first");
        return;
    }
    if (tm_audio_drill(clicks, every) != ESP_OK) {
        reply("@err drill <clicks 1-20> <every_ms 500-5000>");
        return;
    }
    tm_face_press(TM_BUTTON_BLUE, false);      /* Ready, then Start */
    tm_face_press(TM_BUTTON_BLUE, false);
    reply("@ok drill clicks=%" PRIu32 " every_ms=%" PRIu32, clicks, every);
}

/* ---- the reader ----------------------------------------------------------------------------------------------------- */

static void reboot_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(200));             /* the reply out first */
    firmware_check_restart_asked();
    esp_restart();
}

static uint32_t s_off_for;              /* off <s>: 0, until the red button */

static void off_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(200));
    if (s_off_for) {
        tm_board_power_off_for(s_off_for);
    } else {
        tm_board_power_off();
    }
}

/* ota: where the update stands; ota check: look for one now; ota install: the one offered */
static void cmd_ota(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "check") == 0) {
        tm_platform_update_check();
    } else if (argc == 2 && strcmp(argv[1], "install") == 0) {
        tm_platform_update_install();
    } else if (argc != 1) {
        reply("@err ota [check|install]");
        return;
    }
    ota_status_t s;
    char version[32], back[32] = "-";
    ota_mode_get_status(&s, version, sizeof version);
    firmware_check_fell_back(back, sizeof back);
    reply("@ok ota state=%s check=%s version=%s step=%s read=%d size=%d err=%s fallback=%s pending=%d fellback=%s",
          ota_status_state_name(s.state), ota_check_name(s.check), version[0] ? version : "-",
          s.step && s.step[0] ? s.step : "-", s.read, s.size, s.err == ESP_OK ? "-" : esp_err_to_name(s.err),
          firmware_fallback_name(firmware_check_fallback()), firmware_check_pending(), back[0] ? back : "-");
}

/* idle <s>: the screen dark after s seconds, not 5 minutes, until the timer starts again */
static void idle_job(void *arg) {
    tm_ui_idle_after(*(uint32_t *)arg);
}

/* red: the red button held, the Power menu */
static void red_job(void *arg) {
    (void)arg;
    tm_ui_power_menu();
}

/* wifi: where it stands; wifi on|off: the radio; wifi rc 0|1: the remote control over it; wifi forget: set up anew */
static void cmd_wifi(int argc, char **argv) {
    if (argc == 2 && (strcmp(argv[1], "on") == 0 || strcmp(argv[1], "off") == 0)) {
        tm_network_radio(strcmp(argv[1], "on") == 0);
    } else if (argc == 3 && strcmp(argv[1], "rc") == 0) {
        esp_err_t err = tm_network_set_remote(atoi(argv[2]) != 0);
        if (err != ESP_OK) {
            reply("@err wifi rc not saved: %s", esp_err_to_name(err));
            return;
        }
    } else if (argc == 2 && strcmp(argv[1], "forget") == 0) {
        tm_network_forget();
    } else if (argc != 1) {
        reply("@err wifi [on|off|rc <0|1>|forget]");
        return;
    }
    tm_network_t n = tm_network();
    reply("@ok wifi=%s rc=%d host=%s.local ip=%s setup=%s pop=%s", n.state, tm_network_remote(), n.host,
          n.address[0] ? n.address : "-", n.setup_name[0] ? n.setup_name : "-", n.pop[0] ? n.pop : "-");
}

static bool execute_one(const char *command, char *out, size_t out_size, rc_line_fn write, void *write_ctx) {
    char line[RC_LINE_MAX + 1];                 /* cut into words in place */
    char *rest = NULL;
    snprintf(line, sizeof line, "%s", command);
    s_reply = out;
    s_reply_size = out_size;
    s_write = write;
    s_write_ctx = write_ctx;
    char *argv[6] = {0};
    int argc = 0;
    for (char *t = strtok_r(line, " ", &rest); t && argc < 6; t = strtok_r(NULL, " ", &rest)) {
        argv[argc++] = t;
    }
    const char *c = argc ? argv[0] : "";
    if (argc == 0) {
        reply("@err empty");
    } else if (strcmp(c, "help") == 0) {
        reply("@ok help state snap tap lastreset reboot power off i2c reg pin bright vib touch beep sweep listen vol "
              "red idle led skin gain analog gun audio face check button shot run drill timer swipe perf her wifi");
    } else if (strcmp(c, "wifi") == 0) {
        cmd_wifi(argc, argv);
    } else if (strcmp(c, "pin") == 0 && argc == 3) {
        /* an expander pin by its schematic name (PYG2 to PYG14), for bring-up: a part's supply or enable by hand */
        int pyg = atoi(argv[1]);
        esp_err_t err = tm_board_ioe_write(pyg, atoi(argv[2]) != 0);
        if (err != ESP_OK) {
            reply("@err pin %d %s", pyg, esp_err_to_name(err));
        } else {
            reply("@ok pin %d=%d", pyg, atoi(argv[2]) != 0);
        }
    } else if (strcmp(c, "state") == 0) {
        cmd_state();
    } else if (strcmp(c, "snap") == 0 && argc == 3 && strcmp(argv[1], "line") == 0) {
        cmd_snap_line((uint32_t)strtoul(argv[2], NULL, 10));
    } else if (strcmp(c, "snap") == 0) {
        cmd_snap();
    } else if (strcmp(c, "tap") == 0 && argc >= 3) {
        cmd_tap(atoi(argv[1]), atoi(argv[2]), argc >= 4 ? atoi(argv[3]) : 100);
    } else if (strcmp(c, "lastreset") == 0) {
        cmd_lastreset();
    } else if (strcmp(c, "reboot") == 0) {
        reply("@ok reboot");
        xTaskCreate(reboot_task, "reboot", 4096, NULL, 5, NULL);
    } else if (strcmp(c, "power") == 0) {
        cmd_power();
    } else if (strcmp(c, "idle") == 0 && argc == 2) {
        uint32_t ms = (uint32_t)atoi(argv[1]) * 1000;
        reply(ms && lv_display_get_default() && in_lvgl(idle_job, &ms) ? "@ok idle dark after %s s"
                                                                       : "@err idle <s> (%s)", argv[1]);
    } else if (strcmp(c, "led") == 0 && argc == 2) {
        reply(tm_board_led(atoi(argv[1]) != 0) == ESP_OK ? "@ok led %s" : "@err led <0|1> (%s)", argv[1]);
    } else if (strcmp(c, "ota") == 0) {
        cmd_ota(argc, argv);
    } else if (strcmp(c, "red") == 0) {
        reply(lv_display_get_default() && tm_face_shown() && in_lvgl(red_job, NULL) ? "@ok red held" : "@err busy");
    } else if (strcmp(c, "off") == 0 && argc == 2) {        /* and on again by itself */
        s_off_for = (uint32_t)atoi(argv[1]);
        reply("@ok off for %s s", argv[1]);
        xTaskCreate(off_task, "off", 4096, NULL, 5, NULL);
    } else if (strcmp(c, "clock") == 0) {
        reply("@ok clock s=%" PRIu32, tm_platform_clock_s());
    } else if (strcmp(c, "off") == 0) {
        reply("@ok off (the power button starts it again)");
        xTaskCreate(off_task, "off", 4096, NULL, 5, NULL);
    } else if (strcmp(c, "i2c") == 0) {
        char found[96];
        tm_board_i2c_scan(found, sizeof found);
        reply("@ok i2c %s", found[0] ? found : "none");
    } else if (strcmp(c, "reg") == 0 && argc == 3) {
        cmd_reg(argv[1], argv[2]);
    } else if (strcmp(c, "bright") == 0 && argc == 2) {
        tm_display_brightness((uint8_t)atoi(argv[1]));
        reply("@ok bright %d", atoi(argv[1]));
    } else if (strcmp(c, "vib") == 0 && argc >= 2) {
        int ms = atoi(argv[1]);
        if (ms <= 0 || ms > 2000) {
            reply("@err vib <ms 1-2000> [duty 0-100]");
        } else {
            tm_board_vibrate((uint32_t)ms, argc >= 3 ? atoi(argv[2]) : 100);
            reply("@ok vib %d", ms);
        }
    } else if (strcmp(c, "skin") == 0) {
        cmd_skin(argc, argv);
    } else if (strcmp(c, "gun") == 0) {
        cmd_gun(argc, argv);
    } else if (strcmp(c, "her") == 0) {
        cmd_her(argc, argv);
    } else if (strcmp(c, "perf") == 0 && argc == 2 && strcmp(argv[1], "parts") == 0) {
        s_parts[0] = 0;
        if (!in_lvgl(parts_job, NULL)) {
            reply("@err busy");
        } else {
            reply("@ok perf %s", s_parts);
        }
    } else if (strcmp(c, "perf") == 0 && argc == 2 && (strcmp(argv[1], "start") == 0 || strcmp(argv[1], "take") == 0)) {
        cmd_perf_window(strcmp(argv[1], "start") == 0);
    } else if (strcmp(c, "perf") == 0 && argc >= 2) {
        cmd_perf(atoi(argv[1]), argc >= 3 && strcmp(argv[2], "full") == 0);
    } else if (strcmp(c, "touch") == 0 && argc == 2) {
        tm_display_touch_trace((uint32_t)atoi(argv[1]));
        reply("@ok touch tracing %d s in the log", atoi(argv[1]));
    } else if (strcmp(c, "beep") == 0) {
        uint32_t hz = argc >= 2 ? (uint32_t)atoi(argv[1]) : tm_beep_hz();
        uint32_t ms = argc >= 3 ? (uint32_t)atoi(argv[2]) : 300;
        int vol = argc >= 4 ? atoi(argv[3]) : 100;
        tm_tone_t tone = argc >= 5 && strcmp(argv[4], "sine") == 0 ? TM_TONE_SINE : TM_TONE_SQUARE;
        esp_err_t err = tm_audio_beep(hz, ms, vol, tone);
        if (err == ESP_OK) {
            reply("@ok beep hz=%" PRIu32 " ms=%" PRIu32 " vol=%d %s", hz, ms, vol,
                  tone == TM_TONE_SINE ? "sine" : "square");
        } else {
            reply("@err beep %s (hz 100-12000, ms 1-5000, vol 0-100)", esp_err_to_name(err));
        }
    } else if (strcmp(c, "sweep") == 0 && argc >= 4) {
        esp_err_t err = tm_audio_sweep((uint32_t)atoi(argv[1]), (uint32_t)atoi(argv[2]), (uint32_t)atoi(argv[3]),
                                       argc >= 5 ? atoi(argv[4]) : 50);
        if (err == ESP_OK) {
            reply("@ok sweep (the log has what the microphone hears)");
        } else {
            reply("@err sweep %s", esp_err_to_name(err));
        }
    } else if (strcmp(c, "listen") == 0 && argc >= 2) {
        float line_db = argc >= 3 ? strtof(argv[2], NULL) : tm_gun_line_db((tm_gun_t)tm_settings()->gun);
        tm_audio_listen((uint32_t)atoi(argv[1]), line_db);
        reply("@ok listen %d s line=%.1f dBFS (sounds in the log)", atoi(argv[1]), line_db);
    } else if (strcmp(c, "vol") == 0 && argc == 2) {
        tm_audio_set_out_volume(atoi(argv[1]));
        reply("@ok vol %d", tm_audio_state().out_volume);
    } else if (strcmp(c, "gain") == 0 && argc == 2) {
        tm_audio_set_in_gain(strtof(argv[1], NULL));
        reply("@ok gain %.1f dB", tm_audio_state().in_gain_db);
    } else if (strcmp(c, "analog") == 0 && argc == 2) {
        reply(tm_audio_set_analog_gain(atoi(argv[1])) == ESP_OK ? "@ok analog %s dB"
                                                               : "@err analog <0-30, steps of 3> (%s)", argv[1]);
    } else if (strcmp(c, "audio") == 0) {
        cmd_audio();
    } else if (strcmp(c, "face") == 0) {
        cmd_face(true);
    } else if (strcmp(c, "check") == 0) {
        cmd_face(false);
    } else if (strcmp(c, "button") == 0 && argc >= 2) {
        bool blue = strcmp(argv[1], "blue") == 0;
        if (!blue && strcmp(argv[1], "yellow") != 0) {
            reply("@err button <blue|yellow> [hold]");
        } else {
            tm_face_press(blue ? TM_BUTTON_BLUE : TM_BUTTON_YELLOW, false);
            if (argc >= 3 && strcmp(argv[2], "hold") == 0) {
                tm_face_press(TM_BUTTON_BLUE, true);
            }
            reply("@ok button %s%s", argv[1], argc >= 3 ? " hold" : "");
        }
    } else if (strcmp(c, "shot") == 0) {
        tm_face_shot();
        reply("@ok shot");
    } else if (strcmp(c, "swipe") == 0 && argc == 2) {
        cmd_swipe(argv[1]);
    } else if (strcmp(c, "run") == 0) {
        cmd_run();
    } else if (strcmp(c, "drill") == 0) {
        cmd_drill(argc, argv);
    } else if (strcmp(c, "timer") == 0) {
        cmd_timer(argc, argv);
    } else {
        reply("@err unknown %s", c);
    }
    return strncmp(out, "@ok", 3) == 0;
}

static bool execute(const char *command, char *out, size_t out_size, rc_line_fn write, void *write_ctx) {
    xSemaphoreTake(s_one, portMAX_DELAY);
    bool ok = execute_one(command, out, out_size, write, write_ctx);
    xSemaphoreGive(s_one);
    return ok;
}

static const char *last_reset(void) {
    return reset_name(esp_reset_reason());
}

/* The readers' stacks in internal RAM: lastreset reads the stored dump, which maps the flash (ADR-030) */
static const rc_serial_config_t READER = {
    .execute = execute,
    .stack_size = 8192,
    .stack_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT,
    .priority = 2,
    .read_wait_ms = 1000,
};

static const rc_net_config_t NET = {
    .execute = execute,
    .stack_size = 8192,
    .stack_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT,
    .last_reset = last_reset,
};

void tm_remote_start(void) {
    s_one = xSemaphoreCreateMutex();
    if (s_one == NULL || rc_serial_start(&READER) != ESP_OK) {
        printf("remote control: no memory\n");
    }
}

void tm_remote_start_wifi(void) {
    if (rc_net_init(&NET) != ESP_OK) {
        printf("remote control over Wi-Fi: no memory\n");
        return;
    }
    rc_net_set_enabled(tm_network_remote());
}
