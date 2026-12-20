/*
 * The station's remote control over its USB-C console. A task reads lines; what touches LVGL runs in the LVGL task
 * (lv_async_call, the task's stack), as on the unit (AGENTS.md: work runs on the task that owns it). A tap is a finger
 * of its own, a pointer the page sees as a touch, never as a key.
 */
#include <dirent.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bsp/esp-bsp.h"
#include "driver/usb_serial_jtag.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_core_dump.h"
#include "esp_heap_caps.h"
#include "esp_lvgl_port.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "rc_snap.h"
#include "firmware_check.h"
#include "st_board.h"
#include "st_c6.h"
#include "st_kestrel.h"
#include "st_nav.h"
#include "st_platform.h"
#include "st_remote.h"
#include "st_theme.h"

#define CMD_LINE_MAX 128
#define CMD_REPLY_MAX 1024
#define LVGL_WAIT_MS 3000

static char s_line[CMD_LINE_MAX + 1];
static char s_reply[CMD_REPLY_MAX];

/* ---- running in the LVGL task ------------------------------------------------------------------------------------ */

typedef void (*lvgl_job_t)(void *arg);

static SemaphoreHandle_t s_done;
static lvgl_job_t s_job;
static void *s_job_arg;
static bool s_job_wanted;

static void job_async(void *unused) {
    (void)unused;
    if (s_job_wanted) {                 /* the command may have given up waiting */
        s_job(s_job_arg);
        s_job_wanted = false;
        xSemaphoreGive(s_done);
    }
}

/* Runs job(arg) in the LVGL task and waits for it; false when LVGL does not take it in time */
static bool in_lvgl(lvgl_job_t job, void *arg) {
    if (!lvgl_port_lock(LVGL_WAIT_MS)) {
        return false;
    }
    s_job = job;
    s_job_arg = arg;
    s_job_wanted = true;
    xSemaphoreTake(s_done, 0);
    lv_async_call(job_async, NULL);
    lvgl_port_unlock();
    lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);
    if (xSemaphoreTake(s_done, pdMS_TO_TICKS(LVGL_WAIT_MS)) != pdTRUE) {
        if (lvgl_port_lock(LVGL_WAIT_MS)) {
            s_job_wanted = false;
            lvgl_port_unlock();
        }
        return false;
    }
    return true;
}

/* ---- the reply ---------------------------------------------------------------------------------------------------- */

