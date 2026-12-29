#ifndef WIFI_KNOWN_H_
#define WIFI_KNOWN_H_

#include <stdbool.h>
#include <stdint.h>
#include "nvs.h"

// The networks a device keeps itself, passwords included, as they are stored (ADR-035, board 35.25). The Wi-Fi service
// writes them; the Tab5's loader reads the station's. Changing the layout forgets the networks of devices in use.

#define WIFI_KNOWN_SPACE "wifi"     // the NVS namespace they are in
#define WIFI_KNOWN_KEY "known"
#define WIFI_KNOWN_FORMAT 1
#define WIFI_KNOWN_MAX 16

typedef struct {
    char name[33];
    char password[65];
    bool by_itself;                 // joined whenever it is heard
    bool hidden;
} wifi_known_t;

// The last joined first
typedef struct {
    uint32_t format;
    uint32_t n;
    wifi_known_t at[WIFI_KNOWN_MAX];
} wifi_known_list_t;

/** @brief The list read from `h`. False when none was ever kept there or it can't be read: the list is then empty */
bool wifi_known_load(nvs_handle_t h, wifi_known_list_t * out);

/** @brief The list kept in `h`, as much of it as is used */
esp_err_t wifi_known_save(nvs_handle_t h, const wifi_known_list_t * list);

#endif  // WIFI_KNOWN_H_
