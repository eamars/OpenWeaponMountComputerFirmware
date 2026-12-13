#ifndef COMPASS_H
#define COMPASS_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "bno085.h"

// The compass's calibration by the user (ADR-025): the record of the last pass, the magnetometer's own calibration
// switched on only during the routine, and the field read while someone looks at it. The routine's steps are the
// UI's (compass_calibration_view); this service does what they ask of the sensor.

typedef struct {
    bool calibrated;        // a routine has passed and saved
    float field_ut;         // the field's strength the pass settled on
    uint32_t passes;        // how many times it passed, ever
} compass_record_t;

/** @brief Load the record and switch the sensor's periodic saving off. After sensor_frame_init */
esp_err_t compass_init(bno085_ctx_t * dev);

/** @brief The record of the last pass (a copy) */
compass_record_t compass_record(void);

/** @brief The routine starts: the magnetometer's calibration on, the calibrated field reported every 20 ms */
esp_err_t compass_routine_begin(void);

/**
 * @brief The routine ends. On a pass (`save`), the sensor's calibration data is written to its flash and the record
 * keeps `field_ut`; otherwise nothing is saved. Either way nothing learns any more, the field report stops and the
 * sensor is restarted (ADR-025). A pass is refused (ESP_ERR_INVALID_STATE) when the sensor restarted during the routine
 */
esp_err_t compass_routine_end(bool save, float field_ut);

/** @brief True from compass_routine_begin to compass_routine_end; an idle ends the routine too (compass_idle) */
bool compass_routine_running(void);

/**
 * @brief The routine is judged and waits for the user's answer (a strong field: Save, Try again or Cancel): nothing
 * learns while it waits, so a Save keeps what was judged. compass_routine_begin switches the learning on again
 */
esp_err_t compass_routine_stop_learning(void);

/**
 * @brief The unit idles: a routine left running ends as a Cancel does (nothing saved, the sensor restarted), so the
 * sensor does not learn, nor report the field, while nobody is there. Called by the low power service
 */
void compass_idle(void);

/** @brief Keep the field reported for the next few seconds (the Compass page calls it while it shows) */
void compass_watch(void);

/**
 * @brief Put the sensor's field report and self-calibration back as the compass has them (the routine's, the watch's
 * or none), after a test that switched them itself (the remote control's `compass <s>`)
 */
void compass_resume(void);

/** @brief The newest calibrated field (uT, sensor axes), its strength and its status (0..3); false before any report */
bool compass_field(float field_ut[3], float * strength_ut, uint8_t * status);

/** @brief Keep the rotation vector reported for the next few seconds: the aim screen calls it while it shows */
void compass_bearing_watch(void);

/**
 * @brief The bore's magnetic bearing, degrees clockwise from magnetic north, 0 to 360, from the rotation vector (the
 * magnetometer with the gyroscope). False while it is not watched, before its first report, or with the unit too
 * steep to have one
 */
bool compass_bearing(float * bearing_deg);

/** @brief The sensor's status in the user's words: Low, Medium, High */
const char * compass_accuracy_name(uint8_t status);

#endif  // COMPASS_H
