#ifndef RESOLVER_H_
#define RESOLVER_H_

// The ballistic resolver's interface (ADR-023): holds for one target from a rifle, the weather and the shot. This
// repository holds only this interface and a stand-in that has no resolver (resolver_none.c); a build includes the
// computing part only where it is present (OWMC_RESOLVER_DIR, see the project's CMakeLists.txt).
//
// Units are metric whatever the unit shows; angles in are degrees, holds out are mil. Holds are signed as the Kestrel
// sends them (kestrel_link.h), so a Pull and the resolver feed the dope card the same way: negative elevation = up,
// negative windage = right.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RESOLVER_RECORD_SIZE 438    // a rifle as the Kestrel sends it: GetGun's three parts joined, headers removed
#define RESOLVER_NAME_SIZE 24

// A rifle's numbers as received, for the set-up tile
typedef struct {
    char name[RESOLVER_NAME_SIZE];
    float muzzle_velocity_ms;
    float zero_range_m;
    float sight_height_mm;
    float twist_mm;                 // barrel length a turn: > 0 right-hand
    char drag_model[8];             // "G1", "G7" or "Custom"
    float bc;                       // G1 or G7; 0 with a custom curve
    float bullet_mass_g;
    float bullet_diameter_mm;
} resolver_rifle_info_t;

typedef struct {
    float temperature_c;
    float station_pressure_hpa;     // the air where the shooter stands, not sea level
    float humidity_pct;
    float latitude_deg;             // > 0 north
} resolver_weather_t;

typedef struct {
    float range_m;
    float inclination_deg;          // > 0 uphill
    float direction_of_fire_deg;    // from north, clockwise; the unit has no compass, so 0 unless it is known
    float wind1_ms;                 // the wind
    float wind2_ms;                 // the gust; 0 for none
    float wind_from_deg;            // where the wind comes from, clockwise from the line of fire: 0 head, 90 right
} resolver_shot_t;

typedef struct {
    float elevation_mil;
    float wind1_mil;                // at wind1_ms
    float wind2_mil;                // at wind2_ms
} resolver_holds_t;

/** @brief True in a build with the resolver; the stand-in says false and does nothing else */
bool resolver_present(void);

/**
 * @brief Take a rifle as the Kestrel sends it, for every solve from now on, and give its numbers.
 * @return ESP_OK; ESP_ERR_INVALID_CRC or ESP_ERR_INVALID_RESPONSE for a record that does not decode;
 * ESP_ERR_NOT_SUPPORTED without the resolver
 */
esp_err_t resolver_set_rifle(const uint8_t * record, size_t len, resolver_rifle_info_t * info);

/**
 * @brief Holds for one shot with the rifle last set. Any task; the call is computing only, about a tenth of a second
 * at the longest range.
 * @return ESP_OK; ESP_ERR_INVALID_STATE with no rifle set; ESP_ERR_INVALID_ARG for a shot out of reach;
 * ESP_ERR_NOT_SUPPORTED without the resolver
 */
esp_err_t resolver_solve(const resolver_weather_t * weather, const resolver_shot_t * shot, resolver_holds_t * holds);

#ifdef __cplusplus
}
#endif

#endif  // RESOLVER_H_
