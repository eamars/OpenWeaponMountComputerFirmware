/*
 * The station's compass on a PC (ADR-038), the station's own code: the fit and the bearings held to compass_sim.py
 * (compass_check.py gives the readings on stdin), the calibration's routine walked by a station turned in the air, and
 * the GNSS module there, missing, half there, and pulled out, under Bosch's real drivers.
 *
 *   compass_check fit       n lines "x y z": the calibration's words, or "none"
 *   compass_check bearing   lines "mx my mz ux uy uz": a bearing each, or "none"
 *   compass_check round     the last turn, as a station had it (its readings are not in this repository)
 *   compass_check rules     every rule; the exit code is how many fail
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pretend_module.h"
#include "st_compass.h"
#include "st_motion.h"
#include "st_wind.h"

#define RAD (3.14159265358979 / 180)

/* ---- what the station's code asks of its device ------------------------------------------------------------------- */

static struct {
    char name[24], value[128];
} s_set[16];
static int s_sets;

bool st_platform_setting(const char *name, char *out, size_t len) {
    for (int i = 0; i < s_sets; i++) {
        if (strcmp(s_set[i].name, name) == 0) {
            st_copy(out, len, s_set[i].value);
            return true;
        }
    }
    return false;
}

void st_platform_set_setting(const char *name, const char *value) {
    int i = 0;
    while (i < s_sets && strcmp(s_set[i].name, name) != 0) {
        i++;
    }
    s_sets = i == s_sets ? s_sets + 1 : s_sets;
    st_copy(s_set[i].name, sizeof s_set[i].name, name);
    st_copy(s_set[i].value, sizeof s_set[i].value, value);
}

void *st_platform_big(size_t size) {
    return malloc(size);
}

/* ---- a station in the air ------------------------------------------------------------------------------------------ */

/* Its axes as columns in the world: x magnetic east, y magnetic north, z up */
static double s_at[3][3];
static double s_world[3] = {0, 24.43, 47.58};               /* Auckland (compass_sim.py): up out of the ground */
static double s_ripple;                                     /* uT: the field changing from place to place */
static float s_acc[3], s_gyro[3], s_mag[3];
static const float BIAS[3] = {0.4f, -0.3f, 0.2f};
static bool s_crossed;                                      /* the compass chip's y and z read the wrong way, as until 2027-01-01 */
static float s_stand[3];                                    /* uT: of what it stands on, when it stands */
static double s_pull;                                       /* g: outward, turned fast at arm's length */
static int64_t s_ms = 1000;
static st_motion_t s_is;
static int s_beeps;
static bool s_late;                                         /* a pass told before what it found */

static double noise(double rms) {
    double s = 0;
    for (int i = 0; i < 12; i++) {
        s += rand() / (double)RAND_MAX - 0.5;
    }
    return s * rms;
}

/* The back at a heading, up by the inclination; -90 lies on its back */
static void held(double heading, double inclination) {
    const double h = heading * RAD, i = inclination * RAD;
    const double back[3] = {sin(h) * cos(i), cos(h) * cos(i), sin(i)}, right[3] = {cos(h), -sin(h), 0};
    for (int k = 0; k < 3; k++) {
        s_at[k][0] = right[k];
        s_at[k][2] = -back[k];
    }
    for (int k = 0; k < 3; k++) {                           /* y = z x x */
        const int a = (k + 1) % 3, b = (k + 2) % 3;
        s_at[k][1] = s_at[a][2] * s_at[b][0] - s_at[b][2] * s_at[a][0];
    }
}

