#include "firmware_check.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "low_power_mode.h"
#include "ota_mode.h"
#include "wifi.h"

#define TAG "FirmwareCheck"

#define CHECK_RUN_S 60          // it has started: a minute without a restart
#define CHECK_DEADLINE_S 180    // with Wi-Fi set up, an update source answers within this, or it falls back
#define CHECK_RETRY_S 30        // a check no source answered is asked again
#define CHECK_TASK_STACK 3072   // internal RAM: it writes the flash's slot table
#define CHECK_TASK_PRIORITY 2

#define KEEP_WAIT_MS 2000        // a caller that asked for the firmware to be kept waits this long for it

// The slot table is written by the check's own task: ESP-IDF maps the flash to read it, which needs the caller's
// stack in internal RAM, and the tasks that ask (LVGL, the remote control) have theirs in PSRAM. They ask and wait.
// Under this lock the firmware is kept, and a caller finds the task still there to ask
static SemaphoreHandle_t keep_lock = NULL;
static StaticSemaphore_t keep_lock_storage;
static TaskHandle_t check_task_handle = NULL;
static _Atomic(const char *) keep_asked_why = "asked";
static atomic_bool pending = false;
static esp_ota_img_states_t boot_state = ESP_OTA_IMG_UNDEFINED;
static firmware_fallback_e fallback = FIRMWARE_FALLBACK_UNKNOWN;
static char failed_version[32] = "";     // written by firmware_check_init, before any task that reads it starts


static int64_t started_us = 0;     // when the start went on past the boot screen's waiting (ADR-034)

// Seconds since the check started, not since boot: a unit that waited to charge first is timed from its start
static int64_t uptime_s(void) {
    return (esp_timer_get_time() - started_us) / 1000000;
}


// The unit is meant to be on a network: only then must an update source answer
static bool needs_network(void) {
    return wifi_user_config.wifi_enable && wifi_is_provisioned();
}


// An update source answered this start: nothing newer, an offer, or what followed it
static bool source_answered(void) {
    ota_status_t s;
    char version[32];
    ota_mode_get_status(&s, version, sizeof(version));
    return s.state >= OTA_STATUS_NONE && s.state != OTA_STATUS_NO_ANSWER;
}


// On the check's task (or the main task, when the check's could not start): its stack is in internal RAM
static void keep(const char * why) {
    xSemaphoreTake(keep_lock, portMAX_DELAY);
    if (atomic_load(&pending)) {
        ESP_LOGI(TAG, "Firmware %s kept: %s", esp_app_get_description()->version, why);
        esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Could not mark it kept: %s", esp_err_to_name(err));
        }
        atomic_store(&pending, false);
        prevent_idle_for_firmware_check(false);
    }
    xSemaphoreGive(keep_lock);
}


static void check_task(void * arg) {
    int64_t last_ask_s = 0;
    while (firmware_check_pending()) {
        const int64_t now_s = uptime_s();
        const bool network = needs_network();
        const bool answered = network && source_answered();
        if (now_s >= CHECK_RUN_S && (!network || answered)) {
            keep(network ? "it ran a minute and an update source answered" : "it ran a minute (Wi-Fi not in use)");
            break;
        }
        if (network && now_s >= CHECK_DEADLINE_S) {
            if (!esp_ota_check_rollback_is_possible()) {
                keep("no update source answered, but there is no firmware to go back to");
                break;
            }
            ESP_LOGE(TAG, "No update source answered in %d s: back to the firmware before", CHECK_DEADLINE_S);
            esp_ota_mark_app_invalid_rollback_and_reboot();     // returns only if it could not
            keep("going back failed");
            break;
        }
        // A check that no source answered is asked again, so a moment without the internet does not undo it
        if (network && wifi_is_sta_connected() && !answered && now_s - last_ask_s >= CHECK_RETRY_S) {
            ota_mode_check_again();
            last_ask_s = now_s;
        }
        // A second, or until another task asks for the firmware to be kept (ask_keep)
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000)) > 0) {
            keep(atomic_load(&keep_asked_why));
            break;
        }
    }
    vTaskDelete(NULL);
}


