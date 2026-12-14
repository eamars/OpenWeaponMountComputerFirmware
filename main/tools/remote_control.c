#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "settings_ui.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_check.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_debug_helpers.h"
#include "esp_lvgl_port.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_pm.h"
#include "lvgl.h"

#include "remote_control.h"
#include "mem_diag.h"
#include "app_cfg.h"
#include "power_page.h"
#include "ota_mode.h"
#include "common.h"
#include "bno085.h"
#include "digital_level_view_controller.h"  // the level's raw cant and pitch (grav)
#include "digital_level_view.h"             // the level tile's layers (layer)
#include "sensor_frame.h"
#include "low_power_mode.h"
#include "pmic_axp2101.h"
#include "ui_bridge.h"
#include "system_config.h"
#include "ui_theme.h"                  // the skin worn (skin)
#include "firmware_check.h"             // the fallback (ota, lastreset)
#include "wifi.h"
#include "wifi_page.h"
#include "app.h"
#include "main_tileview.h"
#include "display_shape.h"
#include "kestrel_service.h"
#include "buzzer.h"
#include "compass.h"
#include "ballistics.h"
#include "resolver.h"
#include "dope_view.h"
#include "display_flush.h"
#include "lvgl_display.h"
#include "crash_report.h"

#define TAG "RemoteControl"
#define NVS_NAMESPACE "RC"

// Every LVGL call from a command waits at most this long for the lock, then replies `@err busy`. Longer than the
// slowest screen work (a rotation, about 2 s in a build with the resolver), shorter than the host's 5 s for a reply
#define RC_LVGL_LOCK_TIMEOUT_MS 4000

// Gestures: a gesture not consumed by LVGL within its duration plus this margin is dropped
#define RC_GESTURE_MARGIN_MS 1000
#define RC_GESTURE_POLL_MS 10
#define RC_TAP_PRESS_MS 100
#define RC_TAP_HOLD_MAX_MS 3000     // `tap x y hold_ms`: a long press
#define RC_TAP_WAIT_MAX_MS 1500     // held longer, it answers at once (the serial stop timeout), so a snap can be taken
                                    // while it is held
#define RC_SWIPE_STEPS 6
#define RC_SWIPE_STEP_MS 25         // 6 steps over 150 ms
#define RC_SWIPE_DISTANCE_PCT 60
#define RC_POINT_QUEUE_LEN (RC_SWIPE_STEPS + 2)  // press, moves, release

#define RC_REBOOT_DELAY_US (100 * 1000)
#define RC_IDLE_WAKE_MAX_S 3600     // `idle <s>`: the longest timed idle

#define RC_MAX_ARGS 10  // "settings open How to pair"; "kestrel keep" and its slots

#define RC_BT_DEPTH 24
#define RC_HELP_COMMANDS "help state stats sleep lastreset bt pmic snap outline tap swipe tile rot wifi kestrel save idle wake reboot hang bnoreset settings ota top tear grav trace layer aim compass beep skin rifle stage weather solve"


typedef struct {
    int32_t x;          // logical coordinates, as LVGL sees them at the current rotation
    int32_t y;
    bool pressed;
    uint32_t hold_ms;   // how long this point stays current before the next one
} rc_point_t;


HEAPS_CAPS_ATTR remote_control_config_t remote_control_config;
const remote_control_config_t remote_control_config_default = {
    .serial_enable = true,  // on while the firmware is in development; flip before a release build
    .wifi_enable = false,   // anyone on the network could send commands: on only when wanted
};


static SemaphoreHandle_t rc_execute_mutex = NULL;

// Where the command being executed sends its lines besides the reply (the snap data): set by the transport for each
// command, under rc_execute_mutex
static remote_control_write_fn rc_write = NULL;
static void * rc_write_ctx = NULL;
static esp_timer_handle_t rc_reboot_timer = NULL;
static esp_timer_handle_t rc_idle_wake_timer = NULL;

// Virtual pointer. The queue is written by the command task and read by the LVGL task (read_cb);
// the spinlock lets a timed-out command drop the queue without the LVGL lock.
static lv_indev_t * rc_pointer = NULL;
static portMUX_TYPE rc_point_lock = portMUX_INITIALIZER_UNLOCKED;
HEAPS_CAPS_ATTR static rc_point_t rc_point_queue[RC_POINT_QUEUE_LEN];
static size_t rc_point_count = 0;
static size_t rc_point_index = 0;
static bool rc_point_active = false;
static uint32_t rc_point_start_tick = 0;
static rc_point_t rc_point_current = {0};
static volatile bool rc_gesture_pending = false;


esp_err_t load_remote_control_config() {
    // Saved before the Wi-Fi switch existed: loads with it off
    return load_config_grown(NVS_NAMESPACE, &remote_control_config, &remote_control_config_default,
                             sizeof(remote_control_config), offsetof(remote_control_config_t, wifi_enable));
}


esp_err_t save_remote_control_config() {
    return save_config(NVS_NAMESPACE, &remote_control_config, sizeof(remote_control_config));
}


// One line (no line ending) to the transport the command came from
static void rc_write_line(const char *line) {
    if (rc_write != NULL) {
        rc_write(line, rc_write_ctx);
    }
}


static bool rc_reply(char *reply, size_t reply_size, bool ok, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(reply, reply_size, fmt, args);
    va_end(args);

    return ok;
}


static bool rc_parse_long(const char *text, long *value) {
    char *end = NULL;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0') {
        return false;
    }

    *value = parsed;
    return true;
}


// LVGL rotates every pointer reading from panel coordinates into logical ones (lv_display_rotate_point).
// Apply the inverse so the queued logical point lands where it was asked for.
static void rc_pointer_logical_to_physical(lv_display_t * disp, int32_t x, int32_t y, lv_point_t * point) {
    int32_t hor_res = lv_display_get_original_horizontal_resolution(disp);
    int32_t ver_res = lv_display_get_original_vertical_resolution(disp);

    switch (lv_display_get_rotation(disp)) {
        case LV_DISPLAY_ROTATION_90:
            point->x = y;
            point->y = ver_res - x - 1;
            break;
        case LV_DISPLAY_ROTATION_180:
            point->x = hor_res - x - 1;
            point->y = ver_res - y - 1;
            break;
        case LV_DISPLAY_ROTATION_270:
            point->x = hor_res - y - 1;
            point->y = x;
            break;
        default:
            point->x = x;
            point->y = y;
            break;
    }
}


// Runs in the LVGL task with the LVGL lock held
static void rc_pointer_read_cb(lv_indev_t * indev, lv_indev_data_t * data) {
    uint32_t now = lv_tick_get();
    bool queue_empty = false;

    taskENTER_CRITICAL(&rc_point_lock);
    if (rc_point_active && lv_tick_diff(now, rc_point_start_tick) >= rc_point_current.hold_ms) {
        rc_point_index++;
        rc_point_active = false;
    }

    if (!rc_point_active) {
        if (rc_point_index < rc_point_count) {
            rc_point_current = rc_point_queue[rc_point_index];
            rc_point_start_tick = now;
            rc_point_active = true;

            // The last point (the release) is handed to LVGL now and processed in this same read.
            // The waiting command may reply without needing another read, so a tap whose release
            // stops the serial reader (Remote control switch) cannot wait on the blocked LVGL task.
            if (rc_point_index == rc_point_count - 1) {
                rc_gesture_pending = false;
            }
        }
        else {
            rc_point_count = 0;
            rc_point_index = 0;
            queue_empty = true;
        }
    }

    rc_point_t point = rc_point_current;
    taskEXIT_CRITICAL(&rc_point_lock);

    lv_display_t * disp = lv_indev_get_display(indev);
    if (disp == NULL) {
        disp = lv_display_get_default();
    }
    rc_pointer_logical_to_physical(disp, point.x, point.y, &data->point);
    data->state = point.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;

    // Nothing queued: stop polling so the LVGL task can sleep as before
    if (queue_empty) {
        lv_timer_pause(lv_indev_get_read_timer(indev));
    }
}


// Call with the LVGL lock held
static void rc_pointer_start(const rc_point_t * points, size_t count) {
    taskENTER_CRITICAL(&rc_point_lock);
    memcpy(rc_point_queue, points, count * sizeof(rc_point_t));
    rc_point_count = count;
    rc_point_index = 0;
    rc_point_active = false;
    rc_gesture_pending = true;
    taskEXIT_CRITICAL(&rc_point_lock);

    lv_timer_t * read_timer = lv_indev_get_read_timer(rc_pointer);
    lv_timer_resume(read_timer);
    lv_timer_ready(read_timer);
}


// Call without the LVGL lock: LVGL must run to consume the gesture
static bool rc_pointer_wait(uint32_t duration_ms) {
    // Wake the LVGL task now rather than at the end of its sleep
    lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);

    uint32_t waited_ms = 0;
    while (rc_gesture_pending) {
        if (waited_ms >= duration_ms + RC_GESTURE_MARGIN_MS) {
            // LVGL is not running (idle mode) or is blocked: drop the gesture so it is not replayed later
            taskENTER_CRITICAL(&rc_point_lock);
            rc_point_count = 0;
            rc_point_index = 0;
            rc_point_active = false;
            rc_point_current.pressed = false;
            rc_gesture_pending = false;
            taskEXIT_CRITICAL(&rc_point_lock);

            ESP_LOGW(TAG, "Gesture not consumed within %u ms, dropped", (unsigned) (duration_ms + RC_GESTURE_MARGIN_MS));
            return false;
        }

        vTaskDelay(pdMS_TO_TICKS(RC_GESTURE_POLL_MS));
        waited_ms += RC_GESTURE_POLL_MS;
    }

    return true;
}


static int32_t rc_clamp(int32_t value, int32_t min, int32_t max) {
    if (value < min) {
        return min;
    }
    if (value > max) {
        return max;
    }
    return value;
}


static bool rc_cmd_state(char *reply, size_t reply_size) {
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    int col = -1;
    int row = -1;
    lv_obj_t * active_tile = main_tileview ? lv_tileview_get_tile_active(main_tileview) : NULL;
    if (active_tile) {
        int32_t w = lv_obj_get_content_width(main_tileview);
        int32_t h = lv_obj_get_content_height(main_tileview);
        if (w > 0 && h > 0) {
            col = lv_obj_get_x(active_tile) / w;
            row = lv_obj_get_y(active_tile) / h;
        }
    }
    int rotation = lv_display_get_rotation(lv_display_get_default());
    lvgl_port_unlock();

    // home=: where the level is, so the tools need not know the tile grid (ADR-027 moved it)
    return rc_reply(reply, reply_size, true, "@ok tile=%d,%d rot=%d wifi=%s ip=%d idle=%d rc=1 home=%d,%d resolver=%d",
                    col, row, rotation,
                    wifi_user_config.wifi_enable ? "on" : "off",
                    wifi_is_sta_connected() ? 1 : 0,
                    is_idle_mode_activated() ? 1 : 0,
                    MAIN_TILEVIEW_LEVEL_COL, MAIN_TILEVIEW_LEVEL_ROW, resolver_present() ? 1 : 0);
}


// Automatic light sleep while idle (ADR-009): the share of idle spent asleep and what ended each sleep, since boot.
// With CONFIG_PM_PROFILING the PM's own lock table goes to the console first (which lock kept the chip awake)
static bool rc_cmd_sleep(char *reply, size_t reply_size) {
#if CONFIG_PM_PROFILING
    esp_pm_dump_locks(stdout);
    fflush(stdout);
#endif  // CONFIG_PM_PROFILING
    low_power_sleep_stats_t st;
    low_power_mode_get_sleep_stats(&st);
    double share = st.idle_battery_us > 0 ? 100.0 * (double) st.slept_us / (double) st.idle_battery_us : 0.0;
    return rc_reply(reply, reply_size, true,
                    "@ok sleep usb_power=%d idle=%d idle_battery_s=%.1f idles=%" PRIu32 " slept_s=%.1f share=%.1f sleeps=%" PRIu32
                    " wake_gpio=%" PRIu32 " touch=%" PRIu32 " bno=%" PRIu32 " button=%" PRIu32 " pmic=%" PRIu32
                    " no_line=%" PRIu32 " wake_timer=%" PRIu32 " wake_other=%" PRIu32,
                    st.usb_power ? 1 : 0, is_idle_mode_activated() ? 1 : 0,
                    st.idle_battery_us / 1e6, st.idle_periods, st.slept_us / 1e6, share, st.sleeps,
                    st.wake_gpio, st.wake_line[0], st.wake_line[1], st.wake_line[2], st.wake_line[3],
                    st.wake_gpio_no_line, st.wake_timer, st.wake_other);
}


