#include "st_motion.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define PI 3.14159265f
#define CAL_SETTING "compass_cal"
#define FAILS_MAX 10                            /* reads in a row a source with another behind it may miss */
#define MAG_QUIET_MS 2000                       /* a compass with no new reading this long does not answer */
#define SECOND 20                               /* the field's readings in one */

static const st_motion_source_t *s_sources;
static int s_n, s_at;                           /* the source in use, s_n for none */
static st_motion_t s_now;
static float s_zero[3];
static int s_fails;
static int64_t s_last_ms, s_mag_ms;
static st_compass_cal_t s_cal;
static st_compass_cal_t s_pretend_cal;          /* the pretend one's, never kept in the settings */

/* The gyroscope's zero being taken: held still, from 2 s of it */
static float s_still_sum[3];
static int s_still_n;

/* The sensor behind the one in use, its zero taken in the routine's set-down too: started once the station has lain still
 * for a while, as starting one takes the board 0.4 s, in which a turn would be missed */
#define SPARE_PERCENT 30
#define SPARE_SKIP 10                           /* its first readings, 0.2 s */
#define SPARE_MIN 50
static float s_spare_sum[3];
static int s_spare_n, s_spare_percent;
static enum { SPARE_OFF, SPARE_ON, SPARE_SILENT } s_spare;

/* The yaw's zero as a bearing, by the compass: each new reading's, over the last second (compass_sim.py: 2 readings of
 * a hand that sways would be 3 degrees worse) */
static float s_north[SECOND][2];
static int s_north_n, s_north_at;

static volatile bool s_asked[ST_MOTION_ASKS];
static volatile float s_pretend_at;
static volatile bool s_pretend_asked;           /* set after it */
static bool s_pretending;
static float s_pretend_north[3];                /* magnetic north in the station's frame, turned with its gyroscope */
static uint32_t s_random = 1;

void st_motion_ask(st_motion_ask_t what) {
    s_asked[what] = true;
}

void st_motion_pretend(double bearing_deg) {
    s_pretend_at = (float)bearing_deg;
    s_pretend_asked = true;
}

static bool has_compass(void) {
    return s_at < s_n && (s_sources[s_at].compass || s_pretending);
}

/* A start of the sensor: another zero for the yaw, and a routine under way has ended */
static void started(void) {
    char words[128];
    s_now.attitude = (st_attitude_t){.run = s_now.attitude.run + 1};
    s_now.compass = (st_compass_t){.fitted = has_compass()};
    s_now.source = s_at == s_n ? "" : s_pretending ? "a pretend GNSS module" : s_sources[s_at].name;
    if ((s_now.cal.step >= ST_CAL_STILL && s_now.cal.step <= ST_CAL_DOOR) || s_now.cal.step == ST_CAL_STRONG) {
        s_now.cal.step = ST_CAL_RESTARTED;      /* what waits for Save too: it is not this sensor's */
    }
    s_spare_n = 0;
    s_fails = s_still_n = s_north_n = s_north_at = 0;
    s_last_ms = s_mag_ms = 0;
    s_now.zeroing = false;
    memset(s_zero, 0, sizeof s_zero);
    if (s_at < s_n && st_platform_setting(s_sources[s_at].zero, words, sizeof words)) {
        sscanf(words, "%f %f %f", &s_zero[0], &s_zero[1], &s_zero[2]);
    }
    s_cal = s_pretending ? s_pretend_cal : (st_compass_cal_t){0};
    if (has_compass() && !s_pretending && st_platform_setting(CAL_SETTING, words, sizeof words)) {
        st_compass_read(words, &s_cal);
    }
}

static void take_from(int i) {
    for (s_at = i; s_at < s_n && !s_sources[s_at].start(); s_at++) {
    }
    s_spare = SPARE_OFF;
    started();
}

void st_motion_start(const st_motion_source_t *sources, int n) {
    s_sources = sources;
    s_n = n;
    take_from(0);
}