// From any task: has the check's task keep the firmware, and returns once it is kept. Nothing when it is kept already
static void ask_keep(const char * why) {
    xSemaphoreTake(keep_lock, portMAX_DELAY);
    const bool asked = atomic_load(&pending) && check_task_handle != NULL;
    if (asked) {
        // The task is still there: it leaves only after it kept the firmware under this lock
        atomic_store(&keep_asked_why, why);
        xTaskNotifyGive(check_task_handle);
    }
    xSemaphoreGive(keep_lock);
    const int64_t until_us = esp_timer_get_time() + KEEP_WAIT_MS * 1000LL;
    while (asked && firmware_check_pending() && esp_timer_get_time() < until_us) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (firmware_check_pending()) {
        ESP_LOGE(TAG, "The firmware was not kept: %s", why);
    }
}


void firmware_check_init(void) {
    keep_lock = xSemaphoreCreateMutexStatic(&keep_lock_storage);
    const esp_partition_t * running = esp_ota_get_running_partition();
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    if (running == NULL || esp_ota_get_state_partition(running, &state) != ESP_OK) {
        state = ESP_OTA_IMG_UNDEFINED;
    }
    boot_state = state;
    // A bootloader with the fallback turns a new firmware pending at its first start; an older one leaves it new
    fallback = state == ESP_OTA_IMG_PENDING_VERIFY || state == ESP_OTA_IMG_VALID ? FIRMWARE_FALLBACK_YES
             : state == ESP_OTA_IMG_NEW ? FIRMWARE_FALLBACK_NO : FIRMWARE_FALLBACK_UNKNOWN;

    // The slot a firmware failed in keeps that firmware until the next update writes over it
    const esp_partition_t * invalid = esp_ota_get_last_invalid_partition();
    esp_app_desc_t desc;
    if (invalid != NULL && esp_ota_get_partition_description(invalid, &desc) == ESP_OK) {
        snprintf(failed_version, sizeof(failed_version), "%s", desc.version);
        fallback = FIRMWARE_FALLBACK_YES;
    }
    atomic_store(&pending, state == ESP_OTA_IMG_PENDING_VERIFY);
}


void firmware_check_start(void) {
    if (failed_version[0] != '\0') {
        ESP_LOGW(TAG, "Firmware %s did not start: back on %s", failed_version, esp_app_get_description()->version);
    }
    ESP_LOGI(TAG, "Running %s, state %d, fallback %s", esp_app_get_description()->version, (int) boot_state,
             firmware_fallback_name(fallback));

    if (!firmware_check_pending()) {
        return;
    }
    started_us = esp_timer_get_time();
    prevent_idle_for_firmware_check(true);      // idle stops the radio, and the check needs it
    xSemaphoreTake(keep_lock, portMAX_DELAY);
    const BaseType_t created = xTaskCreate(check_task, "fw_check", CHECK_TASK_STACK, NULL, CHECK_TASK_PRIORITY,
                                           &check_task_handle);
    xSemaphoreGive(keep_lock);
    if (created != pdPASS) {
        check_task_handle = NULL;
        keep("its check could not start");     // without its check it cannot prove itself, so it is not undone either
    }
}


void firmware_check_keep_now(void) {
    ask_keep("an update is being installed over it");
}


void firmware_check_restart_asked(void) {
    if (!firmware_check_pending()) {
        return;
    }
    if (!needs_network() || source_answered()) {
        ask_keep(needs_network() ? "a restart was asked for, and an update source has answered"
                                 : "a restart was asked for (Wi-Fi not in use)");
    }
    else {
        ESP_LOGW(TAG, "A restart was asked for before an update source answered: back to the firmware before");
    }
}


bool firmware_check_pending(void) {
    return atomic_load(&pending);
}


firmware_fallback_e firmware_check_fallback(void) {
    return fallback;
}


const char * firmware_fallback_name(firmware_fallback_e value) {
    static const char * const names[] = {"-", "no", "yes"};
    return value <= FIRMWARE_FALLBACK_YES ? names[value] : "?";
}


bool firmware_check_fell_back(char * version, size_t size) {
    if (failed_version[0] == '\0') {
        return false;
    }
    snprintf(version, size, "%s", failed_version);
    return true;
}


bool firmware_check_is_failed_version(const char * version) {
    return failed_version[0] != '\0' && strcmp(version, failed_version) == 0;
}