// Why this boot began (ADR-024), as logged at boot to the USB console only, and how long ago. After a start from no
// power, why the firmware powered the unit off, or off=none (ADR-033)
static bool rc_cmd_lastreset(char *reply, size_t reply_size) {
    char failed[32];
    const bool fell_back = firmware_check_fell_back(failed, sizeof(failed));
    const char *off = pmic_last_power_off();
    return rc_reply(reply, reply_size, true, "@ok lastreset %s%s%s uptime_s=%lld fellback=%s",
                    crash_report_last_reset(), off[0] != '\0' ? " " : "", off,
                    (long long) (esp_timer_get_time() / 1000000), fell_back ? failed : "-");
}


static bool rc_cmd_stats(char *reply, size_t reply_size) {
    int written = snprintf(reply, reply_size, "@ok free_int=%u largest_dma=%u min_int=%u free_spiram=%u",
                           (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                           (unsigned) heap_caps_get_largest_free_block(MALLOC_CAP_DMA),
                           (unsigned) heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                           (unsigned) heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    if (written < 0 || (size_t) written >= reply_size) {
        return true;  // reply buffer too small for even the heap figures; snprintf has truncated it
    }

#if CONFIG_FREERTOS_USE_TRACE_FACILITY
    static const char truncated_marker[] = " ...";
    size_t pos = (size_t) written;

    UBaseType_t capacity = uxTaskGetNumberOfTasks() + 4;
    TaskStatus_t *tasks = heap_caps_malloc(capacity * sizeof(TaskStatus_t), HEAPS_CAPS_ALLOC_DEFAULT_FLAGS);
    if (tasks == NULL) {
        ESP_LOGE(TAG, "stats: no memory for %u tasks", (unsigned) capacity);
        return true;
    }

    UBaseType_t count = uxTaskGetSystemState(tasks, capacity, NULL);
    for (UBaseType_t i = 0; i < count; i++) {
        // Task names may contain spaces; keep each entry one token
        char name[configMAX_TASK_NAME_LEN + 1];
        strlcpy(name, tasks[i].pcTaskName, sizeof(name));
        for (char *c = name; *c; c++) {
            if (*c == ' ') {
                *c = '_';
            }
        }

        int entry_len = snprintf(NULL, 0, " stack:%s=%u", name, (unsigned) tasks[i].usStackHighWaterMark);
        // Keep room for the truncation marker so a cut reply stays recognisable
        if (entry_len < 0 || pos + (size_t) entry_len + sizeof(truncated_marker) > reply_size) {
            strlcpy(reply + pos, truncated_marker, reply_size - pos);
            break;
        }

        snprintf(reply + pos, reply_size - pos, " stack:%s=%u", name, (unsigned) tasks[i].usStackHighWaterMark);
        pos += (size_t) entry_len;
    }

    heap_caps_free(tasks);
#endif  // CONFIG_FREERTOS_USE_TRACE_FACILITY

    return true;
}


// Commands that change the screen run in the LVGL task, as the screen's own events do: the layout pass, a tile's
// enable and a view's rebuild they set off need that task's stack, not this one's (ADR-024). The job is on the
// command's stack; rc_ui_job changes only with the LVGL lock held, so a job is either run or withdrawn
typedef bool (*rc_ui_cmd_t)(int argc, char **argv, char *reply, size_t reply_size);
typedef struct {
    rc_ui_cmd_t cmd;
    int argc;
    char **argv;
    char *reply;
    size_t reply_size;
    bool ok;
} rc_ui_job_t;
static rc_ui_job_t * rc_ui_job = NULL;
static SemaphoreHandle_t rc_ui_done = NULL;

static void rc_ui_job_async(void * p) {
    (void) p;
    rc_ui_job_t * job = rc_ui_job;
    if (job == NULL) {
        return;  // withdrawn: LVGL was stopped (the unit idle) and the command gave up
    }
    job->ok = job->cmd(job->argc, job->argv, job->reply, job->reply_size);
    rc_ui_job = NULL;
    xSemaphoreGive(rc_ui_done);
}


static bool rc_run_in_lvgl(rc_ui_cmd_t cmd, int argc, char **argv, char *reply, size_t reply_size) {
    if (rc_ui_done == NULL) {
        rc_ui_done = xSemaphoreCreateBinary();
        if (rc_ui_done == NULL) {
            return rc_reply(reply, reply_size, false, "@err nomem");
        }
    }
    rc_ui_job_t job = {.cmd = cmd, .argc = argc, .argv = argv, .reply = reply, .reply_size = reply_size};
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    xSemaphoreTake(rc_ui_done, 0);
    rc_ui_job = &job;
    if (lv_async_call(rc_ui_job_async, NULL) != LV_RESULT_OK) {
        rc_ui_job = NULL;
        lvgl_port_unlock();
        return rc_reply(reply, reply_size, false, "@err nomem");
    }
    lvgl_port_unlock();
    lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);

    if (xSemaphoreTake(rc_ui_done, pdMS_TO_TICKS(RC_LVGL_LOCK_TIMEOUT_MS)) == pdTRUE) {
        return job.ok;
    }
    // Not run yet: withdraw it under the lock (a job that holds the lock is running and finishes first). Waits as
    // long as it takes: the job is on this stack, and a hung LVGL task ends in the task watchdog's reset
    lvgl_port_lock(0);
    const bool withdrawn = rc_ui_job != NULL;
    rc_ui_job = NULL;
    lvgl_port_unlock();
    if (withdrawn) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    xSemaphoreTake(rc_ui_done, 0);
    return job.ok;
}


static bool rc_cmd_tap(int argc, char **argv, char *reply, size_t reply_size) {
    long x;
    long y;
    long hold_ms = RC_TAP_PRESS_MS;  // `tap x y hold_ms` holds longer, for a long press
    if ((argc != 3 && argc != 4) || !rc_parse_long(argv[1], &x) || !rc_parse_long(argv[2], &y) ||
        (argc == 4 && (!rc_parse_long(argv[3], &hold_ms) || hold_ms < 1 || hold_ms > RC_TAP_HOLD_MAX_MS))) {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    lv_display_t * disp = lv_display_get_default();
    int32_t w = lv_display_get_horizontal_resolution(disp);
    int32_t h = lv_display_get_vertical_resolution(disp);
    if (x < 0 || x >= w || y < 0 || y >= h) {
        lvgl_port_unlock();
        return rc_reply(reply, reply_size, false, "@err args");
    }

    const rc_point_t points[] = {
        { .x = x, .y = y, .pressed = true, .hold_ms = (uint32_t) hold_ms },
        { .x = x, .y = y, .pressed = false, .hold_ms = 0 },
    };
    rc_pointer_start(points, sizeof(points) / sizeof(points[0]));
    lvgl_port_unlock();

    if (hold_ms > RC_TAP_WAIT_MAX_MS) {
        lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);    // the gesture plays out without us
        return rc_reply(reply, reply_size, true, "@ok tap held");
    }
    if (!rc_pointer_wait((uint32_t) hold_ms)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    return rc_reply(reply, reply_size, true, "@ok tap");
}


static bool rc_cmd_swipe(int argc, char **argv, char *reply, size_t reply_size) {
    if (argc != 2) {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    // Finger movement direction
    int32_t dir_x = 0;
    int32_t dir_y = 0;
    if (strcmp(argv[1], "left") == 0) {
        dir_x = -1;
    }
    else if (strcmp(argv[1], "right") == 0) {
        dir_x = 1;
    }
    else if (strcmp(argv[1], "up") == 0) {
        dir_y = -1;
    }
    else if (strcmp(argv[1], "down") == 0) {
        dir_y = 1;
    }
    else {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    lv_display_t * disp = lv_display_get_default();
    int32_t w = lv_display_get_horizontal_resolution(disp);
    int32_t h = lv_display_get_vertical_resolution(disp);
    int32_t cx = w / 2;
    int32_t cy = h / 2;
    int32_t distance_x = dir_x * w * RC_SWIPE_DISTANCE_PCT / 100;
    int32_t distance_y = dir_y * h * RC_SWIPE_DISTANCE_PCT / 100;

    // Press at the centre, move in equal steps, release at the last point.
    // From the centre, 60% reaches past the edge: points are kept on the screen.
    rc_point_t points[RC_POINT_QUEUE_LEN];
    points[0] = (rc_point_t) { .x = cx, .y = cy, .pressed = true, .hold_ms = RC_SWIPE_STEP_MS };
    for (int step = 1; step <= RC_SWIPE_STEPS; step++) {
        points[step] = (rc_point_t) {
            .x = rc_clamp(cx + distance_x * step / RC_SWIPE_STEPS, 0, w - 1),
            .y = rc_clamp(cy + distance_y * step / RC_SWIPE_STEPS, 0, h - 1),
            .pressed = true,
            .hold_ms = RC_SWIPE_STEP_MS,
        };
    }
    points[RC_SWIPE_STEPS + 1] = points[RC_SWIPE_STEPS];
    points[RC_SWIPE_STEPS + 1].pressed = false;
    points[RC_SWIPE_STEPS + 1].hold_ms = 0;

    rc_pointer_start(points, RC_POINT_QUEUE_LEN);
    lvgl_port_unlock();

    if (!rc_pointer_wait((RC_SWIPE_STEPS + 1) * RC_SWIPE_STEP_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    return rc_reply(reply, reply_size, true, "@ok swipe %s", argv[1]);
}


static bool rc_cmd_tile(int argc, char **argv, char *reply, size_t reply_size) {
    long col;
    long row;
    if (argc != 3 || !rc_parse_long(argv[1], &col) || !rc_parse_long(argv[2], &row)) {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    lv_obj_t * target_tile = NULL;
    int32_t tx = 0;
    int32_t ty = 0;
    // Tile indices are uint8_t in lv_tileview_add_tile
    if (main_tileview && col >= 0 && col <= UINT8_MAX && row >= 0 && row <= UINT8_MAX) {
        lv_obj_update_layout(main_tileview);
        int32_t w = lv_obj_get_content_width(main_tileview);
        int32_t h = lv_obj_get_content_height(main_tileview);

        for (uint32_t i = 0; i < lv_obj_get_child_count(main_tileview); i++) {
            lv_obj_t * child = lv_obj_get_child(main_tileview, i);
            if (lv_obj_check_type(child, &lv_tileview_tile_class) &&
                lv_obj_get_x(child) == col * w && lv_obj_get_y(child) == row * h) {
                target_tile = child;
                tx = lv_obj_get_x(child);
                ty = lv_obj_get_y(child);
                break;
            }
        }
    }

    if (target_tile == NULL) {
        lvgl_port_unlock();
        return rc_reply(reply, reply_size, false, "@err no_tile");
    }

    // Scroll in one step, so the tileview sees one LV_EVENT_SCROLL_END, as at the end of a swipe:
    // its handler makes the tile active and sends LV_EVENT_VALUE_CHANGED once, which runs
    // tile_change_callback (disable the previous tile, enable this one). lv_tileview_set_tile()
    // scrolls x and y separately and can pass through, and enable, a tile on the way.
    int32_t dx = lv_obj_get_scroll_x(main_tileview) - tx;
    int32_t dy = lv_obj_get_scroll_y(main_tileview) - ty;
    lv_obj_scroll_by(main_tileview, dx, dy, LV_ANIM_OFF);
    lvgl_port_unlock();

    return rc_reply(reply, reply_size, true, "@ok tile=%ld,%ld", col, row);
}


static bool rc_cmd_rot(int argc, char **argv, char *reply, size_t reply_size) {
    long rotation;
    if (argc != 2 || !rc_parse_long(argv[1], &rotation) ||
        rotation < LV_DISPLAY_ROTATION_0 || rotation > LV_DISPLAY_ROTATION_270) {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    system_config_set_rotation((lv_display_rotation_t) rotation);
    lvgl_port_unlock();

    return rc_reply(reply, reply_size, true, "@ok rot=%ld", rotation);
}


// settings home | open <title> | row <n> | back | scroll <n> | power show|hide: look at the settings pages and the
// power button's menu without touching the screen (ADR-008). Never changes a setting: toggles and actions that do
// not ask are refused, back cancels
static bool rc_cmd_settings(int argc, char **argv, char *reply, size_t reply_size) {
    if (argc < 2) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    char title[48] = "";
    if (strcmp(argv[1], "open") == 0) {
        for (int i = 2; i < argc; i++) {
            size_t used = strlen(title);
            snprintf(&title[used], sizeof(title) - used, "%s%s", i > 2 ? " " : "", argv[i]);
        }
    }
    long n = 0;
    bool needs_n = strcmp(argv[1], "row") == 0 || strcmp(argv[1], "scroll") == 0;
    if (needs_n && (argc != 3 || !rc_parse_long(argv[2], &n))) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    bool ok = true;
    if (strcmp(argv[1], "home") == 0) {
        settings_ui_test_home();
    }
    else if (strcmp(argv[1], "open") == 0) {
        ok = settings_ui_test_open(title);
    }
    else if (strcmp(argv[1], "row") == 0) {
        ok = settings_ui_test_row((int) n);
    }
    else if (strcmp(argv[1], "back") == 0) {
        settings_ui_test_back();
    }
    else if (strcmp(argv[1], "scroll") == 0) {
        settings_ui_test_scroll((int) n);
    }
#if USE_PMIC
    else if (strcmp(argv[1], "power") == 0 && argc == 3 &&
             (strcmp(argv[2], "show") == 0 || strcmp(argv[2], "hide") == 0)) {
        power_menu_show(strcmp(argv[2], "show") == 0);  // only shows or closes it: its buttons are the owner's
        bool shown = power_menu_shown();
        lvgl_port_unlock();
        return rc_reply(reply, reply_size, true, "@ok settings power %s", shown ? "shown" : "hidden");
    }
#endif  // USE_PMIC
    else {
        ok = false;
    }
    char top[48];
    snprintf(top, sizeof(top), "%s", settings_ui_test_title());
    lvgl_port_unlock();
    return rc_reply(reply, reply_size, ok, ok ? "@ok settings %s" : "@err settings %s", top);
}


// ota: where the update stands, without the screen: state (waiting, checking, none, offered, installing, installed,
// failed), the step while installing, bytes read of the size, the version offered and the failure's code
static bool rc_cmd_ota_status(char *reply, size_t reply_size) {
    ota_status_t status;
    char version[32];
    ota_mode_get_status(&status, version, sizeof(version));
    // fallback= whether a firmware that fails goes back (ADR-029); pending=1 while this one proves itself;
    // fellback= the version that did not start, since the last update
    char failed[32];
    const bool fell_back = firmware_check_fell_back(failed, sizeof(failed));
    return rc_reply(reply, reply_size, true,
                    "@ok ota state=%s check=%s step=%s read=%d size=%d version=%s err=%s fallback=%s pending=%d "
                    "fellback=%s",
                    ota_status_state_name(status.state), ota_check_name(status.check),
                    status.step[0] ? status.step : "-", status.read, status.size, version[0] ? version : "-",
                    status.err == ESP_OK ? "-" : esp_err_to_name(status.err),
                    firmware_fallback_name(firmware_check_fallback()), firmware_check_pending() ? 1 : 0,
                    fell_back ? failed : "-");
}


// ota mock [critical] | offer show|hide|end | view connecting|downloading|done|failed: the update's screens with mock
// data (ADR-008), memory only. `tile 0 1` shows the OTA tile; its view here does not start a download
static bool rc_cmd_ota(int argc, char **argv, char *reply, size_t reply_size) {
    if (argc < 2 || argc > 3) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    bool ok = true;
    if (strcmp(argv[1], "mock") == 0) {
        ota_mode_test_mock(argc == 3 && strcmp(argv[2], "critical") == 0);
    }
    else if (strcmp(argv[1], "offer") == 0 && argc == 3) {
        if (strcmp(argv[2], "end") == 0) {
            ota_mode_test_offer_end();
        }
        else {
            ota_mode_test_offer(strcmp(argv[2], "show") == 0);
        }
    }
    else if (strcmp(argv[1], "view") == 0 && argc == 3) {
        ok = ota_mode_test_view(argv[2]);
    }
    else {
        ok = false;
    }
    lvgl_port_unlock();
    return rc_reply(reply, reply_size, ok, ok ? "@ok ota %s" : "@err ota %s", argv[1]);
}


// rifle: the rifle in use, and the last comparison of the unit's holds with the Kestrel's for the Kestrel's own shot
// (ADR-023): k= the Kestrel's, u= the unit's, each elevation/wind/gust in mil as the Kestrel signs them
static bool rc_cmd_rifle(int argc, char **argv, char *reply, size_t reply_size) {
    if (!resolver_present()) {
        return rc_reply(reply, reply_size, false, "@err rifle no resolver in this build");
    }
    // `rifle list`: the kept rifles, `*` on the one in use; `rifle use <i>`, `rifle delete <i>` as set-up's
    if (argc == 2 && strcmp(argv[1], "list") == 0) {
        int used = snprintf(reply, reply_size, "@ok rifle list");
        for (int i = 0; i < BALLISTICS_RIFLE_MAX && used > 0 && (size_t) used < reply_size; i++) {
            char name[RESOLVER_NAME_SIZE];
            if (ballistics_rifle_name(i, name, sizeof(name))) {
                used += snprintf(reply + used, reply_size - (size_t) used, " %d%s=%s", i,
                                 i == ballistics_rifle_in_use() ? "*" : "", name);
            }
        }
        return true;
    }
    long index = -1;
    if (argc == 3 && (strcmp(argv[1], "use") == 0 || strcmp(argv[1], "delete") == 0) &&
        rc_parse_long(argv[2], &index)) {
        const esp_err_t ret = strcmp(argv[1], "use") == 0 ? ballistics_use_rifle((int) index)
                                                         : ballistics_delete_rifle((int) index);
        if (ret != ESP_OK) {
            return rc_reply(reply, reply_size, false, "@err rifle %s %ld %s", argv[1], index, esp_err_to_name(ret));
        }
        return rc_reply(reply, reply_size, true, "@ok rifle %s %ld", argv[1], index);
    }
    if (argc != 1) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    ballistics_status_t s = ballistics_get_status();
    if (!s.have_rifle) {
        return rc_reply(reply, reply_size, true, "@ok rifle none");
    }
    if (!s.have_check) {
        return rc_reply(reply, reply_size, true, "@ok rifle name=%s mv=%.1f dm=%s bc=%.3f zero=%.0f check=none",
                        s.rifle.name, (double) s.rifle.muzzle_velocity_ms, s.rifle.drag_model, (double) s.rifle.bc,
                        (double) s.rifle.zero_range_m);
    }
    return rc_reply(reply, reply_size, true,
                    "@ok rifle name=%s mv=%.1f dm=%s bc=%.3f zero=%.0f range=%.0f k=%.2f/%.2f/%.2f u=%.2f/%.2f/%.2f "
                    "result=%s ms=%lu",
                    s.rifle.name, (double) s.rifle.muzzle_velocity_ms, s.rifle.drag_model, (double) s.rifle.bc,
                    (double) s.rifle.zero_range_m, (double) s.kestrel.range_m, (double) s.kestrel.elevation_mil,
                    (double) s.kestrel.wind1_mil, (double) s.kestrel.wind2_mil, (double) s.unit.elevation_mil,
                    (double) s.unit.wind1_mil, (double) s.unit.wind2_mil, esp_err_to_name(s.check_result),
                    (unsigned long) s.check_ms);
}


// weather (ADR-023): the weather the holds are worked out with: its source, the values, the station pressure used,
// the density altitude, and the age of the Kestrel's last values (-1: none since the start); `weather kestrel` reads the
// Kestrel once, `weather wind` reads it for the stage's wind too
static bool rc_cmd_weather(int argc, char **argv, char *reply, size_t reply_size) {
    if (!resolver_present()) {
        return rc_reply(reply, reply_size, false, "@err weather no resolver in this build");
    }
    if (argc == 2 && (strcmp(argv[1], "kestrel") == 0 || strcmp(argv[1], "wind") == 0)) {
        esp_err_t ret = ballistics_read_kestrel(strcmp(argv[1], "wind") == 0, dope_target_count());
        return rc_reply(reply, reply_size, ret == ESP_OK, ret == ESP_OK ? "@ok weather %s" : "@err weather %s",
                        ret == ESP_OK ? "reading" : esp_err_to_name(ret));
    }
    if (argc != 1) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    const ballistics_weather_t w = ballistics_get_weather();
    return rc_reply(reply, reply_size, true,
                    "@ok weather src=%s given=%s t=%.1f station=%.1f h=%d lat=%.1f alt=%d sl=%.1f used=%.1f da=%.0f "
                    "age_s=%ld",
                    w.source == BALLISTICS_WEATHER_KESTREL ? "kestrel" : "hand",
                    w.pressure_given == BALLISTICS_PRESSURE_ALTITUDE ? "altitude" : "station",
                    w.temperature_x10 / 10.0, w.station_x10 / 10.0, w.humidity_pct, w.latitude_x10 / 10.0,
                    w.altitude_m, w.sea_level_x10 / 10.0, (double) ballistics_station_pressure_hpa(&w),
                    (double) ballistics_density_altitude_m(&w), (long) ballistics_kestrel_weather_age_s());
}


// stage (ADR-023): the stage's wind (from= a bearing) and, for each target on the card, its index, range, bearing (-
// not aimed; ADR-025), where the wind comes from on its line (degrees from 12:00) and its holds in mil as the Kestrel
// signs them (! when not worked out); ms is the time to work out the whole card
static bool rc_cmd_stage(int argc, char **argv, char *reply, size_t reply_size) {
    if (argc != 1) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    if (!resolver_present()) {
        return rc_reply(reply, reply_size, false, "@err stage no resolver in this build");
    }
    HEAPS_CAPS_ATTR static ballistics_stage_t stage;
    HEAPS_CAPS_ATTR static ballistics_answer_t answers[BALLISTICS_STAGE_MAX];
    ballistics_get_stage(&stage);
    const int64_t start = esp_timer_get_time();
    const int count = dope_target_count();     // the targets the card shows
    ballistics_solve_stage(count, answers);
    const long took_ms = (long) ((esp_timer_get_time() - start) / 1000);

    static const char * const sent_names[] = {"no", "yes", "changed"};
    int used = snprintf(reply, reply_size, "@ok stage wind=%u.%u/%u.%u from=%u north=%u.%u sent=%s ms=%ld",
                        stage.wind_x10 / 10, stage.wind_x10 % 10, stage.gust_x10 / 10, stage.gust_x10 % 10,
                        stage.wind_from_x10 / 10U, stage.north_x10 / 10U, stage.north_x10 % 10U,
                        stage.sent < 3 ? sent_names[stage.sent] : "?", took_ms);
    for (int i = 0; i < count && i < BALLISTICS_STAGE_MAX && used > 0 && (size_t) used < reply_size; i++) {
        const ballistics_target_t * t = &stage.target[i];
        if (t->range_m == 0) {
            continue;
        }
        char angle[12];
        if (t->angle_x10 == BALLISTICS_NOT_AIMED) {
            snprintf(angle, sizeof(angle), "-");
        }
        else {
            snprintf(angle, sizeof(angle), "%.1f", t->angle_x10 / 10.0);
        }
        const ballistics_answer_t * a = &answers[i];
        used += snprintf(reply + used, reply_size - (size_t) used, " %d=%u,%s,%u,%.2f/%.2f/%.2f%s", i, t->range_m,
                         angle, a->wind_clock_deg, (double) a->holds.elevation_mil, (double) a->holds.wind1_mil,
                         (double) a->holds.wind2_mil, a->result == ESP_OK ? "" : "!");
    }
    return true;
}


// solve <range_m> [inclination_deg [n]]: the resolver's speed on a unit. One shot with the rifle and the weather in
// use and the stage's wind (on the reference's line, as an unaimed target takes it), worked out n times (1 when left
// out, at most 50); us is the quickest and the mean time of one, then its holds in mil as the Kestrel signs them
static bool rc_cmd_solve(int argc, char **argv, char *reply, size_t reply_size) {
    if (argc < 2 || argc > 4) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    if (!resolver_present()) {
        return rc_reply(reply, reply_size, false, "@err solve no resolver in this build");
    }
    const float range_m = strtof(argv[1], NULL);
    const float inclination_deg = argc >= 3 ? strtof(argv[2], NULL) : 0.0f;
    const long n = argc == 4 ? strtol(argv[3], NULL, 10) : 1;
    if (!(range_m > 0.0f) || !(fabsf(inclination_deg) < 90.0f) || n < 1 || n > 50) {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    HEAPS_CAPS_ATTR static ballistics_stage_t stage;
    ballistics_get_stage(&stage);
    const ballistics_weather_t w = ballistics_get_weather();
    const resolver_weather_t air = {
        .temperature_c = w.temperature_x10 / 10.0f,
        .station_pressure_hpa = ballistics_station_pressure_hpa(&w),
        .humidity_pct = w.humidity_pct,
        .latitude_deg = w.latitude_x10 / 10.0f,
    };
    const resolver_shot_t shot = {
        .range_m = range_m,
        .inclination_deg = inclination_deg,
        .direction_of_fire_deg = 0.0f,
        .wind1_ms = stage.wind_x10 / 10.0f,
        .wind2_ms = stage.gust_x10 / 10.0f,
        .wind_from_deg = fmodf(stage.wind_from_x10 / 10.0f - ballistics_reference_deg(&stage, dope_target_count()) +
                               360.0f, 360.0f),
    };

    resolver_holds_t holds = {0};
    int64_t quickest_us = INT64_MAX;
    int64_t total_us = 0;
    for (long i = 0; i < n; i++) {
        const int64_t start = esp_timer_get_time();
        const esp_err_t ret = ballistics_resolver_solve(&air, &shot, &holds);
        const int64_t took_us = esp_timer_get_time() - start;
        if (ret != ESP_OK) {
            return rc_reply(reply, reply_size, false, "@err solve %s", esp_err_to_name(ret));
        }
        total_us += took_us;
        if (took_us < quickest_us) {
            quickest_us = took_us;
        }
    }
    return rc_reply(reply, reply_size, true, "@ok solve range=%.0f incl=%.1f n=%ld us=%ld/%ld holds=%.3f/%.3f/%.3f",
                    (double) range_m, (double) inclination_deg, n, (long) quickest_us, (long) (total_us / n),
                    (double) holds.elevation_mil, (double) holds.wind1_mil, (double) holds.wind2_mil);
}


// kestrel: the pull's status in one line; kestrel pull: start a pull (ADR-007). The pull logs every phase and
// target; this command only starts it and reports
static bool rc_cmd_kestrel(int argc, char **argv, char *reply, size_t reply_size) {
#if USE_BNO085
    if (argc >= 2 && strcmp(argv[1], "stream") == 0) {
        // kestrel stream: the live stream's state and last reading in one line (ADR-020)
        if (argc != 2) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        kestrel_stream_t s = kestrel_stream_get();
        return rc_reply(reply, reply_size, true,
                        "@ok kestrel stream state=%d n=%lu drops=%lu age_ms=%ld range=%.1f elev=%.2f wind=%.2f/%.2f msg=%s",
                        (int) s.state, (unsigned long) s.readings, (unsigned long) s.drops,
                        s.have_reading ? (long) (kestrel_stream_now_ms() - s.reading_ms) : -1L,
                        (double) s.reading.range_m, (double) s.reading.elevation_mil, (double) s.reading.wind1_mil,
                        (double) s.reading.wind2_mil, s.message);
    }
    if ((argc == 2 || argc == 3) && strcmp(argv[1], "pull") == 0) {
        // kestrel pull [count]: the count the dope tile last used when left out
        int count = argc == 3 ? atoi(argv[2]) : dope_settings.pull_count;
        esp_err_t ret = kestrel_request_pull(count);
        if (ret != ESP_OK) {
            kestrel_status_t s = kestrel_get_status();
            return rc_reply(reply, reply_size, false, "@err kestrel %s", s.message);
        }
        return rc_reply(reply, reply_size, true, "@ok kestrel pull");
    }
    if (argc == 2 && strcmp(argv[1], "rifle") == 0) {
        // kestrel rifle: read the gun selected on the Kestrel and its live solution (ADR-023); `rifle` shows the result
        esp_err_t ret = kestrel_request_rifle();
        if (ret != ESP_OK) {
            kestrel_status_t s = kestrel_get_status();
            return rc_reply(reply, reply_size, false, "@err kestrel %s", s.message);
        }
        return rc_reply(reply, reply_size, true, "@ok kestrel rifle");
    }
    if (argc >= 2 && strcmp(argv[1], "guns") == 0) {
        // kestrel guns: read every gun on the Kestrel for picking (ADR-027 step 6); kestrel guns stop stops it;
        // kestrel guns list: what was read (n= slots known, read= a bit each, sel= the Kestrel's, all, more, back=
        // the Kestrel left on its gun) and each gun read, slot=name, '!' when it cannot be used
        if (argc == 3 && strcmp(argv[2], "stop") == 0) {
            kestrel_stop_guns();
            return rc_reply(reply, reply_size, true, "@ok kestrel guns stop");
        }
        if (argc == 3 && strcmp(argv[2], "list") == 0) {
            const kestrel_status_t s = kestrel_get_status();
            char names[400] = "";
            size_t used = 0;
            for (int slot = 0; slot < KESTREL_GUN_LIST_MAX && used < sizeof(names) - 20; slot++) {
                resolver_rifle_info_t info;
                if (!(s.guns_read & (1U << slot))) {
                    continue;
                }
                const bool known = ballistics_gun_list_info(slot, &info);
                used += snprintf(&names[used], sizeof(names) - used, " %d=%s%s", slot, known ? info.name : "?",
                                 known ? "" : "!");
            }
            return rc_reply(reply, reply_size, true,
                            "@ok kestrel guns n=%d read=%08lx sel=%d all=%d more=%d back=%d kept=%d%s",
                            s.guns_count, (unsigned long) s.guns_read, s.guns_selected, s.guns_all, s.guns_more,
                            s.guns_restored, s.kept_count, names);
        }
        esp_err_t ret = kestrel_request_guns();
        if (ret != ESP_OK) {
            return rc_reply(reply, reply_size, false, "@err kestrel %s", kestrel_get_status().message);
        }
        return rc_reply(reply, reply_size, true, "@ok kestrel guns");
    }
    if (argc >= 3 && strcmp(argv[1], "keep") == 0) {
        // kestrel keep <in_use> [slot ...]: keep the guns read in those slots, <in_use> in use (ADR-027 step 6)
        const int in_use = atoi(argv[2]);
        uint32_t slots = in_use >= 0 && in_use < 32 ? 1U << in_use : 0;
        for (int i = 3; i < argc; i++) {
            const int slot = atoi(argv[i]);
            slots |= slot >= 0 && slot < 32 ? 1U << slot : 0;
        }
        esp_err_t ret = kestrel_keep_guns(slots, in_use);
        return rc_reply(reply, reply_size, ret == ESP_OK, ret == ESP_OK ? "@ok kestrel keep" : "@err kestrel keep %s",
                        esp_err_to_name(ret));
    }
    if (argc >= 2 && strcmp(argv[1], "receive") == 0) {
        // kestrel receive: wait for a gun from the Kestrel app (ADR-027 step 5); kestrel receive stop ends it;
        // `kestrel` shows how it goes (rcv= the guns received since start-up)
        if (argc == 3 && strcmp(argv[2], "stop") == 0) {
            kestrel_stop_receive();
            return rc_reply(reply, reply_size, true, "@ok kestrel receive stop");
        }
        esp_err_t ret = kestrel_request_receive();
        return rc_reply(reply, reply_size, ret == ESP_OK, ret == ESP_OK ? "@ok kestrel receive" : "@err kestrel %s",
                        esp_err_to_name(ret));
    }
    if (argc == 2 && strcmp(argv[1], "find") == 0) {
        // Phone mode: search for Kestrels; `kestrel` then lists them (found=)
        esp_err_t ret = kestrel_request_search();
        return rc_reply(reply, reply_size, ret == ESP_OK, ret == ESP_OK ? "@ok kestrel find" : "@err kestrel busy");
    }
    if (argc == 3 && strcmp(argv[1], "mode") == 0) {
        // kestrel mode 0|1|2: Off, HUD, Phone, in memory only (as the page's dropdown before Save)
        int mode = atoi(argv[2]);
        if (mode < KESTREL_MODE_OFF || mode > KESTREL_MODE_PHONE) {
            return rc_reply(reply, reply_size, false, "@err kestrel mode 0-2");
        }
        kestrel_settings.mode = (uint8_t) mode;
        kestrel_settings_changed();
        return rc_reply(reply, reply_size, true, "@ok kestrel mode=%d", mode);
    }
    if (argc == 3 && strcmp(argv[1], "pick") == 0) {
        esp_err_t ret = kestrel_choose(atoi(argv[2]));
        return rc_reply(reply, reply_size, ret == ESP_OK, ret == ESP_OK ? "@ok kestrel pick %s" : "@err kestrel pick %s",
                        kestrel_settings.peer_name);
    }
    if (argc != 1) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    kestrel_status_t s = kestrel_get_status();
    if (s.found_count > 0) {
        return rc_reply(reply, reply_size, true,
                        "@ok kestrel state=%d seq=%lu total_ms=%lu result=%lu n=%d found=%d first=%s,%d msg=%s",
                        (int) s.state, (unsigned long) s.sequence, (unsigned long) s.total_ms,
                        (unsigned long) (s.have_result ? s.result_id : 0), s.target_count, s.found_count,
                        s.found[0].name, s.found[0].rssi, s.message);
    }
    return rc_reply(reply, reply_size, true, "@ok kestrel state=%d seq=%lu total_ms=%lu result=%lu n=%d rcv=%lu msg=%s",
                    (int) s.state, (unsigned long) s.sequence, (unsigned long) s.total_ms,
                    (unsigned long) (s.have_result ? s.result_id : 0), s.target_count,
                    (unsigned long) s.received_id, s.message);
#else
    return rc_reply(reply, reply_size, false, "@err unsupported");
#endif
}


static bool rc_cmd_wifi(int argc, char **argv, char *reply, size_t reply_size) {
    bool enable;
    if (argc == 2 && strcmp(argv[1], "on") == 0) {
        enable = true;
    }
    else if (argc == 2 && strcmp(argv[1], "off") == 0) {
        enable = false;
    }
    else if (argc == 2 && strcmp(argv[1], "expire") == 0) {
        // Debug: end the Wi-Fi window now, as the expiry timer would; Wi-Fi stays off until the next boot
        wifi_expire_now();
        return rc_reply(reply, reply_size, true, "@ok wifi=expire");
    }
    else if (argc == 2 && strcmp(argv[1], "drop") == 0) {
        // Debug: disconnect from the AP, handled as a lost connection (the AP gone), to test the reconnect
        wifi_drop_now();
        return rc_reply(reply, reply_size, true, "@ok wifi=drop");
    }
    else {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    // A request to the Wi-Fi service, as the switch makes it: no LVGL lock, the switch follows by itself
    // (ADR-005 step 3). The radio starts or stops in the service task, so a start/stop error is only logged there.
    // After the expiry, on starts a new Wi-Fi window, as the switch does
    wifi_request_enable(enable);
    return rc_reply(reply, reply_size, true, "@ok wifi=%s", enable ? "on" : "off");
}


static bool rc_cmd_save(int argc, char **argv, char *reply, size_t reply_size) {
    bool system_page;
    if (argc == 2 && strcmp(argv[1], "system") == 0) {
        system_page = true;
    }
    else if (argc == 2 && strcmp(argv[1], "wifi") == 0) {
        system_page = false;
    }
    else {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    // The configs are changed by UI callbacks in the LVGL task; save under the same lock the Save button runs under
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    esp_err_t ret;
    if (system_page) {
        // Same saves as the System page's Save button
        ret = save_system_config();
        if (ret == ESP_OK) {
            ret = save_remote_control_config();
        }
    }
    else {
        ret = save_wifi_user_config();
    }
    lvgl_port_unlock();

    if (ret != ESP_OK) {
        return rc_reply(reply, reply_size, false, "@err nvs %s", esp_err_to_name(ret));
    }

    return rc_reply(reply, reply_size, true, "@ok save %s", argv[1]);
}


// `idle <s>` wakes by this timer: over Wi-Fi the radio stops with the idle, so no `wake` can reach the unit
// (ADR-013). With automatic light sleep the timer is also a real wake from it
static void rc_idle_wake_timer_cb(void *arg) {
    // Still fading to dark (ADR-031): the wake calls the idle off, so a short idle cannot leave the unit asleep
    if (is_idle_mode_activated() || is_idle_fade_activated()) {
        low_power_mode_note_wake_cause("timer");
        wake_from_idle_mode();
    }
}


// `idle`, or `idle <s>`: idle, then wake by a timer after s seconds
static bool rc_cmd_idle(int argc, char **argv, char *reply, size_t reply_size) {
    long seconds = 0;
    if (argc > 2 || (argc == 2 && (!rc_parse_long(argv[1], &seconds) || seconds < 1 ||
                                   seconds > RC_IDLE_WAKE_MAX_S))) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    low_power_mode_request_idle();
    lvgl_port_unlock();

    if (seconds == 0) {
        return rc_reply(reply, reply_size, true, "@ok idle");
    }
    esp_timer_stop(rc_idle_wake_timer);     // a timed idle before it: this one counts
    esp_err_t ret = esp_timer_start_once(rc_idle_wake_timer, (uint64_t) seconds * 1000000);
    if (ret != ESP_OK) {
        return rc_reply(reply, reply_size, false, "@err %s", esp_err_to_name(ret));
    }
    return rc_reply(reply, reply_size, true, "@ok idle %ld", seconds);
}


static bool rc_cmd_wake(char *reply, size_t reply_size) {
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    // Every existing caller wakes only from idle; waking an active device would rerun the exit path
    if (is_idle_mode_activated()) {
        low_power_mode_note_wake_cause("rc");
        wake_from_idle_mode();
    }
    lvgl_port_unlock();

    return rc_reply(reply, reply_size, true, "@ok wake");
}


static void rc_reboot_timer_cb(void *arg) {
    esp_restart();
}


static bool rc_cmd_reboot(char *reply, size_t reply_size) {
    firmware_check_restart_asked();
    // The transport prints and flushes the reply before the timer fires
    esp_err_t ret = esp_timer_start_once(rc_reboot_timer, RC_REBOOT_DELAY_US);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start reboot timer: %s", esp_err_to_name(ret));
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    return rc_reply(reply, reply_size, true, "@ok reboot");
}


// Skins (ADR-028): `skin` answers the skin worn and the level's four colours (left, right, level, foreground, as
// picks of the colour list); `skin <n>` wears skin n as Settings' row does (the level takes its colours) and restarts;
// `skin colours <l> <r> <v> <f>` saves the level's four colours, to put a unit back as it was found
static bool rc_cmd_skin(int argc, char **argv, char *reply, size_t reply_size) {
    digital_level_view_config_t * c = &digital_level_view_config;
    if (argc == 1) {
        return rc_reply(reply, reply_size, true, "@ok skin worn=%d name=%s colours=%d,%d,%d,%d", ui_theme_skin(),
                        ui_skin_names[ui_theme_skin()], (int) c->colour_left_tilt_indicator,
                        (int) c->colour_right_tilt_indicator, (int) c->colour_horizontal_level_indicator,
                        (int) c->colour_foreground);
    }
    if (argc == 2) {
        char *end = NULL;
        const long skin = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || skin < 0 || skin >= UI_SKIN_COUNT) {
            return rc_reply(reply, reply_size, false, "@err skin 0..%d", UI_SKIN_COUNT - 1);
        }
        system_config_wear_skin((int) skin);
        firmware_check_restart_asked();
        if (esp_timer_start_once(rc_reboot_timer, RC_REBOOT_DELAY_US) != ESP_OK) {
            return rc_reply(reply, reply_size, false, "@err busy");
        }
        return rc_reply(reply, reply_size, true, "@ok skin worn=%ld name=%s restarting", skin, ui_skin_names[skin]);
    }
    if (argc == 6 && strcmp(argv[1], "colours") == 0) {
        long v[4];
        for (int i = 0; i < 4; i++) {
            char *end = NULL;
            v[i] = strtol(argv[2 + i], &end, 10);
            if (end == argv[2 + i] || *end != '\0' || v[i] < 0 || v[i] > UINT8_MAX) {
                return rc_reply(reply, reply_size, false, "@err colours");
            }
        }
        c->colour_left_tilt_indicator = (lv_palette_t) v[0];
        c->colour_right_tilt_indicator = (lv_palette_t) v[1];
        c->colour_horizontal_level_indicator = (lv_palette_t) v[2];
        c->colour_foreground = (lv_palette_t) v[3];
        if (save_digital_level_view_config() != ESP_OK) {
            return rc_reply(reply, reply_size, false, "@err save");
        }
        return rc_reply(reply, reply_size, true, "@ok skin colours=%ld,%ld,%ld,%ld", v[0], v[1], v[2], v[3]);
    }
    return rc_reply(reply, reply_size, false, "@err args");
}


// The PMIC service's newest reading, and the battery level the UI bridge holds for the status bar icon
// (101 = USB icon), so a script can see a reading reach the UI (ADR-005 step 3)
static bool rc_cmd_pmic(char *reply, size_t reply_size) {
    axp2101_status_t status = pmic_get_status();

    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    int32_t icon = lv_subject_get_int(ui_battery_level);
    const axp2101_status_t *shown = (const axp2101_status_t *) lv_subject_get_pointer(ui_pmic_status);
    unsigned shown_vbat = shown->vbatt_voltage_mv;
    lvgl_port_unlock();

    return rc_reply(reply, reply_size, true,
                    "@ok pmic valid=%d soc=%d vbat=%u vbus=%u vsys=%u usb=%d chg=%d icon=%ld shown_vbat=%u"
                    " ts_raw=%u ts=%.1f",
                    status.valid ? 1 : 0, status.battery_percentage, (unsigned) status.vbatt_voltage_mv,
                    (unsigned) status.vbus_voltage_mv, (unsigned) status.vsys_voltage_mv,
                    status.is_usb_connected ? 1 : 0, status.charge_status, (long) icon, shown_vbat,
                    (unsigned) status.ts_raw, (double) status.ts_temperature);
}


#define RC_PMIC_REGS_TIMEOUT_MS 1000

// Field decodes from the AXP2101 datasheet, 6.13.2; -1 for a reserved code
static int rc_pmic_input_current_ma(uint8_t reg) {
    static const int ma[] = {100, 500, 900, 1000, 1500, 2000};
    unsigned n = reg & 0x07;
    return n < sizeof(ma) / sizeof(ma[0]) ? ma[n] : -1;
}

static int rc_pmic_charge_current_ma(uint8_t reg) {
    unsigned n = reg & 0x1F;
    if (n <= 8) {
        return (int) (25 * n);
    }
    return n <= 16 ? (int) (200 + 100 * (n - 8)) : -1;
}

static int rc_pmic_charge_voltage_mv(uint8_t reg) {
    static const int mv[] = {5000, 4000, 4100, 4200, 4350, 4400};
    unsigned n = reg & 0x07;
    return n < sizeof(mv) / sizeof(mv[0]) ? mv[n] : -1;
}

static const char *rc_pmic_charging_state(uint8_t status2) {
    static const char *names[] = {"tri", "pre", "cc", "cv", "done", "none"};
    unsigned n = status2 & 0x07;
    return n < sizeof(names) / sizeof(names[0]) ? names[n] : "reserved";
}

static const char *rc_pmic_current_direction(uint8_t status2) {
    static const char *names[] = {"standby", "charge", "discharge", "reserved"};
    return names[(status2 >> 5) & 0x03];
}


// Every register from 0x00 to 0xA4, read only (`pmic dump`): two hex digits each, 0x00 first
// Static, not on the transports' stacks (rc_serial has had 564 B left); commands run one at a time
static uint8_t rc_pmic_dump_regs[PMIC_DUMP_REG_COUNT];
static char rc_pmic_dump_text[PMIC_DUMP_REG_COUNT * 2 + 1];

// `pmic ilim <mA>` (ADR-024): the USB input current limit, in RAM only (as the Power page before Save), to test the
// unit on a supply that gives less than it asks for. A restart puts the saved limit back
static bool rc_cmd_pmic_ilim(const char *arg, char *reply, size_t reply_size) {
    static const struct {
        int ma;
        pmic_vbus_current_limit_e limit;
    } limits[] = {
        {100, PMIC_VBUS_CURRENT_LIMIT_100MA},   {500, PMIC_VBUS_CURRENT_LIMIT_500MA},
        {900, PMIC_VBUS_CURRENT_LIMIT_900MA},   {1000, PMIC_VBUS_CURRENT_LIMIT_1000MA},
        {1500, PMIC_VBUS_CURRENT_LIMIT_1500MA}, {2000, PMIC_VBUS_CURRENT_LIMIT_2000MA},
    };
    int ma = atoi(arg);
    for (size_t i = 0; i < sizeof(limits) / sizeof(limits[0]); i++) {
        if (limits[i].ma == ma) {
            power_management_config.vbus_current_limit = limits[i].limit;
            if (axp2101_request_apply_charge_settings(axp2101_dev) != ESP_OK) {
                return rc_reply(reply, reply_size, false, "@err pmic busy");
            }
            return rc_reply(reply, reply_size, true, "@ok pmic ilim=%d", ma);
        }
    }
    return rc_reply(reply, reply_size, false, "@err pmic ilim 100|500|900|1000|1500|2000");
}

static bool rc_cmd_pmic_dump(char *reply, size_t reply_size) {
    uint8_t *regs = rc_pmic_dump_regs;
    esp_err_t ret = pmic_dump_registers(regs, RC_PMIC_REGS_TIMEOUT_MS);
    if (ret != ESP_OK) {
        return rc_reply(reply, reply_size, false, "@err pmic %s", esp_err_to_name(ret));
    }
    static const char hex[] = "0123456789abcdef";
    char *data = rc_pmic_dump_text;
    for (int i = 0; i < PMIC_DUMP_REG_COUNT; i++) {
        data[2 * i] = hex[regs[i] >> 4];
        data[2 * i + 1] = hex[regs[i] & 0x0F];
    }
    data[PMIC_DUMP_REG_COUNT * 2] = '\0';
    return rc_reply(reply, reply_size, true, "@ok pmic dump from=00 n=%d data=%s", PMIC_DUMP_REG_COUNT, data);
}


// The charger's registers, raw and decoded (`pmic regs`); `pmic tdie on|off` switches the die temperature ADC
// channel, then replies the same. Neither changes a charge setting
static bool rc_cmd_pmic_regs(char *reply, size_t reply_size, const char *tdie) {
    if (tdie != NULL) {
        bool on = strcmp(tdie, "on") == 0;
        if (!on && strcmp(tdie, "off") != 0) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        if (pmic_request_die_temp_adc(on) != ESP_OK) {
            return rc_reply(reply, reply_size, false, "@err pmic none");
        }
    }

    pmic_charger_regs_t r;
    esp_err_t ret = pmic_read_charger_regs(&r, RC_PMIC_REGS_TIMEOUT_MS);
    if (ret != ESP_OK) {
        return rc_reply(reply, reply_size, false, "@err pmic %s", esp_err_to_name(ret));
    }

    bool tdie_adc = (r.adc_ctrl & 0x10) != 0;
    char tdie_text[16];
    if (!tdie_adc) {
        snprintf(tdie_text, sizeof(tdie_text), "off");
    } else if (r.tdie_raw == 0) {
        snprintf(tdie_text, sizeof(tdie_text), "none");  // no conversion yet after the channel was turned on
    } else {
        // XPowersLib's conversion (XPOWERS_AXP2101_CONVERSION); the datasheet gives the channel in mV only
        snprintf(tdie_text, sizeof(tdie_text), "%.1f", 22.0 + (7274 - (int) r.tdie_raw) / 20.0);
    }

    return rc_reply(reply, reply_size, true,
                    "@ok pmic regs 00=%02x 01=%02x 13=%02x 14=%02x 15=%02x 16=%02x 18=%02x 30=%02x 61=%02x 62=%02x"
                    " 63=%02x 64=%02x 65=%02x 67=%02x 68=%02x tdie_raw=%u"
                    " vbus_good=%d batfet=%d bat=%d active=%d thermal_reg=%d current_limit=%d"
                    " dir=%s system_on=%d vindpm_active=%d chg=%s"
                    " die_detect=%d vsys_dpm_mv=%d vindpm_mv=%d input_ma=%d chg_en=%d gauge=%d wdt=%d"
                    " pre_ma=%d cc_ma=%d iterm_en=%d iterm_ma=%d cv_mv=%d treg_c=%d bat_det=%d tdie_adc=%d tdie=%s",
                    r.status1, r.status2, r.die_temp_ctrl, r.vsys_dpm, r.vindpm, r.input_current, r.charger_ctrl,
                    r.adc_ctrl, r.precharge, r.charge_current, r.termination, r.charge_voltage,
                    r.thermal_regulation, r.charge_timer, r.battery_detect, (unsigned) r.tdie_raw,
                    (r.status1 >> 5) & 1, (r.status1 >> 4) & 1, (r.status1 >> 3) & 1, (r.status1 >> 2) & 1,
                    (r.status1 >> 1) & 1, r.status1 & 1,
                    rc_pmic_current_direction(r.status2), (r.status2 >> 4) & 1, (r.status2 >> 3) & 1,
                    rc_pmic_charging_state(r.status2),
                    r.die_temp_ctrl & 1, 4100 + 100 * ((r.vsys_dpm >> 4) & 0x07), 3880 + 80 * (r.vindpm & 0x0F),
                    rc_pmic_input_current_ma(r.input_current), (r.charger_ctrl >> 1) & 1,
                    (r.charger_ctrl >> 3) & 1, r.charger_ctrl & 1,
                    25 * (r.precharge & 0x0F), rc_pmic_charge_current_ma(r.charge_current),
                    (r.termination >> 4) & 1, 25 * (r.termination & 0x0F), rc_pmic_charge_voltage_mv(r.charge_voltage),
                    60 + 20 * (r.thermal_regulation & 0x03), r.battery_detect & 1, tdie_adc ? 1 : 0, tdie_text);
}


// Debug: copy what the screen shows and print it, for layout checks without a camera (ADR-006). The image is
// RGB565 (LVGL's byte order), run-length encoded as little-endian (uint16 count, uint16 pixel) pairs, printed as
// base64 lines "@sd <data>" between "@snap <w> <h> rgb565rle" and the reply. The copy lives in PSRAM only while
// it is printed
#define RC_SNAP_PAIRS_PER_LINE 96    // 384 bytes of pairs, 512 characters of base64 per line

static const char rc_base64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

HEAPS_CAPS_ATTR static uint8_t rc_snap_pairs[RC_SNAP_PAIRS_PER_LINE * 4];
HEAPS_CAPS_ATTR static char rc_snap_line[4 + (RC_SNAP_PAIRS_PER_LINE * 4 / 3 + 1) * 4 + 2];

// Write one data line from the first `len` bytes of rc_snap_pairs
static void rc_snap_write_line(size_t len) {
    size_t out = 0;
    memcpy(rc_snap_line, "@sd ", 4);
    out = 4;
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = (uint32_t) rc_snap_pairs[i] << 16;
        if (i + 1 < len) {
            v |= (uint32_t) rc_snap_pairs[i + 1] << 8;
        }
        if (i + 2 < len) {
            v |= rc_snap_pairs[i + 2];
        }
        rc_snap_line[out++] = rc_base64_chars[(v >> 18) & 0x3F];
        rc_snap_line[out++] = rc_base64_chars[(v >> 12) & 0x3F];
        rc_snap_line[out++] = (i + 1 < len) ? rc_base64_chars[(v >> 6) & 0x3F] : '=';
        rc_snap_line[out++] = (i + 2 < len) ? rc_base64_chars[v & 0x3F] : '=';
    }
    rc_snap_line[out] = '\0';
    rc_write_line(rc_snap_line);
}


// The copy is rendered in the LVGL task: rendering needs its stack (the serial task's overflowed)
// rc_snap_wanted and rc_snap_buf change only with the LVGL lock held (the async call runs with it)
static lv_draw_buf_t * rc_snap_buf = NULL;
static bool rc_snap_wanted = false;
static SemaphoreHandle_t rc_snap_done = NULL;

static void rc_snap_render_async(void * p) {
    if (!rc_snap_wanted) {
        return;  // the command gave up waiting (LVGL was stopped, the unit idle)
    }
    rc_snap_buf = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
    xSemaphoreGive(rc_snap_done);
}


static bool rc_cmd_snap(char *reply, size_t reply_size) {
    if (rc_snap_done == NULL) {
        rc_snap_done = xSemaphoreCreateBinary();
        if (rc_snap_done == NULL) {
            return rc_reply(reply, reply_size, false, "@err nomem");
        }
    }

    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    rc_snap_buf = NULL;
    rc_snap_wanted = true;
    xSemaphoreTake(rc_snap_done, 0);
    lv_async_call(rc_snap_render_async, NULL);
    lvgl_port_unlock();
    lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);

    if (xSemaphoreTake(rc_snap_done, pdMS_TO_TICKS(RC_LVGL_LOCK_TIMEOUT_MS)) != pdTRUE) {
        // LVGL is stopped while the unit is idle: withdraw the request, so the call does nothing when LVGL
        // resumes; a copy that arrived meanwhile is freed here
        bool locked = lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS);
        rc_snap_wanted = false;
        if (locked && rc_snap_buf != NULL) {
            lv_draw_buf_destroy(rc_snap_buf);
            rc_snap_buf = NULL;
        }
        if (locked) {
            lvgl_port_unlock();
        }
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    rc_snap_wanted = false;
    lv_draw_buf_t * snap = rc_snap_buf;
    rc_snap_buf = NULL;
    if (snap == NULL) {
        return rc_reply(reply, reply_size, false, "@err nomem");
    }

    uint32_t w = snap->header.w;
    uint32_t h = snap->header.h;
    uint32_t stride = snap->header.stride;
    char header[48];
    snprintf(header, sizeof(header), "@snap %" PRIu32 " %" PRIu32 " rgb565rle", w, h);
    rc_write_line(header);

    // Pixels in row order; a run may cross rows
    size_t pair_bytes = 0;
    uint32_t lines = 0;
    uint16_t run_pixel = 0;
    uint32_t run_count = 0;
    for (uint32_t y = 0; y < h; y++) {
        const uint16_t * row = (const uint16_t *) (snap->data + y * stride);
        for (uint32_t x = 0; x < w; x++) {
            uint16_t pixel = row[x];
            if (run_count > 0 && pixel == run_pixel && run_count < UINT16_MAX) {
                run_count++;
                continue;
            }
            if (run_count > 0) {
                rc_snap_pairs[pair_bytes++] = run_count & 0xFF;
                rc_snap_pairs[pair_bytes++] = run_count >> 8;
                rc_snap_pairs[pair_bytes++] = run_pixel & 0xFF;
                rc_snap_pairs[pair_bytes++] = run_pixel >> 8;
                if (pair_bytes == sizeof(rc_snap_pairs)) {
                    rc_snap_write_line(pair_bytes);
                    pair_bytes = 0;
                    lines++;
                }
            }
            run_pixel = pixel;
            run_count = 1;
        }
    }
    if (run_count > 0) {
        rc_snap_pairs[pair_bytes++] = run_count & 0xFF;
        rc_snap_pairs[pair_bytes++] = run_count >> 8;
        rc_snap_pairs[pair_bytes++] = run_pixel & 0xFF;
        rc_snap_pairs[pair_bytes++] = run_pixel >> 8;
    }
    if (pair_bytes > 0) {
        rc_snap_write_line(pair_bytes);
        lines++;
    }

    lv_draw_buf_destroy(snap);

    return rc_reply(reply, reply_size, true, "@ok snap %" PRIu32 " %" PRIu32 " lines=%" PRIu32, w, h, lines);
}


// Debug: draw the panel's rounded outline on top of everything (ADR-006)
static bool rc_cmd_outline(int argc, char **argv, char *reply, size_t reply_size) {
    if (argc != 2 || (strcmp(argv[1], "on") != 0 && strcmp(argv[1], "off") != 0)) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    display_shape_show_outline(strcmp(argv[1], "on") == 0);
    lvgl_port_unlock();

    return rc_reply(reply, reply_size, true, "@ok outline %s", argv[1]);
}


// Debug: print every task's backtrace to the console (ROM printing). Needs no LVGL lock, so it
// still works when the LVGL task is stuck; decode the addresses with the matching ELF.
static bool rc_cmd_bt(char *reply, size_t reply_size) {
    esp_err_t ret = esp_backtrace_print_all_tasks(RC_BT_DEPTH);
    return rc_reply(reply, reply_size, true, "@ok bt %s", ret == ESP_OK ? "complete" : "corrupt");
}


// Debug: take the LVGL lock and never give it back, the state of the LVGL lock freeze. The LVGL
// task stops, its watchdog entry goes unfed, and the task watchdog panics and reboots the device.
static bool rc_cmd_hang(char *reply, size_t reply_size) {
    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }
    // No unlock, on purpose
    return rc_reply(reply, reply_size, true, "@ok hang");
}


// Debug (ADR-011): `grav` gives "up" in the sensor's own frame from the newest game rotation vector, the level's
// raw cant and pitch in degrees (against the factory calibration, before the rotation term and the rifle zero), and
// the report count. Needs a tile that runs the game rotation vector (the level, the calibration)
static bool rc_cmd_grav(int argc, char **argv, char *reply, size_t reply_size) {
    if (argc != 1) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    float quat[4];
    float up[3];
    const uint32_t count = bno085_get_game_rotation_quaternion(bno085_dev, quat);
    if (count == 0) {
        return rc_reply(reply, reply_size, false, "@err no game rotation vector yet");
    }
    sensor_frame_up_from_quaternion(quat, up);
    return rc_reply(reply, reply_size, true, "@ok grav up=%.4f,%.4f,%.4f cant=%.2f pitch=%.2f n=%" PRIu32,
                    (double) up[0], (double) up[1], (double) up[2], (double) RAD_TO_DEG(sensor_roll_thread_unsafe),
                    (double) RAD_TO_DEG(sensor_pitch_thread_unsafe), count);
}


// Debug (ADR-014): `trace <s> [now]` logs the level's cant and pitch and the count of game rotation reports every
// 50 ms for s seconds, from the next wake (or now). RAM only, one trace at a time. While armed its timer wakes the chip
// 20 times a second
#define RC_TRACE_PERIOD_US (50 * 1000)
#define RC_TRACE_MAX_S 30
static esp_timer_handle_t rc_trace_timer = NULL;
static int64_t rc_trace_wake_us = 0;        // 0 until the wake is seen
static int64_t rc_trace_length_us = 0;
static bool rc_trace_seen_idle = false;

static void rc_trace_timer_cb(void *arg) {
    const bool idle = is_idle_mode_activated();
    if (rc_trace_wake_us == 0) {
        if (idle) {
            rc_trace_seen_idle = true;
            return;
        }
        if (!rc_trace_seen_idle) {
            return;
        }
        rc_trace_wake_us = esp_timer_get_time();
    }
    const int64_t since_us = esp_timer_get_time() - rc_trace_wake_us;
    float quat[4];
    const uint32_t count = bno085_get_game_rotation_quaternion(bno085_dev, quat);
    ESP_LOGI(TAG, "wtrace t=%" PRId64 " cant=%.2f pitch=%.2f n=%" PRIu32 " idle=%d", since_us / 1000,
             (double) RAD_TO_DEG(sensor_roll_thread_unsafe), (double) RAD_TO_DEG(sensor_pitch_thread_unsafe), count,
             idle ? 1 : 0);
    if (since_us >= rc_trace_length_us) {
        esp_timer_stop(rc_trace_timer);
        ESP_LOGI(TAG, "wtrace end");
    }
}


static bool rc_cmd_trace(int argc, char **argv, char *reply, size_t reply_size) {
    // `trace <s>` from the next wake, `trace <s> now` from now
    long seconds = 0;
    const bool now = argc == 3 && strcmp(argv[2], "now") == 0;
    if ((argc != 2 && !now) || !rc_parse_long(argv[1], &seconds) || seconds < 1 || seconds > RC_TRACE_MAX_S) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    esp_timer_stop(rc_trace_timer);
    rc_trace_wake_us = now ? esp_timer_get_time() : 0;
    rc_trace_seen_idle = false;
    rc_trace_length_us = (int64_t) seconds * 1000000;
    ESP_LOGI(TAG, "wtrace armed cant=%.2f", (double) RAD_TO_DEG(sensor_roll_thread_unsafe));
    esp_err_t ret = esp_timer_start_periodic(rc_trace_timer, RC_TRACE_PERIOD_US);
    if (ret != ESP_OK) {
        return rc_reply(reply, reply_size, false, "@err %s", esp_err_to_name(ret));
    }
    return rc_reply(reply, reply_size, true, "@ok trace %ld", seconds);
}


// Debug (ADR-019): where the unit points. `aim <s> [us]` logs, 25 times a second for s seconds, the game rotation
// vector and the gyro rotation vector as quaternions (real, i, j, k) at full resolution, their report counts and
// the gyro rotation vector's angular velocity; the host works out yaw and pitch. The gyro rotation vector runs
// only during the trace, a report every `us` microseconds (5000 when left out). `aim cal <0|1>` switches the
// gyroscope's dynamic calibration (RAM only: a reboot turns it back on)
#define RC_AIM_PERIOD_US (40 * 1000)
#define RC_AIM_MAX_S 120
#define RC_AIM_GIRV_DEFAULT_US 5000
static esp_timer_handle_t rc_aim_timer = NULL;
static int64_t rc_aim_start_us = 0;
static int64_t rc_aim_length_us = 0;

static void rc_aim_timer_cb(void *arg) {
    const int64_t since_us = esp_timer_get_time() - rc_aim_start_us;
    float g[4];
    float i[4];
    float w[3];
    const uint32_t g_count = bno085_get_game_rotation_quaternion(bno085_dev, g);
    const uint32_t i_count = bno085_get_gyro_rotation_quaternion(bno085_dev, i, w);
    ESP_LOGI(TAG, "aim t=%" PRId64 " g=%.6f,%.6f,%.6f,%.6f gn=%" PRIu32 " i=%.6f,%.6f,%.6f,%.6f in=%" PRIu32
             " w=%.4f,%.4f,%.4f",
             since_us / 1000, (double) g[0], (double) g[1], (double) g[2], (double) g[3], g_count,
             (double) i[0], (double) i[1], (double) i[2], (double) i[3], i_count,
             (double) w[0], (double) w[1], (double) w[2]);
    if (since_us >= rc_aim_length_us) {
        esp_timer_stop(rc_aim_timer);
        bno085_enable_gyro_rotation_vector_report(bno085_dev, 0);
        ESP_LOGI(TAG, "aim end");
    }
}


static bool rc_cmd_aim(int argc, char **argv, char *reply, size_t reply_size) {
#if USE_BNO085
    long value = 0;
    if (argc == 3 && strcmp(argv[1], "cal") == 0 && rc_parse_long(argv[2], &value) && (value == 0 || value == 1)) {
        esp_err_t ret = bno085_set_dynamic_calibration(bno085_dev, value ? SH2_CAL_GYRO : 0);
        return rc_reply(reply, reply_size, ret == ESP_OK, ret == ESP_OK ? "@ok aim cal=%ld" : "@err aim cal=%ld",
                        value);
    }

    long interval_us = RC_AIM_GIRV_DEFAULT_US;
    if ((argc != 2 && argc != 3) || !rc_parse_long(argv[1], &value) || value < 1 || value > RC_AIM_MAX_S ||
        (argc == 3 && (!rc_parse_long(argv[2], &interval_us) || interval_us < 1000 || interval_us > 100000))) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    esp_timer_stop(rc_aim_timer);
    esp_err_t ret = bno085_enable_gyro_rotation_vector_report(bno085_dev, (uint32_t) interval_us);
    if (ret == ESP_OK) {
        rc_aim_start_us = esp_timer_get_time();
        rc_aim_length_us = (int64_t) value * 1000000;
        ret = esp_timer_start_periodic(rc_aim_timer, RC_AIM_PERIOD_US);
    }
    if (ret != ESP_OK) {
        // Not started: the report is no longer wanted, or the sensor's next reset would switch it on (the driver
        // sends again every report asked for) with nothing to switch it off
        bno085_enable_gyro_rotation_vector_report(bno085_dev, 0);
        return rc_reply(reply, reply_size, false, "@err aim %s", esp_err_to_name(ret));
    }
    return rc_reply(reply, reply_size, true, "@ok aim %ld s, gyro rotation vector every %ld us", value, interval_us);
#else
    return rc_reply(reply, reply_size, false, "@err aim needs the sensor");
#endif  // USE_BNO085
}


// Debug (ADR-023 step 7): the compass. `compass <s>` turns on, for s seconds, the rotation vector (fused with the
// magnetometer, from magnetic north) and the calibrated magnetic field, each every 20 ms, with the magnetometer's
// dynamic calibration; it logs, 25 times a second, the rotation vector (real, i, j, k), the hub's heading accuracy
// estimate (degrees) and status (0..3), the screen normal's heading in the fusion's frame (h, as
// sensor_frame_heading_deg; - within 20 degrees of vertical) and the field (uT, the sensor's axes) with its status.
// The host works out the bearing. At the end the reports stop and the calibration is the gyroscope's alone again;
// what the magnetometer learnt stays until the hub resets. `compass` alone answers the newest values in one line
#define RC_COMPASS_PERIOD_US (40 * 1000)
#define RC_COMPASS_REPORT_MS 20
#define RC_COMPASS_MAX_S 600
static esp_timer_handle_t rc_compass_timer = NULL;
static int64_t rc_compass_start_us = 0;
static int64_t rc_compass_length_us = 0;

#if USE_BNO085
typedef struct {
    float q[4];
    float accuracy_deg;
    uint8_t status;
    uint32_t count;
    float m[3];
    uint8_t m_status;
    uint32_t m_count;
    bool has_heading;
    float heading_deg;
} rc_compass_sample_t;

static void rc_compass_read(rc_compass_sample_t *s) {
    float accuracy_rad = 0;
    s->count = bno085_get_rotation_vector(bno085_dev, s->q, &accuracy_rad, &s->status);
    s->accuracy_deg = RAD_TO_DEG(accuracy_rad);
    s->m_count = bno085_get_magnetic_field(bno085_dev, s->m, &s->m_status);
    s->has_heading = s->count > 0 && sensor_frame_heading_deg(s->q, &s->heading_deg);
}
#endif  // USE_BNO085

static void rc_compass_timer_cb(void *arg) {
#if USE_BNO085
    const int64_t since_us = esp_timer_get_time() - rc_compass_start_us;
    rc_compass_sample_t s;
    rc_compass_read(&s);
    char heading[16] = "-";
    if (s.has_heading) {
        snprintf(heading, sizeof(heading), "%.2f", (double) s.heading_deg);
    }
    ESP_LOGI(TAG, "compass t=%" PRId64 " rv=%.6f,%.6f,%.6f,%.6f acc=%.1f st=%u n=%" PRIu32 " h=%s m=%.2f,%.2f,%.2f"
             " mst=%u mn=%" PRIu32,
             since_us / 1000, (double) s.q[0], (double) s.q[1], (double) s.q[2], (double) s.q[3],
             (double) s.accuracy_deg, s.status, s.count, heading, (double) s.m[0], (double) s.m[1], (double) s.m[2],
             s.m_status, s.m_count);
    if (since_us >= rc_compass_length_us) {
        esp_timer_stop(rc_compass_timer);
        bno085_enable_rotation_vector_report(bno085_dev, 0);
        compass_resume();
        ESP_LOGI(TAG, "compass end");
    }
#endif  // USE_BNO085
}


// Debug (ADR-025): `beep <on_ms> <off_ms> <count>` sounds the beeper as the UI does, to see what it does to the
// magnetometer
static bool rc_cmd_beep(int argc, char **argv, char *reply, size_t reply_size) {
#if USE_BUZZER
    long on_ms = 0;
    long off_ms = 0;
    long count = 0;
    if (argc != 4 || !rc_parse_long(argv[1], &on_ms) || !rc_parse_long(argv[2], &off_ms) ||
        !rc_parse_long(argv[3], &count) || on_ms < 1 || on_ms > 10000 || off_ms < 0 || off_ms > 10000 ||
        count < 1 || count > 100) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    esp_err_t ret = buzzer_run((uint32_t) on_ms, (uint32_t) off_ms, (uint8_t) count, false);
    return rc_reply(reply, reply_size, ret == ESP_OK, ret == ESP_OK ? "@ok beep %ld %ld %ld" : "@err beep %ld %ld %ld",
                    on_ms, off_ms, count);
#else
    return rc_reply(reply, reply_size, false, "@err beep needs the beeper");
#endif  // USE_BUZZER
}


static bool rc_cmd_compass(int argc, char **argv, char *reply, size_t reply_size) {
#if USE_BNO085
    if (argc == 1) {
        rc_compass_sample_t s;
        rc_compass_read(&s);
        const compass_record_t rec = compass_record();
        const bool running = esp_timer_is_active(rc_compass_timer);
        const long left_s = running ? (long) ((rc_compass_length_us - (esp_timer_get_time() - rc_compass_start_us))
                                              / 1000000) : 0;
        char heading[16] = "-";
        if (s.has_heading) {
            snprintf(heading, sizeof(heading), "%.1f", (double) s.heading_deg);
        }
        const float field = sqrtf(s.m[0] * s.m[0] + s.m[1] * s.m[1] + s.m[2] * s.m[2]);
        return rc_reply(reply, reply_size, true,
                        "@ok compass h=%s acc=%.1f st=%u n=%" PRIu32 " m=%.1f,%.1f,%.1f |m|=%.1f mst=%u mn=%" PRIu32
                        " run=%ld rec=%d,%.1f,%" PRIu32, heading, (double) s.accuracy_deg, s.status, s.count,
                        (double) s.m[0], (double) s.m[1], (double) s.m[2], (double) field, s.m_status, s.m_count,
                        left_s, rec.calibrated, (double) rec.field_ut, rec.passes);
    }
    // `compass save` writes the hub's calibration data to its flash; `compass autosave <0|1>` switches its periodic
    // saving (ADR-025 step 1). Both are kept by the hub, not by us
    if (argc == 2 && strcmp(argv[1], "save") == 0) {
        esp_err_t ret = bno085_save_calibration(bno085_dev);
        return rc_reply(reply, reply_size, ret == ESP_OK, ret == ESP_OK ? "@ok compass save" : "@err compass save");
    }
    // `compass dcd`: the calibration data as the hub's flash holds it, its length and CRC-32, to see what changes it
    if (argc == 2 && strcmp(argv[1], "dcd") == 0) {
        uint16_t words = 0;
        uint32_t crc = 0;
        esp_err_t ret = bno085_read_calibration_record(bno085_dev, &words, &crc);
        return rc_reply(reply, reply_size, ret == ESP_OK,
                        ret == ESP_OK ? "@ok compass dcd words=%u crc=%08" PRIx32 : "@err compass dcd", words, crc);
    }
    long autosave = 0;
    if (argc == 3 && strcmp(argv[1], "autosave") == 0 && rc_parse_long(argv[2], &autosave) &&
        (autosave == 0 || autosave == 1)) {
        esp_err_t ret = bno085_set_calibration_autosave(bno085_dev, autosave == 1);
        return rc_reply(reply, reply_size, ret == ESP_OK,
                        ret == ESP_OK ? "@ok compass autosave=%ld" : "@err compass autosave=%ld", autosave);
    }

    long value = 0;
    if (argc != 2 || !rc_parse_long(argv[1], &value) || value < 1 || value > RC_COMPASS_MAX_S) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    esp_timer_stop(rc_compass_timer);
    esp_err_t ret = bno085_set_dynamic_calibration(bno085_dev, SH2_CAL_GYRO | SH2_CAL_MAG);
    if (ret == ESP_OK) {
        ret = bno085_enable_rotation_vector_report(bno085_dev, RC_COMPASS_REPORT_MS);
    }
    if (ret == ESP_OK) {
        ret = bno085_enable_magnetic_field_report(bno085_dev, RC_COMPASS_REPORT_MS);
    }
    if (ret != ESP_OK) {
        return rc_reply(reply, reply_size, false, "@err compass %s", esp_err_to_name(ret));
    }
    rc_compass_start_us = esp_timer_get_time();
    rc_compass_length_us = (int64_t) value * 1000000;
    ret = esp_timer_start_periodic(rc_compass_timer, RC_COMPASS_PERIOD_US);
    if (ret != ESP_OK) {
        return rc_reply(reply, reply_size, false, "@err compass %s", esp_err_to_name(ret));
    }
    return rc_reply(reply, reply_size, true, "@ok compass %ld s", value);
#else
    return rc_reply(reply, reply_size, false, "@err compass needs the sensor");
#endif  // USE_BNO085
}


// `layer` gives the level tile's background and foreground by their stored numbers (ADR-017); `layer bg <n>` or
// `layer fg <n>` shows another one. Not saved, as `rot`: a reboot brings the saved pair back (a change on the Level
// page meanwhile saves the page's whole block, this pair with it)
static bool rc_cmd_layer(int argc, char **argv, char *reply, size_t reply_size) {
#if USE_BNO085
    if (argc == 3) {
        long n;
        const bool background = strcmp(argv[1], "bg") == 0;
        if ((!background && strcmp(argv[1], "fg") != 0) || !rc_parse_long(argv[2], &n)) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
            return rc_reply(reply, reply_size, false, "@err busy");
        }
        const bool shown = background ? digital_level_view_show_background((int) n) :
                                        digital_level_view_show_foreground((int) n);
        lvgl_port_unlock();
        if (!shown) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
    }
    else if (argc != 1) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    return rc_reply(reply, reply_size, true, "@ok layer bg=%d fg=%d", (int) digital_level_view_config.level_style,
                    (int) digital_level_view_config.foreground);
#else
    return rc_reply(reply, reply_size, false, "@err layer needs the sensor");
#endif  // USE_BNO085
}


// Trial (ADR-010 step 2): `tear [free|off]` shows or sets anti-tearing (the flush's wait for the panel's scan).
// RAM only: a reboot restores it
static bool rc_cmd_tear(int argc, char **argv, char *reply, size_t reply_size) {
    if (argc == 2 && strcmp(argv[1], "free") == 0) {
        display_flush_set_tear_free(true);
    }
    else if (argc == 2 && strcmp(argv[1], "off") == 0) {
        display_flush_set_tear_free(false);
    }
    else if (argc != 1) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    return rc_reply(reply, reply_size, true, "@ok tear %s", display_flush_get_tear_free() ? "free" : "off");
}


// Debug (ADR-009): `top [ms]` logs each task's CPU share over the window (default 2000 ms, at most 4000, inside the
// runner's reply timeout); verification builds only
static bool rc_cmd_top(int argc, char **argv, char *reply, size_t reply_size) {
    uint32_t window_ms = 2000;
    if (argc == 2) {
        window_ms = (uint32_t) strtoul(argv[1], NULL, 10);
    }
    if (argc > 2 || window_ms < 100 || window_ms > 4000) {
        return rc_reply(reply, reply_size, false, "@err args");
    }
    if (!mem_diag_cpu_report(window_ms)) {
        return rc_reply(reply, reply_size, false, "@err unsupported");
    }
    return rc_reply(reply, reply_size, true, "@ok top window_ms=%" PRIu32, window_ms);
}


// Debug: pulse the BNO085's reset line, so the sensor restarts as after an unexpected reset and the
// driver's recovery (re-enabling the saved reports) runs (ADR-005 B6).
static bool rc_cmd_bnoreset(char *reply, size_t reply_size) {
    esp_err_t ret = bno085_hardware_reset(bno085_dev);
    if (ret != ESP_OK) {
        return rc_reply(reply, reply_size, false, "@err %s", esp_err_to_name(ret));
    }
    return rc_reply(reply, reply_size, true, "@ok bnoreset");
}


static bool rc_execute_locked(char *line, char *reply, size_t reply_size) {
    char *argv[RC_MAX_ARGS] = {0};
    int argc = 0;
    char *save_ptr = NULL;

    for (char *token = strtok_r(line, " \t", &save_ptr); token != NULL; token = strtok_r(NULL, " \t", &save_ptr)) {
        if (argc == RC_MAX_ARGS) {
            argc++;  // too many arguments for any command
            break;
        }
        argv[argc++] = token;
    }

    if (argc == 0) {
        return rc_reply(reply, reply_size, false, "@err unknown");
    }

    const char *cmd = argv[0];
    bool is_observer = strcmp(cmd, "idle") == 0 || strcmp(cmd, "state") == 0 || strcmp(cmd, "top") == 0 ||
                       strcmp(cmd, "stats") == 0 || strcmp(cmd, "sleep") == 0 || strcmp(cmd, "help") == 0 ||
                       strcmp(cmd, "lastreset") == 0 || strcmp(cmd, "rifle") == 0 || strcmp(cmd, "stage") == 0 ||
                       strcmp(cmd, "weather") == 0 || strcmp(cmd, "solve") == 0 ||
                       strcmp(cmd, "bt") == 0 || strcmp(cmd, "pmic") == 0 || strcmp(cmd, "snap") == 0;
    bool is_known = is_observer ||
                    strcmp(cmd, "tap") == 0 || strcmp(cmd, "swipe") == 0 || strcmp(cmd, "tile") == 0 ||
                    strcmp(cmd, "rot") == 0 || strcmp(cmd, "wifi") == 0 || strcmp(cmd, "save") == 0 ||
                    strcmp(cmd, "wake") == 0 || strcmp(cmd, "reboot") == 0 || strcmp(cmd, "hang") == 0 ||
                    strcmp(cmd, "bnoreset") == 0 || strcmp(cmd, "outline") == 0 || strcmp(cmd, "kestrel") == 0 ||
                    strcmp(cmd, "settings") == 0 || strcmp(cmd, "ota") == 0 ||
                    strcmp(cmd, "top") == 0 || strcmp(cmd, "tear") == 0 || strcmp(cmd, "grav") == 0 ||
                    strcmp(cmd, "trace") == 0 || strcmp(cmd, "layer") == 0 || strcmp(cmd, "aim") == 0 ||
                    strcmp(cmd, "compass") == 0 || strcmp(cmd, "beep") == 0 || strcmp(cmd, "skin") == 0;

    if (!is_known) {
        return rc_reply(reply, reply_size, false, "@err unknown %s", cmd);
    }

    // A scripted session keeps the device awake the way a person does; observing it does not
    if (!is_observer) {
        update_low_power_mode_last_activity_event();
    }

    if (argc > RC_MAX_ARGS) {
        return rc_reply(reply, reply_size, false, "@err args");
    }

    if (strcmp(cmd, "help") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_reply(reply, reply_size, true, "@ok help " RC_HELP_COMMANDS);
    }
    if (strcmp(cmd, "state") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_state(reply, reply_size);
    }
    if (strcmp(cmd, "stats") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_stats(reply, reply_size);
    }
    if (strcmp(cmd, "sleep") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_sleep(reply, reply_size);
    }
    if (strcmp(cmd, "lastreset") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_lastreset(reply, reply_size);
    }
    if (strcmp(cmd, "bt") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_bt(reply, reply_size);
    }
    if (strcmp(cmd, "outline") == 0) {
        return rc_run_in_lvgl(rc_cmd_outline, argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "snap") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_snap(reply, reply_size);
    }
    if (strcmp(cmd, "pmic") == 0) {
        if (argc == 1) {
            return rc_cmd_pmic(reply, reply_size);
        }
        if (argc == 2 && strcmp(argv[1], "regs") == 0) {
            return rc_cmd_pmic_regs(reply, reply_size, NULL);
        }
        if (argc == 2 && strcmp(argv[1], "dump") == 0) {
            return rc_cmd_pmic_dump(reply, reply_size);
        }
        if (argc == 3 && strcmp(argv[1], "tdie") == 0) {
            return rc_cmd_pmic_regs(reply, reply_size, argv[2]);
        }
        if (argc == 3 && strcmp(argv[1], "ilim") == 0) {
            return rc_cmd_pmic_ilim(argv[2], reply, reply_size);
        }
        return rc_reply(reply, reply_size, false, "@err args");
    }
    if (strcmp(cmd, "idle") == 0) {
        return rc_cmd_idle(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "wake") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_wake(reply, reply_size);
    }
    if (strcmp(cmd, "reboot") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_reboot(reply, reply_size);
    }
    if (strcmp(cmd, "hang") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_hang(reply, reply_size);
    }
    if (strcmp(cmd, "bnoreset") == 0) {
        if (argc != 1) {
            return rc_reply(reply, reply_size, false, "@err args");
        }
        return rc_cmd_bnoreset(reply, reply_size);
    }
    if (strcmp(cmd, "tap") == 0) {
        return rc_cmd_tap(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "swipe") == 0) {
        return rc_cmd_swipe(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "tile") == 0) {
        return rc_run_in_lvgl(rc_cmd_tile, argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "rot") == 0) {
        return rc_run_in_lvgl(rc_cmd_rot, argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "settings") == 0) {
        return rc_run_in_lvgl(rc_cmd_settings, argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "wifi") == 0) {
        return rc_cmd_wifi(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "kestrel") == 0) {
        return rc_cmd_kestrel(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "rifle") == 0) {
        return rc_cmd_rifle(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "stage") == 0) {
        return rc_cmd_stage(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "weather") == 0) {
        return rc_cmd_weather(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "solve") == 0) {
        return rc_cmd_solve(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "top") == 0) {
        return rc_cmd_top(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "tear") == 0) {
        return rc_cmd_tear(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "grav") == 0) {
        return rc_cmd_grav(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "trace") == 0) {
        return rc_cmd_trace(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "layer") == 0) {
        return rc_run_in_lvgl(rc_cmd_layer, argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "aim") == 0) {
        return rc_cmd_aim(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "compass") == 0) {
        return rc_cmd_compass(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "beep") == 0) {
        return rc_cmd_beep(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "skin") == 0) {
        return rc_cmd_skin(argc, argv, reply, reply_size);
    }
    if (strcmp(cmd, "ota") == 0) {
        if (argc == 1) {
            return rc_cmd_ota_status(reply, reply_size);
        }
        if (argc == 2 && strcmp(argv[1], "check") == 0) {
            // Check for update, as its row does (ADR-026); `ota` then follows it
            return rc_reply(reply, reply_size, true, "@ok ota check=%s", ota_check_name(ota_mode_check_now()));
        }
        return rc_run_in_lvgl(rc_cmd_ota, argc, argv, reply, reply_size);
    }
    return rc_cmd_save(argc, argv, reply, reply_size);
}


bool remote_control_execute(const char *line, char *reply, size_t reply_size, remote_control_write_fn write,
                            void *write_ctx) {
    if (reply == NULL || reply_size == 0) {
        return false;
    }
    if (line == NULL || rc_execute_mutex == NULL) {
        return rc_reply(reply, reply_size, false, "@err busy");
    }

    // Tokenising writes into the line, so work on a copy
    char line_copy[REMOTE_CONTROL_LINE_MAX + 1];
    if (strlen(line) > REMOTE_CONTROL_LINE_MAX) {
        return rc_reply(reply, reply_size, false, "@err too_long");
    }
    strlcpy(line_copy, line, sizeof(line_copy));

    // One command at a time, whichever transport it comes from
    xSemaphoreTake(rc_execute_mutex, portMAX_DELAY);
    rc_write = write;
    rc_write_ctx = write_ctx;
    bool ok = rc_execute_locked(line_copy, reply, reply_size);
    rc_write = NULL;
    rc_write_ctx = NULL;
    xSemaphoreGive(rc_execute_mutex);

    return ok;
}


esp_err_t remote_control_init(void) {
    rc_execute_mutex = xSemaphoreCreateMutex();
    if (rc_execute_mutex == NULL) {
        ESP_LOGE(TAG, "Failed to create rc_execute_mutex");
        return ESP_ERR_NO_MEM;
    }

    const esp_timer_create_args_t reboot_timer_args = {
        .callback = rc_reboot_timer_cb,
        .name = "rc_reboot",
    };
    esp_err_t ret = esp_timer_create(&reboot_timer_args, &rc_reboot_timer);
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to create reboot timer: %s", esp_err_to_name(ret));

    const esp_timer_create_args_t idle_wake_timer_args = {
        .callback = rc_idle_wake_timer_cb,
        .name = "rc_idle_wake",
    };
    ret = esp_timer_create(&idle_wake_timer_args, &rc_idle_wake_timer);
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to create idle wake timer: %s", esp_err_to_name(ret));

    const esp_timer_create_args_t trace_timer_args = {
        .callback = rc_trace_timer_cb,
        .name = "rc_trace",
    };
    ret = esp_timer_create(&trace_timer_args, &rc_trace_timer);
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to create trace timer: %s", esp_err_to_name(ret));

    const esp_timer_create_args_t aim_timer_args = {
        .callback = rc_aim_timer_cb,
        .name = "rc_aim",
    };
    ret = esp_timer_create(&aim_timer_args, &rc_aim_timer);
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to create aim timer: %s", esp_err_to_name(ret));

    const esp_timer_create_args_t compass_timer_args = {
        .callback = rc_compass_timer_cb,
        .name = "rc_compass",
    };
    ret = esp_timer_create(&compass_timer_args, &rc_compass_timer);
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to create compass timer: %s", esp_err_to_name(ret));

    if (!lvgl_port_lock(RC_LVGL_LOCK_TIMEOUT_MS)) {
        ESP_LOGE(TAG, "Failed to take the LVGL lock");
        return ESP_ERR_TIMEOUT;
    }

    // Virtual pointer for `tap` and `swipe`; its read timer only runs while a gesture is queued
    rc_pointer = lv_indev_create();
    if (rc_pointer) {
        lv_indev_set_type(rc_pointer, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(rc_pointer, rc_pointer_read_cb);
        lv_timer_pause(lv_indev_get_read_timer(rc_pointer));
        lvgl_display_drags_are_not_taps(rc_pointer);    // a swipe is no tap, as on the touch screen
    }
    lvgl_port_unlock();

    if (rc_pointer == NULL) {
        ESP_LOGE(TAG, "Failed to create the virtual pointer");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "Remote control initialized");

    return ESP_OK;
}
