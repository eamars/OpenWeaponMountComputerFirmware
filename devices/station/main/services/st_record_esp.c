/*
 * The station's log and its weather, written by one task (st_record.h). The log: its starts, what is done to the
 * matches and by whom (st_api's events), the Kestrel and Wi-Fi coming and going. The weather: a line for each new
 * wind the Kestrel tells, and one a minute while it is connected.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "st_air.h"
#include "st_card.h"
#include "st_platform.h"
#include "st_record.h"

#define TAG "st_record"
#define LINES_MAX 32                        /* waiting for the card or the clock */
#define WEATHER_EVERY_S 60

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

/* Adds a line to a day's file; a file begun starts with its header */
static bool add(const char *folder, const char *date, const char *suffix, const char *header, const char *words) {
    char dir[80], path[120], text[320];
    snprintf(dir, sizeof dir, "%s/%s", st_platform_card(), folder);
    snprintf(path, sizeof path, "%s/%s%s", dir, date, suffix);
    const bool begun = st_card_exists(path);
    if (!begun && !st_card_mkdir(dir)) {
        return false;
    }
    snprintf(text, sizeof text, "%s%.200s\n", begun ? "" : header, words);
    return st_card_append(path, text, strlen(text));
}

/* The lines waiting, once there is a date and a card for them; one not written stays first */
static void write_lines(void) {
    char date[11], clock[8];
    line_t l;
    st_platform_date(date);
    st_platform_clock(clock);
    while (date[0] && xQueuePeek(s_lines, &l, 0) == pdTRUE) {
        char text[240];
        snprintf(text, sizeof text, "%s %.200s", l.clock[0] ? l.clock : clock, l.words);
        if (!add("log", l.date[0] ? l.date : date, ".txt", "", text)) {
            return;
        }
        if (xQueueReceive(s_lines, &l, 0) == pdTRUE) {
            free(l.words);
        }
    }
}

static void write_weather(void) {
    static uint32_t winds;
    static TickType_t last;
    static bool any;
    st_air_told_t t;
    if (!st_air_told(&t) ||
        (any && t.winds == winds && xTaskGetTickCount() - last < pdMS_TO_TICKS(WEATHER_EVERY_S * 1000))) {
        return;
    }
    char date[11], clock[8], row[120], v[ST_W_N][12], wind[40] = ",,";
    st_platform_date(date);
    st_platform_clock(clock);
    if (!date[0]) {
        return;
    }
    for (int i = 0; i < ST_W_N; i++) {      /* what the Kestrel does not tell is left empty */
        v[i][0] = 0;
        if (t.known[i]) {
            snprintf(v[i], sizeof v[i], "%.1f", t.value[i]);
        }
    }
    if (t.wind) {
        snprintf(wind, sizeof wind, "%.1f,%.1f,%.0f", t.speed_ms, t.gust_ms, t.from_deg);
    }
    snprintf(row, sizeof row, "%s,%s,%s,%s,%s", clock, v[ST_W_TEMPERATURE], v[ST_W_PRESSURE], v[ST_W_HUMIDITY], wind);
    if (add("weather", date, ".csv", "time,temperature_c,pressure_hpa,humidity_pc,wind_ms,gust_ms,from_deg\n", row)) {
        winds = t.winds;
        last = xTaskGetTickCount();
        any = true;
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

static const char *why(void) {
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "switched on";
    case ESP_RST_SW: return "restarted as asked";
    case ESP_RST_USB: return "restarted over USB";
    case ESP_RST_BROWNOUT: return "after its supply dropped";
    default: return "after a crash";
    }
}

static void record_task(void *arg) {
    (void)arg;
    char ver[40], line[120], battery[24] = "";
    st_platform_version(ver);
    if (st_platform_battery() >= 0) {
        snprintf(battery, sizeof battery, ", battery %d%%", st_platform_battery());
    }
    snprintf(line, sizeof line, "started, %s, version %s%s", why(), ver, battery);
    st_record_log(line);
    for (;;) {
        watch();
        write_lines();
        write_weather();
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
