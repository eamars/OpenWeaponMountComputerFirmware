/*
 * The holds for one target (ADR-023's resolver, through components/resolver), with the rifle and weather in use. A
 * station built without the resolver has none: it plans everything but the holds.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "st_platform.h"
#include "st_rifles.h"

typedef struct {
    double drop;                /* mil, up */
    double wind, gust;          /* mil, for the wind and the gust across the line */
    bool right, gust_right;     /* each hold's own side: in a light wind the bullet's drift may take one across, not the other */
} st_hold_t;

/* True in a build that works out holds (the resolver), whether or not a rifle is chosen */
bool st_holds_resolver(void);

/* True where holds can be worked out (a resolver and a rifle in use) */
bool st_holds_present(void);

/* True while the weather in use says enough to work them out: the temperature and the pressure. Without either there are
 * none: never worked out for an air that was only assumed. The humidity and the latitude hardly move a hold; missing,
 * they are 50% and the equator, as the unit has them until they are given */
bool st_holds_air(void);

/* The holds at a range, the target above (up positive) or below the shooter by an angle, the wind from `from_deg` against
 * the target's line (0 head, 90 from the right). False past the rifle's reach, or without a rifle or the air. Kept, so
 * a page made again works out only what changed. With the station's data, from the task that has the screen's lock */
bool st_holds_for(double range_m, double inclination_deg, double wind_ms, double gust_ms, double from_deg, st_hold_t *out);

/* The rifle in use with another velocity, for truing (35.16): begun, its drops asked for in an air (by st_weather_value_t),
 * ended; the holds in use are then as they were. False without a rifle */
bool st_holds_try(double velocity_ms);
bool st_holds_tried(double range_m, double inclination_deg, const double air[ST_W_N], double *drop);
void st_holds_try_end(void);

/* A rifle's values read from the Kestrel's record, by the resolver; false without one, or when it does not read */
bool st_holds_decode(const uint8_t *record, size_t len, st_rifle_values_t *out);

/* The rifle in use: its name and its line ("319 m/s • zero 50 m"); false with none */
bool st_holds_rifle(char *name, int name_len, char *line, int line_len);
