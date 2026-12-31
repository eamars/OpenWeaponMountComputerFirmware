/* The weather typed by hand, kept by the station, and what is worked out from the weather (35.4) */
#pragma once

#include <stdbool.h>

#include "st_platform.h"

/* What a value may be, the unit's limits */
void st_weather_limits(st_weather_value_t which, double *min, double *max);

/* A value typed by hand, kept over a restart; false, and nothing kept, when it is outside its limits */
bool st_weather_set(st_weather_value_t which, double value);

/* The value typed by hand forgotten: not known again */
void st_weather_clear(st_weather_value_t which);

/* The value kept by hand; false while none was typed */
bool st_weather_by_hand(st_weather_value_t which, double *out);

/* What neither the Kestrel nor the shooter gave, from the GNSS module: the latitude, and by hand the pressure */
void st_weather_from_module(st_weather_t *w);

/* Density altitude in metres from the temperature (C), the station pressure (hPa) and the humidity (%): the
 * standard atmosphere's height with the air's density, as a Kestrel gives it */
double st_density_altitude(double temperature_c, double pressure_hpa, double humidity_pc);
