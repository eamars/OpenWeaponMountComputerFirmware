/*
 * Wi-Fi and the update on the Tab5, for the station's pages (st_platform.h): the unit's Wi-Fi service and update
 * engine, shared (components/wifi_service, components/ota_update), read and asked here in the pages' words. Both run
 * once the C6 answers (st_c6_esp.c); before that, and without it, Wi-Fi says "no radio".
 */
#include <stdio.h>
#include <string.h>

#include "esp_system.h"
#include "firmware_check.h"
#include "ota_update.h"
#include "st_boot.h"
#include "st_c6.h"
#include "st_platform.h"
#include "wifi.h"
#include "wifi_provision.h"

st_wifi_t st_platform_wifi(void) {
    st_wifi_t w = {0};
    wifi_status_t s = wifi_get_status();
    w.on = s.enabled && !s.expired;
    w.set_up = s.provisioned;
    const char *state = "not connected";
    if (!st_c6_up()) {
        state = "no radio";
    } else if (!w.on) {
        state = "off";
    } else if (s.state == WIRELESS_STATE_PROVISIONING || s.state == WIRELESS_STATE_NOT_PROVISIONED) {
        state = "setting up";
        snprintf(w.setup_name, sizeof w.setup_name, "%s", wifi_provision_state.service_name);
        snprintf(w.pop, sizeof w.pop, "%s", wifi_provision_state.pop);
    } else if (s.state == WIRELESS_STATE_CONNECTING) {
        state = "connecting";
    } else if (s.state == WIRELESS_STATE_CONNECTED) {
        state = "connected";
        if (!wifi_get_address(w.address, sizeof w.address)) {
            w.address[0] = 0;
        }
    }
    snprintf(w.state, sizeof w.state, "%s", state);
    snprintf(w.host, sizeof w.host, "%s", wifi_get_hostname());
    return w;
}

void st_platform_wifi_on(bool on) {
    if (st_c6_up()) {
        wifi_request_enable(on);
    }
}

void st_platform_wifi_forget(void) {
    if (st_c6_up()) {
        wifi_request_reset_provisioning();
    }
}

st_update_t st_platform_update(void) {
    st_update_t u = {0};
    ota_status_t s;
    ota_mode_get_status(&s, u.version, sizeof u.version);
    snprintf(u.state, sizeof u.state, "%s", s.state == OTA_STATUS_NO_ANSWER ? "no answer" : ota_status_state_name(s.state));
    snprintf(u.step, sizeof u.step, "%s", s.step ? s.step : "");
    u.read = s.read;
    u.size = s.size;
    if (s.state == OTA_STATUS_FAILED) {
        snprintf(u.error, sizeof u.error, "%s", esp_err_to_name(s.err));
    }
    u.critical = s.state >= OTA_STATUS_OFFERED && ota_manifest.importance > OTA_IMPORTANCE_NORMAL;
    return u;
}

void st_platform_update_check(void) {
    ota_mode_check_now();
}

void st_platform_update_install(void) {
    ota_status_t s;
    char version[32];
    ota_mode_get_status(&s, version, sizeof version);
    if (s.state == OTA_STATUS_OFFERED) {
        ota_update_install();
    }
}

void st_platform_restart(void) {
    firmware_check_restart_asked();
    esp_restart();
}

void st_platform_open_apps(void) {
    st_boot_ask_loader();
    st_platform_restart();
}
