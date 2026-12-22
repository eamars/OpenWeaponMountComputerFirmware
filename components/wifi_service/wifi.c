#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "freertos/timers.h"

#include "wifi.h"
#include "wifi_networks.h"
#include "wifi_provision.h"
#include "common.h"
#include "wifi_port.h"

#include "esp_attr.h"

#include "network_provisioning/manager.h"
#include "network_provisioning/scheme_softap.h"
#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_check.h"
#include "mdns.h"

#define TAG "WiFi"
#define NVS_NAMESPACE "WIFI"

// How long low power waits for the radio to stop or start (it waits so it can sleep right after)
#define WIFI_SUSPEND_TIMEOUT_MS 5000
#define WIFI_REQUEST_QUEUE_LENGTH 16


ESP_EVENT_DEFINE_BASE(WIFI_SERVICE_EVENT);

// Everything that changes Wi-Fi is a request to the service task, so one task owns the state
typedef enum {
    WIFI_REQ_BRING_UP,              // first request: start provisioning or the station
    WIFI_REQ_ENABLE,                // the user's setting changed (flag)
    WIFI_REQ_SUSPEND,               // idle or sleep (flag); the caller waits for wifi_suspend_done
    WIFI_REQ_RESET_PROVISIONING,
    WIFI_REQ_EXPIRE,                // the expiry timer fired (or `wifi expire`)
    WIFI_REQ_DROP,                  // debug: `wifi drop`
    WIFI_REQ_ANNOUNCE,              // the service announced on mDNS changed (wifi_announce_service)
    WIFI_REQ_NETWORKS,              // about the networks this device keeps (wifi_networks.c)
    WIFI_REQ_NETWORKS_TIMER,
    WIFI_REQ_SYS_EVENT,             // an ESP-IDF Wi-Fi, IP or provisioning event, forwarded
} wifi_req_type_e;

typedef struct {
    wifi_req_type_e type;
    bool flag;
    esp_event_base_t base;
    int32_t id;
    uint8_t reason;                 // WIFI_EVENT_STA_DISCONNECTED
    wifi_suspend_e suspend_mode;    // WIFI_REQ_SUSPEND
    const char *service;            // WIFI_REQ_ANNOUNCE: the service ("_owmc-rc"); port 0 withdraws it
    const char *proto;
    const char *version;
    uint16_t port;
    void *ask;                      // WIFI_REQ_NETWORKS
} wifi_req_t;


EventGroupHandle_t wireless_event_group = NULL;
static QueueHandle_t wifi_request_queue = NULL;
static SemaphoreHandle_t wifi_suspend_done = NULL;
static TimerHandle_t wifi_expiry_timeout_timer = NULL;
static TimerHandle_t wifi_networks_wait_timer = NULL;   // only on a device that keeps its networks
static TaskHandle_t wifi_service_task_handle = NULL;

// Written by the service task only; read by others through wifi_get_status()
static portMUX_TYPE wifi_status_lock = portMUX_INITIALIZER_UNLOCKED;
static wifi_status_t wifi_status = {
    .state = WIRELESS_STATE_NOT_PROVISIONED,
};

// Service task only
static wifi_suspend_e wifi_suspend_mode = WIFI_SUSPEND_NONE;
static bool wifi_radio_on = false;      // esp_wifi_start() done and not stopped since
static bool wifi_drop_simulated = false;
static bool wifi_prov_mgr_active = false;  // network_prov_mgr_init() done and not de-initialised since
static bool wifi_provisioning_started = false;  // SoftAP provisioning running: started, not yet ended
// mDNS is this task's: it is freed and started again here, so the one service announced on it (the remote control
// over Wi-Fi) is added and removed here too, never from another task while mDNS is being freed (ADR-025)
static bool wifi_mdns_running = false;
static wifi_req_t wifi_announced = { .port = 0 };   // the service wanted; port 0: none


EXT_RAM_BSS_ATTR wifi_user_config_t wifi_user_config;
const wifi_user_config_t default_wifi_user_config = {
    .wifi_enable = true,
    .wifi_expiry_timeout_s = 600,  // 10 minutes
};


static inline esp_err_t create_wireless_event_group() {
    // If not created, then create the event group. This function may be called before the `wifi_init()`.
    if (wireless_event_group == NULL) {
        wireless_event_group = xEventGroupCreate();
        if (wireless_event_group == NULL) {
            ESP_LOGE(TAG, "Failed to create wireless_event_group");
            return ESP_FAIL;
        }
    }
    return ESP_OK;
}


esp_err_t save_wifi_user_config() {
    return save_config(NVS_NAMESPACE, &wifi_user_config, sizeof(wifi_user_config));
}


esp_err_t load_wifi_user_config() {
    return load_config(NVS_NAMESPACE, &wifi_user_config, &default_wifi_user_config, sizeof(wifi_user_config));
}


