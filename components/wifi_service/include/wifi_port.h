#ifndef WIFI_PORT_H_
#define WIFI_PORT_H_

#include <stdbool.h>
#include "nvs.h"

// What the Wi-Fi service takes from the device it runs on (the unit, the planning station; ADR-035): each device
// defines these in its own main/. Everything else in the service is the same on every device.

/** @brief The set-up SoftAP's name before the device's number: "OWMC_" on the unit */
const char * wifi_port_setup_prefix(void);

/** @brief The DHCP and mDNS host name before the device's number: "owmc-" on the unit */
const char * wifi_port_host_prefix(void);

/** @brief A point to log the free memory at, where mDNS starts and stops */
void wifi_port_checkpoint(const char * where);

/** @brief Wi-Fi's radio is up, and the service is about to read the network it keeps: nothing on the unit */
void wifi_port_radio_up(void);

/**
 * @brief Wi-Fi's set-up from the phone takes the device's HTTP port, 80. False when it does not need it: a network is
 * known, or the set-up has ended. True just before it starts: a server of the device's own lets the port go before
 * this returns, or the set-up fails. On the Wi-Fi service's task; nothing on the unit, which has no server
 */
void wifi_port_setup_http(bool taken);

/**
 * @brief True: this device lets the user pick a network on its own screen and keeps several, in the place
 * wifi_port_networks_open() opens; the phone's set-up runs only when it is asked for (ADR-035, board 35.25). False, as
 * on the unit: the phone gives it one network, which the radio keeps
 */
bool wifi_port_keeps_networks(void);

/** @brief Where they are kept, passwords included, opened to read and write; the service closes it */
esp_err_t wifi_port_networks_open(nvs_handle_t * h);

#endif  // WIFI_PORT_H_
