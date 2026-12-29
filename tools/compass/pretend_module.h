/*
 * M5Stack's GNSS module as Bosch's drivers meet it: the registers of its BMI270 (0x69) and, behind it, of its BMM150, as
 * their datasheets have them. How the station is held is given in the station's frame; the registers are in the chips'.
 */
#pragma once

#include <stdbool.h>

#include "gnss_module.h"

typedef enum {
    PRETEND_FITTED,
    PRETEND_NONE,               /* nothing answers at 0x69 */
    PRETEND_NO_COMPASS,         /* its BMI270 answers, its BMM150 does not */
    PRETEND_OTHER,              /* another chip answers there */
} pretend_t;

extern const gnss_module_bus_t pretend_bus;

void pretend_module(pretend_t what);

/* What it feels: g, degrees a second, uT */
void pretend_held(const float acc[3], const float gyro[3], const float mag[3]);

/* It answers so many more times, then never; -1: always. Its compass alone goes quiet */
void pretend_stops_after(int transfers);
void pretend_compass_stops(bool stopped);

/* The time its drivers asked to wait, us, and how many transfers there were */
extern long pretend_waited_us;
extern int pretend_transfers;
