#ifndef BALLISTICS_H_
#define BALLISTICS_H_

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "kestrel_link.h"
#include "kestrel_service.h"
#include "resolver.h"

// The ballistic resolver's state on the unit (ADR-023): the rifle in use, kept in NVS and given to the resolver, the
// weather, the stage, and the last comparison of the unit's holds with the Kestrel's. No task and no LVGL; started at
// boot only in a build with the resolver.

// The weather, one set for the unit, as the Kestrel's Environment page (ADR-023 board 5). Its layout is the stored
// format
typedef enum {
    BALLISTICS_WEATHER_HAND = 0,    // typed; a read of the Kestrel changes nothing (the Kestrel's Lock)
    BALLISTICS_WEATHER_KESTREL = 1, // the Kestrel's, whenever the unit reads it (its Live)
} ballistics_weather_source_t;

typedef enum {
    BALLISTICS_PRESSURE_STATION = 0,    // station pressure, as a Kestrel or a phone's barometer gives it
    BALLISTICS_PRESSURE_ALTITUDE = 1,   // the altitude and the sea-level pressure of a weather report
} ballistics_pressure_given_t;

typedef struct {
    uint8_t source;                 // ballistics_weather_source_t
    uint8_t pressure_given;         // ballistics_pressure_given_t; Hand only (the Kestrel gives station pressure)
    int16_t temperature_x10;        // degrees C, tenths
    int16_t station_x10;            // station pressure, hPa, tenths
    int16_t humidity_pct;
    int16_t latitude_x10;           // tenths of a degree, > 0 north
    int16_t altitude_m;             // with BALLISTICS_PRESSURE_ALTITUDE
    int16_t sea_level_x10;          // hPa, tenths, with BALLISTICS_PRESSURE_ALTITUDE
    int16_t reserved;
} ballistics_weather_t;

/** @brief The station pressure the holds are worked out with: as given, or from the altitude and sea level, hPa */
float ballistics_station_pressure_hpa(const ballistics_weather_t * weather);
/** @brief The density altitude of this weather, m: information, as the Kestrel shows it */
float ballistics_density_altitude_m(const ballistics_weather_t * weather);
/** @brief Seconds since the Kestrel's weather last arrived; -1 when none has since the unit started */
int32_t ballistics_kestrel_weather_age_s(void);

// The stage (ADR-023 step 3): one wind for the stage and up to 15 targets, as many as the dope card uses. The targets'
// directions and the wind's are bearings in one frame (ADR-025): its 0 is the first target aimed, until a compass gives
// north. Its layout is the stored format. The card shows the first `count` targets (the Card size); the others are
// kept for when it grows, and the card works on the shown ones alone (ADR-027): every `count` below is that size
#define BALLISTICS_RANGE_MIN_M 25   // below it the range reads Off: the target is not on the card
#define BALLISTICS_RANGE_MAX_M 1500
#define BALLISTICS_STAGE_MAX 15     // the dope card's largest size
#define BALLISTICS_NOT_AIMED INT16_MIN

// Where the dope card stands against the stage (ADR-023 step 5), stored with the stage
typedef enum {
    BALLISTICS_NOT_SENT = 0,
    BALLISTICS_SENT = 1,                // the card holds the stage's holds as they are now
    BALLISTICS_CHANGED_SINCE_SENT = 2,  // a target, the stage wind, the weather or the rifle changed since
} ballistics_sent_t;
typedef struct {
    uint16_t range_m;               // 0: not on the card
    int16_t angle_x10;              // bearing in the stage's frame, degrees in tenths, -180 to 180, > 0 right;
                                    // BALLISTICS_NOT_AIMED: not aimed, taken on the reference's line
    int16_t inclination_x10;        // degrees, > 0 up, kept with the angle; 0 until aimed
    uint16_t reserved;
} ballistics_target_t;

typedef struct {
    uint16_t wind_x10;              // m/s, tenths
    uint16_t gust_x10;              // m/s, tenths; 0: no second hold
    uint16_t wind_from_x10;         // the bearing the wind comes from in the stage's frame, degrees in tenths, 0 to 3599
    uint16_t sent;                  // ballistics_sent_t: where the dope card stands
    ballistics_target_t target[BALLISTICS_STAGE_MAX];
    uint16_t north_x10;             // the frame's 0 as a magnetic bearing, degrees in tenths, 0 to 3599: taken from the
                                    // compass when the first target is set; what is shown is the frame turned by it
} ballistics_stage_t;

// One target's answer
typedef struct {
    esp_err_t result;               // ESP_OK; ESP_ERR_INVALID_STATE with no rifle or no range; ESP_ERR_INVALID_ARG
                                    // when out of reach
    resolver_holds_t holds;         // signed as the Kestrel's: elevation < 0 up, wind < 0 right
    uint16_t wind_clock_deg;        // where the wind comes from on this target's line, degrees from 12:00
} ballistics_answer_t;

typedef struct {
    bool have_rifle;
    uint32_t rifle_id;              // counts changes to the rifle in use and the rifles kept, so a reader
                                    // redraws only on a change
    resolver_rifle_info_t rifle;
    // The last rifle read's comparison: the Kestrel's live solution, and the unit's holds for the same shot
    bool have_check;
    kl_live_t kestrel;
    esp_err_t check_result;         // ESP_OK when `unit` holds the unit's holds
    resolver_holds_t unit;
    uint32_t check_ms;              // the solve's time on the unit
} ballistics_status_t;

