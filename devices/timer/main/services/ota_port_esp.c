/*
 * The timer's side of the update's engine (components/ota_update, ota_port.h): its own manifest, so it is never offered
 * another device's firmware (ADR-035). Its Version page reads the update's state as it is drawn, so the engine's news
 * needs nothing here.
 */
#include "ota_port.h"

#include "esp_log.h"
#include "wifi_port.h"

const char *ota_port_manifest_name(void) {
    return "timer_manifest.json";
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

/* Its screen may go dark, its radio and its processor do not */
void ota_port_hold_awake(bool hold) {
    (void)hold;
}

void ota_port_checkpoint(const char *where) {
    wifi_port_checkpoint(where);
}
