/*
 * The C6 on the Tab5: its power is a pin of the board's second I/O expander, so ESP-Hosted starts here, once the board
 * is up, and never before app_main (sdkconfig.defaults.esp32p4). What it found is logged and kept for `state`.
 */
#include <stdio.h>
#include <string.h>

#include "bsp/esp-bsp.h"
#include "esp_hosted.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "st_c6.h"

static const char *TAG = "c6";

static char s_status[48] = "off";
static volatile bool s_up;          /* answering: its Wi-Fi and Bluetooth can be used */

static void set_status(const char *words, int code) {
    char s[sizeof s_status];
    if (code) {
        snprintf(s, sizeof s, "%s %d", words, code);
    } else {
        snprintf(s, sizeof s, "%s", words);
    }
    memcpy(s_status, s, sizeof s_status);       /* read by `state` from another task: whole words, never torn */
    ESP_LOGI(TAG, "%s", s_status);
}

static void c6_task(void *arg) {
    (void)arg;
    set_status("starting", 0);
    esp_err_t err = bsp_feature_enable(BSP_FEATURE_WIFI, true);
    if (err != ESP_OK) {
        set_status("no power", err);
        vTaskDelete(NULL);
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(100));             /* the C6's own start, before its reset pin is driven */
    int r = esp_hosted_init();
    if (r != 0) {
        set_status("hosted init failed", r);
        vTaskDelete(NULL);
        return;
    }
    r = esp_hosted_connect_to_slave();
    if (r != 0) {
        set_status("no answer", r);
        vTaskDelete(NULL);
        return;
    }
    s_up = true;
    esp_hosted_coprocessor_fwver_t v = {0};
    if (esp_hosted_get_coprocessor_fwversion(&v) == 0) {
        char s[sizeof s_status];
        snprintf(s, sizeof s, "up %u.%u.%u", (unsigned)v.major1, (unsigned)v.minor1, (unsigned)v.patch1);
        set_status(s, 0);
    } else {
        set_status("up, version not read", 0);
    }
    vTaskDelete(NULL);
}

void st_c6_start(void) {
    if (xTaskCreate(c6_task, "c6", 8192, NULL, 3, NULL) != pdPASS) {
        set_status("no task", 0);
    }
}

void st_c6_status(char *out, size_t len) {
    snprintf(out, len, "%s", s_status);
}

bool st_c6_up(void) {
    return s_up;
}