static void feel(const double w[3]) {
    double b[3], east = s_ripple * sin((double)s_ms / 170), up = s_ripple * cos((double)s_ms / 230);
    for (int i = 0; i < 3; i++) {
        s_acc[i] = (float)(s_at[2][i] + noise(0.002) + (i == 1 ? s_pull : 0));
        s_gyro[i] = (float)(w[i] + BIAS[i] + noise(0.03));
        b[i] = 0;
        for (int k = 0; k < 3; k++) {
            b[i] += s_at[k][i] * (s_world[k] + (k == 0 ? east : k == 2 ? up : 0));
        }
    }
    s_mag[0] = (float)(0.98 * b[0] + 0.02 * b[1] + 36 + noise(0.3));
    s_mag[1] = (float)(0.02 * b[0] + 1.03 * b[1] - 0.02 * b[2] + 36 + noise(0.3));
    s_mag[2] = (float)(0.98 * b[2] - 0.02 * b[1] + 18 + noise(0.3));
    for (int i = 0; i < 3; i++) {
        s_mag[i] += s_stand[i];
    }
    if (s_crossed) {
        s_mag[1] = -s_mag[1];
        s_mag[2] = -s_mag[2];
    }
    pretend_held(s_acc, s_gyro, s_mag);
}

/* Turned at w degrees a second, about its own axes, for so long */
static void go(double x, double y, double z, double seconds) {
    const double w[3] = {x, y, z}, rate = sqrt(x * x + y * y + z * z);
    for (int i = 0; i < (int)lround(seconds * 50); i++) {
        s_ms += 20;
        if (rate > 0) {                                     /* Rodrigues, in its own frame */
            const double a = rate * 0.02 * RAD, u[3] = {x / rate, y / rate, z / rate}, c = cos(a), s = sin(a);
            double r[3][3], was[3][3];
            for (int j = 0; j < 3; j++) {
                for (int k = 0; k < 3; k++) {
                    const double e = j == k ? 0 : ((k - j + 3) % 3 == 1 ? -1 : 1) * u[3 - j - k];
                    r[j][k] = (j == k ? c : 0) + s * e + (1 - c) * u[j] * u[k];
                }
            }
            memcpy(was, s_at, sizeof was);
            for (int j = 0; j < 3; j++) {
                for (int k = 0; k < 3; k++) {
                    s_at[j][k] = was[j][0] * r[0][k] + was[j][1] * r[1][k] + was[j][2] * r[2][k];
                }
            }
        }
        feel(w);
        st_motion_step(s_ms, &s_is);
        s_beeps += s_is.beep;
        s_late |= s_is.cal.step == ST_CAL_PASS && (float)s_is.compass.calibrated_ut != s_is.cal.cal.field_ut;
    }
}

static double off(double a, double b) {
    return remainder(a - b, 360);
}

/* ---- its two sensors ---------------------------------------------------------------------------------------------- */

static gnss_module_state_t s_state;

static bool module_start(void) {
    s_state = gnss_module_start(&pretend_bus);
    return s_state == GNSS_MODULE_OK;
}

static const float OWN_BIAS[3] = {-0.25f, 0.2f, 0.15f};      /* its zero, beside the module's */
static bool s_own_silent;

static bool own_start(void) {
    return !s_own_silent;
}

static bool own_read(float acc[3], float gyro[3], float mag[3], bool *mag_new) {
    (void)mag;
    memcpy(acc, s_acc, sizeof s_acc);
    for (int i = 0; i < 3; i++) {
        gyro[i] = s_gyro[i] - BIAS[i] + OWN_BIAS[i];
    }
    *mag_new = false;
    return true;
}

static const st_motion_source_t SOURCES[] = {
    {"the GNSS module", "gyro_zero_gnss", true, module_start, gnss_module_read},
    {"the station", "gyro_zero", false, own_start, own_read},
};

static void power_on(pretend_t what) {
    pretend_module(what);
    held(40, 0);
    feel((const double[3]){0, 0, 0});
    st_motion_start(SOURCES, 2);
    go(0, 0, 0, 1.5);
}

/* ---- the rules ----------------------------------------------------------------------------------------------------- */

int receiver_check(void);                    /* receiver_check.c */

static int s_failed;

static void check(bool ok, const char *fmt, ...) {
    va_list v;
    va_start(v, fmt);
    printf("%s ", ok ? "ok  " : "FAIL");
    vprintf(fmt, v);
    printf("\n");
    va_end(v);
    s_failed += !ok;
}

static void set_down(double seconds) {
    held(0, -90);
    go(0, 0, 0, seconds);
}

