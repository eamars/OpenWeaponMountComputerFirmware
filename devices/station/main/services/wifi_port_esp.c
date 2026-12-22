/*
 * The station's side of the Wi-Fi service (components/wifi_service, wifi_port.h): its names on the network carry its
 * own number, as the unit's do (ADR-035): OWMC_STATION_<n> while it is set up, owmc-station-<n> on the network.
 */
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "st_api.h"
#include "st_boot.h"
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

bool wifi_port_keeps_networks(void) {
    return true;
}

/* With the loader's settings, outside the station's own: those go to the card when another application is loaded, and a
 * password must not */
esp_err_t wifi_port_networks_open(nvs_handle_t *h) {
    static esp_partition_t p = {.type = ESP_PARTITION_TYPE_DATA, .subtype = ESP_PARTITION_SUBTYPE_DATA_NVS,
                                .address = ST_LOADER_SETTINGS, .size = ST_LOADER_SETTINGS_SIZE, .erase_size = 0x1000,
                                .label = "kept"};
    static bool up;
    if (!up) {
        p.flash_chip = esp_flash_default_chip;
        esp_err_t err = nvs_flash_init_partition_ptr(&p);
        if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
            err = nvs_flash_erase_partition_ptr(&p) == ESP_OK ? nvs_flash_init_partition_ptr(&p) : err;
        }
        if (err != ESP_OK) {
            return err;
        }
        up = true;
    }
    return nvs_open_from_partition(p.label, "wifi", NVS_READWRITE, h);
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