const char * wifi_state_name(wireless_state_e state) {
    switch (state) {
        case WIRELESS_STATE_NOT_PROVISIONED:     return "not provisioned";
        case WIRELESS_STATE_PROVISIONED:         return "provisioned";
        case WIRELESS_STATE_PROVISIONING:        return "provisioning";
        case WIRELESS_STATE_PROVISION_FAILED:    return "provision failed";
        case WIRELESS_STATE_PROVISION_EXPIRE:    return "provision expired";
        case WIRELESS_STATE_NOT_CONNECTED:       return "not connected";
        case WIRELESS_STATE_CONNECTING:          return "connecting";
        case WIRELESS_STATE_CONNECTED:           return "connected";
        case WIRELESS_STATE_DISCONNECTED:        return "disconnected";
        case WIRELESS_STATE_NOT_CONNECTED_EXPIRE: return "connect expired";
        default:                                 return "unknown";
    }
}


wifi_status_t wifi_get_status() {
    portENTER_CRITICAL(&wifi_status_lock);
    wifi_status_t status = wifi_status;
    portEXIT_CRITICAL(&wifi_status_lock);
    return status;
}


// ---- Service task only ------------------------------------------------------------------------------------------

static void wifi_publish() {
    // The UI bridge reads wifi_get_status() when it handles this, so the newest status is always shown
    if (esp_event_post(WIFI_SERVICE_EVENT, WIFI_SERVICE_EVENT_STATUS_CHANGED, NULL, 0, pdMS_TO_TICKS(50)) != ESP_OK) {
        ESP_LOGW(TAG, "Status change not posted (event queue full)");
    }
}

void wifi_set_state(wireless_state_e state) {
    portENTER_CRITICAL(&wifi_status_lock);
    wifi_status.state = state;
    portEXIT_CRITICAL(&wifi_status_lock);

    ESP_LOGI(TAG, "Status: %s", wifi_state_name(state));
    wifi_publish();
}

static void wifi_set_flags(bool enabled, bool expired, bool provisioned) {
    portENTER_CRITICAL(&wifi_status_lock);
    wifi_status.enabled = enabled;
    wifi_status.expired = expired;
    wifi_status.provisioned = provisioned;
    portEXIT_CRITICAL(&wifi_status_lock);

    wifi_publish();
}


void wifi_set_provisioned(bool provisioned) {
    wifi_set_flags(wifi_status.enabled, wifi_status.expired, provisioned);
    if (provisioned) {
        xEventGroupSetBits(wireless_event_group, WIRELESS_STATEFUL_IS_PROVISIONED);
    }
    else {
        xEventGroupClearBits(wireless_event_group, WIRELESS_STATEFUL_IS_PROVISIONED);
    }
}


// The Wi-Fi window runs only while the station is not connected. Provisioning's last events (credentials accepted,
// provisioning ended) come after the IP address, and restarting the timer there let a connected unit expire 10
// minutes after provisioning
static void wifi_expiry_watchdog_restart() {
    if (wifi_is_sta_connected()) {
        return;
    }
    xTimerReset(wifi_expiry_timeout_timer, 0);
    ESP_LOGW(TAG, "Restart Wifi expiry timer");
}

static void wifi_expiry_watchdog_start() {
    if (xTimerIsTimerActive(wifi_expiry_timeout_timer) == pdFALSE) {
        xTimerReset(wifi_expiry_timeout_timer, 0);
        ESP_LOGW(TAG, "Start Wifi expiry timer as disconnected from WiFi hotspot");
    }
}

void wifi_window_runs() {
    wifi_expiry_watchdog_start();
}

static void wifi_expiry_watchdog_stop() {
    xTimerStop(wifi_expiry_timeout_timer, 0);
    ESP_LOGI(TAG, "Wifi expiry timer stopped");
}


// The device's prefix and its number ("owmc-" on the unit): the DHCP and mDNS host name, and the mDNS instance (ADR-013)
static char wifi_hostname[32];
static esp_netif_t * wifi_sta_netif = NULL;


const char * wifi_get_hostname() {
    return wifi_hostname;
}


bool wifi_get_address(char * buf, size_t size) {
    esp_netif_ip_info_t info;
    if (wifi_sta_netif == NULL || !wifi_is_sta_connected() || esp_netif_get_ip_info(wifi_sta_netif, &info) != ESP_OK ||
        info.ip.addr == 0) {
        return false;
    }
    snprintf(buf, size, IPSTR, IP2STR(&info.ip));
    return true;
}


// The wanted service on mDNS, while mDNS runs. Service task only
static void add_announced_service() {
    if (!wifi_mdns_running || wifi_announced.port == 0) {
        return;
    }
    mdns_txt_item_t txt[] = {{"version", wifi_announced.version}};
    esp_err_t ret = mdns_service_add(NULL, wifi_announced.service, wifi_announced.proto, wifi_announced.port, txt,
                                     wifi_announced.version != NULL ? 1 : 0);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "mDNS service %s not announced: %s", wifi_announced.service, esp_err_to_name(ret));
    }
}


static esp_err_t start_mdns_service() {
    wifi_port_checkpoint("mdns_restart begin");

    // Make sure the previous session is terminated
    wifi_mdns_running = false;
    mdns_free();
    wifi_port_checkpoint("mdns_free end");

    // Initialize mDNS
    esp_err_t ret = mdns_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "mDNS init failed: %s", esp_err_to_name(ret));
    }
    wifi_port_checkpoint("mdns_init end");
    if (ret != ESP_OK) {
        return ret;
    }

    // The unit's name, so a host finds it without knowing its address (the remote control over Wi-Fi announces its
    // service under it, ADR-013)
    ret = mdns_hostname_set(wifi_hostname);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "mDNS hostname: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(mdns_instance_name_set(wifi_hostname));  // one instance per unit
    ESP_LOGI(TAG, "mDNS name %s.local", wifi_hostname);
    wifi_mdns_running = true;
    add_announced_service();

    return ret;
}