/* The three turns, each so many degrees at so many a second */
static void turns(double deg, double dps) {
    const double s = fabs(deg / dps);
    held(10, 0);
    go(3, -4, dps, s);
    held(100, 5);
    go(dps, 3, -3, s);
    held(200, -5);
    go(-3, dps, 4, s);
}

/* Stood up and turned once more, as the three turns left it */
static void last_turn(double deg, double dps) {
    held(70, -5);
    go(0, 0, 0, 3.2);
    go(0, -dps, 0, fabs(deg / dps));
}

static st_cal_step_t routine(double deg, double dps) {
    st_motion_ask(ST_MOTION_CAL);
    s_beeps = 0;
    set_down(3.2);
    turns(deg, dps);
    if (s_is.cal.step == ST_CAL_STAND) {
        last_turn(deg, dps);
    }
    return s_is.cal.step;
}

static double worst_bearing(void) {
    double worst = 0;
    for (int h = 0; h < 360; h += 30) {
        for (int i = -20; i <= 40; i += 20) {
            held(h, i);
            go(0, 0, 0, 1.2);
            worst = s_is.compass.bearing_known ? fmax(worst, fabs(off(s_is.compass.bearing_deg, h))) : 999;
        }
    }
    return worst;
}

static void the_routine(void) {
    power_on(PRETEND_FITTED);
    check(s_is.compass.fitted && !s_is.compass.calibrated && s_is.compass.bearing_known && strcmp(s_is.source, "the GNSS module") == 0,
          "fitted: its compass answers, not calibrated, %.0f uT with the station's iron", s_is.compass.field_ut);
    check(pretend_waited_us < 400000, "... started in %.0f ms of waits and %d transfers", pretend_waited_us / 1000.0,
          pretend_transfers);
    st_motion_ask(ST_MOTION_CAL);
    go(0.8, -0.9, 0.7, 0.2);
    for (int i = 0; i < 20; i++) {                          /* held in a hand */
        go(1.2 * sin(i), 1.1 * cos(i * 1.7), 0, 0.2);
    }
    check(s_is.cal.step == ST_CAL_STILL && s_is.cal.moved, "set down: in a hand it does not count, and says so");
    set_down(3.2);
    check(s_is.cal.step == ST_CAL_WHEEL && s_beeps == 1, "... on a table 3 s: a beep, then the steering wheel");
    held(10, 0);
    go(0, 0, 60, 3);
    check(s_is.cal.step == ST_CAL_WHEEL && abs(s_is.cal.percent - 54) < 3, "half a turn is %d%% of it", s_is.cal.percent);
    go(0, 0, -60, 3);
    check(s_is.cal.percent < 3, "... and turned back, %d%%", s_is.cal.percent);
    st_motion_ask(ST_MOTION_CAL_END);
    go(0, 0, 0, 0.1);
    check(s_is.cal.step == ST_CAL_OFF && !s_is.compass.calibrated, "left on the way: nothing kept");

    st_cal_step_t step = routine(345, 70);
    check(step == ST_CAL_PASS && s_beeps == 6, "three full turns and the last: a pass, %d beeps, %.1f uT, steady to %.2f uT", s_beeps,
          (double)s_is.cal.cal.field_ut, (double)s_is.cal.cal.spread_ut);
    go(0, 0, 0, 0.1);
    check(s_is.compass.calibrated && s_is.compass.accuracy == 3 && fabs(s_is.compass.calibrated_ut - 53.5) < 1.5,
          "... kept: accuracy %d, %.1f uT (53.5 there)", s_is.compass.accuracy, s_is.compass.calibrated_ut);
    check(!s_late, "... told with the pass, not after it");
    double w = worst_bearing();
    check(w < 3, "every bearing, held 20 down to 40 up: within %.1f degrees", w);
    held(90, 0);
    go(0, 0, 0, 1.2);
    go(0, 120, 0, 0.75);                                    /* to the left, as a hand turns it */
    check(fabs(off(s_is.compass.bearing_deg, 0)) < 3, "turned from 90 to 0 at once: %.1f", s_is.compass.bearing_deg);
    held(90, 80);
    go(0, 0, 0, 0.1);
    check(!s_is.compass.upright && !s_is.compass.bearing_known, "held near straight up: no bearing");

    char cal[128] = "", zero[48] = "", own[48] = "";
    st_platform_setting("compass_cal", cal, sizeof cal);
    st_platform_setting("gyro_zero_gnss", zero, sizeof zero);
    check(cal[0] && zero[0], "in the settings: %s; gyroscope %s", cal, zero);
    float o[3] = {9, 9, 9};
    check(st_platform_setting("gyro_zero", own, sizeof own) && sscanf(own, "%f %f %f", &o[0], &o[1], &o[2]) == 3 &&
          fabsf(o[0] - OWN_BIAS[0]) < 0.02f && fabsf(o[1] - OWN_BIAS[1]) < 0.02f && fabsf(o[2] - OWN_BIAS[2]) < 0.02f,
          "... and the station's own gyroscope, from the same set-down: %s", own);
    st_platform_set_setting("gyro_zero", "1 2 3");
    st_motion_ask(ST_MOTION_CAL);
    set_down(2.5);
    go(0, 30, 0, 1);                                        /* picked up, and put down again */
    set_down(3.2);
    st_platform_setting("gyro_zero", own, sizeof own);
    check(s_is.cal.step == ST_CAL_WHEEL && strcmp(own, "1 2 3") == 0, "... nothing of it kept before a pass");
    turns(345, 70);
    last_turn(345, 70);
    st_platform_setting("gyro_zero", own, sizeof own);
    sscanf(own, "%f %f %f", &o[0], &o[1], &o[2]);
    check(s_is.cal.step == ST_CAL_PASS && fabsf(o[1] - OWN_BIAS[1]) < 0.02f, "... moved on the way, the turn is not in it: %s", own);
    s_own_silent = true;
    power_on(PRETEND_FITTED);
    st_platform_set_setting("gyro_zero", "1 2 3");
    step = routine(345, 70);
    s_own_silent = false;
    st_platform_setting("gyro_zero", own, sizeof own);
    check(step == ST_CAL_PASS && strcmp(own, "1 2 3") == 0, "... it does not answer: the compass passes, its old zero kept");
    st_platform_set_setting("gyro_zero", "0 0 0");
    power_on(PRETEND_FITTED);
    w = worst_bearing();
    check(s_is.compass.calibrated && w < 3, "switched off and on: still calibrated, within %.1f degrees", w);

    check(routine(-345, 90) == ST_CAL_PASS, "the other way round does as well");
    check(routine(345, 24) == ST_CAL_PASS, "and slowly, 45 s of turning");

    st_motion_ask(ST_MOTION_CAL);
    set_down(3.2);
    turns(345, 70);
    s_stand[0] = 9;                                         /* as the owner's station stood, 2027-01-01 */
    s_stand[2] = -3;
    held(70, -60);
    go(0, 0, 0, 4);
    check(s_is.cal.step == ST_CAL_STAND, "the last turn: lying back, it is not begun");
    held(70, 0);
    go(0, 0, 0, 3.2);
    go(0, 50, 0, 2);
    held(170, -80);
    go(0, 0, 0, 0.1);
    check(s_is.cal.step == ST_CAL_STAND && s_is.cal.moved, "... tipped over on the way: stood up again");
    st_motion_ask(ST_MOTION_CAL_END);
    go(0, 0, 0, 0.1);
    w = worst_bearing();
    check(w > 20, "what it stands on, 9 uT of iron: %.0f degrees off without it", w);
    st_motion_ask(ST_MOTION_CAL);
    s_stand[0] = s_stand[2] = 0;
    set_down(3.2);
    turns(345, 70);
    s_stand[0] = 9;
    s_stand[2] = -3;
    held(70, 0);
    go(0, 0, 0, 3.2);
    for (int i = 0; i < 4; i++) {                           /* with rests, as a hand does */
        go(0, 90, 0, 0.96);
        go(0, 0, 0, i);
    }
    w = worst_bearing();
    check(s_is.cal.step == ST_CAL_PASS && w < 4, "... %.1f with it, and it says %.1f", w, (double)s_is.cal.round_deg);
    s_stand[0] = s_stand[2] = 0;
    st_cal_t c;
    st_cal_begin(&c);
    c.step = ST_CAL_STAND;
    for (int i = 0; i < 150 + 70; i++) {                    /* still, then 336 degrees in 1.4 s, the field read 20 times a second */
        const float dps = c.step == ST_CAL_ROUND ? 240 : 0, a = dps * (float)(i - 150) * 0.02f * (float)RAD;
        st_cal_step(&c, &(st_cal_reading_t){100000 + i * 20, (const float[3]){0, 1, 0}, (const float[3]){0, dps, 0},
                                            i % 5 && i % 5 != 2 ? NULL : (const float[3]){20 * sinf(a), 50, 20 * cosf(a)}});
    }
    check(c.step == ST_CAL_ROUND && c.percent > 50, "turned in a second and a half: %d%%, more is asked for", c.percent);
    st_motion_ask(ST_MOTION_CAL);
    set_down(3.2);
    turns(345, 70);
    s_ripple = 18;
    last_turn(345, 70);
    check(s_is.cal.step == ST_CAL_UNSTEADY && s_is.cal.round_deg > 20, "the field another as it turns: Not steady, %.0f degrees",
          (double)s_is.cal.round_deg);
    s_ripple = 10;
    step = routine(345, 70);
    check(step == ST_CAL_UNSTEADY, "the field changing by 10 uT: Not steady (%.1f uT)", (double)s_is.cal.cal.spread_ut);
    s_ripple = 4.5;
    step = routine(345, 70);
    check(step == ST_CAL_UNSTEADY, "by 4.5 uT: the same (%.1f uT)", (double)s_is.cal.cal.spread_ut);
    s_ripple = 0;
    s_crossed = true;
    step = routine(345, 70);
    check(step == ST_CAL_UNSETTLED && s_is.cal.dip_deg > 15, "the compass chip's y and z the wrong way: Did not settle, by %.0f degrees",
          (double)s_is.cal.dip_deg);
    s_crossed = false;
    s_pull = 0.45;
    step = routine(345, 70);
    check(step == ST_CAL_PASS, "turned fast at arm's length, 0.45 g outward: a pass, %.0f degrees apart", (double)s_is.cal.dip_deg);
    s_pull = 0;
    s_world[1] *= 0.3;
    s_world[2] *= 0.3;
    step = routine(345, 70);
    check(step == ST_CAL_WEAK, "a third of the field: Weak field, %.0f uT", (double)s_is.cal.cal.field_ut);
    s_world[1] /= 0.3;
    s_world[2] /= 0.3;
    st_platform_setting("compass_cal", own, sizeof own);
    s_world[1] *= 2;
    s_world[2] *= 2;
    step = routine(345, 70);
    check(step == ST_CAL_STRONG && fabs((double)s_is.cal.cal.field_ut - 107) < 3, "twice the field: Strong field, %.0f uT",
          (double)s_is.cal.cal.field_ut);
    go(0, 0, 0, 0.1);
    check(fabs(s_is.compass.calibrated_ut - 53.5) < 1.5, "... the old calibration kept, %.0f uT", s_is.compass.calibrated_ut);
    st_motion_ask(ST_MOTION_CAL_SAVE);
    go(0, 0, 0, 0.1);
    check(fabs(s_is.compass.calibrated_ut - 107) < 3 && s_is.cal.step == ST_CAL_OFF, "... until Save: %.0f uT",
          s_is.compass.calibrated_ut);
    s_world[1] /= 2;
    s_world[2] /= 2;
}