// The rifles kept on the unit (ADR-023 board 2): a received rifle becomes the one in use; one with the name of a kept
// rifle replaces it; with all places taken it replaces the one received longest ago
#define BALLISTICS_RIFLE_MAX 6

/** @brief Kept rifle `index`'s name; false when that place is empty */
bool ballistics_rifle_name(int index, char * buf, size_t size);
/** @brief Kept rifle `index`'s numbers as received; false when that place is empty or its rifle does not decode */
bool ballistics_rifle_info(int index, resolver_rifle_info_t * info);
/** @brief The kept rifle in use; -1 when none is */
int ballistics_rifle_in_use(void);
/** @brief Use kept rifle `index` from now on; stored */
esp_err_t ballistics_use_rifle(int index);
/** @brief Forget kept rifle `index`; when it was in use, no rifle is */
esp_err_t ballistics_delete_rifle(int index);
/**
 * @brief The numbers of the gun read for picking in slot `slot` (kestrel_request_guns, ADR-027 step 6); false when
 * it was not read or does not decode, so cannot be kept
 */
bool ballistics_gun_list_info(int slot, resolver_rifle_info_t * info);

/** @brief Where kept rifle `index` came from (kestrel_gun_source_t): a Kestrel 5700, or the Kestrel app */
kestrel_gun_source_t ballistics_rifle_source(int index);

/** @brief Load the rifle in use and take the Kestrel's rifle reads from now on. Needs NVS and the Kestrel service */
esp_err_t ballistics_init(void);

/** @brief A copy of the state; any task */
ballistics_status_t ballistics_get_status(void);

ballistics_weather_t ballistics_get_weather(void);
/** @brief Use and store the weather; stored only when it changed */
esp_err_t ballistics_set_weather(const ballistics_weather_t * weather);

/**
 * @brief Read the Kestrel's current solution once (kestrel_request_live): its weather is taken when the weather's
 * source is the Kestrel, and with `stage_wind` its two wind speeds and its wind's direction become the stage's wind
 * (ADR-023: From the Kestrel), on the line of the reference among the first `count` targets. Returns as
 * kestrel_request_live(); kestrel_get_status() says how the read goes
 */
esp_err_t ballistics_read_kestrel(bool stage_wind, int count);

/**
 * @brief Clear the stage's first `count` targets, their aims, and the stage's wind. The frame ends with them, so the
 * targets past `count` keep their ranges and lose their aims. The dope card keeps what was sent
 */
esp_err_t ballistics_clear_stage(int count);

/** @brief A copy of the stage */
void ballistics_get_stage(ballistics_stage_t * stage);
/**
 * @brief The reference: the first of the first `count` targets that is aimed, -1 when none is. The angles and the
 * stage's wind are shown from it, and a target not aimed is taken on its line
 */
int ballistics_reference(const ballistics_stage_t * stage, int count);
/** @brief The reference's bearing, degrees; 0 when there is none */
float ballistics_reference_deg(const ballistics_stage_t * stage, int count);
/** @brief The magnetic bearing, in tenths, of a bearing in the stage's frame (also in tenths): 0 to 3599 */
int32_t ballistics_magnetic_x10(const ballistics_stage_t * stage, int32_t frame_x10);
/**
 * @brief A new frame, set as its first target is aimed with none of the first `count` aimed: its 0 as a magnetic
 * bearing, in tenths. The targets past `count` lose their aims, which were in the frame before. Stored when it changed
 */
esp_err_t ballistics_start_frame(uint16_t north_x10, int count);
/** @brief The stage's wind, `wind_from_x10` a bearing in tenths of a degree; used and stored at once, only when it changed */
esp_err_t ballistics_set_stage_wind(uint16_t wind_x10, uint16_t gust_x10, uint16_t wind_from_x10);
/** @brief A target's range (below BALLISTICS_RANGE_MIN_M: off the card); used and stored at once, only when changed */
esp_err_t ballistics_set_target_range(int index, uint16_t range_m);
/**
 * @brief A target's aim (ADR-023 step 4): its bearing (> 0 right) and its inclination (> 0 up), degrees in tenths;
 * BALLISTICS_NOT_AIMED clears it (the reference's line, level). Used and stored at once, only when it changed
 */
esp_err_t ballistics_set_target_aim(int index, int16_t angle_x10, int16_t inclination_x10);

/**
 * @brief Counts changes to anything the holds depend on: the stage, the weather, the rifle. A reader works the holds
 * out again when it moved
 */
uint32_t ballistics_change_count(void);

/**
 * @brief Send went through: the dope card holds the holds worked out at `change_count` (ballistics_change_count()
 * read before they were). A change since makes it Changed since sent at once. Stored with the stage
 */
esp_err_t ballistics_mark_sent(uint32_t change_count);
/** @brief Seconds since Send while the card is as sent; -1 when not known (not sent, changed, or sent before a restart) */
int32_t ballistics_sent_age_s(void);

/**
 * @brief The holds for the first `count` targets of the stage, with the rifle in use and the weather. Any task; runs
 * the resolver once a target on the range (about 1 ms at 300 m, 9 ms at 1500 m)
 */
void ballistics_solve_stage(int count, ballistics_answer_t * answers);

/** @brief One shot through the resolver, one caller at a time (the remote control's `solve`) */
esp_err_t ballistics_resolver_solve(const resolver_weather_t * weather, const resolver_shot_t * shot,
                                    resolver_holds_t * holds);

#endif  // BALLISTICS_H_