// The radio runs when the user wants Wi-Fi, the window has not expired and the unit is awake, or idle while it
// waits to be provisioned (idle would cut the SoftAP the phone is talking to). One rule for the switch, idle/wake,
// sleep and the expiry, where each used to call esp_wifi_start/stop on its own terms
static void wifi_apply_radio() {
    bool awake_enough = wifi_suspend_mode == WIFI_SUSPEND_NONE ||
                        (wifi_suspend_mode == WIFI_SUSPEND_IDLE && !wifi_status.provisioned);
    bool want = wifi_user_config.wifi_enable && !wifi_status.expired && awake_enough;
    if (want == wifi_radio_on) {
        return;
    }

    esp_err_t ret = want ? esp_wifi_start() : esp_wifi_stop();
    ESP_LOGI(TAG, "%s the radio: %s", want ? "Starting" : "Stopping", esp_err_to_name(ret));
    if (ret == ESP_OK) {
        wifi_radio_on = want;
        if (!want) {
            // No network without the radio. mDNS kept its 100 ms timer running, which woke the chip out of light
            // sleep ten times a second while idle (ADR-009); it starts again with the next address
            wifi_mdns_running = false;
            mdns_free();
        }
    }
}


static void wifi_sys_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);


// The provisioning manager runs while the unit waits for credentials; a provisioning reset starts it again
static esp_err_t wifi_prov_mgr_start() {
    if (wifi_prov_mgr_active) {
        return ESP_OK;
    }

    network_prov_mgr_config_t config = {
        .network_prov_wifi_conn_cfg = {
            .wifi_conn_attempts = 5,
        },
        .scheme = network_prov_scheme_softap,
        .scheme_event_handler = NETWORK_PROV_EVENT_HANDLER_NONE,
    };
    esp_err_t ret = network_prov_mgr_init(config);
    if (ret == ESP_OK) {
        wifi_prov_mgr_active = true;
    }
    return ret;
}

static void wifi_prov_mgr_stop() {
    if (wifi_prov_mgr_active) {
        network_prov_mgr_deinit();
        wifi_prov_mgr_active = false;
        wifi_provisioning_started = false;
    }
}


// A device that keeps its networks: it joins one it knows, or waits for the user to pick one
static void wifi_bring_up_networks() {
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    const bool known = wifi_networks_load();
    wifi_set_flags(wifi_user_config.wifi_enable, false, known);
    wifi_set_provisioned(known);
    wifi_port_setup_http(false);
    wifi_set_state(!wifi_user_config.wifi_enable ? WIRELESS_STATE_DISCONNECTED :
                   known ? WIRELESS_STATE_NOT_CONNECTED : WIRELESS_STATE_NOT_PROVISIONED);
    wifi_apply_radio();
}


static void wifi_bring_up() {
    if (wifi_port_keeps_networks()) {
        wifi_bring_up_networks();
        return;
    }
    ESP_ERROR_CHECK(wifi_prov_mgr_start());

    bool is_provisioned = false;
    ESP_ERROR_CHECK(network_prov_mgr_is_wifi_provisioned(&is_provisioned));
    wifi_set_flags(wifi_user_config.wifi_enable, false, is_provisioned);

    if (!is_provisioned) {
        wifi_set_state(WIRELESS_STATE_NOT_PROVISIONED);
        wifi_port_setup_http(true);
        ESP_ERROR_CHECK(wifi_provision_init());  // starts the radio for SoftAP provisioning
        wifi_provisioning_started = true;
        wifi_radio_on = true;
    }
    else {
        ESP_LOGI(TAG, "Already provisioned, starting WiFi STA");
        wifi_set_state(WIRELESS_STATE_NOT_CONNECTED);
        xEventGroupSetBits(wireless_event_group, WIRELESS_STATEFUL_IS_PROVISIONED);

        // Already provisioned, we can start the WiFi directly
        wifi_prov_mgr_stop(); // Deinitialize the manager as we don't need it anymore
        wifi_port_setup_http(false);

        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_start());
        wifi_radio_on = true;
        wifi_set_state(WIRELESS_STATE_CONNECTING);
    }

    // Disable wifi if configured so
    if (!wifi_user_config.wifi_enable) {
        wifi_set_state(WIRELESS_STATE_DISCONNECTED);
        xEventGroupClearBits(wireless_event_group, WIRELESS_STATEFUL_IS_STA_CONNECTED);
        wifi_apply_radio();
    }
}


