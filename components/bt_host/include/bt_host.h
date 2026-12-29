#ifndef BT_HOST_H_
#define BT_HOST_H_

// The Bluetooth stack's one owner (ADR-035). The Kestrel service and the OWMC link are two users of one NimBLE host: it
// is up while either has it open, and each connection's events go to the user who made it. What there is one of is
// shared here: the table of services, advertising (one advertisement at a time, turn about), and seeking (one search or
// one connection attempt at a time).
//
// open and close are called from tasks on the Bluetooth core (CONFIG_BT_NIMBLE_PINNED_TO_CORE): NimBLE's port keeps out
// only tasks of its own core while it stops.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "host/ble_hs.h"

/** @brief Services in the table whenever the stack is shared. Called at start-up, before the first open; kept, not copied */
void bt_host_serve(const struct ble_gatt_svc_def * services);

/** @brief The device's name over Bluetooth while the stack is shared; kept, not copied */
void bt_host_set_name(const char * name);

/**
 * @brief Brings the stack up, or joins who has it. Returns once the host runs.
 * @param alone NULL to share it. Else the only services served, under alone_name: whoever shares it is asked to let go
 *              (bt_host_wanted_alone) and waited for, and none may join until it is closed
 * @return ESP_ERR_INVALID_STATE while another has it alone; ESP_ERR_TIMEOUT when a sharer did not let go or the host
 *         did not start
 */
esp_err_t bt_host_open(const struct ble_gatt_svc_def * alone, const char * alone_name);

/** @brief Lets the stack go; the last one stops it. The user's own connections are ended before */
void bt_host_close(void);

/** @brief True while someone waits for the stack alone: a sharer closes soon */
bool bt_host_wanted_alone(void);

typedef enum {
    BT_ADVERT_KESTREL,
    BT_ADVERT_LINK,
    BT_ADVERT_COUNT,
} bt_advert_who_t;

typedef struct {
    uint8_t own_addr_type;          // BLE_OWN_ADDR_RANDOM: `random` is set as the device's random address
    uint8_t random[6];
    uint8_t data[BLE_HS_ADV_MAX_SZ], data_len;
    uint8_t rsp[BLE_HS_ADV_MAX_SZ], rsp_len;        // 0: no scan response
    uint16_t interval_ms;           // 0: NimBLE's own
    ble_gap_event_fn * event;       // the connection it brings, and all that connection's events
} bt_advert_t;

/**
 * @brief Advertises until something connects by it, or NULL is given. While both users advertise, each has its turn
 * @return 0, or NimBLE's error
 */
int bt_host_advertise(bt_advert_who_t who, const bt_advert_t * advert);

/** @brief Before a search or a connection attempt, of which there is one at a time: waits for the turn; false: not now */
bool bt_host_seek(uint32_t wait_ms);
void bt_host_seek_end(void);

/**
 * @brief On while one user pairs with a device that asks a person to compare a number on both screens (ADR-040): the
 *        connection's BLE_GAP_EVENT_PASSKEY_ACTION brings it. Off, as it is from the start, pairing asks nothing. A bond
 *        kept is used the same either way
 */
void bt_host_compare_numbers(bool on);

#endif  // BT_HOST_H_
