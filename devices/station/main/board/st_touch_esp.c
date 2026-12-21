/*
 * The touch screen read in a task of its own (ADR-035). The port reads the touch in LVGL's task, once for each report
 * of the controller, as it stands then: a tap that began and ended while LVGL drew was read as a finger already up,
 * and lost. Here the controller's interrupt wakes this task, which reads that report at once and queues what changed
 * (a press, a move, a release); LVGL takes the queue in order at its next read, so every tap reaches it whole.
 * Reports are read only when the controller says it has one: its reader takes "no new report" as "no finger".
 */
#include "st_touch.h"

#include <stdio.h>

#include "bsp/esp-bsp.h"
#include "esp_lcd_touch.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "touch";

#define QUEUE_LEN 32
#define TASK_PRIO 6                         /* above LVGL's: a report is read when it comes, not when LVGL is free */

typedef enum { T_RELEASE, T_PRESS, T_MOVE } kind_t;
typedef struct {
    uint8_t kind;
    int16_t x, y;
} sample_t;

/* The queue, between this task and LVGL's */
static sample_t s_q[QUEUE_LEN];
static int s_head, s_n;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static sample_t s_last = {.kind = T_RELEASE};   /* LVGL's side: what it was last given */

static esp_lcd_touch_handle_t s_tp;
static TaskHandle_t s_task;
static volatile uint32_t s_reports, s_presses, s_taken, s_dropped;

/* A move after a move only changes where the finger is: the queue keeps the latest, so it never fills while held */
static void push(kind_t kind, int x, int y) {
    sample_t s = {.kind = (uint8_t)kind, .x = (int16_t)x, .y = (int16_t)y};
    portENTER_CRITICAL(&s_lock);
    int last = (s_head + s_n - 1) % QUEUE_LEN;
    if (kind == T_MOVE && s_n > 0 && s_q[last].kind == T_MOVE) {
        s_q[last] = s;
    } else if (s_n < QUEUE_LEN) {
        s_q[(s_head + s_n) % QUEUE_LEN] = s;
        s_n++;
    } else {
        s_dropped++;
    }
    portEXIT_CRITICAL(&s_lock);
}

static bool pop(sample_t *s, bool *more) {
    portENTER_CRITICAL(&s_lock);
    bool got = s_n > 0;
    if (got) {
        *s = s_q[s_head];
        s_head = (s_head + 1) % QUEUE_LEN;
        s_n--;
    }
    *more = s_n > 0;
    portEXIT_CRITICAL(&s_lock);
    return got;
}

static void IRAM_ATTR on_report(esp_lcd_touch_handle_t tp) {
    (void)tp;
    BaseType_t woke = pdFALSE;
    vTaskNotifyGiveFromISR(s_task, &woke);
    portYIELD_FROM_ISR(woke);
}

static void touch_task(void *arg) {
    (void)arg;
    bool down = false;
    int x = 0, y = 0;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (esp_lcd_touch_read_data(s_tp) != ESP_OK) {
            continue;                       /* a failed read is no news: the finger stays as it was */
        }
        s_reports++;
        esp_lcd_touch_point_data_t p[1];
        uint8_t n = 0;
        esp_lcd_touch_get_data(s_tp, p, &n, 1);
        if (n > 0) {
            bool moved = p[0].x != x || p[0].y != y;
            x = p[0].x;
            y = p[0].y;
            if (!down) {
                push(T_PRESS, x, y);
                s_presses++;
            } else if (moved) {
                push(T_MOVE, x, y);
            }
        } else if (down) {
            push(T_RELEASE, x, y);
        }
        down = n > 0;
        lvgl_port_task_wake(LVGL_PORT_EVENT_TOUCH, NULL);
    }
}

/* LVGL's read: the queue in order, all of it in one read; with nothing new, the finger as it last was */
static void read_cb(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    bool more = false;
    sample_t s;
    if (pop(&s, &more)) {
        s_last = s;
        s_taken += s.kind == T_PRESS;
    }
    data->point.x = s_last.x;
    data->point.y = s_last.y;
    data->state = s_last.kind == T_RELEASE ? LV_INDEV_STATE_RELEASED : LV_INDEV_STATE_PRESSED;
    data->continue_reading = more;
}

void st_touch_start(void) {
    lv_indev_t *indev = bsp_display_get_input_dev();
    /* the port's record of the touch: its first field the controller's handle (esp_lvgl_port_touch.c) */
    typedef struct {
        esp_lcd_touch_handle_t handle;
    } port_touch_t;
    const port_touch_t *port = indev ? lv_indev_get_driver_data(indev) : NULL;
    s_tp = port ? port->handle : NULL;
    if (!s_tp || s_tp->config.int_gpio_num == GPIO_NUM_NC) {
        ESP_LOGW(TAG, "no touch interrupt: the port reads the touch");
        return;
    }
    if (xTaskCreate(touch_task, "touch", 3072, NULL, TASK_PRIO, &s_task) != pdPASS) {
        ESP_LOGE(TAG, "no task: the port reads the touch");
        return;
    }
    lv_indev_set_read_cb(indev, read_cb);
    lv_indev_set_mode(indev, LV_INDEV_MODE_TIMER);  /* only a timer's read takes more than one sample at a time */
    esp_lcd_touch_register_interrupt_callback(s_tp, NULL);
    esp_lcd_touch_register_interrupt_callback(s_tp, on_report);
    ESP_LOGI(TAG, "read in its own task");
}

void st_touch_inject(bool down, int x, int y) {
    /* the panel's own point for a point on the landscape screen: LVGL turns it back (lv_display_rotate_point) */
    lv_display_t *d = lv_display_get_default();
    int w = 720, h = 1280;                  /* the panel's, portrait */
    int rx = y, ry = h - 1 - x;             /* turned 90 */
    if (d && lv_display_get_rotation(d) == LV_DISPLAY_ROTATION_270) {
        rx = w - 1 - y;
        ry = x;
    }
    push(down ? T_PRESS : T_RELEASE, rx, ry);
    lvgl_port_task_wake(LVGL_PORT_EVENT_TOUCH, NULL);
}

void st_touch_status(char *out, size_t len) {
    snprintf(out, len, "task=%s reports=%lu presses=%lu taken=%lu dropped=%lu", s_task ? "yes" : "no",
             (unsigned long)s_reports, (unsigned long)s_presses, (unsigned long)s_taken, (unsigned long)s_dropped);
}
