#include "st_weather.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* One setting each: a value typed never waits on the others */
static const char *const SETTINGS[ST_W_N] = {"wx_temp", "wx_press", "wx_humid", "wx_lat"};
static const double LIMITS[ST_W_N][2] = {{-40, 60}, {500, 1100}, {0, 100}, {-90, 90}};

/* As kept, read once: the frame asks for the weather every second */
static struct {
    bool read, known;
    double value;
} s_kept[ST_W_N];

void st_weather_limits(st_weather_value_t which, double *min, double *max) {
    *min = LIMITS[which][0];
    *max = LIMITS[which][1];
}

bool st_weather_set(st_weather_value_t which, double value) {
    if (!(value >= LIMITS[which][0] && value <= LIMITS[which][1])) {
        return false;
    }
    char v[16];
    snprintf(v, sizeof v, "%.1f", value);
    st_platform_set_setting(SETTINGS[which], v);
    s_kept[which].read = s_kept[which].known = true;
    s_kept[which].value = atof(v);
    return true;
}

void st_weather_clear(st_weather_value_t which) {
    st_platform_set_setting(SETTINGS[which], "");
    s_kept[which].read = true;
    s_kept[which].known = false;
    s_kept[which].value = 0;
}

bool st_weather_by_hand(st_weather_value_t which, double *out) {
    if (!s_kept[which].read) {
        char v[16];
        s_kept[which].known = st_platform_setting(SETTINGS[which], v, sizeof v) && v[0];
        s_kept[which].value = s_kept[which].known ? atof(v) : 0;
        s_kept[which].read = true;
    }
    *out = s_kept[which].value;
    return s_kept[which].known;
}

void st_weather_from_module(st_weather_t *w) {
    for (int i = 0; i < ST_W_N; i++) {
        if (!w->known[i] && (!w->kestrel || i == ST_W_LATITUDE)) {
            w->known[i] = w->by_module[i] = st_platform_module_value(i, &w->value[i]);
        }
    }
}

double st_density_altitude(double temperature_c, double pressure_hpa, double humidity_pc) {
    double es = 6.1078 * pow(10, 7.5 * temperature_c / (temperature_c + 237.3));    /* saturation, hPa */
    double e = humidity_pc / 100 * es;
    double tk = temperature_c + 273.15;
    double rho = (pressure_hpa - e) * 100 / (287.058 * tk) + e * 100 / (461.495 * tk);  /* dry air and vapour */
    return 44330.8 * (1 - pow(rho / 1.225, 0.234969));
}
