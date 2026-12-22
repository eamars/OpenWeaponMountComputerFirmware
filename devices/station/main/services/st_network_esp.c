/*
 * Wi-Fi and the update on the Tab5, for the station's pages (st_platform.h): the unit's Wi-Fi service and update
 * engine, shared (components/wifi_service, components/ota_update), read and asked here in the pages' words. Both run
 * once the C6 answers (st_c6_esp.c); before that, and without it, Wi-Fi says "no radio".
 */
#include <stdio.h>
#include <string.h>

#include "esp_system.h"
#include "esp_wifi_types.h"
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
    w.rests = s.enabled && s.expired;
    w.set_up = s.provisioned;
    const char *state = "not connected";
    if (!st_c6_up()) {
        state = "no radio";
    } else if (!w.on) {
        state = "off";
    } else if (s.state == WIRELESS_STATE_PROVISIONING) {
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
        wifi_network_t first;                           /* the one joined is the first */
        if (wifi_get_networks(&first, 1) == 1 && first.joined) {
            st_copy(w.name, sizeof w.name, first.name);
        }
    }
    snprintf(w.state, sizeof w.state, "%s", state);
    snprintf(w.host, sizeof w.host, "%s", wifi_get_hostname());
    return w;
}

void st_platform_wifi_on(bool on) {
    if (st_c6_up()) {
        wifi_request_enable(on);
        save_wifi_user_config();
    }
}

void st_platform_wifi_rest(bool rest) {
    const wifi_status_t s = wifi_get_status();
    if (st_c6_up() && s.enabled && s.expired != rest) {
        if (rest) {
            wifi_expire_now();
        } else {
            wifi_request_enable(true);          /* a new window, as the switch gives */
        }
    }
}

static const char *security_words(uint8_t mode) {
    switch (mode) {
    case WIFI_AUTH_OPEN: return "None";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK:
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2, WPA3";
    case WIFI_AUTH_OWE: return "No password";
    default: return "Enterprise";
    }
}

int st_platform_networks(st_network_t *out, int max) {
    static ST_LARGE wifi_network_t nets[ST_NETWORKS_MAX];        /* the LVGL task's only */
    int n = wifi_get_networks(nets, max < ST_NETWORKS_MAX ? max : ST_NETWORKS_MAX);
    for (int i = 0; i < n; i++) {
        const wifi_network_t *w = &nets[i];
        const bool heard = w->signal != 0;
        st_network_t *o = &out[i];
        memset(o, 0, sizeof *o);
        st_copy(o->name, sizeof o->name, w->name);
        o->strength = !heard ? 0 : w->signal >= -60 ? 3 : w->signal >= -72 ? 2 : 1;
        o->locked = heard ? w->security != WIFI_AUTH_OPEN && w->security != WIFI_AUTH_OWE : w->has_password;
        snprintf(o->security, sizeof o->security, "%s", heard ? security_words(w->security) : "");
        o->known = w->known;
        o->by_itself = w->by_itself;
        o->joined = w->joined;
    }
    return n;
}

void st_platform_networks_hear(void) {
    if (st_c6_up() && wifi_get_status().enabled) {
        wifi_request_hear();
    }
}

void st_platform_network_join(const char *name, const char *password, bool by_itself, bool hidden) {
    wifi_request_join(name, password, by_itself, hidden);
}

st_join_t st_platform_network_joining(char name[33]) {
    static const st_join_t HOW[] = {[WIFI_JOIN_NONE] = ST_JOIN_NONE, [WIFI_JOIN_TRYING] = ST_JOIN_WORKING,
                                    [WIFI_JOIN_JOINED] = ST_JOIN_DONE, [WIFI_JOIN_REFUSED] = ST_JOIN_PASSWORD,
                                    [WIFI_JOIN_NOT_HEARD] = ST_JOIN_NOT_HEARD, [WIFI_JOIN_FAILED] = ST_JOIN_FAILED};
    return HOW[wifi_get_join(name)];
}

void st_platform_network_by_itself(const char *name, bool on) {
    wifi_request_by_itself(name, on);
}

void st_platform_network_forget(const char *name) {
    wifi_request_forget(name);
}

void st_platform_wifi_phone(bool on) {
    wifi_request_phone(on);
}

st_update_t st_platform_update(void) {
    st_update_t u = {0};
    firmware_check_fell_back(u.fell_back, sizeof u.fell_back);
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
