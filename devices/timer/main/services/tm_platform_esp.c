/*
 * What the timer's run and its screens read from the StopWatch (tm_platform.h): the codec's sample clock, its beep,
 * the battery from the power manager, and the run kept in NVS, saved on a task of its own so a write to the flash
 * never holds up the run's task.
 */
#include <string.h>

#include "common.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "tm_audio.h"
#include "tm_board.h"
#include "tm_platform.h"

#define BEEP_VOLUME     100
#define KEEP_NS         "tm_run"
#define KEEP_STACK      4096            /* in internal RAM: the flash is written from it */
#define KEEP_PRIO       2               /* under the run's and the sound's */

static const char *TAG = "tm_keep";

/* A LiPo's resting voltage to its charge, roughly: 3.40 V empty, 4.15 V full (the timer shows it as a guide) */
#define CELL_EMPTY_MV   3400
#define CELL_FULL_MV    4150

uint64_t tm_platform_samples(void) {
    return tm_audio_samples();
}

void tm_platform_beep(uint32_t hz, uint32_t ms) {
    tm_audio_beep(hz, ms, BEEP_VOLUME, TM_TONE_SQUARE);
}

int tm_platform_battery_pct(void) {
    tm_board_power_t p = tm_board_power();
    if (!p.pmic || p.battery_mv == 0) {
        return -1;
    }
    int pct = ((int)p.battery_mv - CELL_EMPTY_MV) * 100 / (CELL_FULL_MV - CELL_EMPTY_MV);
    return pct < 0 ? 0 : pct > 100 ? 100 : pct;
}

uint32_t tm_platform_random(void) {
    return esp_random();
}

/* ---- the run kept --------------------------------------------------------------------------------------------------- */

static SemaphoreHandle_t s_keep_lock;
static TaskHandle_t s_keep_task;
static tm_kept_t s_keep_asked;          /* the latest run asked to be kept, under s_keep_lock */
static size_t s_keep_size;

static void keep_task(void *arg) {
    (void)arg;
    static tm_kept_t k;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        xSemaphoreTake(s_keep_lock, portMAX_DELAY);
        size_t size = s_keep_size;
        memcpy(&k, &s_keep_asked, size);
        xSemaphoreGive(s_keep_lock);
        esp_err_t err = save_config(KEEP_NS, &k, size);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "the run was not kept: %s", esp_err_to_name(err));
        }
    }
}

void tm_platform_keep(const tm_kept_t *kept, size_t size) {
    if (!s_keep_task) {
        s_keep_lock = xSemaphoreCreateMutex();
        if (!s_keep_lock || xTaskCreatePinnedToCore(keep_task, "tm_keep", KEEP_STACK, NULL, KEEP_PRIO, &s_keep_task,
                                                    1) != pdPASS) {
            ESP_LOGE(TAG, "no task to keep the run");
            return;
        }
    }
    xSemaphoreTake(s_keep_lock, portMAX_DELAY);
    memcpy(&s_keep_asked, kept, size);
    s_keep_size = size;
    xSemaphoreGive(s_keep_lock);
    xTaskNotifyGive(s_keep_task);
}

bool tm_platform_kept(tm_kept_t *kept) {
    static const tm_kept_t NONE = {0};
    if (load_config_grown(KEEP_NS, kept, &NONE, sizeof *kept, offsetof(tm_kept_t, shot)) != ESP_OK) {
        return false;
    }
    return kept->run != TM_KEPT_NONE || kept->string_no != 0;
}
