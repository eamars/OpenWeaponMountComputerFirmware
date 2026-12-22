#ifndef RC_NET_H_
#define RC_NET_H_

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "rc_serial.h"

#ifdef __cplusplus
extern "C" {
#endif

// The remote control over Wi-Fi (ADR-013), the same on every device (ADR-036): the same command lines, replies and
// snap lines as the serial remote control, plus the device's log, on one TCP port while the device has an address
// and the switch is on. It needs the Wi-Fi service (components/wifi_service), which owns the connection and mDNS.
#define RC_NET_PORT 3333
#define RC_NET_MDNS_SERVICE "_owmc-rc"
#define RC_NET_MDNS_PROTO "_tcp"

#define RC_NET_TASK_PRIORITY 3

// What a device gives it: its commands (the serial reader's, which must take two callers at once), its task's stack
// (bytes, and where), and why this boot began, for the line its kept log gets after a restart
typedef struct {
    rc_execute_fn execute;
    uint32_t stack_size;
    uint32_t stack_caps;
    const char *(*last_reset)(void);
} rc_net_config_t;


/**
 * @brief Create the task and hook the log. Call once at start-up; nothing listens until rc_net_set_enabled(true).
 * `config` is kept by its address: it lives as long as the firmware runs.
 */
esp_err_t rc_net_init(const rc_net_config_t *config);

/**
 * @brief Listen while the device has an address (on), or close the port and the connection (off). Returns at once;
 * the task follows within a poll period. Safe from LVGL callbacks.
 */
void rc_net_set_enabled(bool enabled);

#ifdef __cplusplus
}
#endif

#endif  // RC_NET_H_
