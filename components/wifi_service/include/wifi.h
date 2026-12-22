#ifndef WIFI_H_
#define WIFI_H_

#include <stdbool.h>
#include <stdint.h>
#include "esp_event.h"
#include "esp_err.h"

// The Wi-Fi service (ADR-005 step 3). It owns the Wi-Fi state, its settings and one task; every change goes
// through that task, which never calls LVGL. State changes are posted as WIFI_SERVICE_EVENT on the default event
// loop; the UI bridge (ui_bridge.c) shows them. It needs no UI, so it can start before or after the display.

#define WIFI_SERVICE_TASK_STACK 4096
#define WIFI_SERVICE_TASK_PRIORITY 3


typedef struct {
    char service_name[24];      // the set-up SoftAP's name: the device's prefix and number
    char pop[9];
} wireless_provision_state_t;


typedef enum {
    WIRELESS_STATE_NOT_PROVISIONED,
    WIRELESS_STATE_PROVISIONED,
    WIRELESS_STATE_PROVISIONING,
    WIRELESS_STATE_PROVISION_FAILED,
    WIRELESS_STATE_PROVISION_EXPIRE,

    WIRELESS_STATE_NOT_CONNECTED,
    WIRELESS_STATE_CONNECTING,
    WIRELESS_STATE_CONNECTED,
    WIRELESS_STATE_DISCONNECTED,
    WIRELESS_STATE_NOT_CONNECTED_EXPIRE,
} wireless_state_e;


// For other tasks to block waiting for Wi-Fi (`wifi_wait_for_*`)
typedef enum {
    WIRELESS_STATEFUL_IS_PROVISIONED = (1 << 0),
    WIRELESS_STATEFUL_IS_STA_CONNECTED = (1 << 1),
    WIRELESS_STATEFUL_IS_EXPIRED = (1 << 2),
} wireless_stateful_event_e;


typedef struct {
    uint32_t crc32;
    bool wifi_enable;
    uint32_t wifi_expiry_timeout_s;
} wifi_user_config_t;


// What the service shows to others; read it with wifi_get_status()
typedef struct {
    wireless_state_e state;
    bool enabled;       // the user's Wi-Fi setting
    bool expired;       // the Wi-Fi window ran out: the radio is off until Wi-Fi is switched on again
    bool provisioned;   // credentials are known (stored, or just received)
} wifi_status_t;


ESP_EVENT_DECLARE_BASE(WIFI_SERVICE_EVENT);
typedef enum {
    WIFI_SERVICE_EVENT_STATUS_CHANGED,      // no data: read wifi_get_status()
    WIFI_SERVICE_EVENT_PROVISION_RESET,     // data: esp_err_t, the result of wifi_request_reset_provisioning()
} wifi_service_event_e;


/**
 * @brief Load the Wi-Fi settings, bring up the stack and start the service task. Needs the default event loop and
 * NVS; does not need the UI.
 */
esp_err_t wifi_init();

/** @brief A copy of the current status; callable from any task. Before wifi_init() it reads "not provisioned". */
wifi_status_t wifi_get_status();

/** @brief Short name of a state, as the settings page and the log show it ("connected", ...). */
const char * wifi_state_name(wireless_state_e state);

/**
 * @brief The user's Wi-Fi setting (switch, remote control). The setting changes at once (so a save right after
 * keeps it); the radio follows in the service task. On after the window expired starts a new window. Returns at once.
 */
void wifi_request_enable(bool enable);

typedef enum {
    WIFI_SUSPEND_NONE,      // awake
    WIFI_SUSPEND_IDLE,      // screen off: the radio stops, except while waiting to be provisioned (the phone is
                            // talking to the unit's SoftAP)
    WIFI_SUSPEND_SLEEP,     // light sleep: the radio always stops
} wifi_suspend_e;

/**
 * @brief Tell the service the unit's power state. Returns once the service task has started or stopped the radio
 * for it, so the caller may sleep right after; times out after a few seconds. Call it without the LVGL lock.
 */
esp_err_t wifi_request_suspend(wifi_suspend_e mode);

