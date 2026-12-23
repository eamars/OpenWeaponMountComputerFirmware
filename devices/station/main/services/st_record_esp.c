/*
 * The station's log, written by one task (st_record.h): its starts, what is done to the matches and by whom, the
 * Kestrel and Wi-Fi coming and going.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "st_card.h"
#include "st_platform.h"
#include "st_record.h"
#include "st_started.h"

#define TAG "st_record"
#define LINES_MAX 32                        /* waiting for the card or the clock */

typedef struct {
    char date[11], clock[8];                /* "" when the clock was not set as it happened */
    char *words;
} line_t;

static QueueHandle_t s_lines;

void st_record_log(const char *words) {
    line_t l = {.words = s_lines ? strdup(words) : NULL};
    if (!l.words) {
        return;
    }
    for (char *c = l.words; *c; c++) {
        *c = (unsigned char)*c < ' ' ? ' ' : *c;            /* one line, whatever an agent calls itself */
    }
    st_platform_date(l.date);
    st_platform_clock(l.clock);
    if (xQueueSend(s_lines, &l, 0) != pdTRUE) {
        line_t oldest;                      /* full: the oldest goes */
        if (xQueueReceive(s_lines, &oldest, 0) == pdTRUE) {
            free(oldest.words);
        }
        if (xQueueSend(s_lines, &l, 0) != pdTRUE) {
            free(l.words);
        }
    }
}

/* Adds a line to a day's file */
static bool add(const char *date, const char *words) {
    char dir[80], path[120], text[480];
    snprintf(dir, sizeof dir, "%s/log", st_platform_card());
    snprintf(path, sizeof path, "%s/%s.txt", dir, date);
    if (!st_card_exists(path) && !st_card_mkdir(dir)) {
        return false;
    }
    snprintf(text, sizeof text, "%.440s\n", words);
    return st_card_append(path, text, strlen(text));
}

/* The lines waiting, once there is a date and a card for them; one not written is kept, and first the next time */
static void write_lines(void) {
    static line_t l;
    static bool held;
    char date[11], clock[8];
    st_platform_date(date);
    st_platform_clock(clock);
    while (date[0] && (held || xQueueReceive(s_lines, &l, 0) == pdTRUE)) {
        char text[440];
        held = true;
        snprintf(text, sizeof text, "%s %.420s", l.clock[0] ? l.clock : clock, l.words);
        if (!add(l.date[0] ? l.date : date, text)) {
            return;
        }
        free(l.words);
        held = false;
    }
}

/* The Kestrel and Wi-Fi, as they come and go */
static void watch(void) {
    static int kestrel = -1, wifi = -1;
    int k = st_platform_link(ST_LINK_KESTREL) != ST_LINK_OFF;
    int w = strcmp(st_platform_wifi().state, "connected") == 0;
    if (k != kestrel && (kestrel >= 0 || k)) {
        st_record_log(k ? "Kestrel connected" : "Kestrel disconnected");
    }
    if (w != wifi && (wifi >= 0 || w)) {
        st_record_log(w ? "Wi-Fi connected" : "Wi-Fi disconnected");
    }
    kestrel = k;
    wifi = w;
}

static void record_task(void *arg) {
    (void)arg;
    char ver[40], line[420], battery[24] = "";
    st_platform_version(ver);
    if (st_platform_battery() >= 0) {
        snprintf(battery, sizeof battery, ", battery %d%%", st_platform_battery());
    }
    snprintf(line, sizeof line, "started, %s, version %s%s", st_started_words(), ver, battery);
    st_record_log(line);
    for (;;) {
        watch();
        write_lines();
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void st_record_start(void) {
    s_lines = xQueueCreate(LINES_MAX, sizeof(line_t));
    if (!s_lines || xTaskCreateWithCaps(record_task, "record", 8192, NULL, 2, NULL,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        ESP_LOGE(TAG, "nothing is written down: no memory for it");
    }
}
