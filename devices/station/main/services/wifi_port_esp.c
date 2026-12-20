/*
 * The station's side of the Wi-Fi service (components/wifi_service, wifi_port.h): its names on the network carry its
 * own number, as the unit's do (ADR-035): OWMC_STATION_<n> while it is set up, owmc-station-<n> on the network.
 */
#include "esp_heap_caps.h"
#include "esp_log.h"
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
