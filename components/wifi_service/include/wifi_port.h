#ifndef WIFI_PORT_H_
#define WIFI_PORT_H_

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

#endif  // WIFI_PORT_H_
