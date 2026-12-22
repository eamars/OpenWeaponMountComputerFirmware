#ifndef BT_HOST_PORT_H_
#define BT_HOST_PORT_H_

#include "esp_err.h"

// What the Bluetooth host takes from the device it runs on (ADR-035): each device defines these in its own main/

/**
 * @brief Before the Bluetooth host starts: the controller ready for it. ESP_OK on a device whose controller is its own
 * chip's; where the controller is another chip's, the link to it brought up
 */
esp_err_t bt_host_port_up(void);

/** @brief After the Bluetooth host stopped: the controller let go, as bt_host_port_up() took it */
void bt_host_port_down(void);

#endif  // BT_HOST_PORT_H_