static void reply(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void reply(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_reply, sizeof s_reply, fmt, ap);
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

static int rotation(void) {
    char v[4];
    return st_platform_setting("rot", v, sizeof v) && atoi(v) == 3 ? 3 : 1;
}

typedef struct {
    char page[40];
} state_t;

static void state_job(void *arg) {
    state_t *s = arg;
    int a = 0;
    const st_page_t *p = st_nav_current(&a);
    snprintf(s->page, sizeof s->page, "%s/%d", p ? p->name : "-", a);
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
          " reset=%s c6=%s",
          rotation(), s.page, esp_app_get_description()->version, chip.revision / 100, chip.revision % 100,
          lv_display_get_default() ? "yes" : "no", card ? "yes" : "no",
          (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
          esp_timer_get_time() / 1000000, reset_name(esp_reset_reason()), c6);
}

static void cmd_lastreset(void) {
    int n = snprintf(s_reply, sizeof s_reply, "@ok lastreset reason=%s", reset_name(esp_reset_reason()));
    esp_core_dump_summary_t *d = malloc(sizeof *d);
    if (d && esp_core_dump_image_check() == ESP_OK && esp_core_dump_get_summary(d) == ESP_OK) {
        snprintf(s_reply + n, sizeof s_reply - n, " dump=yes task=%s pc=0x%08" PRIx32, d->exc_task, d->exc_pc);
    } else {
        snprintf(s_reply + n, sizeof s_reply - n, " dump=no");
    }
    free(d);
}

/* ---- snap ----------------------------------------------------------------------------------------------------------- */

static lv_draw_buf_t *s_snap;

static void snap_line(const char *line, void *ctx) {
    (void)ctx;
    printf("%s\n", line);
}

/* The page and what is open over it (a dialog, on the top layer, which a copy of the screen leaves out: moved onto
 * the screen for the copy, and back) */
static void snap_job(void *arg) {
    (void)arg;
    lv_obj_t *over[8];
    uint32_t n_over = lv_obj_get_child_count(lv_layer_top());
    n_over = n_over > 8 ? 8 : n_over;
    for (uint32_t i = 0; i < n_over; i++) {
        over[i] = lv_obj_get_child(lv_layer_top(), 0);
        lv_obj_set_parent(over[i], lv_screen_active());
    }
    lv_obj_update_layout(lv_screen_active());
    s_snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
    for (uint32_t i = 0; i < n_over; i++) {
        lv_obj_set_parent(over[i], lv_layer_top());
    }
}

static void cmd_snap(void) {
    s_snap = NULL;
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
    lv_draw_buf_destroy(s_snap);
    s_snap = NULL;
    reply("@ok snap %" PRIu32 " %" PRIu32 " lines=%" PRIu32, w, h, lines);
}

/* ---- tap: a finger of its own --------------------------------------------------------------------------------------- */

static lv_indev_t *s_finger;
static volatile int32_t s_finger_x, s_finger_y;
static volatile bool s_finger_down;

static void finger_read(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    data->point.x = s_finger_x;
    data->point.y = s_finger_y;
    data->state = s_finger_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* The point on the screen as the station draws it (1280 x 720), turned back to the panel's own, which LVGL turns
 * again by the display's rotation (lv_display_rotate_point), as it does a real finger's */
static void finger_job(void *arg) {
    lv_point_t *p = arg;
    lv_display_t *d = lv_display_get_default();
    if (!s_finger) {
        s_finger = lv_indev_create();
        lv_indev_set_type(s_finger, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(s_finger, finger_read);
        lv_indev_set_display(s_finger, d);
    }
    int32_t hor = lv_display_get_original_horizontal_resolution(d), ver = lv_display_get_original_vertical_resolution(d);
    switch (lv_display_get_rotation(d)) {
    case LV_DISPLAY_ROTATION_90:
        s_finger_x = p->y;
        s_finger_y = ver - p->x - 1;
        break;
    case LV_DISPLAY_ROTATION_180:
        s_finger_x = hor - p->x - 1;
        s_finger_y = ver - p->y - 1;
        break;
    case LV_DISPLAY_ROTATION_270:
        s_finger_x = hor - p->y - 1;
        s_finger_y = p->x;
        break;
    default:
        s_finger_x = p->x;
        s_finger_y = p->y;
        break;
    }
}

static void cmd_tap(int x, int y, int ms) {
    lv_point_t p = {x, y};
    if (x < 0 || y < 0 || x >= ST_W || y >= ST_H || ms < 20 || ms > 3000) {
        reply("@err args");
        return;
    }
    if (!lv_display_get_default() || !in_lvgl(finger_job, &p)) {
        reply("@err busy");
        return;
    }
    s_finger_down = true;
    vTaskDelay(pdMS_TO_TICKS(ms < 80 ? 80 : ms));   /* longer than LVGL's read period (33 ms), so it is seen */
    s_finger_down = false;
    vTaskDelay(pdMS_TO_TICKS(100));
    reply("@ok tap %d %d %d", x, y, ms);
}

/* ---- key, open, rot ------------------------------------------------------------------------------------------------- */

static void key_job(void *arg) {
    st_nav_key(*(uint32_t *)arg);
}

static void cmd_key(const char *name) {
    static const struct {
        const char *name;
        uint32_t key;
    } NAMED[] = {{"up", LV_KEY_UP}, {"down", LV_KEY_DOWN}, {"left", LV_KEY_LEFT}, {"right", LV_KEY_RIGHT},
                 {"enter", LV_KEY_ENTER}, {"esc", LV_KEY_ESC}, {"tab", LV_KEY_NEXT}, {"back", LV_KEY_BACKSPACE},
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

static void rot_job(void *arg) {
    lv_display_t *d = lv_display_get_default();
    bsp_display_rotate(d, *(int *)arg == 3 ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_90);
    st_nav_refresh();
}

static void cmd_rot(int r) {
    if (r != 1 && r != 3) {
        reply("@err args (1: 90 degrees, 3: 270)");
        return;
    }
    char v[4];
    snprintf(v, sizeof v, "%d", r);
    st_platform_set_setting("rot", v);
    if (lv_display_get_default() && !in_lvgl(rot_job, &r)) {
        reply("@err busy");
        return;
    }
    reply("@ok rot=%d", r);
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
    int n = snprintf(s_reply, sizeof s_reply, "@ok ls %s:", path);
    struct dirent *e;
    while ((e = readdir(dir)) != NULL && n < (int)sizeof s_reply - 64) {
        n += snprintf(s_reply + n, sizeof s_reply - n, " %s%s", e->d_name, e->d_type == DT_DIR ? "/" : "");
    }
    closedir(dir);
    if (e) {
        snprintf(s_reply + n, sizeof s_reply - n, " ...");
    }
}

/* ---- the station's own hardware and its Kestrel ---------------------------------------------------------------- */

static void cmd_power(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "fast") == 0) {
        st_platform_set_fast_charge(atoi(argv[2]) != 0);
    } else if (argc == 3 && strcmp(argv[1], "usb") == 0) {
        st_platform_set_usb_out(atoi(argv[2]) != 0);
    } else if (argc != 1) {
        reply("@err power [fast 0|1 | usb 0|1]");
        return;
    }
    st_power_t p = st_platform_power();
    reply("@ok power known=%d percent=%d pack_mv=%d current_ma=%d charging=%d fast=%d usb_out=%d", p.known, p.percent,
          p.pack_mv, p.current_ma, p.charging, p.fast_charge, p.usb_out);
}

static void cmd_motion(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "cal") == 0 && !st_platform_motion_calibrate()) {
        reply("@err motion no_sensor");
        return;
    }
    char raw[220];
    st_board_motion_raw(raw, sizeof raw);
    reply("@ok motion %s", raw);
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
    int n = snprintf(s_reply, sizeof s_reply, "%s kestrel state=%d kestrel=%s found=%d guns=%d read=%d selected=%d "
                     "all=%d received=%" PRIu32 " msg=%s", ok ? "@ok" : "@err", (int)k.state,
                     k.kestrel[0] ? k.kestrel : "-", k.found, k.guns, k.read, k.selected, k.all, k.received, k.message);
    for (int i = 0; i < k.found && n < (int)sizeof s_reply - 32; i++) {
        n += snprintf(s_reply + n, sizeof s_reply - n, " %d=%s", i, k.found_names[i]);
    }
    for (int i = 0; i < k.guns && n < (int)sizeof s_reply - 64; i++) {
        st_gun_t g;
        if (st_kestrel_gun(i, &g)) {
            n += snprintf(s_reply + n, sizeof s_reply - n, " g%d=%s", i, g.v.name);
        }
    }
}

/* ---- Wi-Fi and the update, in the unit's words (rc_run.py reads both) -------------------------------------------- */

static void cmd_wifi(int argc, char **argv) {
    if (argc == 2 && (strcmp(argv[1], "on") == 0 || strcmp(argv[1], "off") == 0)) {
        st_platform_wifi_on(strcmp(argv[1], "on") == 0);
    } else if (argc == 2 && strcmp(argv[1], "forget") == 0) {
        st_platform_wifi_forget();
    } else if (argc != 1) {
        reply("@err wifi [on | off | forget]");
        return;
    }
    st_wifi_t w = st_platform_wifi();
    reply("@ok wifi=%s on=%d set_up=%d host=%s.local address=%s setup=%s", w.state, w.on, w.set_up,
          w.host[0] ? w.host : "-", w.address[0] ? w.address : "-", w.setup_name[0] ? w.setup_name : "-");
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

static void execute(char *line) {
    char *argv[5] = {0};
    int argc = 0;
    for (char *t = strtok(line, " "); t && argc < 5; t = strtok(NULL, " ")) {
        argv[argc++] = t;
    }
    if (argc == 0) {
        reply("@err empty");
    } else if (strcmp(argv[0], "help") == 0) {
        reply("@ok help state snap tap key open rot ls lastreset reboot power motion time beep kestrel wifi ota");
    } else if (strcmp(argv[0], "state") == 0) {
        cmd_state();
    } else if (strcmp(argv[0], "snap") == 0) {
        cmd_snap();
    } else if (strcmp(argv[0], "tap") == 0 && argc >= 3) {
        cmd_tap(atoi(argv[1]), atoi(argv[2]), argc >= 4 ? atoi(argv[3]) : 100);
    } else if (strcmp(argv[0], "key") == 0 && argc == 2) {
        cmd_key(argv[1]);
    } else if (strcmp(argv[0], "open") == 0 && argc == 2) {
        cmd_open(argv[1]);
    } else if (strcmp(argv[0], "rot") == 0 && argc == 2) {
        cmd_rot(atoi(argv[1]));
    } else if (strcmp(argv[0], "ls") == 0) {
        cmd_ls(argc >= 2 ? argv[1] : "");
    } else if (strcmp(argv[0], "power") == 0) {
        cmd_power(argc, argv);
    } else if (strcmp(argv[0], "motion") == 0) {
        cmd_motion(argc, argv);
    } else if (strcmp(argv[0], "time") == 0) {
        cmd_time(argc, argv);
    } else if (strcmp(argv[0], "beep") == 0) {
        st_platform_beep(argc >= 2 ? atoi(argv[1]) : 2000, argc >= 3 ? atoi(argv[2]) : 150);
        reply("@ok beep");
    } else if (strcmp(argv[0], "kestrel") == 0) {
        cmd_kestrel(argc, argv);
    } else if (strcmp(argv[0], "wifi") == 0) {
        cmd_wifi(argc, argv);
    } else if (strcmp(argv[0], "ota") == 0) {
        cmd_ota(argc, argv);
    } else if (strcmp(argv[0], "lastreset") == 0) {
        cmd_lastreset();
    } else if (strcmp(argv[0], "reboot") == 0) {
        reply("@ok reboot");
        xTaskCreate(reboot_task, "reboot", 4096, NULL, 5, NULL);
    } else {
        reply("@err unknown %s", argv[0]);
    }
}

static void remote_task(void *arg) {
    (void)arg;
    char chunk[32];
    size_t len = 0;
    bool discarding = false;
    while (usb_serial_jtag_read_bytes(chunk, sizeof chunk, 0) > 0) {
    }                                           /* what was typed before it started is not run */
    while (1) {
        int got = usb_serial_jtag_read_bytes(chunk, sizeof chunk, pdMS_TO_TICKS(1000));
        for (int i = 0; i < got; i++) {
            char c = chunk[i];
            if (c == '\r' || c == '\n') {
                if (!discarding && len > 0) {
                    s_line[len] = 0;
                    execute(s_line);
                    printf("%s\n", s_reply);    /* one printf a reply: never cut by a log line */
                    fflush(stdout);
                }
                len = 0;
                discarding = false;
            } else if (!discarding && len == CMD_LINE_MAX) {
                discarding = true;
                printf("@err too_long\n");
            } else if (!discarding) {
                s_line[len++] = c;
            }
        }
    }
}

void st_remote_start(void) {
    s_done = xSemaphoreCreateBinary();
    if (!s_done || xTaskCreate(remote_task, "remote", 8192, NULL, 2, NULL) != pdPASS) {
        printf("remote control: no memory\n");
    }
}
