/*
 * The station's side of the Wi-Fi service (components/wifi_service, wifi_port.h): its names on the network carry its
 * own number, as the unit's do (ADR-035): OWMC_STATION_<n> while it is set up, owmc-station-<n> on the network.
 */
#include "esp_heap_caps.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "st_api.h"
#include "st_platform.h"
#include "wifi_port.h"

const char *wifi_port_setup_prefix(void) {
    return "OWMC_STATION_";
}

const char *wifi_port_host_prefix(void) {
    return "owmc-station-";
}

void wifi_port_checkpoint(const char *where) {
    ESP_LOGI("mem", "%s: internal %u, PSRAM %u free", where, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

/* The agent's interface has the port but while the phone sets Wi-Fi up */
void wifi_port_setup_http(bool taken) {
    if (taken) {
        st_api_stop();
    } else {
        st_api_serve();
    }
}

/* The C6 keeps Wi-Fi's network in its own flash: on a C6 new to this station it is someone else's (a Tab5's C6 comes
 * holding M5Stack's factory network), so the station forgets it once, before the service reads it */
void wifi_port_radio_up(void) {
    char ours[4];
    if (st_platform_setting("c6_wifi", ours, sizeof ours)) {
        return;
    }
    esp_err_t err = esp_wifi_restore();
    if (err == ESP_OK) {
        st_platform_set_setting("c6_wifi", "1");
        ESP_LOGI("c6", "the C6's Wi-Fi settings from before this station: forgotten");
    } else {
        ESP_LOGE("c6", "the C6's Wi-Fi settings from before this station not forgotten: %s", esp_err_to_name(err));
    }
}
