#include "rc_pointer.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"

#define TAG "RemoteControl"

// Gestures: a gesture not consumed by LVGL within its duration plus this margin is dropped
#define RC_GESTURE_MARGIN_MS 1000
#define RC_GESTURE_POLL_MS 10

// Virtual pointer. The queue is written by the command task and read by the LVGL task (read_cb);
// the spinlock lets a timed-out command drop the queue without the LVGL lock.
static lv_indev_t * rc_pointer = NULL;
static portMUX_TYPE rc_point_lock = portMUX_INITIALIZER_UNLOCKED;
EXT_RAM_BSS_ATTR static rc_point_t rc_point_queue[RC_POINTER_QUEUE_LEN];
static size_t rc_point_count = 0;
static size_t rc_point_index = 0;
static bool rc_point_active = false;
static uint32_t rc_point_start_tick = 0;
static rc_point_t rc_point_current = {0};
static volatile bool rc_gesture_pending = false;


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


lv_indev_t * rc_pointer_create(void) {
    if (rc_pointer == NULL) {
        rc_pointer = lv_indev_create();
        if (rc_pointer != NULL) {
            lv_indev_set_type(rc_pointer, LV_INDEV_TYPE_POINTER);
            lv_indev_set_read_cb(rc_pointer, rc_pointer_read_cb);
            lv_timer_pause(lv_indev_get_read_timer(rc_pointer));
        }
    }
    return rc_pointer;
}


void rc_pointer_start(const rc_point_t * points, size_t count) {
    if (rc_pointer == NULL || count == 0 || count > RC_POINTER_QUEUE_LEN) {
        return;
    }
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


bool rc_pointer_wait(uint32_t duration_ms) {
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
