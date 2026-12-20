// The unit's side of the Kestrel service (components/kestrel_service, kestrel_port.h): what the service did here
// before it was shared with the planning station (ADR-035), unchanged.

#include "kestrel_port.h"

#include "common.h"
#include "low_power_mode.h"
#include "mem_diag.h"
#include "ota_mode.h"
#include "pmic_axp2101.h"
#include "wifi.h"

int kestrel_port_battery_percent(void) {
    return pmic_get_status().battery_percentage;
}


void kestrel_port_activity(void) {
    update_low_power_mode_last_activity_event();
}


const char * kestrel_port_radio_blocked(void) {
    if (wifi_get_status().state == WIRELESS_STATE_PROVISIONING) {
        return "Not while Wi-Fi is being set up";
    }
    if (ota_mode_is_active()) {
        return "Not while updating";
    }
    return NULL;
}


void kestrel_port_number(char * buf, size_t size) {
    unit_number(buf, size);
}


esp_err_t kestrel_port_load(const char * ns, void * cfg, const void * def, size_t size) {
    return load_config(ns, cfg, def, size);
}


esp_err_t kestrel_port_save(const char * ns, void * cfg, size_t size) {
    return save_config(ns, cfg, size);
}


void kestrel_port_checkpoint(const char * where) {
    mem_diag_log_checkpoint(where);
}


// The controller is the ESP32-S3's own: NimBLE's port starts and stops it
esp_err_t kestrel_port_bt_up(void) {
    return ESP_OK;
}


void kestrel_port_bt_down(void) {
}
