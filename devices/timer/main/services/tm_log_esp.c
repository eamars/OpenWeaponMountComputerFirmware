/*
 * The log for those who may not wait (tm_log.h).
 */
#include "tm_log.h"

#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define LINES           24
#define STACK           4096
#define PRIO            1

typedef struct {
    const char *tag;
    char words[TM_LOG_WORDS + 1];
} line_t;

static QueueHandle_t s_lines;
static atomic_uint s_dropped;

static void log_task(void *arg) {
    (void)arg;
    static line_t line;
    for (;;) {
        xQueueReceive(s_lines, &line, portMAX_DELAY);
        ESP_LOGI(line.tag, "%s", line.words);
        unsigned dropped = atomic_exchange(&s_dropped, 0);
        if (dropped) {
            ESP_LOGW("tm_log", "%u lines had no room", dropped);
        }
    }
}

void tm_log_start(void) {
    s_lines = xQueueCreateWithCaps(LINES, sizeof(line_t), MALLOC_CAP_SPIRAM);
    if (!s_lines || xTaskCreatePinnedToCoreWithCaps(log_task, "tm_log", STACK, NULL, PRIO, NULL, tskNO_AFFINITY,
                                                    MALLOC_CAP_SPIRAM) != pdPASS) {
        ESP_LOGE("tm_log", "no memory: the sound and the buttons are not logged");
    }
}

void tm_log(const char *tag, const char *format, ...) {
    line_t line = {.tag = tag};
    va_list args;
    va_start(args, format);
    vsnprintf(line.words, sizeof line.words, format, args);
    va_end(args);
    if (!s_lines || xQueueSend(s_lines, &line, 0) != pdTRUE) {
        atomic_fetch_add(&s_dropped, 1);
    }
}
