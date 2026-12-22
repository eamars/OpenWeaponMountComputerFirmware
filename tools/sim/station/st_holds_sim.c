/*
 * The holds on a PC (tools/sim), which has no resolver: stand-ins, never in the station's firmware, which works its
 * holds out with the resolver or shows none.
 * - A subsonic rifle (the boards' .22): the boards' drawn table (station_boards.py, elev and wind_hold), zeroed at
 *   50 m, so the PC shows the stages as the boards draw them.
 * - A supersonic one: a plain point-mass flight from the rifle's own velocity, drag model and BC, zero and sight
 *   height, in still standard air, out to where it slows to Mach 1.1; the wind by the lag rule. Near enough to show
 *   a centre-fire match's pages, never a dope.
 */
#include <math.h>
#include <stdio.h>

#include "sim_station.h"
#include "st_holds.h"
#include "st_platform.h"
#include "st_rifles.h"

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

bool st_holds_decode(const uint8_t *record, size_t len, st_rifle_values_t *out) {
    (void)record;
    (void)len;
    (void)out;
    return false;                   /* no resolver to read a Kestrel's record */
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

/* ---- a supersonic rifle: point mass ---- */

#define SOUND 340.0
#define RHO 1.225

/* The standard projectiles' drag coefficient by Mach number, coarse */
static double cd_std(bool g7, double mach) {
    static const double G7[][2] = {{0.5, 0.119}, {0.9, 0.128}, {1.0, 0.380}, {1.1, 0.401}, {1.2, 0.388},
                                   {1.5, 0.353}, {2.0, 0.298}, {2.5, 0.261}, {3.0, 0.231}};
    static const double G1[][2] = {{0.5, 0.203}, {0.9, 0.367}, {1.0, 0.481}, {1.1, 0.535}, {1.2, 0.555},
                                   {1.5, 0.520}, {2.0, 0.480}, {2.5, 0.443}, {3.0, 0.415}};
    const double(*t)[2] = g7 ? G7 : G1;
    int n = 9;
    if (mach <= t[0][0]) {
        return t[0][1];
    }
    for (int i = 0; i + 1 < n; i++) {
        if (mach <= t[i + 1][0]) {
            return t[i][1] + (t[i + 1][1] - t[i][1]) * (mach - t[i][0]) / (t[i + 1][0] - t[i][0]);
        }
    }
    return t[n - 1][1];
}

/* Fired level: how far it has fallen (m) and how long it took (s) to range x, and its speed there */
static void fly(const st_rifle_t *r, double x, double *fall, double *time, double *speed) {
    double bc = r->bc * 703.07;                          /* lb/in^2 to kg/m^2 */
    bool g7 = r->drag[0] == 'G' && r->drag[1] == '7';
    double px = 0, vx = r->velocity_ms, vy = 0, py = 0, t = 0;
    const double dt = 0.0005;
    while (px < x && vx > 50) {
        double v = sqrt(vx * vx + vy * vy);
        double a = RHO * v * v * cd_std(g7, v / SOUND) * M_PI / (8 * bc);
        vx -= a * vx / v * dt;
        vy -= (a * vy / v + 9.81) * dt;
        px += vx * dt;
        py += vy * dt;
        t += dt;
    }
    *fall = -py;
    *time = t;
    *speed = vx;
}

static bool point_mass(const st_rifle_t *r, double range_m, double wind_ms, double gust_ms, double cross,
                       st_hold_t *out) {
    double fall, t, v, fall_z, t_z, v_z;
    fly(r, range_m, &fall, &t, &v);
    if (v < 1.1 * SOUND) {
        return false;
    }
    double sight = r->sight_mm / 1000, zero = r->zero_m > 0 ? r->zero_m : 100;
    fly(r, zero, &fall_z, &t_z, &v_z);
    double angle = (sight + fall_z) / zero;              /* small angles: the bore up to cross the sight line at zero */
    double above = -sight + range_m * angle - fall;      /* where it passes the sight line, m */
    out->drop = -above / range_m * 1000;
    double lag = t - range_m / r->velocity_ms;
    out->wind = wind_ms * fabs(cross) * lag / range_m * 1000;
    out->gust = gust_ms * fabs(cross) * lag / range_m * 1000;
    out->right = out->gust_right = cross >= 0;
    return true;
}

bool st_holds_air(void) {
    const st_weather_t w = st_platform_weather();
    return w.known[ST_W_TEMPERATURE] && w.known[ST_W_PRESSURE];
}

/* The velocity in use: tried, else trued, else the rifle's own; the drawn table's drops moved by what gravity does in the
 * other flight time */
static double s_tried;

static double velocity(const st_rifle_t *r) {
    return s_tried > 0 ? s_tried : r->trued_ms > 0 ? r->trued_ms : r->velocity_ms;
}

static double table_drop(const st_rifle_t *r, double range_m) {
    const double v = velocity(r), g = 0.5 * 9.81 * 1000;
    const double now = g * (range_m - 50) / (v * v), drawn = g * (range_m - 50) / (r->velocity_ms * r->velocity_ms);
    return elev(range_m) + 1.35 * (now - drawn);
}

bool st_holds_try(double velocity_ms) {
    s_tried = velocity_ms;
    return st_holds_present();
}

bool st_holds_tried(double range_m, double inclination_deg, const double air[ST_W_N], double *drop) {
    (void)air;
    st_hold_t h;
    const bool ok = st_holds_for(range_m, inclination_deg, 0, 0, 0, &h);
    *drop = h.drop;
    return ok;
}

void st_holds_try_end(void) {
    s_tried = 0;
}

bool st_holds_for(double range_m, double inclination_deg, double wind_ms, double gust_ms, double from_deg, st_hold_t *out) {
    (void)inclination_deg;
    if (sim_no_resolver || range_m <= 0 || !st_holds_air()) {
        return false;
    }
    double cross = sin(from_deg * M_PI / 180);
    st_rifle_t r;
    if (st_rifles_in_use(&r) && r.velocity_ms > SOUND && r.bc > 0) {
        r.velocity_ms = velocity(&r);
        return point_mass(&r, range_m, wind_ms, gust_ms, cross, out);
    }
    if (range_m > REACH) {
        return false;
    }
    out->drop = st_rifles_in_use(&r) ? table_drop(&r, range_m) : elev(range_m);
    out->wind = wind_hold(range_m, wind_ms * fabs(cross));
    out->gust = wind_hold(range_m, gust_ms * fabs(cross));
    out->right = out->gust_right = cross >= 0;
    return true;
}
