/*
 * The station's side of the update's engine (components/ota_update, ota_port.h): its own manifest, so it is never
 * offered the unit's firmware (ADR-035). Its screens read the update's state as they draw (Settings, Wi-Fi and
 * update), so the engine's news needs nothing here; the station never idles, so nothing holds it awake.
 */
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "ota_port.h"

const char *ota_port_manifest_name(void) {
    return "station_manifest.json";
}

void ota_port_offer(bool show) {
    (void)show;
}

void ota_port_show(const char *step, int read, int size) {
    (void)step;
    (void)read;
    (void)size;
}

void ota_port_result(bool ok, const char *reason, esp_err_t err) {
    if (ok) {
        ESP_LOGI("update", "installed: restart to run it");
    } else {
        ESP_LOGW("update", "failed: %s %s", reason, esp_err_to_name(err));
    }
}

void ota_port_hold_awake(bool hold) {
    (void)hold;
}

void ota_port_checkpoint(const char *where) {
    ESP_LOGI("mem", "%s: internal %u, PSRAM %u free", where, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}
