/*
 * The C6 on the Tab5: its power is a pin of the board's second I/O expander, so ESP-Hosted starts here, once the board
 * is up, and never before app_main (sdkconfig.defaults.esp32p4). What it found is logged and kept for `state`.
 *
 * The C6 runs the station's radio (devices/station/radio), the image this firmware carries: when it runs another, the
 * station puts its own on it over ESP-Hosted and restarts, once. An image is tried twice at most; after that the C6
 * keeps what it runs and the station says so. Then Wi-Fi, the update and the firmware's check start, which need it.
 * A firmware still to prove itself (ADR-029) does not: the restart would undo it. It proves itself on the radio the C6
 * runs, and puts its own on at the next start, once it is kept.
 */
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bsp/esp-bsp.h"
#include "esp_hosted.h"
#include "esp_hosted_ota.h"
#include "firmware_check.h"
#include "ota_update.h"
#include "radio_image.h"
#include "st_platform.h"
#include "wifi.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "st_api.h"
#include "st_board.h"
#include "st_c6.h"

static const char *TAG = "c6";

static char s_status[48] = "off";
static volatile bool s_up;          /* answering: its Wi-Fi and Bluetooth can be used */
static atomic_int s_radio_at = -1;  /* a radio going on the C6: how far, 0 to 100; -1: none */

#define RADIO_CHUNK 1024                /* bytes a write: within one SDIO frame with its headers, for the Tab5's 1.4.1 */
#define RADIO_TRIES 2                   /* an image put on the C6 at most this many times */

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

/* The radio's identity: the first bytes of its ELF's SHA-256, from its app description (after the image's and the
 * first segment's headers), in hex */
static void radio_id(const uint8_t *image, size_t len, char out[17]) {
    out[0] = 0;
    if (len < 32 + 176 || image[0] != 0xE9) {
        return;
    }
    for (int i = 0; i < 8; i++) {
        snprintf(out + 2 * i, 3, "%02x", image[32 + 144 + i]);
    }
}

/* Whether this image is to go on the C6: not when it already went, nor after it failed RADIO_TRIES times. How many
 * times it was tried in `tries` */
static bool radio_wanted(const char *id, int *tries) {
    char kept[24], tried[32];
    *tries = 0;
    if (!id[0] || (st_platform_setting("c6_radio", kept, sizeof kept) && strcmp(kept, id) == 0)) {
        return false;
    }
    if (st_platform_setting("c6_tries", tried, sizeof tried) && strncmp(tried, id, 16) == 0) {
        *tries = atoi(tried + 16);
    }
    return *tries < RADIO_TRIES;
}

/* This firmware's radio when the C6 is to get it, its identity in `id`; NULL when not */
static const uint8_t *radio_due(size_t *len, char id[17]) {
    const uint8_t *image = radio_image(len);
    int tries;
    radio_id(image, *len, id);
    if (firmware_check_pending() || !radio_wanted(id, &tries)) {
        return NULL;
    }
    return image;
}

void st_c6_look(void) {
    size_t len;
    char id[17];
    atomic_store(&s_radio_at, radio_due(&len, id) ? 0 : -1);
}

int st_c6_radio_at(void) {
    return atomic_load(&s_radio_at);
}

/* The station's radio onto the C6 over ESP-Hosted, then the C6 and the station restarted; returns only on a failure */
static void radio_put(const uint8_t *image, size_t len, const char *id, const esp_hosted_coprocessor_fwver_t *v) {
    char tried[32];
    int tries;
    radio_wanted(id, &tries);
    snprintf(tried, sizeof tried, "%s%d", id, tries + 1);    /* counted before: a crash mid-way counts too */
    st_platform_set_setting("c6_tries", tried);
    ESP_LOGW(TAG, "the C6 runs another radio: putting this firmware's on it (%u bytes)", (unsigned)len);
    esp_err_t err = esp_hosted_cp_ota_begin();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "the C6 refused to begin: %d", err);
    }
    for (size_t at = 0; err == ESP_OK && at < len; at += RADIO_CHUNK) {
        size_t n = len - at < RADIO_CHUNK ? len - at : RADIO_CHUNK;
        err = esp_hosted_cp_ota_write(image + at, n);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "the C6 refused the write at %u of %u: %d", (unsigned)at, (unsigned)len, err);
        }
        if (at % (64 * RADIO_CHUNK) == 0) {
            char s[24];
            atomic_store(&s_radio_at, (int)(at * 100 / len));
            snprintf(s, sizeof s, "updating %u%%", (unsigned)(at * 100 / len));
            set_status(s, 0);
        }
    }
    if (err == ESP_OK) {
        err = esp_hosted_cp_ota_end();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "the C6 refused the image at its end: %d", err);
        }
    }
    /* a C6 from ESP-Hosted 2.6 on switches to the new image when asked; an older one does when the image ends */
    if (err == ESP_OK && (v->major1 > 2 || (v->major1 == 2 && v->minor1 > 5))) {
        err = esp_hosted_cp_ota_activate();
    }
    if (err != ESP_OK) {
        set_status("radio update failed", err);
        return;
    }
    st_platform_set_setting("c6_radio", id);
    atomic_store(&s_radio_at, 100);
    set_status("radio updated: restarting", 0);
    esp_hosted_deinit();
    vTaskDelay(pdMS_TO_TICKS(2000));        /* the C6's own restart into its new radio, as ESP-Hosted's example waits */
    esp_restart();
}

/* Once the C6 answers: Wi-Fi, the update's tasks, and the firmware's check, which needs an update source to answer */
static void network_start(void) {
    st_api_start();                         /* the agent's interface: served once Wi-Fi has a network (wifi_port_esp.c) */
    esp_err_t err = wifi_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi did not start: %s", esp_err_to_name(err));
        return;
    }
    st_board_clock_sync();
    ota_update_start();
}

/* The C6 up, with this firmware's radio; false when it does not answer */
static bool c6_up(void) {
    set_status("starting", 0);
    esp_err_t err = bsp_feature_enable(BSP_FEATURE_WIFI, true);
    if (err != ESP_OK) {
        set_status("no power", err);
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(100));             /* the C6's own start, before its reset pin is driven */
    int r = esp_hosted_init();
    if (r != 0) {
        set_status("hosted init failed", r);
        return false;
    }
    r = esp_hosted_connect_to_slave();
    if (r != 0) {
        set_status("no answer", r);
        return false;
    }
    esp_hosted_coprocessor_fwver_t v = {0};
    bool versioned = esp_hosted_get_coprocessor_fwversion(&v) == 0;
    size_t len;
    char id[17];
    int tries;
    const uint8_t *image = radio_due(&len, id);
    if (image) {
        radio_put(image, len, id, &v);      /* restarts when it went on */
    } else if (!radio_wanted(id, &tries) && tries >= RADIO_TRIES) {
        set_status("radio not updated", tries);
    }
    s_up = true;
    char s[sizeof s_status];
    if (versioned) {
        snprintf(s, sizeof s, "up %u.%u.%u", (unsigned)v.major1, (unsigned)v.minor1, (unsigned)v.patch1);
    } else {
        snprintf(s, sizeof s, "up, version not read");
    }
    if (strncmp(s_status, "radio", 5) != 0) {       /* a radio's failure stays said */
        set_status(s, 0);
    }
    return true;
}

static void c6_task(void *arg) {
    (void)arg;
    const bool up = c6_up();
    atomic_store(&s_radio_at, -1);              /* on already, given up, or no C6 to put it on: the pages open */
    if (up) {
        network_start();
    }
    firmware_check_start();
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
