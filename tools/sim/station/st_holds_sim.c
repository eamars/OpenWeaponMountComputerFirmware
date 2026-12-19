/*
 * The holds on a PC (tools/sim), which has no resolver: the boards' drawn .22 (station_boards.py, elev and wind_hold),
 * zeroed at 50 m, so the PC shows the stages as the boards draw them. Never in the station's firmware, which works
 * its holds out with the resolver or shows none.
 */
#include <math.h>
#include <stdio.h>

#include "sim_station.h"
#include "st_holds.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const double ELEV[][2] = {{50, 0.0}, {75, 0.4}, {100, 0.95}, {125, 1.55}, {150, 2.2}, {175, 3.0}, {200, 3.85},
                                 {225, 4.8}};
#define REACH 300

bool sim_no_resolver;

bool st_holds_resolver(void) {
    return !sim_no_resolver;
}

bool st_holds_present(void) {
    char name[40], line[64];
    return !sim_no_resolver && st_holds_rifle(name, sizeof name, line, sizeof line);
}

static double elev(double r) {
    if (r < 50) {
        double fall50 = 0.5 * 9.81 * pow(50 / 319.0, 2) * 1000, fall = 0.5 * 9.81 * pow(r / 319.0, 2) * 1000;
        return -(-50 + r * (50 + fall50) / 50 - fall) / r;
    }
    int n = (int)(sizeof ELEV / sizeof ELEV[0]);
    for (int i = 0; i + 1 < n; i++) {
        if (r <= ELEV[i + 1][0]) {
            return ELEV[i][1] + (ELEV[i + 1][1] - ELEV[i][1]) * (r - ELEV[i][0]) / (ELEV[i + 1][0] - ELEV[i][0]);
        }
    }
    return ELEV[n - 1][1] + (ELEV[n - 1][1] - ELEV[n - 2][1]) * (r - ELEV[n - 1][0]) / (ELEV[n - 1][0] - ELEV[n - 2][0]);
}

static double wind_hold(double r, double speed) {
    return 0.25 * pow(r / 100, 1.2) * speed;
}

bool st_holds_for(double range_m, double wind_ms, double gust_ms, double from_deg, st_hold_t *out) {
    if (sim_no_resolver || range_m <= 0 || range_m > REACH) {
        return false;
    }
    double cross = sin(from_deg * M_PI / 180);
    out->drop = elev(range_m);
    out->wind = wind_hold(range_m, wind_ms * fabs(cross));
    out->gust = wind_hold(range_m, gust_ms * fabs(cross));
    out->right = cross >= 0;
    return true;
}