static void the_module(void) {
    power_on(PRETEND_NONE);
    check(!s_is.compass.fitted && s_is.attitude.known && strcmp(s_is.source, "the station") == 0 && s_state == GNSS_MODULE_OTHER,
          "never fitted: the station's own sensor, no compass");
    power_on(PRETEND_OTHER);
    check(!s_is.compass.fitted && strcmp(s_is.source, "the station") == 0, "another chip at its address: the same");
    power_on(PRETEND_NO_COMPASS);
    check(!s_is.compass.fitted && s_state == GNSS_MODULE_NO_COMPASS && strcmp(s_is.source, "the station") == 0,
          "its magnetometer silent: the same, and known for what it is");

    pretend_module(PRETEND_FITTED);
    pretend_transfers = 0;
    gnss_module_start(&pretend_bus);
    const int whole = pretend_transfers;
    bool left = true;
    for (int n = 0; n < whole; n++) {
        pretend_module(PRETEND_FITTED);
        pretend_stops_after(n);
        left &= gnss_module_start(&pretend_bus) != GNSS_MODULE_OK;
    }
    check(left, "pulled out while it starts, at any of its %d transfers: not used, and the start ends", whole);

    power_on(PRETEND_FITTED);
    unsigned run = s_is.attitude.run;
    go(0, 60, 0, 1);
    pretend_stops_after(0);
    go(0, 0, 0, 0.18);
    check(s_is.attitude.run == run, "pulled out: 9 reads missed are waited for");
    go(0, 0, 0, 0.1);
    check(s_is.attitude.run == run + 1 && !s_is.compass.fitted && s_is.attitude.known, "... the tenth: the station's own sensor, its yaw afresh");
    power_on(PRETEND_FITTED);
    st_motion_ask(ST_MOTION_CAL);
    set_down(3.2);
    pretend_stops_after(0);
    go(0, 0, 50, 1);
    check(s_is.cal.step == ST_CAL_RESTARTED, "... in the routine: Sensor restarted");
    power_on(PRETEND_FITTED);
    s_world[1] *= 2;
    s_world[2] *= 2;
    st_platform_set_setting("gyro_zero", "1 2 3");
    const st_cal_step_t strong = routine(345, 70);
    s_world[1] /= 2;
    s_world[2] /= 2;
    pretend_stops_after(0);
    go(0, 0, 0, 0.3);
    st_motion_ask(ST_MOTION_CAL_SAVE);
    go(0, 0, 0, 0.1);
    char own[48] = "";
    st_platform_setting("gyro_zero", own, sizeof own);
    check(strong == ST_CAL_STRONG && s_is.cal.step == ST_CAL_RESTARTED && strcmp(own, "1 2 3") == 0,
          "... with a strong field waiting for Save: the same, nothing kept");
    st_platform_set_setting("gyro_zero", "0 0 0");
    power_on(PRETEND_FITTED);
    run = s_is.attitude.run;
    pretend_compass_stops(true);
    go(0, 0, 0, 1);
    check(s_is.compass.fitted && !s_is.compass.bearing_known, "its magnetometer stops: no bearing");
    go(0, 0, 0, 1.5);
    check(s_is.attitude.run == run + 1 && !s_is.compass.fitted, "... for 2 s: the station's own sensor");
}