/**
 * @brief Forget the stored credentials and start provisioning again, with a new proof of possession and a new
 * Wi-Fi window; no reboot needed. The result comes as WIFI_SERVICE_EVENT_PROVISION_RESET. Returns at once.
 */
void wifi_request_reset_provisioning();

/**
 * @brief Debug (remote control `wifi expire`): end the Wi-Fi window now, as the expiry timer would. The radio
 * stops and the stack stays; switching Wi-Fi on starts a new window.
 */
void wifi_expire_now();

/** @brief Debug (remote control `wifi drop`): disconnect, and handle that one disconnect as a lost connection. */
void wifi_drop_now();

/**
 * @brief Block waiting for system to be provisioned. The function will return immediately if already provisioned.
 */
esp_err_t wifi_wait_for_provision(uint32_t block_wait_ms);
bool wifi_is_provisioned();

/**
 * @brief Block waiting for system to be connected to wifi in STA mode. The function will return immediately if already connected
 */
esp_err_t wifi_wait_for_sta_connected(uint32_t block_wait_ms);
bool wifi_is_sta_connected();

/** @brief The unit's host name on the network, "owmc-" and its number (mDNS adds ".local"); set by wifi_init() */
const char * wifi_get_hostname();

/** @brief The unit's IP address as text, while it is connected; false (buf untouched) otherwise. Any task */
bool wifi_get_address(char * buf, size_t size);

/**
 * @brief Announce one service on mDNS while connected (the remote control over Wi-Fi), or withdraw it with port 0.
 * The Wi-Fi service owns mDNS and starts it afresh at each connection, so it adds the service again itself. Any task;
 * the strings must outlive the service (literals, the app's version)
 */
void wifi_announce_service(const char * service, const char * proto, uint16_t port, const char * version);

/**
 * @brief Block waiting for wifi to expire.
 */
esp_err_t wifi_wait_for_expire(uint32_t block_wait_ms);
bool wifi_is_expired();

// ---- Several networks, on a device that keeps them itself (wifi_port_keeps_networks) --------------------------------
// On any other device the requests do nothing and there is nothing to read.

#define WIFI_NETWORKS_MAX 24

typedef struct {
    char name[33];
    int8_t signal;          // dBm; 0 while it is not heard
    uint8_t security;       // wifi_auth_mode_t, while it is heard
    bool known;             // joined before, its password kept
    bool has_password;      // a known one: it has one
    bool by_itself;         // joined whenever it is heard
    bool joined;            // now, with an address
} wifi_network_t;

/** @brief The networks heard and the ones known: the one joined, then the strongest, then those not heard. Any task */
int wifi_get_networks(wifi_network_t * out, int max);

/** @brief Listen again, unless it did in the last seconds. While a list of them is in view. Returns at once */
void wifi_request_hear();

/**
 * @brief Join a network: with a password, or NULL for the one kept (an open network has none). hidden: it does not say
 * its name. Kept once it is joined; when it is not, the device goes back to one it knows. Returns at once
 */
void wifi_request_join(const char * name, const char * password, bool by_itself, bool hidden);

/** @brief How the last join asked for went, and the network it was for */
typedef enum {
    WIFI_JOIN_NONE,
    WIFI_JOIN_TRYING,
    WIFI_JOIN_JOINED,
    WIFI_JOIN_REFUSED,      // its password
    WIFI_JOIN_NOT_HEARD,
    WIFI_JOIN_FAILED,       // no answer, or no address given
} wifi_join_e;
wifi_join_e wifi_get_join(char name[33]);

void wifi_request_by_itself(const char * name, bool on);
void wifi_request_forget(const char * name);

/** @brief The phone's set-up on or off: its SoftAP and code (wifi_provision_state). It leaves the network meanwhile */
void wifi_request_phone(bool on);

esp_err_t save_wifi_user_config();
esp_err_t load_wifi_user_config();

// Shared state, defined in wifi.c
extern wifi_user_config_t wifi_user_config;
extern const wifi_user_config_t default_wifi_user_config;

#endif  // WIFI_H_
