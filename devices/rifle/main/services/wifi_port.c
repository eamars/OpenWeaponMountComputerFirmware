// The unit's side of the Wi-Fi service (components/wifi_service, wifi_port.h): its names as before the service was
// shared with the planning station (ADR-035), unchanged.

#include "wifi_port.h"

#include "mem_diag.h"

const char * wifi_port_setup_prefix(void) {
    return "OWMC_";
}


const char * wifi_port_host_prefix(void) {
    return "owmc-";
}


void wifi_port_checkpoint(const char * where) {
    mem_diag_log_checkpoint(where);
}


void wifi_port_radio_up(void) {
}


void wifi_port_setup_http(bool taken) {
    (void) taken;
}


bool wifi_port_keeps_networks(void) {
    return false;
}


esp_err_t wifi_port_networks_open(nvs_handle_t * h) {
    return ESP_ERR_NOT_SUPPORTED;
}
