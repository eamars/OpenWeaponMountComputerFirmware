/*
 * The station's radio on the Tab5's ESP32-C6 (ADR-035): ESP-Hosted's co-processor carries the station's Wi-Fi and
 * its Bluetooth controller to the P4 over SDIO. ESP-Hosted runs by itself once started; this only readies the
 * settings' storage it keeps Wi-Fi's in.
 */
#include "esp_log.h"
#include "nvs_flash.h"

void app_main(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_LOGI("radio", "the station's radio: Wi-Fi and Bluetooth's controller over ESP-Hosted");
}
