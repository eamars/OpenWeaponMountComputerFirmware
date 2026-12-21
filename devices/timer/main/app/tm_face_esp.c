/*
 * The timer's run on the StopWatch, owned by the LVGL task (ADR-024): the buttons' edges, the sounds heard and the
 * beep's first sample are posted to a queue, which an LVGL timer empties every 10 ms into the run, then ticks it. The
 * audio task never waits on the screen. The face (tm_ui) follows the run.
 */
#include "tm_display.h"
#include "tm_face.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "lvgl.h"
#include "tm_audio.h"
#include "tm_board.h"
#include "tm_check.h"
#include "tm_run.h"
#include "tm_settings.h"
#include "tm_ui.h"

static const char *TAG = "tm_face";

#define QUEUE_LEN       32
#define TICK_MS         10
#define HOLD_US         1000000         /* PRS's Stop: Blue held 1 s */

typedef enum {
    EV_BUTTON,
    EV_SOUND,
    EV_BEEP,
    EV_HANDLED,
} ev_kind_t;

typedef struct {
    ev_kind_t kind;
    tm_button_t button;
    uint64_t sample;
} ev_t;

static QueueHandle_t s_queue;
static lv_timer_t *s_timer;
static int64_t s_blue_down_us;          /* while Blue is down: when it went down; 0 when up or its hold was sent */

static void post(const ev_t *e) {
    if (s_queue && xQueueSend(s_queue, e, 0) != pdTRUE) {
        ESP_LOGW(TAG, "the run's queue is full: an event dropped");
    }
}

/* A hand on the timer: its click is no shot (tm_run_handled). Before the press itself, so a Hit never marks the click */
static void handled(void) {
    ev_t e = {.kind = EV_HANDLED, .sample = tm_audio_samples()};
    post(&e);
}

static void touch_cb(bool pressed) {
    (void)pressed;
    handled();
}

static void button_cb(tm_button_id_t button, bool pressed, int64_t at_us, void *ctx) {
    (void)ctx;
    handled();
    if (button == TM_BUTTON_ID_BLUE) {
        s_blue_down_us = pressed ? at_us : 0;
    }
    if (pressed) {
        ev_t e = {.kind = EV_BUTTON, .button = button == TM_BUTTON_ID_BLUE ? TM_BUTTON_BLUE : TM_BUTTON_YELLOW};
        post(&e);
    }
}

static void sound_cb(uint64_t at_sample, float peak_db, uint32_t clip_samples, void *ctx) {
    (void)peak_db;
    (void)clip_samples;
    (void)ctx;
    ev_t e = {.kind = EV_SOUND, .sample = at_sample};
    post(&e);
}

static void beep_cb(uint64_t at_sample, void *ctx) {
    (void)ctx;
    ev_t e = {.kind = EV_BEEP, .sample = at_sample};
    post(&e);
}

static void run_timer_cb(lv_timer_t *t) {
    (void)t;
    ev_t e;
    while (xQueueReceive(s_queue, &e, 0) == pdTRUE) {
        switch (e.kind) {
        case EV_BUTTON: tm_ui_button(e.button, false); break;
        case EV_SOUND: tm_run_sound(e.sample); break;
        case EV_BEEP: tm_run_beep_started(e.sample); break;
        case EV_HANDLED:
            ESP_LOGI(TAG, "handled t=%llu", (unsigned long long)(e.sample * 1000 / 48000));
            tm_run_handled(e.sample);
            break;
        }
    }
    int64_t down = s_blue_down_us;
    if (down && esp_timer_get_time() - down >= HOLD_US) {
        s_blue_down_us = 0;
        tm_ui_button(TM_BUTTON_BLUE, true);
    }
    tm_run_tick();
}

void tm_face_press(tm_button_t button, bool held) {
    ev_t e = {.kind = EV_BUTTON, .button = button};
    if (held) {
        s_blue_down_us = button == TM_BUTTON_BLUE ? esp_timer_get_time() - HOLD_US : 0;
        return;                                 /* the run's timer sends the hold */
    }
    post(&e);
}

void tm_face_shot(void) {
    ev_t e = {.kind = EV_SOUND, .sample = tm_audio_samples()};
    post(&e);
}

bool tm_face_shown(void) {
    return s_timer != NULL;
}

void tm_face_show(bool face) {
    if (!s_queue) {
        s_queue = xQueueCreate(QUEUE_LEN, sizeof(ev_t));
        tm_settings_load();
        tm_run_init();
    }
    if (face) {
        tm_check_stop();
        tm_board_buttons_start(button_cb, NULL);
        tm_audio_set_sound_cb(sound_cb, NULL);
        tm_audio_set_beep_cb(beep_cb, NULL);
        tm_display_set_touch_cb(touch_cb);
        tm_audio_listen(24 * 3600, -12.0f);     /* the run listens all the time it is shown */
        tm_ui_start();
        if (!s_timer) {
            s_timer = lv_timer_create(run_timer_cb, TICK_MS, NULL);
        }
    } else {
        if (s_timer) {
            lv_timer_delete(s_timer);
            s_timer = NULL;
        }
        tm_board_buttons_start(NULL, NULL);
        tm_audio_set_sound_cb(NULL, NULL);
        tm_display_set_touch_cb(NULL);
        tm_audio_set_beep_cb(NULL, NULL);
        tm_audio_listen(0, -12.0f);
        tm_ui_stop();
        lv_obj_clean(lv_screen_active());
        tm_check_start();
    }
}