// The window ran out: the radio stops and the stack stays (owner, 2026-11-07: Wi-Fi's memory stays counted, so new
// features cannot lean on memory that only exists after the expiry). Events from the stopping radio are ignored
// while expired (see the service task), so the stop is not taken for a lost connection (ADR-005 B12)
static void wifi_expire() {
    if (wifi_status.expired) {
        return;
    }

    ESP_LOGW(TAG, "Wifi is not active in time. Stopping the radio until Wi-Fi is switched on again");

    if (wifi_networks_on()) {
        wifi_networks_expired();
    }
    wifi_status_t status = wifi_get_status();
    wifi_set_flags(status.enabled, true, status.provisioned);
    xEventGroupClearBits(wireless_event_group, WIRELESS_STATEFUL_IS_STA_CONNECTED);
    xEventGroupSetBits(wireless_event_group, WIRELESS_STATEFUL_IS_EXPIRED);
    wifi_expiry_watchdog_stop();
    wifi_apply_radio();

    // A provisioned unit only failed to connect in time; otherwise the provisioning window ran out
    wifi_set_state(status.provisioned ? WIRELESS_STATE_NOT_CONNECTED_EXPIRE : WIRELESS_STATE_PROVISION_EXPIRE);
}


// A new Wi-Fi window after the expiry: the user switched Wi-Fi on, or reset the provisioning
static void wifi_revive() {
    if (!wifi_status.expired) {
        return;
    }

    ESP_LOGI(TAG, "New Wi-Fi window after the expiry");

    wifi_status_t status = wifi_get_status();
    wifi_set_flags(status.enabled, false, status.provisioned);
    xEventGroupClearBits(wireless_event_group, WIRELESS_STATEFUL_IS_EXPIRED);
    wifi_expiry_watchdog_restart();
    wifi_set_state(status.provisioned ? WIRELESS_STATE_CONNECTING :
                   wifi_networks_on() ? WIRELESS_STATE_NOT_PROVISIONED : WIRELESS_STATE_PROVISIONING);
    wifi_apply_radio();
}


void wifi_new_window() {
    if (wifi_status.expired) {
        wifi_revive();
    }
    else {
        wifi_expiry_watchdog_restart();
    }
}


// The phone's set-up on a device that keeps its networks: only while it is asked for
esp_err_t wifi_phone_start() {
    esp_err_t ret = wifi_prov_mgr_start();
    if (ret == ESP_OK) {
        wifi_port_setup_http(true);
        ret = wifi_provision_init();
    }
    wifi_provisioning_started = ret == ESP_OK;
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "The phone's set-up did not start: %s", esp_err_to_name(ret));
    }
    return ret;
}

void wifi_phone_stop() {
    wifi_prov_mgr_stop();
    wifi_port_setup_http(false);
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_storage(WIFI_STORAGE_RAM));  // the manager leaves it on the flash
}


// Forget the credentials and start provisioning again, without a reboot: the radio stops, the credentials are
// erased, the provisioning manager (de-initialised once the unit was provisioned) starts again with a new proof of
// possession, and a new Wi-Fi window starts (also after an expiry)
static esp_err_t wifi_reprovision() {
    wifi_status_t status = wifi_get_status();

    // Already waiting for credentials: nothing to erase and provisioning runs; only a new window (also after an
    // expiry). Stopping the radio and starting provisioning again here left the radio off ("already started")
    if (!status.provisioned && wifi_provisioning_started) {
        ESP_LOGI(TAG, "Already waiting for credentials: new Wi-Fi window");
        wifi_set_flags(status.enabled, false, false);
        xEventGroupClearBits(wireless_event_group, WIRELESS_STATEFUL_IS_EXPIRED);
        wifi_expiry_watchdog_restart();
        wifi_set_state(WIRELESS_STATE_PROVISIONING);
        wifi_apply_radio();
        return ESP_OK;
    }

    if (wifi_radio_on) {
        esp_wifi_stop();
        wifi_radio_on = false;
    }

    esp_err_t ret = wifi_provision_reset();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to erase the credentials: %s", esp_err_to_name(ret));
        wifi_apply_radio();
        return ret;
    }
    ESP_LOGI(TAG, "Credentials erased, provisioning again");

    xEventGroupClearBits(wireless_event_group,
                         WIRELESS_STATEFUL_IS_PROVISIONED | WIRELESS_STATEFUL_IS_STA_CONNECTED | WIRELESS_STATEFUL_IS_EXPIRED);
    wifi_set_flags(status.enabled, false, false);
    wifi_set_state(WIRELESS_STATE_NOT_PROVISIONED);
    wifi_expiry_watchdog_restart();

    ret = wifi_prov_mgr_start();
    if (ret == ESP_OK) {
        wifi_port_setup_http(true);
        ret = wifi_provision_init();  // starts the radio for SoftAP provisioning
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start provisioning again: %s", esp_err_to_name(ret));
        wifi_apply_radio();
        return ret;
    }
    wifi_provisioning_started = true;
    wifi_radio_on = true;

    // Wi-Fi switched off: provisioning waits until it is switched on
    wifi_apply_radio();
    return ESP_OK;
}


