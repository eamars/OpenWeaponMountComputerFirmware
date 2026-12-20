#ifndef KESTREL_PORT_H_
#define KESTREL_PORT_H_

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

// What the Kestrel service takes from the device it runs on (the unit, the planning station; ADR-035): each device
// defines these in its own main/. Everything else in the service is the same on every device.

/** @brief The battery, 0 to 100, for the Battery service a Kestrel app reads; -1 when not known */
int kestrel_port_battery_percent(void);

/** @brief The device is in use: a link is up or a phone is sending, so it does not go idle meanwhile */
void kestrel_port_activity(void);

/** @brief Why the radio may not be used now ("Not while updating"), or NULL when it may */
const char * kestrel_port_radio_blocked(void);

/** @brief A point to log the free memory at, where the Bluetooth stack starts and stops */
void kestrel_port_checkpoint(const char * where);

/**
 * @brief Before the Bluetooth host starts: the controller ready for it. ESP_OK on a device whose controller is its own
 * chip's; where the controller is another chip's, the link to it brought up
 */
esp_err_t kestrel_port_bt_up(void);

/** @brief After the Bluetooth host stopped: the controller let go, as kestrel_port_bt_up() took it */
void kestrel_port_bt_down(void);

#endif  // KESTREL_PORT_H_
