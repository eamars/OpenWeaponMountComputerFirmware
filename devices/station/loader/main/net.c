#include "net.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "bsp/esp-bsp.h"
#include "common.h"
#include "esp_event.h"
#include "esp_hosted.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "loader.h"
#include "mdns.h"
#include "nvs.h"
#include "web.h"
#include "wifi_known.h"

#define TAG "net"
#define NAME "owmc-loader-"
#define SERVICE "_owmc-loader"          /* rc_run.py find */
#define RADIO_MAJOR 3                   /* ESP-Hosted's version on the C6, which must be this side's */
#define JOIN_MS 20000                   /* let in and given an address by then, or the next one is tried */
#define LEAVE_MS 2000
#define AGAIN_MS 5000                   /* none let it in: from the first again after this */

#define IN BIT0                         /* on the network, with an address */
#define OUT BIT1

static EventGroupHandle_t s_bits;
static atomic_int s_state = NET_STARTING;
static wifi_known_t s_try[WIFI_KNOWN_MAX + 1];      /* in the order they are tried */
static int s_n;
static atomic_int s_at;                 /* the one joined, or being joined */
static esp_netif_t *s_netif;
static char s_name[sizeof NAME + UNIT_NUMBER_SIZE];

net_state_t net_state(void) {
    return atomic_load(&s_state);
}

const char *net_name(void) {
    if (!s_name[0]) {
        char number[UNIT_NUMBER_SIZE];
        unit_number(number, sizeof number);
        snprintf(s_name, sizeof s_name, NAME "%s", number);
    }
    return s_name;
}

const char *net_number(void) {
    return net_name() + sizeof NAME - 1;
}

void net_address(char out[16]) {
    esp_netif_ip_info_t ip;
    out[0] = 0;
    if (net_state() == NET_ON && esp_netif_get_ip_info(s_netif, &ip) == ESP_OK) {
        snprintf(out, 16, IPSTR, IP2STR(&ip.ip));
    }
}

void net_words(char *out, size_t size) {
    switch (net_state()) {
        case NET_STARTING:
            snprintf(out, size, "Wi-Fi: starting");
            break;
        case NET_JOINING:
            snprintf(out, size, "Wi-Fi: joining %s", s_try[atomic_load(&s_at)].name);
            break;
        case NET_ON:
            snprintf(out, size, "Wi-Fi: %s.local", net_name());
            break;
        case NET_NONE_KNOWN:
            snprintf(out, size, "No Wi-Fi: no network known yet");
            break;
        case NET_NO_RADIO:
            snprintf(out, size, "No Wi-Fi: the radio does not answer");
            break;
        case NET_OTHER_RADIO:
            snprintf(out, size, "No Wi-Fi: start Planning station once");
            break;
    }
}

/* The page's line follows */
static void state_is(net_state_t state) {
    atomic_store(&s_state, state);
    char words[96];
    net_words(words, sizeof words);
    ESP_LOGI(TAG, "%s", words);
    if (bsp_display_lock(1000)) {
        loader_ui_net(words, state == NET_STARTING || state == NET_JOINING);
        bsp_display_unlock();
    }
}

static void event_cb(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "out, reason %d", ((wifi_event_sta_disconnected_t *)data)->reason);
        xEventGroupClearBits(s_bits, IN);
        xEventGroupSetBits(s_bits, OUT);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(s_bits, IN);
    }
}

/* As the station starts it (st_c6_esp.c) */
static bool radio_up(void) {
    if (bsp_feature_enable(BSP_FEATURE_WIFI, true) != ESP_OK) {
        state_is(NET_NO_RADIO);
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(100));             /* the C6's own start, before its reset pin is driven */
    if (esp_hosted_init() != 0 || esp_hosted_connect_to_slave() != 0) {
        state_is(NET_NO_RADIO);
        return false;
    }
    esp_hosted_coprocessor_fwver_t v = {0};
    if (esp_hosted_get_coprocessor_fwversion(&v) != 0 || v.major1 != RADIO_MAJOR) {
        ESP_LOGW(TAG, "the C6 runs ESP-Hosted %u.%u.%u", (unsigned)v.major1, (unsigned)v.minor1, (unsigned)v.patch1);
        state_is(NET_OTHER_RADIO);
        return false;
    }
    return true;
}

static esp_err_t wifi_up(void) {
    const wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t err = esp_netif_init();
    err = err ? err : esp_event_loop_create_default();
    if (err != ESP_OK) {
        return err;
    }
    s_netif = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(s_netif, net_name());
    err = esp_wifi_init(&cfg);
    err = err ? err : esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, event_cb, NULL);
    err = err ? err : esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, event_cb, NULL);
    return err ? err : esp_wifi_set_mode(WIFI_MODE_STA);
}

/* The networks to try. First the one on the radio's chip, where an application that keeps no list of its own (XiaomanHID)
 * has it; then the station's, the last joined first, from the loader's own settings, where the station keeps them */