static void the_pretend(void) {
    power_on(PRETEND_NONE);
    const int sets = s_sets;
    unsigned run = s_is.attitude.run;
    held(123, 0);
    go(0, 0, 0, 0.5);
    st_motion_pretend(250);
    go(0, 0, 0, 1.2);
    check(s_is.compass.fitted && !s_is.compass.calibrated && s_is.attitude.run == run + 1, "compass pretend: a module, not calibrated");
    check(routine(345, 70) == ST_CAL_PASS, "... its routine passes, steady to %.2f uT", (double)s_is.cal.cal.spread_ut);
    st_motion_pretend(250);
    held(123, 0);
    go(0, 0, 0, 1.5);
    check(fabs(off(s_is.compass.bearing_deg, 250)) < 3, "... this way is 250: %.1f", s_is.compass.bearing_deg);
    go(0, -60, 0, 1.5);
    go(0, 0, 0, 1.2);
    check(fabs(off(s_is.compass.bearing_deg, 340)) < 3, "... turned 90 to the right: %.1f", s_is.compass.bearing_deg);
    st_motion_ask(ST_MOTION_PRETEND_OFF);
    go(0, 0, 0, 0.1);
    check(!s_is.compass.fitted && strcmp(s_is.source, "the station") == 0 && s_sets == sets, "... off: as it was, nothing kept");
}

