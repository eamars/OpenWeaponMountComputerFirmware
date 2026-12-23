/*
 * The station's side of the update's engine (components/ota_update, ota_port.h): its own manifest, so it is never
 * offered the unit's firmware (ADR-035). Its screens read the update's state as they draw (Settings, Wi-Fi and
 * update), so the engine's news needs nothing here, nor to keep it awake (ui/st_busy.c).
 */
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "ota_port.h"

const char *ota_port_manifest_name(void) {
    return "station_manifest.json";
}

void ota_port_offer(bool show) {
    (void)show;
}

/* The flash is cleared for a new firmware in one go, 8 s without a pause for the core's idle task: the task watchdog,
 * which restarts the station when it hangs, then only says so */
static void watchdog_restarts(bool on) {
    const esp_task_wdt_config_t cfg = {.timeout_ms = CONFIG_ESP_TASK_WDT_TIMEOUT_S * 1000,
                                       .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
                                       .trigger_panic = on};
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_task_wdt_reconfigure(&cfg));
}

void ota_port_show(const char *step, int read, int size) {
    if (step) {
        watchdog_restarts(strcmp(step, "Preparing") != 0);
    }
    (void)read;
    (void)size;
}

void ota_port_result(bool ok, const char *reason, esp_err_t err) {
    watchdog_restarts(true);
    if (ok) {
        ESP_LOGI("update", "installed: restart to run it");
    } else {
        ESP_LOGW("update", "failed: %s %s", reason, esp_err_to_name(err));
    }
}

void ota_port_hold_awake(bool hold) {
    (void)hold;                                 /* with its screen dark its radio stays on */
}

void ota_port_checkpoint(const char *where) {
    ESP_LOGI("mem", "%s: internal %u, PSRAM %u free", where, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}
