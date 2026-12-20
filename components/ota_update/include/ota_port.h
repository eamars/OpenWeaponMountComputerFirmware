#ifndef OTA_PORT_H_
#define OTA_PORT_H_

#include <stdbool.h>

#include "esp_err.h"

// What the update's engine takes from the device it runs on (the unit, the planning station; ADR-035): each device
// defines these in its own main/. Everything else in the engine is the same on every device. Each is called from the
// update's own tasks, never the screen's.

/** @brief The device's manifest, by name, on the update sources: "manifest.json" on the unit */
const char * ota_port_manifest_name(void);

/** @brief A newer firmware is in ota_manifest: the device's offer made, and shown at once when `show` */
void ota_port_offer(bool show);

/** @brief While installing: the step's name (NULL: unchanged), and the amount read of the size when `read` >= 0 */
void ota_port_show(const char * step, int read, int size);

/** @brief The install's end: installed (restart to run it), or failed, why, and the running firmware stays */
void ota_port_result(bool ok, const char * reason, esp_err_t err);

/** @brief While the firmware's check runs (firmware_check.c): the device stays awake, its radio on */
void ota_port_hold_awake(bool hold);

/** @brief A point to log the free memory at, where the update's tasks start */
void ota_port_checkpoint(const char * where);

#endif  // OTA_PORT_H_
