#include "st_weather.h"

#include <math.h>

double st_density_altitude(double temperature_c, double pressure_hpa, double humidity_pc) {
    double es = 6.1078 * pow(10, 7.5 * temperature_c / (temperature_c + 237.3));    /* saturation, hPa */
    double e = humidity_pc / 100 * es;
    double tk = temperature_c + 273.15;
    double rho = (pressure_hpa - e) * 100 / (287.058 * tk) + e * 100 / (461.495 * tk);  /* dry air and vapour */
    return 44330.8 * (1 - pow(rho / 1.225, 0.234969));
}
