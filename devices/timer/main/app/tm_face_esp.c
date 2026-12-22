/*
 * The timer's run on the StopWatch, owned by the LVGL task (ADR-024): the buttons' edges, the sounds heard and the
 * beep's first sample are posted to a queue, which an LVGL timer empties every 10 ms into the run, then ticks it. The
 * audio task never waits on the screen. The face (tm_ui) follows the run.
 */
#include "tm_face.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "lvgl.h"
#include "tm_audio.h"
#include "tm_board.h"
#include "tm_check.h"
#include "tm_platform.h"
#include "tm_run.h"
#include "tm_settings.h"
#include "tm_ui.h"

static const char *TAG = "tm_face";

#define QUEUE_LEN       32
#define TICK_MS         10
#define RED_POLL_MS     100
#define RED_HOLD_MS     1000            /* the Power menu, as the rifle unit's button */
#define HOLD_US         1000000         /* PRS's Stop: Blue held 1 s */

typedef enum {
    EV_BUTTON,
    EV_SOUND,
    EV_EDGE,                            /* a button pressed or let go, by a hand */
    EV_BEEP,
} ev_kind_t;

typedef struct {
    ev_kind_t kind;
    tm_button_t button;
    uint64_t sample;
    float peak_db;
} ev_t;

static QueueHandle_t s_queue;
static lv_timer_t *s_timer;
static int64_t s_blue_down_us;          /* while Blue is down: when it went down; 0 when up or its hold was sent */

static void post(const ev_t *e) {
    if (s_queue && xQueueSend(s_queue, e, 0) != pdTRUE) {
        ESP_LOGW(TAG, "the run's queue is full: an event dropped");
    }
}

static void button_cb(tm_button_id_t button, bool pressed, int64_t at_us, void *ctx) {
    (void)ctx;
    if (button == TM_BUTTON_ID_BLUE) {
        s_blue_down_us = pressed ? at_us : 0;
    }
    ev_t edge = {.kind = EV_EDGE, .sample = tm_audio_samples()};
    post(&edge);
    if (pressed) {                      /* its moment on the clock of the log's sounds */
        ESP_LOGI(TAG, "press %s at=%llu", button == TM_BUTTON_ID_BLUE ? "blue" : "yellow",
                 (unsigned long long)(edge.sample * 1000 / TM_AUDIO_RATE));
        ev_t e = {.kind = EV_BUTTON, .button = button == TM_BUTTON_ID_BLUE ? TM_BUTTON_BLUE : TM_BUTTON_YELLOW};
        post(&e);
    }
}

static void sound_cb(uint64_t at_sample, float peak_db, uint32_t clip_samples, void *ctx) {
    (void)clip_samples;
    (void)ctx;
    ev_t e = {.kind = EV_SOUND, .sample = at_sample, .peak_db = peak_db};
    post(&e);
}

static void beep_cb(uint64_t at_sample, void *ctx) {
    (void)ctx;
    ev_t e = {.kind = EV_BEEP, .sample = at_sample};
    post(&e);
}

/* The red button is the power manager's, asked in turn. A hold counts once let go of since the start: the press that
 * switched the timer on is no hold */
static void red_button(void) {
    static uint32_t asked, since;
    static enum { RED_FIRST, RED_UP, RED_DOWN, RED_TOLD } red;
    if (lv_tick_elaps(asked) < RED_POLL_MS) {
        return;
    }
    asked = lv_tick_get();
    bool pressed, down = tm_board_power_button(&pressed);
    if (pressed && tm_ui_wake()) {
        red = RED_TOLD;                         /* the press that woke the screen is no hold either */
    } else if (!down) {
        red = RED_UP;
    } else if (red == RED_UP) {
        red = RED_DOWN;
        since = asked;
    } else if (red == RED_DOWN && lv_tick_elaps(since) >= RED_HOLD_MS) {
        red = RED_TOLD;
        ESP_LOGI(TAG, "the red button held: the Power menu");
        tm_ui_power_menu();
    }
}

static void run_timer_cb(lv_timer_t *t) {
    (void)t;
    red_button();
    ev_t e;
    while (xQueueReceive(s_queue, &e, 0) == pdTRUE) {
        switch (e.kind) {
        case EV_BUTTON:
            if (!tm_ui_wake()) {
                tm_ui_button(e.button, false);
            }
            break;
        case EV_SOUND: tm_run_sound(e.sample, e.peak_db); break;
        case EV_EDGE: tm_run_pressed(e.sample); break;
        case EV_BEEP: tm_run_beep_started(e.sample); break;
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
        tm_platform_shot_line(tm_gun_line_db((tm_gun_t)tm_settings()->gun));     /* the run listens all the time it is shown */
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
        tm_audio_set_beep_cb(NULL, NULL);
        tm_audio_listen(0, 0.0f);
        tm_ui_stop();
        lv_obj_clean(lv_screen_active());
        tm_check_start();
    }
}
