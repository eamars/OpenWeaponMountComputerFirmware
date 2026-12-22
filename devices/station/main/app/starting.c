#include "starting.h"

#include <stdatomic.h>

#include "bsp/esp-bsp.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "st_board.h"
#include "st_c6.h"
#include "st_start.h"
#include "st_ui.h"

/* The radio not getting on for this long, the station opens its pages without it: a C6 that hangs costs the links only */
#define RADIO_WAIT_MS 20000

static const char *TAG = "station";

static TaskHandle_t s_prepare;
static TaskHandle_t s_waiting;                  /* app_main, until the picture is read */
static lv_image_dsc_t *s_picture;
static atomic_bool s_ready;                     /* what the pages need is made */

/* Off the LVGL task, so the ring turns if it is still at it once the panel is lit */
static void prepare_task(void *arg) {
    (void)arg;
    s_picture = st_start_read(ST_START_PICTURE);
    xTaskNotifyGive(s_waiting);
    st_ui_prepare();
    atomic_store(&s_ready, true);
    ESP_LOGI(TAG, "pages ready");
    vTaskDeleteWithCaps(NULL);
}

void starting_begin(void) {
    st_ui_look();
    s_waiting = xTaskGetCurrentTaskHandle();
    /* its stack as the LVGL task's, in the PSRAM: a match's file is read on it */
    if (xTaskCreatePinnedToCoreWithCaps(prepare_task, "prepare", 24 * 1024, NULL, 3, &s_prepare, 1,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_prepare = NULL;
    }
}

/* The panel stays dark until there is a whole frame to show */
static void light(lv_event_t *e) {
    bsp_display_brightness_set(st_board_brightness());
    lv_display_remove_event_cb_with_user_data(lv_event_get_target(e), light, NULL);
    ESP_LOGI(TAG, "screen lit");
}

static void light_with_next_frame(void) {
    lv_display_add_event_cb(lv_display_get_default(), light, LV_EVENT_REFR_READY, NULL);
}

/* In the LVGL task: the radio's bar while it goes on, then the pages in the start's place */
static void watch(lv_timer_t *t) {
    static int percent = -1;
    static uint32_t moved;                      /* when the radio last got on */
    lv_obj_t *start = lv_timer_get_user_data(t);        /* the start's screen, or NULL: the first page comes at once */
    const int at = st_c6_radio_at();
    if (at != percent) {
        percent = at;
        moved = lv_tick_get();
    }
    if (start && at >= 0 && lv_tick_elaps(moved) < RADIO_WAIT_MS) {
        st_start_percent(start, at);
        return;
    }
    if (s_prepare && !atomic_load(&s_ready)) {
        return;
    }
    lv_timer_delete(t);
    if (!s_prepare) {
        st_ui_prepare();                        /* no task for it: here, the ring still */
    }
    st_ui_start();
    if (start) {
        lv_obj_delete(start);
    } else {
        light_with_next_frame();
    }
    ESP_LOGI(TAG, "pages up");
}

void starting_show(void) {
    if (s_prepare) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);        /* the picture read, or not to be had */
    }
    const bool radio = st_c6_radio_at() >= 0;
    lv_obj_t *screen = NULL;
    if (radio || !atomic_load(&s_ready)) {
        screen = st_start_make(lv_screen_active(), s_picture, radio ? "Finishing the update" : "Starting",
                               radio ? "The radio" : NULL, esp_app_get_description()->version);
        light_with_next_frame();
    } else {
        st_start_give_back(s_picture);
    }
    lv_timer_create(watch, 20, screen);
}