static void networks_read(void) {
    wifi_config_t c;
    if (esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK && c.sta.ssid[0]) {
        wifi_known_t *k = &s_try[s_n++];
        memcpy(k->name, c.sta.ssid, sizeof c.sta.ssid);             /* not ended when they are full */
        memcpy(k->password, c.sta.password, sizeof c.sta.password);
    }
    static wifi_known_list_t list;
    nvs_handle_t h;
    if (nvs_open(WIFI_KNOWN_SPACE, NVS_READONLY, &h) == ESP_OK) {
        wifi_known_load(h, &list);
        nvs_close(h);
    }
    for (uint32_t i = 0; i < list.n; i++) {
        const wifi_known_t *k = &list.at[i];
        if (k->by_itself && !(s_n && strcmp(k->name, s_try[0].name) == 0 && strcmp(k->password, s_try[0].password) == 0)) {
            s_try[s_n++] = *k;
        }
    }
    memset(&list, 0, sizeof list);
    memset(&c, 0, sizeof c);
}

static void config_of(const wifi_known_t *k, wifi_config_t *c) {
    memset(c, 0, sizeof *c);
    memcpy(c->sta.ssid, k->name, strnlen(k->name, sizeof c->sta.ssid));
    memcpy(c->sta.password, k->password, strnlen(k->password, sizeof c->sta.password));
    c->sta.pmf_cfg.capable = true;
    c->sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
}

static bool join(const wifi_known_t *k) {
    wifi_config_t c;
    config_of(k, &c);
    state_is(NET_JOINING);
    xEventGroupClearBits(s_bits, IN | OUT);
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &c);
    err = err ? err : esp_wifi_connect();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "not joining %s: %s", k->name, esp_err_to_name(err));
        return false;
    }
    if (xEventGroupWaitBits(s_bits, IN | OUT, pdFALSE, pdFALSE, pdMS_TO_TICKS(JOIN_MS)) & IN) {
        return true;
    }
    if (!(xEventGroupGetBits(s_bits) & OUT) && esp_wifi_disconnect() == ESP_OK) {   /* let in, and given no address */
        xEventGroupWaitBits(s_bits, OUT, pdFALSE, pdFALSE, pdMS_TO_TICKS(LEAVE_MS));
    }
    return false;
}

static void named(void) {
    static bool done;
    if (done || mdns_init() != ESP_OK) {
        return;
    }
    done = true;
    mdns_hostname_set(net_name());
    mdns_instance_name_set(net_name());
    mdns_service_add(NULL, "_http", "_tcp", WEB_PORT, NULL, 0);
    mdns_service_add(NULL, SERVICE, "_tcp", WEB_PORT, NULL, 0);
}

static void net_task(void *arg) {
    (void)arg;
    if (!radio_up()) {
        vTaskDelete(NULL);
    }
    esp_err_t err = wifi_up();
    if (err == ESP_OK) {
        networks_read();
        esp_wifi_set_storage(WIFI_STORAGE_RAM);     /* one only tried does not take the place of the one kept there */
        err = esp_wifi_start();
        esp_wifi_set_ps(WIFI_PS_NONE);              /* a file at the network's speed, not at its beacons' */
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi did not start: %s", esp_err_to_name(err));
        state_is(NET_NO_RADIO);
    } else if (!s_n) {
        state_is(NET_NONE_KNOWN);
    }
    for (int i = 0; err == ESP_OK && s_n;) {
        atomic_store(&s_at, i);
        if (join(&s_try[i])) {
            named();
            web_start();
            state_is(NET_ON);
            ESP_LOGI(TAG, "on %s, %lld ms after the start, stack left %u", s_try[i].name, esp_timer_get_time() / 1000,
                     (unsigned)uxTaskGetStackHighWaterMark(NULL));
            xEventGroupWaitBits(s_bits, OUT, pdFALSE, pdFALSE, portMAX_DELAY);
            continue;                               /* lost: the same one first */
        }
        i = (i + 1) % s_n;
        if (i == 0) {
            vTaskDelay(pdMS_TO_TICKS(AGAIN_MS));
        }
    }
    vTaskDelete(NULL);
}

void net_start(void) {
    s_bits = xEventGroupCreate();
    if (!s_bits || xTaskCreate(net_task, "net", 8192, NULL, 3, NULL) != pdPASS) {
        state_is(NET_NO_RADIO);
    }
}

void net_leave(void) {
    if (net_state() != NET_ON) {
        return;
    }
    wifi_config_t c;
    config_of(&s_try[atomic_load(&s_at)], &c);
    esp_err_t err = esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    err = err ? err : esp_wifi_set_config(WIFI_IF_STA, &c);
    ESP_LOGI(TAG, "the network left on the radio: %s", esp_err_to_name(err));
    memset(&c, 0, sizeof c);
}