static void wifi_handle_sys_event(const wifi_req_t *req) {
    if (req->base == WIFI_EVENT) {
        switch (req->id) {
            case WIFI_EVENT_STA_START: {
                if (wifi_networks_on()) {
                    wifi_networks_started();
                    break;
                }
                // Before credentials exist the provisioning manager drives the station (it connects once it
                // receives them); connecting here then only failed with ESP_ERR_WIFI_SSID
                if (!wifi_status.provisioned) {
                    break;
                }
                ESP_LOGI(TAG, "Starting STA connection");
                esp_err_t ret = esp_wifi_connect();
                if (ret != ESP_OK) {
                    ESP_LOGE(TAG, "Failed to connect to AP: %s", esp_err_to_name(ret));
                }
                break;
            }

            case WIFI_EVENT_STA_DISCONNECTED: {
                uint8_t reason = req->reason;
                if (wifi_drop_simulated) {
                    // Test hook (remote control `wifi drop`): handle this one as a lost connection
                    wifi_drop_simulated = false;
                    reason = WIFI_REASON_BEACON_TIMEOUT;
                }
                ESP_LOGI(TAG, "Disconnected, reason %d%s", req->reason,
                         reason != req->reason ? " (handled as a lost connection: wifi drop)" : "");

                wifi_set_state(WIRELESS_STATE_DISCONNECTED);
                xEventGroupClearBits(wireless_event_group, WIRELESS_STATEFUL_IS_STA_CONNECTED);
                if (wifi_networks_on()) {
                    wifi_networks_dropped(reason);
                    break;
                }

                // The reason tells the unit's own stops (idle, the switch, a reboot: all "station left") from a
                // lost connection or a failed connect attempt (ADR-005 B8)
                if (reason == WIFI_REASON_ASSOC_LEAVE) {
                    break;
                }

                // While provisioning, a failed attempt is the provisioning manager's to retry (it makes up to five)
                if (!wifi_status.provisioned) {
                    break;
                }

                // Connect again. The expiry timer ends the retries if the AP stays away (ADR-005 B8)
                ESP_LOGI(TAG, "Connection lost. Connecting to the AP again...");
                wifi_expiry_watchdog_start();
                esp_err_t ret = esp_wifi_connect();
                if (ret != ESP_OK) {
                    ESP_LOGE(TAG, "Failed to connect to AP: %s", esp_err_to_name(ret));
                }
                break;
            }

            case WIFI_EVENT_SCAN_DONE:
                if (wifi_networks_on()) {
                    wifi_networks_heard();
                }
                break;

            default:
                break;
        }
    }
    else if (req->base == IP_EVENT && req->id == IP_EVENT_STA_GOT_IP) {
        if (wifi_networks_on()) {
            wifi_networks_addressed();
        }
        wifi_set_state(WIRELESS_STATE_CONNECTED);

        // Stop the timer
        wifi_expiry_watchdog_stop();

        // Start mDNS service
        start_mdns_service();

        // Update event to unblock other tasks
        xEventGroupSetBits(wireless_event_group, WIRELESS_STATEFUL_IS_STA_CONNECTED);
    }
    else if (req->base == NETWORK_PROV_EVENT) {
        wifi_status_t status = wifi_get_status();

        switch (req->id) {
            case NETWORK_PROV_START:
                ESP_LOGI(TAG, "Provisioning started");
                wifi_set_state(WIRELESS_STATE_PROVISIONING);
                break;

            case NETWORK_PROV_WIFI_CRED_RECV:
                wifi_expiry_watchdog_restart();
                if (wifi_networks_on()) {
                    wifi_networks_phone_gives();
                }
                break;

            case NETWORK_PROV_WIFI_CRED_FAIL:
                if (wifi_networks_on()) {
                    // The set-up stays open for another try from the phone; what was known stays known
                    wifi_networks_phone_refused(req->flag);
                    network_prov_mgr_reset_wifi_sm_state_on_failure();
                    wifi_set_state(WIRELESS_STATE_PROVISIONING);
                    wifi_expiry_watchdog_restart();
                    break;
                }
                wifi_set_state(WIRELESS_STATE_PROVISION_FAILED);
                xEventGroupClearBits(wireless_event_group, WIRELESS_STATEFUL_IS_PROVISIONED);
                wifi_expiry_watchdog_restart();
                break;

            case NETWORK_PROV_WIFI_CRED_SUCCESS:
                ESP_LOGI(TAG, "Provisioning successful");
                wifi_expiry_watchdog_restart();
                wifi_set_flags(status.enabled, status.expired, true);
                if (wifi_networks_on()) {
                    wifi_networks_phone_joined();
                }
                break;

            case NETWORK_PROV_END:
                ESP_LOGI(TAG, "Provisioning ended");
                wifi_provisioning_started = false;
                wifi_port_setup_http(false);
                // Provisioned is a flag (set at the credentials' success); the state is the link's, and the station
                // is usually connected by now
                if (!wifi_is_sta_connected()) {
                    wifi_set_state(WIRELESS_STATE_PROVISIONED);
                }
                wifi_expiry_watchdog_restart();
                if (wifi_networks_on()) {
                    wifi_networks_phone_ended();
                    break;
                }
                xEventGroupSetBits(wireless_event_group, WIRELESS_STATEFUL_IS_PROVISIONED);
                break;

            default:
                break;
        }
    }
}


