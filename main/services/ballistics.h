#ifndef BALLISTICS_H_
#define BALLISTICS_H_

#include <stdbool.h>

#include "esp_err.h"
#include "kestrel_link.h"
#include "resolver.h"

// The ballistic resolver's state on the unit (ADR-023): the rifle in use, kept in NVS and given to the resolver, and
// the last comparison of the unit's holds with the Kestrel's. No task and no LVGL; started at boot only in a build
// with the resolver.

typedef struct {
    bool have_rifle;
    resolver_rifle_info_t rifle;
    // The last rifle read's comparison: the Kestrel's live solution, and the unit's holds for the same shot
    bool have_check;
    kl_live_t kestrel;
    esp_err_t check_result;         // ESP_OK when `unit` holds the unit's holds
    resolver_holds_t unit;
    uint32_t check_ms;              // the solve's time on the unit
} ballistics_status_t;

/** @brief Load the rifle in use and take the Kestrel's rifle reads from now on. Needs NVS and the Kestrel service */
esp_err_t ballistics_init(void);

/** @brief A copy of the state; any task */
ballistics_status_t ballistics_get_status(void);

#endif  // BALLISTICS_H_
