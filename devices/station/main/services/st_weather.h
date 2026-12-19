/* What the station works out from the weather (35.4) */
#pragma once

/* Density altitude in metres from the temperature (C), the station pressure (hPa) and the humidity (%): the
 * standard atmosphere's height with the air's density, as a Kestrel gives it */
double st_density_altitude(double temperature_c, double pressure_hpa, double humidity_pc);
