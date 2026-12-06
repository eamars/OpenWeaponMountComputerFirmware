#ifndef BALLISTICS_H_
#define BALLISTICS_H_

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "kestrel_link.h"
#include "resolver.h"

// The ballistic resolver's state on the unit (ADR-023): the rifle in use, kept in NVS and given to the resolver, and
// the last comparison of the unit's holds with the Kestrel's. No task and no LVGL; started at boot only in a build
// with the resolver.

// The weather, one set for the unit, entered by hand. Its layout is the stored format
typedef struct {
    int16_t temperature_c;
    int16_t pressure_hpa;           // station pressure
    int16_t humidity_pct;
    int16_t latitude_x10;           // tenths of a degree, > 0 north
} ballistics_weather_t;

// The one target of step 1c: its range and the wind. Its layout is the stored format
#define BALLISTICS_RANGE_MIN_M 25   // below it the range reads Off: no target
#define BALLISTICS_RANGE_MAX_M 1500
typedef struct {
    uint16_t range_m;
    uint16_t wind_x10;              // m/s, tenths
    uint16_t wind_clock;            // where the wind comes from, in half hours from 12:00: 0 head, 6 = 3:00 (right)
    uint16_t reserved;
} ballistics_target_t;

typedef struct {
    bool have_rifle;
    uint32_t rifle_id;              // counts rifles taken, so a reader redraws only on a change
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

ballistics_weather_t ballistics_get_weather(void);
/** @brief Use and store the weather; stored only when it changed */
esp_err_t ballistics_set_weather(const ballistics_weather_t * weather);

ballistics_target_t ballistics_get_target(void);
/** @brief Use and store the target; stored only when it changed */
esp_err_t ballistics_set_target(const ballistics_target_t * target);

/**
 * @brief The holds for the target with the rifle in use and the weather, at this inclination (> 0 uphill). No gust.
 * @return ESP_OK; ESP_ERR_INVALID_STATE with no rifle or no range; ESP_ERR_INVALID_ARG when out of reach
 */
esp_err_t ballistics_solve_target(float inclination_deg, resolver_holds_t * holds);

#endif  // BALLISTICS_H_