static void the_wind(void) {
    int64_t t = 1000000;
    st_wind_told(t, 2, 3, 290, 200);
    st_wind_t w = st_wind_in_use(t, 2);
    check(w.known && w.readings == 1 && fabs(w.from_deg - 290) < 0.01 && w.has_line, "the wind: the Kestrel's while it tells it");
    st_wind_t mine = {.speed_ms = 4, .gust_ms = 5, .from_deg = 77, .aimed_run = 3, .has_line = true, .line_deg = 50};
    st_wind_by_hand(&mine);
    for (int i = 1; i < 900; i++) {
        st_wind_told(t + i * 1000, 2 + i % 7, 5 + i % 7, 100 + i % 90, 200);
    }
    w = st_wind_in_use(t + 900000, 2);
    check(w.from_deg == 77 && w.speed_ms == 4 && w.aimed_run == 3 && w.readings == 0, "... aimed into, it stays through 899 readings");
    t += 900000;
    st_wind_taken(t, &(st_wind_t){.speed_ms = 1, .gust_ms = 2, .from_deg = 10, .has_line = true, .line_deg = 200});
    w = st_wind_in_use(t + 500, 2);
    check(w.from_deg == 10 && w.speed_ms == 1, "... Read takes the Kestrel's");
    st_wind_told(t + 1000, 6, 7, 30, 200);
    w = st_wind_in_use(t + 1000, 2);
    check(w.readings == 1 && fabs(w.from_deg - 30) < 0.01, "... and its next reading then changes it, as before");
    st_wind_by_hand(&mine);
    st_wind_follow();
    w = st_wind_in_use(t + 2000, 2);
    check(w.readings == 1 && fabs(w.from_deg - 30) < 0.01, "... the Kestrel picked on Weather: its last reading again");
}

