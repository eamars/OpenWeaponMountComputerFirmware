/*
 * The timer on the network (ADR-036): the shared Wi-Fi service, and the timer's side of it (wifi_port.h).
 */
#include "tm_network.h"

#include <stdio.h>

#include "esp_heap_caps.h"
#include "common.h"
#include "esp_log.h"
#include "rc_net.h"
#include "wifi.h"
#include "wifi_port.h"
#include "wifi_provision.h"

const char *wifi_port_setup_prefix(void) {
    return "OWMC_TIMER_";
}

const char *wifi_port_host_prefix(void) {
    return "owmc-timer-";
}

void wifi_port_checkpoint(const char *where) {
    ESP_LOGI("mem", "%s: internal %u, PSRAM %u free", where, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void wifi_port_radio_up(void) {
}

/* No server of its own on port 80 */
void wifi_port_setup_http(bool taken) {
    (void)taken;
}

/* One network, given by the phone and kept by the radio, as the unit's */
bool wifi_port_keeps_networks(void) {
    return false;
}

esp_err_t wifi_port_networks_open(nvs_handle_t *h) {
    (void)h;
    return ESP_ERR_NOT_SUPPORTED;
}

#define REMOTE_NS   "tm_rc"

typedef struct {
    bool wifi;
} remote_config_t;

static remote_config_t s_remote;

bool tm_network_remote(void) {
    return s_remote.wifi;
}

esp_err_t tm_network_set_remote(bool on) {
    s_remote.wifi = on;
    rc_net_set_enabled(on);
    return save_config(REMOTE_NS, &s_remote, sizeof s_remote);
}

esp_err_t tm_network_start(void) {
    static const remote_config_t OFF = {.wifi = false};
    load_config(REMOTE_NS, &s_remote, &OFF, sizeof s_remote);
    return wifi_init();
}

tm_network_t tm_network(void) {
    tm_network_t n = {.state = "off"};
    wifi_status_t s = wifi_get_status();
    snprintf(n.host, sizeof n.host, "%s", wifi_get_hostname());
    n.known = s.provisioned;
    n.on = s.enabled && !s.expired;
    n.ran_out = s.enabled && s.expired;
    if (!n.on) {
        return n;
    }
    switch (s.state) {
    case WIRELESS_STATE_NOT_PROVISIONED:
    case WIRELESS_STATE_PROVISIONING:
        n.state = "setting up";
        snprintf(n.setup_name, sizeof n.setup_name, "%s", wifi_provision_state.service_name);
        snprintf(n.pop, sizeof n.pop, "%s", wifi_provision_state.pop);
        snprintf(n.qr, sizeof n.qr, WIFI_PROVISION_QR_FORMAT, n.setup_name, n.pop);
        break;
    case WIRELESS_STATE_CONNECTING:
        n.state = "connecting";
        break;
    case WIRELESS_STATE_CONNECTED:
        n.state = "connected";
        if (!wifi_get_address(n.address, sizeof n.address)) {
            n.address[0] = '\0';
        }
        break;
    default:
        n.state = "not connected";
        break;
    }
    return n;
}

void tm_network_radio(bool on) {
    wifi_request_enable(on);
    esp_err_t err = save_wifi_user_config();
    if (err != ESP_OK) {
        ESP_LOGE("network", "Wi-Fi's setting not saved: %s", esp_err_to_name(err));
    }
}

void tm_network_forget(void) {
    wifi_request_reset_provisioning();
}
