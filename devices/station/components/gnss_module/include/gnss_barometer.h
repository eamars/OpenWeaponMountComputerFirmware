/*
 * The barometer of M5Stack's GNSS module, a Bosch BMP280: the air's pressure where the station is (ADR-039). Its
 * thermometer is only for its own correction: it reads the warm case. No ESP-IDF call, so a PC runs it.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gnss_module.h"

typedef struct {
    double t[3], p[9];                      /* the chip's own calibration */
} gnss_barometer_t;

/* False when no BMP280 answers. Its first reading comes some 50 ms later, then two a second */
bool gnss_barometer_start(gnss_barometer_t *b, const gnss_module_bus_t *bus);

/* The newest reading, hPa; false when there is none, or the chip has started afresh and is to be started again */
bool gnss_barometer_read(const gnss_barometer_t *b, const gnss_module_bus_t *bus, double *hpa);

/* What the chip measures in hPa, by its datasheet's sums */
double gnss_barometer_hpa(const gnss_barometer_t *b, int32_t raw_t, int32_t raw_p);