int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "rules";
    if (strcmp(what, "fit") == 0) {
        static float m[4096][3];
        st_compass_cal_t c;
        char words[128];
        int n = 0;
        while (n < 4096 && scanf("%f %f %f", &m[n][0], &m[n][1], &m[n][2]) == 3) {
            n++;
        }
        const bool fits = st_compass_fit((const float (*)[3])m, n, &c);
        st_compass_words(&c, words, sizeof words);
        puts(fits ? words : "none");
        return 0;
    }
    if (strcmp(what, "bearing") == 0) {
        float m[3], u[3];
        double deg;
        while (scanf("%f %f %f %f %f %f", &m[0], &m[1], &m[2], &u[0], &u[1], &u[2]) == 6) {
            st_compass_bearing(m, u, &deg) ? printf("%.4f\n", deg) : puts("none");
        }
        return 0;
    }
    if (strcmp(what, "round") == 0) {                       /* lines "ms ax ay az gx gy gz new mx my mz": a real one again */
        st_cal_t c = {.step = ST_CAL_STAND, .cal = {.known = true, .shape = {1, 1, 1}}};
        float a[3], g[3], m[3];
        long long ms;
        int new;
        while (scanf("%lld %f %f %f %f %f %f %d %f %f %f", &ms, &a[0], &a[1], &a[2], &g[0], &g[1], &g[2], &new, &m[0],
                     &m[1], &m[2]) == 11 && st_cal_runs(c.step)) {
            st_cal_step(&c, &(st_cal_reading_t){ms, a, g, new ? m : NULL});
        }
        printf("step %d, offset %.2f %.2f %.2f, within %.1f degrees\n", (int)c.step, (double)c.cal.offset[0],
               (double)c.cal.offset[1], (double)c.cal.offset[2], (double)c.round_deg);
        return 0;
    }
    if (strcmp(what, "receiver") == 0) {
        return receiver_check();
    }
    srand(38);
    s_failed += receiver_check();
    the_routine();
    the_module();
    the_pretend();
    the_wind();
    printf("%s\n", s_failed ? "FAILED" : "all passed");
    return s_failed;
}