/* ---- the pretend compass ------------------------------------------------------------------------------------------ */

static float noise(float ut) {                  /* even, of that RMS; nothing depends on more */
    s_random = s_random * 1664525u + 1013904223u;
    return ((float)(s_random >> 8) / 8388608.0f - 1.0f) * ut * 1.732f;
}

static void cross(const float a[3], const float b[3], float out[3]) {
    const float r[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    memcpy(out, r, sizeof r);
}

/* Square to up, of length 1 */
static void level(float v[3], const float up[3]) {
    const float d = v[0] * up[0] + v[1] * up[1] + v[2] * up[2];
    for (int i = 0; i < 3; i++) {
        v[i] -= d * up[i];
    }
    const float n = st_compass_strength(v);
    for (int i = 0; i < 3; i++) {
        v[i] /= n > 0.001f ? n : 1;
    }
}

/* The way the back points becomes the bearing asked for: north is that far to the left of it */
static void pretend_start(const float up[3], float bearing_deg) {
    float back[3] = {0, 0, -1}, right[3];
    if (!st_compass_upright(up)) {
        back[1] = 1;                            /* lying down: the way its top points */
        back[2] = 0;
    }
    level(back, up);
    cross(back, up, right);
    const float b = bearing_deg * PI / 180;
    for (int i = 0; i < 3; i++) {
        s_pretend_north[i] = cosf(b) * back[i] - sinf(b) * right[i];
    }
}

/* Auckland's field, up out of the ground there (compass_sim.py), and the station's iron as one published Tab5 with its
 * module had it */
static void pretend_field(const float up[3], const float w[3], float dt, float mag[3]) {
    float turn[3];
    cross(w, s_pretend_north, turn);            /* what stands still in the world turns against the station */
    for (int i = 0; i < 3; i++) {
        s_pretend_north[i] -= turn[i] * dt * PI / 180;
    }
    level(s_pretend_north, up);
    for (int i = 0; i < 3; i++) {
        mag[i] = 24.4f * s_pretend_north[i] + 47.6f * up[i];
    }
    mag[0] = mag[0] * 0.98f + 0.02f * mag[1] + 36 + noise(0.3f);
    mag[1] = mag[1] * 1.03f + 0.02f * mag[0] + 36 + noise(0.3f);
    mag[2] = mag[2] * 0.98f + 18 + noise(0.3f);
}

/* ---- a reading ---------------------------------------------------------------------------------------------------- */

static void store_zero(const char *name, const float zero[3]) {
    char words[48];
    snprintf(words, sizeof words, "%.3f %.3f %.3f", (double)zero[0], (double)zero[1], (double)zero[2]);
    st_platform_set_setting(name, words);
}

static void keep_zero(const float zero[3]) {
    memcpy(s_zero, zero, sizeof s_zero);
    if (!s_pretending) {
        store_zero(s_sources[s_at].zero, zero);
    }
}

static void take_zero(const float g[3]) {
    for (int i = 0; i < 3 && s_still_n > 0; i++) {
        if (fabsf(g[i] - s_still_sum[i] / (float)s_still_n) > 2.0f) {       /* moved: start again */
            s_still_n = 0;
        }
    }
    for (int i = 0; i < 3; i++) {
        s_still_sum[i] = (s_still_n ? s_still_sum[i] : 0) + g[i];
    }
    if (++s_still_n >= 100) {
        const float n = (float)s_still_n;
        keep_zero((const float[3]){s_still_sum[0] / n, s_still_sum[1] / n, s_still_sum[2] / n});
        s_now.zeroing = false;
        s_still_n = 0;
    }
}

static void tell_cal(void) {
    s_now.compass.calibrated = s_cal.known;
    s_now.compass.calibrated_ut = (double)s_cal.field_ut;
    s_now.compass.accuracy = st_compass_accuracy(&s_cal);
}

/* The compass now, and its bearing carried by the gyroscope: the yaw, and what the last second says its zero is */
static void compass_step(int64_t ms, const float up[3], const float *mag) {
    st_compass_t *c = &s_now.compass;
    c->upright = st_compass_upright(up);
    tell_cal();
    if (!c->upright) {
        s_north_n = s_north_at = 0;
    }
    double deg;
    float field[3];
    if (mag) {
        s_mag_ms = ms;
        st_compass_correct(&s_cal, mag, field);
        c->field_ut = (double)st_compass_strength(field);
        if (c->upright && st_compass_bearing(field, up, &deg)) {
            const float z = (float)(deg - s_now.attitude.yaw_deg) * PI / 180;
            s_north[s_north_at][0] = sinf(z);
            s_north[s_north_at][1] = cosf(z);
            s_north_at = (s_north_at + 1) % SECOND;
            s_north_n += s_north_n < SECOND;
        }
    }
    float s = 0, k = 0;
    for (int i = 0; i < s_north_n; i++) {
        s += s_north[i][0];
        k += s_north[i][1];
    }
    c->bearing_known = s_north_n >= SECOND / 2 && ms - s_mag_ms < 500;
    c->bearing_deg = fmod((double)(atan2f(s, k) * 180 / PI) + s_now.attitude.yaw_deg + 720, 360);
}

static void spare_step(void) {
    const int percent = s_now.cal.percent;
    float a[3], g[3], m[3];
    bool mag_new;
    if (percent < s_spare_percent || percent < SPARE_PERCENT) {         /* moved, or another routine: from its start */
        s_spare_n = 0;
        memset(s_spare_sum, 0, sizeof s_spare_sum);
    }
    s_spare_percent = percent;
    if (s_at + 1 >= s_n || percent < SPARE_PERCENT) {
        return;
    }
    if (s_spare == SPARE_OFF) {
        s_spare = s_sources[s_at + 1].start() ? SPARE_ON : SPARE_SILENT;
    }
    if (s_spare == SPARE_ON && s_sources[s_at + 1].read(a, g, m, &mag_new) && ++s_spare_n > SPARE_SKIP) {
        for (int i = 0; i < 3; i++) {
            s_spare_sum[i] += g[i];
        }
    }
}

static void spare_save(void) {
    const float n = (float)(s_spare_n - SPARE_SKIP);
    if (n >= SPARE_MIN) {
        store_zero(s_sources[s_at + 1].zero, (const float[3]){s_spare_sum[0] / n, s_spare_sum[1] / n, s_spare_sum[2] / n});
    }
}

/* The routine: what it has learnt is the calibration once it passes, or the shooter keeps it in a strong field */
static void cal_save(void) {
    char words[128];
    s_cal = s_now.cal.cal;
    keep_zero(s_now.cal.zero);
    spare_save();
    if (s_pretending) {
        s_pretend_cal = s_cal;
    } else {
        st_compass_words(&s_cal, words, sizeof words);
        st_platform_set_setting(CAL_SETTING, words);
    }
    s_north_n = s_north_at = 0;                 /* the bearings before it do not count */
    tell_cal();                                 /* with the pass, not a step later: the page shows both */
}

/* Asked since the last step: once */
static bool ask(st_motion_ask_t what) {
    const bool is = s_asked[what];
    s_asked[what] = false;
    return is;
}

static void asked(void) {
    if (ask(ST_MOTION_ZERO) && s_at < s_n) {
        s_now.zeroing = true;
        s_still_n = 0;
    }
    if (ask(ST_MOTION_CAL_SAVE) && s_now.cal.step == ST_CAL_STRONG) {
        cal_save();
        s_now.cal.step = ST_CAL_OFF;
    }
    if (ask(ST_MOTION_CAL_END)) {
        s_now.cal.step = ST_CAL_OFF;
    }
    if (ask(ST_MOTION_CAL) && has_compass()) {
        st_cal_begin(&s_now.cal);
        s_spare_n = 0;
        s_spare = s_spare == SPARE_SILENT ? SPARE_OFF : s_spare;        /* asked again */
    }
    if (ask(ST_MOTION_PRETEND_OFF) && s_pretending) {
        s_pretending = false;
        started();
    }
}

void st_motion_step(int64_t ms, st_motion_t *out) {
    float a[3], g[3], mag[3] = {0};
    bool mag_new = false;
    asked();
    s_now.beep = false;
    if (s_at < s_n && !s_sources[s_at].read(a, g, mag, &mag_new)) {
        /* the last one is waited for; one with another behind it, not long */
        if (++s_fails >= FAILS_MAX && s_at + 1 < s_n) {
            take_from(s_at + 1);
        }
        *out = s_now;
        return;
    }
    s_fails = 0;
    const float n = s_at < s_n ? st_compass_strength(a) : 0;
    if (n < 0.5f || n > 1.5f) {                 /* no sensor; or shaken: no reading of gravity now */
        *out = s_now;
        return;
    }
    const float dt = s_last_ms ? fminf((float)(ms - s_last_ms) / 1000, 0.1f) : 0.02f;
    s_last_ms = ms;
    const float up[3] = {a[0] / n, a[1] / n, a[2] / n};
    if (s_now.zeroing) {
        take_zero(g);
    }
    const float w[3] = {g[0] - s_zero[0], g[1] - s_zero[1], g[2] - s_zero[2]};
    const bool still = fabsf(w[0]) < 1.0f && fabsf(w[1]) < 1.0f && fabsf(w[2]) < 1.0f && fabsf(n - 1.0f) < 0.05f;
    /* the back of the station points out of the screen's far side, -z: its inclination up from level */
    s_now.attitude.inclination_deg = (double)(asinf(up[2] > 1 ? -1 : up[2] < -1 ? 1 : -up[2]) * 180 / PI);
    /* clockwise seen from above: against the rotation about up */
    const float yaw_rate = -(w[0] * up[0] + w[1] * up[1] + w[2] * up[2]);
    s_now.attitude.known = true;
    if (!still) {
        s_now.attitude.yaw_deg = fmod(s_now.attitude.yaw_deg + (double)(yaw_rate * dt) + 360.0, 360.0);
    }
    if (s_pretend_asked) {
        s_pretend_asked = false;
        s_pretending = !s_sources[s_at].compass;            /* never in a module's place */
        pretend_start(up, s_pretend_at);
        started();
        *out = s_now;
        return;
    }
    static int64_t pretend_ms;
    if (s_pretending) {
        pretend_field(up, still ? (const float[3]){0} : w, dt, mag);     /* the yaw stands still then too */
        mag_new = ms - pretend_ms >= 50;
        pretend_ms = mag_new ? ms : pretend_ms;
    }
    if (has_compass()) {
        s_mag_ms = s_mag_ms ? s_mag_ms : ms;
        compass_step(ms, up, mag_new ? mag : NULL);
        if (ms - s_mag_ms > MAG_QUIET_MS && s_at + 1 < s_n) {
            take_from(s_at + 1);
            *out = s_now;
            return;
        }
        if (s_now.cal.step >= ST_CAL_STILL && s_now.cal.step <= ST_CAL_DOOR) {
            s_now.beep = st_cal_step(&s_now.cal, &(st_cal_reading_t){ms, a, g, mag_new ? mag : NULL});
            if (s_now.cal.step == ST_CAL_STILL) {
                spare_step();
            }
            if (s_now.cal.step == ST_CAL_PASS) {
                cal_save();
            }
        }
    }
    memcpy(s_now.acc, a, sizeof a);
    memcpy(s_now.gyro, g, sizeof g);
    memcpy(s_now.mag, mag, sizeof mag);
    memcpy(s_now.zero, s_zero, sizeof s_zero);
    *out = s_now;
}