static void wifi_service_task(void *p) {
    wifi_req_t req;

    while (1) {
        if (xQueueReceive(wifi_request_queue, &req, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        switch (req.type) {
            case WIFI_REQ_BRING_UP:
                wifi_bring_up();
                break;

            case WIFI_REQ_ENABLE: {
                // wifi_user_config.wifi_enable is already set by wifi_request_enable()
                ESP_LOGI(TAG, "Wi-Fi setting: %s", req.flag ? "on" : "off");
                wifi_status_t status = wifi_get_status();
                wifi_set_flags(req.flag, status.expired, status.provisioned);
                if (req.flag && status.expired) {
                    wifi_revive();
                }
                else {
                    wifi_apply_radio();
                }
                break;
            }

            case WIFI_REQ_SUSPEND:
                ESP_LOGI(TAG, "Power state %d at state: %s", req.suspend_mode, wifi_state_name(wifi_status.state));
                wifi_suspend_mode = req.suspend_mode;
                wifi_apply_radio();
                xSemaphoreGive(wifi_suspend_done);
                break;

            case WIFI_REQ_RESET_PROVISIONING: {
                esp_err_t ret = wifi_reprovision();
                esp_event_post(WIFI_SERVICE_EVENT, WIFI_SERVICE_EVENT_PROVISION_RESET, &ret, sizeof(ret), pdMS_TO_TICKS(50));
                break;
            }

            case WIFI_REQ_EXPIRE:
                wifi_expire();
                break;

            case WIFI_REQ_DROP:
                if (!wifi_status.expired) {
                    wifi_drop_simulated = true;
                    esp_wifi_disconnect();
                }
                break;

            case WIFI_REQ_ANNOUNCE:
                if (wifi_mdns_running && wifi_announced.port != 0) {
                    mdns_service_remove(wifi_announced.service, wifi_announced.proto);
                }
                wifi_announced = req;
                add_announced_service();
                break;

            case WIFI_REQ_NETWORKS:
                wifi_networks_asked(req.ask);
                break;

            case WIFI_REQ_NETWORKS_TIMER:
                if (wifi_networks_on() && wifi_radio_on && !wifi_status.expired) {
                    wifi_networks_timer();
                }
                break;

            case WIFI_REQ_SYS_EVENT:
                // While expired the radio is off on purpose: its stopping events change nothing (ADR-005 B12)
                if (!wifi_status.expired) {
                    wifi_handle_sys_event(&req);
                }
                break;
        }
    }
}


// ---- Any task ---------------------------------------------------------------------------------------------------

static bool wifi_send_request(const wifi_req_t *req, TickType_t wait) {
    if (wifi_request_queue == NULL) {
        ESP_LOGW(TAG, "Request %d before wifi_init(), ignored", req->type);
        return false;
    }
    if (xQueueSend(wifi_request_queue, req, wait) != pdTRUE) {
        ESP_LOGE(TAG, "Request queue full, request %d dropped", req->type);
        return false;
    }
    return true;
}


bool wifi_send_ask(void *ask) {
    wifi_req_t req = { .type = WIFI_REQ_NETWORKS, .ask = ask };
    return wifi_send_request(&req, 0);
}


static void wifi_networks_wait_cb(TimerHandle_t timer) {
    wifi_req_t req = { .type = WIFI_REQ_NETWORKS_TIMER };
    wifi_send_request(&req, 0);
}

void wifi_networks_wait(uint32_t ms) {
    if (wifi_networks_wait_timer == NULL) {
        wifi_networks_wait_timer = xTimerCreate("wifi_networks", pdMS_TO_TICKS(1000), pdFALSE, NULL, wifi_networks_wait_cb);
    }
    if (ms > 0) {
        xTimerChangePeriod(wifi_networks_wait_timer, pdMS_TO_TICKS(ms), portMAX_DELAY);     // and starts it
    }
    else {
        xTimerStop(wifi_networks_wait_timer, portMAX_DELAY);
    }
}


// System event task: log what needs the event data, forward the rest to the service task
static void wifi_sys_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    wifi_req_t req = {
        .type = WIFI_REQ_SYS_EVENT,
        .base = event_base,
        .id = event_id,
    };

    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                break;
            case WIFI_EVENT_SCAN_DONE:
                if (!wifi_networks_on()) {
                    return;
                }
                break;
            case WIFI_EVENT_STA_DISCONNECTED:
                req.reason = ((wifi_event_sta_disconnected_t *) event_data)->reason;
                break;
            case WIFI_EVENT_AP_STACONNECTED:
                ESP_LOGI(TAG, "SoftAP transport: Connected");
                return;
            case WIFI_EVENT_AP_STADISCONNECTED:
                ESP_LOGI(TAG, "SoftAP transport: Disconnected");
                return;
            default:
                return;
        }
    }
    else if (event_base == IP_EVENT) {
        if (event_id != IP_EVENT_STA_GOT_IP) {
            return;
        }
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Connected with IP Address:" IPSTR, IP2STR(&event->ip_info.ip));
    }
    else if (event_base == NETWORK_PROV_EVENT) {
        switch (event_id) {
            case NETWORK_PROV_WIFI_CRED_RECV: {
                wifi_sta_config_t *wifi_sta_cfg = (wifi_sta_config_t *) event_data;
                // SSID only: the console is readable by anyone with a cable (ADR-005 B11)
                ESP_LOGI(TAG, "Received WiFi credentials for SSID %s", (const char *) wifi_sta_cfg->ssid);
                break;
            }
            case NETWORK_PROV_WIFI_CRED_FAIL: {
                network_prov_wifi_sta_fail_reason_t *reason = (network_prov_wifi_sta_fail_reason_t *) event_data;
                ESP_LOGE(TAG, "Provisioning failed! Reason: %s. Please reset to factory and retry provisioning",
                         (*reason == NETWORK_PROV_WIFI_STA_AUTH_ERROR) ?
                         "Wi-Fi station authentication failed" : "Wi-Fi access-point not found");
                req.flag = *reason == NETWORK_PROV_WIFI_STA_AUTH_ERROR;
                break;
            }
            case NETWORK_PROV_START:
            case NETWORK_PROV_WIFI_CRED_SUCCESS:
            case NETWORK_PROV_END:
                break;
            default:
                return;
        }
    }
    else if (event_base == PROTOCOMM_SECURITY_SESSION_EVENT) {
        switch (event_id) {
            case PROTOCOMM_SECURITY_SESSION_SETUP_OK:
                ESP_LOGI(TAG, "Secured session established!");
                break;
            case PROTOCOMM_SECURITY_SESSION_INVALID_SECURITY_PARAMS:
                ESP_LOGE(TAG, "Received invalid security parameters for establishing secure session!");
                break;
            case PROTOCOMM_SECURITY_SESSION_CREDENTIALS_MISMATCH:
                ESP_LOGE(TAG, "Received incorrect username and/or PoP for establishing secure session!");
                break;
            default:
                break;
        }
        return;
    }
    else {
        return;
    }

    wifi_send_request(&req, pdMS_TO_TICKS(100));
}


