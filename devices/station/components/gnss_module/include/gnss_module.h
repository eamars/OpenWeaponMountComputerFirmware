/*
 * The motion sensor and the compass of M5Stack's GNSS module (ADR-038): a BMI270, and behind it, on a private bus of its
 * own, a BMM150. Bosch's drivers do the work, unchanged. No ESP-IDF call: a PC runs it against a pretend module
 * (tools/compass).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GNSS_MODULE_BMI270 0x69             /* its address with switch SW4 set for a Tab5, whose own BMI270 is at 0x68 */
#define GNSS_MODULE_BMP280 0x76             /* its barometer: there at either setting of that switch */

/* The BMI270's registers on the station's bus; false when it does not answer */
typedef struct {
    bool (*read)(uint8_t reg, uint8_t *data, size_t n);
    bool (*write)(uint8_t reg, const uint8_t *data, size_t n);
    void (*wait_us)(uint32_t us);
} gnss_module_bus_t;

typedef enum {
    GNSS_MODULE_OK,
    GNSS_MODULE_OTHER,                      /* what answers there is no BMI270, or it does not start */
    GNSS_MODULE_NO_COMPASS,                 /* the BMI270 answers, its BMM150 does not */
} gnss_module_state_t;

/* Both started, or neither is to be used. Some 0.3 s: the BMI270 is given its 8 KB at every start */
gnss_module_state_t gnss_module_start(const gnss_module_bus_t *bus);

/* One reading in the station's frame (x to the right of the screen, y up it, z out of it): g, degrees a second, uT.
 * mag_new: the field is another than at the last reading; it comes 20 times a second. False when it does not answer */
bool gnss_module_read(float acc[3], float gyro[3], float mag[3], bool *mag_new);