static void wifi_expiry_timeout_cb(TimerHandle_t timer) {
    // Timer service task: hand the expiry to the service task
    wifi_req_t req = { .type = WIFI_REQ_EXPIRE };
    wifi_send_request(&req, 0);
}


esp_err_t wifi_init() {
    ESP_ERROR_CHECK(create_wireless_event_group());

    // The service owns its settings (the settings page used to load them, which tied Wi-Fi to the UI)
    ESP_ERROR_CHECK(load_wifi_user_config());

    // Every name carries the unit's number (read from eFuse: esp_wifi_get_mac() needs esp_wifi_init(), which runs
    // further down, ADR-005 B9): OWMC_<n> while it is set up, owmc-<n> on the network, as HUD-<n> for the Kestrel
    char number[UNIT_NUMBER_SIZE];
    unit_number(number, sizeof(number));
    snprintf(wifi_provision_state.service_name, sizeof(wifi_provision_state.service_name), "%s%s",
             wifi_port_setup_prefix(), number);
    snprintf(wifi_hostname, sizeof(wifi_hostname), "%s%s", wifi_port_host_prefix(), number);
    ESP_LOGI(TAG, "Set-up name %s, host name %s", wifi_provision_state.service_name, wifi_hostname);

    wifi_request_queue = xQueueCreate(WIFI_REQUEST_QUEUE_LENGTH, sizeof(wifi_req_t));
    wifi_suspend_done = xSemaphoreCreateBinary();
    if (wifi_request_queue == NULL || wifi_suspend_done == NULL) {
        ESP_LOGE(TAG, "Failed to create the Wi-Fi request queue");
        return ESP_ERR_NO_MEM;
    }

    // Initialize WiFi stack
    ESP_ERROR_CHECK(esp_netif_init());
    // Register Wifi events
    ESP_ERROR_CHECK(esp_event_handler_register(NETWORK_PROV_EVENT, ESP_EVENT_ANY_ID, &wifi_sys_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(PROTOCOMM_SECURITY_SESSION_EVENT, ESP_EVENT_ANY_ID, &wifi_sys_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_sys_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_sys_event_handler, NULL));

    // Initialize Wifi including netif with default configuration
    wifi_sta_netif = esp_netif_create_default_wifi_sta();
    ESP_ERROR_CHECK(esp_netif_set_hostname(wifi_sta_netif, wifi_hostname));     // what the router lists

    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    // A radio that does not answer (the station's C6) is said, not a restart: the device starts without Wi-Fi
    ESP_RETURN_ON_ERROR(esp_wifi_init(&cfg), TAG, "Wi-Fi's radio did not start");
    wifi_port_radio_up();


    // Setup a watchdog timer to check provisioning status after the configured time
    wifi_expiry_timeout_timer = xTimerCreate(
        "expiry_timer",
        pdMS_TO_TICKS(wifi_user_config.wifi_expiry_timeout_s * 1000),
        pdFALSE,
        NULL,
        wifi_expiry_timeout_cb);
    if (wifi_expiry_timeout_timer == NULL) {
        ESP_LOGE(TAG, "Failed to create wifi_expiry_timeout_timer");
        ESP_ERROR_CHECK(ESP_FAIL);
    }

    ESP_LOGI(TAG, "Expiry timer: %" PRIu32 "s", wifi_user_config.wifi_expiry_timeout_s);

    // Start the timer
    xTimerStart(wifi_expiry_timeout_timer, 0);

    // Internal RAM stack: the task calls esp_wifi_* and the provisioning reset, which write NVS (flash)
    BaseType_t rtos_return = xTaskCreate(
        wifi_service_task,
        "wifi_service",
        WIFI_SERVICE_TASK_STACK,
        NULL,
        WIFI_SERVICE_TASK_PRIORITY,
        &wifi_service_task_handle
    );
    if (rtos_return != pdPASS) {
        ESP_LOGE(TAG, "Failed to create wifi_service task");
        ESP_ERROR_CHECK(ESP_FAIL);
    }

    // The first request: provisioning or the station starts in the service task, like every later change
    wifi_req_t req = { .type = WIFI_REQ_BRING_UP };
    wifi_send_request(&req, portMAX_DELAY);

    return ESP_OK;
}


void wifi_request_enable(bool enable) {
    // The setting at once (so a save right after keeps it); the radio follows in the service task
    wifi_user_config.wifi_enable = enable;

    wifi_req_t req = { .type = WIFI_REQ_ENABLE, .flag = enable };
    wifi_send_request(&req, 0);
}


esp_err_t wifi_request_suspend(wifi_suspend_e mode) {
    if (wifi_request_queue == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    // One caller (the low power task), so one completion semaphore; drop a late completion of a timed-out call
    xSemaphoreTake(wifi_suspend_done, 0);

    wifi_req_t req = { .type = WIFI_REQ_SUSPEND, .suspend_mode = mode };
    if (!wifi_send_request(&req, pdMS_TO_TICKS(WIFI_SUSPEND_TIMEOUT_MS))) {
        return ESP_ERR_TIMEOUT;
    }
    if (xSemaphoreTake(wifi_suspend_done, pdMS_TO_TICKS(WIFI_SUSPEND_TIMEOUT_MS)) != pdTRUE) {
        ESP_LOGW(TAG, "Power state %d not applied within %d ms", mode, WIFI_SUSPEND_TIMEOUT_MS);
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}


void wifi_request_reset_provisioning() {
    wifi_req_t req = { .type = WIFI_REQ_RESET_PROVISIONING };
    wifi_send_request(&req, 0);
}


void wifi_announce_service(const char *service, const char *proto, uint16_t port, const char *version) {
    wifi_req_t req = { .type = WIFI_REQ_ANNOUNCE, .service = service, .proto = proto, .version = version, .port = port };
    wifi_send_request(&req, 0);
}


void wifi_drop_now() {
    ESP_LOGW(TAG, "Wifi drop forced");
    wifi_req_t req = { .type = WIFI_REQ_DROP };
    wifi_send_request(&req, 0);
}


void wifi_expire_now() {
    ESP_LOGW(TAG, "Wifi expiry forced");
    wifi_req_t req = { .type = WIFI_REQ_EXPIRE };
    wifi_send_request(&req, 0);
}


esp_err_t wifi_wait_for_provision(uint32_t block_wait_ms) {
    create_wireless_event_group();

    // Wait for provision event
    EventBits_t asserted_bits = xEventGroupWaitBits(
        wireless_event_group,
        WIRELESS_STATEFUL_IS_PROVISIONED,
        pdFALSE,        // don't clear on assert -> Calling the same function when provisioned will return immediately
        pdTRUE,         // wait for all bits to assert
        pdMS_TO_TICKS(block_wait_ms)
    );

    if (asserted_bits & WIRELESS_STATEFUL_IS_PROVISIONED) {
        return ESP_OK;
    }

    return ESP_ERR_TIMEOUT;
}


bool wifi_is_provisioned() {
    create_wireless_event_group();
    EventBits_t asserted_bits = xEventGroupGetBits(wireless_event_group);

    return asserted_bits & WIRELESS_STATEFUL_IS_PROVISIONED;
}


esp_err_t wifi_wait_for_sta_connected(uint32_t block_wait_ms) {
    create_wireless_event_group();

    // Wait for connect event
    EventBits_t asserted_bits = xEventGroupWaitBits(
        wireless_event_group,
        WIRELESS_STATEFUL_IS_STA_CONNECTED,
        pdFALSE,        // don't clear on assert
        pdTRUE,         // wait for all bits to assert
        pdMS_TO_TICKS(block_wait_ms)
    );

    if (asserted_bits & WIRELESS_STATEFUL_IS_STA_CONNECTED) {
        return ESP_OK;
    }

    return ESP_ERR_TIMEOUT;
}

bool wifi_is_sta_connected() {
    create_wireless_event_group();
    EventBits_t asserted_bits = xEventGroupGetBits(wireless_event_group);

    return asserted_bits & WIRELESS_STATEFUL_IS_STA_CONNECTED;
}


esp_err_t wifi_wait_for_expire(uint32_t block_wait_ms) {
    create_wireless_event_group();

    // Wait for expire event
    EventBits_t asserted_bits = xEventGroupWaitBits(
        wireless_event_group,
        WIRELESS_STATEFUL_IS_EXPIRED,
        pdFALSE,        // don't clear on assert
        pdTRUE,         // wait for all bits to assert
        pdMS_TO_TICKS(block_wait_ms)
    );

    if (asserted_bits & WIRELESS_STATEFUL_IS_EXPIRED) {
        return ESP_OK;
    }

    return ESP_ERR_TIMEOUT;
}


bool wifi_is_expired() {
    create_wireless_event_group();
    EventBits_t asserted_bits = xEventGroupGetBits(wireless_event_group);

    return asserted_bits & WIRELESS_STATEFUL_IS_EXPIRED;
}
