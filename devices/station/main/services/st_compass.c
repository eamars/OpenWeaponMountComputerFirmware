#include "st_compass.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_platform.h"

#define PI 3.14159265358979
#define SCALE 50.0                          /* uT: keeps the fit's numbers near 1 */

/* The routine's limits, the unit's (compass_calibration_view.c) */
#define STILL_MS 3000
#define TURN_DEG 330.0f
#define QUIET_MS 300
#define EARTH_MIN_UT 20.0f
#define EARTH_MAX_UT 80.0f
#define MIN_READINGS 40                     /* 2 s of them */
/* ... and what stands for the unit's sensor being sure of itself: the spread (ADR-038's table), and the field keeping its
 * angle to gravity all the way round, which it does not when the two chips are not read the same way round */
#define HIGH_UT 1.0f
#define DIP_DEG 15.0f

/* ---- the fit ----------------------------------------------------------------------------------------------------- */

/* a x = b for n unknowns, a symmetric and solved in place; false when it has no answer */
static bool solve(double a[9][10], int n) {
    for (int c = 0; c < n; c++) {
        int p = c;
        for (int r = c + 1; r < n; r++) {
            p = fabs(a[r][c]) > fabs(a[p][c]) ? r : p;
        }
        if (fabs(a[p][c]) < 1e-9) {
            return false;
        }
        for (int k = 0; k <= n; k++) {
            const double t = a[c][k];
            a[c][k] = a[p][k];
            a[p][k] = t;
        }
        for (int r = 0; r < n; r++) {
            const double f = r == c ? 0 : a[r][c] / a[c][c];
            for (int k = c; f != 0 && k <= n; k++) {
                a[r][k] -= f * a[c][k];
            }
        }
    }
    for (int c = 0; c < n; c++) {
        a[c][n] /= a[c][c];
    }
    return true;
}

/* The symmetric matrix whose square is q, made of volume 1; false when q is no ellipsoid's */
static bool root_of(const double q[3][3], double root[3][3]) {
    double a[3][3], v[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    memcpy(a, q, sizeof a);
    for (int sweep = 0; sweep < 20; sweep++) {              /* Jacobi's turns: a to its own axes */
        for (int i = 0; i < 2; i++) {
            for (int j = i + 1; j < 3; j++) {
                if (fabs(a[i][j]) < 1e-14) {
                    continue;
                }
                const double th = 0.5 * atan2(2 * a[i][j], a[j][j] - a[i][i]), c = cos(th), s = sin(th);
                for (int k = 0; k < 3; k++) {
                    const double x = a[k][i], y = a[k][j];
                    a[k][i] = c * x - s * y;
                    a[k][j] = s * x + c * y;
                }
                for (int k = 0; k < 3; k++) {
                    const double x = a[i][k], y = a[j][k], vx = v[k][i], vy = v[k][j];
                    a[i][k] = c * x - s * y;
                    a[j][k] = s * x + c * y;
                    v[k][i] = c * vx - s * vy;
                    v[k][j] = s * vx + c * vy;
                }
            }
        }
    }
    if (a[0][0] <= 0 || a[1][1] <= 0 || a[2][2] <= 0) {
        return false;
    }
    const double w[3] = {sqrt(a[0][0]), sqrt(a[1][1]), sqrt(a[2][2])}, volume = cbrt(w[0] * w[1] * w[2]);
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            root[i][j] = 0;
            for (int k = 0; k < 3; k++) {
                root[i][j] += v[i][k] * w[k] * v[j][k] / volume;
            }
        }
    }
    return true;
}

/* An ellipsoid through the readings, by least squares: its middle is the offset, and the shape makes it a sphere of the
 * same volume (compass_sim.py, fit_ellipsoid) */
bool st_compass_fit(const float (*mag)[3], int n, st_compass_cal_t *out) {
    static ST_LARGE double a[9][10];
    double mean[3] = {0};
    memset(a, 0, sizeof a);
    memset(out, 0, sizeof *out);
    if (n < 20) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 3; k++) {
            mean[k] += mag[i][k] / n;
        }
    }
    for (int i = 0; i < n; i++) {
        const double x = (mag[i][0] - mean[0]) / SCALE, y = (mag[i][1] - mean[1]) / SCALE, z = (mag[i][2] - mean[2]) / SCALE;
        const double v[10] = {x * x, y * y, z * z, 2 * x * y, 2 * x * z, 2 * y * z, 2 * x, 2 * y, 2 * z, 1};
        for (int r = 0; r < 9; r++) {
            for (int c = 0; c < 10; c++) {
                a[r][c] += v[r] * v[c] / n;
            }
        }
    }
    if (!solve(a, 9)) {
        return false;
    }
    double q[3][3] = {{a[0][9], a[3][9], a[4][9]}, {a[3][9], a[1][9], a[5][9]}, {a[4][9], a[5][9], a[2][9]}};
    double m[9][10] = {{0}}, root[3][3];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            m[i][j] = q[i][j];
        }
        m[i][3] = -a[6 + i][9];
    }
    if (!solve(m, 3)) {
        return false;
    }
    const double o[3] = {m[0][3], m[1][3], m[2][3]};
    double k = 1;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            k += o[i] * q[i][j] * o[j];
        }
    }
    for (int i = 0; i < 9; i++) {
        q[i / 3][i % 3] /= k;
    }
    if (!root_of(q, root)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        out->offset[i] = (float)(o[i] * SCALE + mean[i]);
        out->shape[i] = (float)root[i][i];
    }
    out->shape[3] = (float)root[0][1];
    out->shape[4] = (float)root[0][2];
    out->shape[5] = (float)root[1][2];
    out->known = true;
    double sum = 0, squares = 0;
    for (int i = 0; i < n; i++) {
        float b[3];
        st_compass_correct(out, mag[i], b);
        const double s = st_compass_strength(b);
        sum += s;
        squares += s * s;
    }
    out->field_ut = (float)(sum / n);
    out->spread_ut = (float)sqrt(fmax(0, squares / n - sum / n * sum / n));
    return true;
}

void st_compass_correct(const st_compass_cal_t *cal, const float raw[3], float out[3]) {
    if (!cal->known) {
        memmove(out, raw, 3 * sizeof *out);
        return;
    }
    const float *s = cal->shape, x = raw[0] - cal->offset[0], y = raw[1] - cal->offset[1], z = raw[2] - cal->offset[2];
    out[0] = s[0] * x + s[3] * y + s[4] * z;
    out[1] = s[3] * x + s[1] * y + s[5] * z;
    out[2] = s[4] * x + s[5] * y + s[2] * z;
}

float st_compass_strength(const float mag[3]) {
    return sqrtf(mag[0] * mag[0] + mag[1] * mag[1] + mag[2] * mag[2]);
}

bool st_compass_upright(const float up[3]) {
    return up[0] * up[0] + up[1] * up[1] > 0.117f;      /* sin(20 degrees) squared, of a length of 1 */
}

bool st_compass_bearing(const float mag[3], const float up[3], double *deg) {
    /* east is the field crossed with up, north is up crossed with east; the back is -z */
    const float e[3] = {mag[1] * up[2] - mag[2] * up[1], mag[2] * up[0] - mag[0] * up[2], mag[0] * up[1] - mag[1] * up[0]};
    const float north_z = up[0] * e[1] - up[1] * e[0];
    if (!st_compass_upright(up) || (e[0] == 0 && e[1] == 0 && e[2] == 0)) {
        return false;
    }
    *deg = fmod(atan2(-(double)e[2], -(double)north_z) * 180 / PI + 360, 360);
    return true;
}

int st_compass_accuracy(const st_compass_cal_t *cal) {
    return !cal->known ? 0 : cal->spread_ut <= HIGH_UT ? 3 : cal->spread_ut <= ST_COMPASS_STEADY_UT ? 2 : 1;
}

void st_compass_words(const st_compass_cal_t *cal, char *out, size_t len) {
    const float *o = cal->offset, *s = cal->shape;
    snprintf(out, len, "%.2f %.2f %.2f %.4f %.4f %.4f %.4f %.4f %.4f %.1f %.2f", (double)o[0], (double)o[1], (double)o[2],
             (double)s[0], (double)s[1], (double)s[2], (double)s[3], (double)s[4], (double)s[5], (double)cal->field_ut,
             (double)cal->spread_ut);
}

bool st_compass_read(const char *words, st_compass_cal_t *out) {
    float *o = out->offset, *s = out->shape;
    memset(out, 0, sizeof *out);
    out->known = sscanf(words, "%f %f %f %f %f %f %f %f %f %f %f", &o[0], &o[1], &o[2], &s[0], &s[1], &s[2], &s[3], &s[4],
                        &s[5], &out->field_ut, &out->spread_ut) == 11 && s[0] > 0 && s[1] > 0 && s[2] > 0;
    return out->known;
}

/* ---- the routine ------------------------------------------------------------------------------------------------- */

#define KEPT 2048                           /* readings: 100 s of them, then every second one, and so on */
typedef struct {
    float mag[KEPT][3], up[KEPT][3];
} kept_t;
static kept_t *s_kept;                      /* asked for at the first routine: a station with no module has none */
static int s_n, s_every, s_skipped;
static int64_t s_last_ms, s_still_ms, s_quiet_ms;
static float s_turned, s_sum[3];
static int s_sums;

static void next(st_cal_t *c, st_cal_step_t step, int64_t ms) {
    c->step = step;
    c->percent = 0;
    s_turned = 0;
    s_quiet_ms = ms + QUIET_MS;
    s_still_ms = 0;
    c->moved = false;
}

void st_cal_begin(st_cal_t *c) {
    if (!s_kept) {
        s_kept = st_platform_big(sizeof *s_kept);
    }
    memset(c, 0, sizeof *c);
    c->step = ST_CAL_STILL;
    s_n = s_skipped = s_sums = 0;
    s_every = 1;
    s_last_ms = s_still_ms = 0;
    memset(s_sum, 0, sizeof s_sum);
}

static void keep(const float mag[3], const float up[3]) {
    if (++s_skipped < s_every || !s_kept) {
        return;
    }
    s_skipped = 0;
    if (s_n == KEPT) {                                      /* turned slowly: half of them do as well */
        for (int i = 0; i < KEPT / 2; i++) {
            memcpy(s_kept->mag[i], s_kept->mag[2 * i], sizeof s_kept->mag[0]);
            memcpy(s_kept->up[i], s_kept->up[2 * i], sizeof s_kept->up[0]);
        }
        s_n /= 2;
        s_every *= 2;
    }
    memcpy(s_kept->mag[s_n], mag, sizeof s_kept->mag[0]);
    memcpy(s_kept->up[s_n], up, sizeof s_kept->up[0]);
    s_n++;
}

/* How far the field's angle to gravity went as the station turned, degrees RMS */
static double dip_spread(const st_compass_cal_t *cal) {
    double sum = 0, squares = 0;
    for (int i = 0; i < s_n; i++) {
        float b[3];
        st_compass_correct(cal, s_kept->mag[i], b);
        const float *u = s_kept->up[i], s = st_compass_strength(b);
        const double in = s > 0 ? (double)((b[0] * u[0] + b[1] * u[1] + b[2] * u[2]) / s) : 0;
        const double d = asin(in > 1 ? 1 : in < -1 ? -1 : in) * 180 / PI;
        sum += d;
        squares += d * d;
    }
    return sqrt(fmax(0, squares / s_n - sum / s_n * sum / s_n));
}

/* Once, after the third turn. The place first, then the turning: metal spoils the angle to gravity as well, and turning
 * again beside it would not help */
static st_cal_step_t judged(st_cal_t *c) {
    st_compass_cal_t *cal = &c->cal;
    if (!s_kept || s_n < MIN_READINGS || !st_compass_fit((const float (*)[3])s_kept->mag, s_n, cal)) {
        return ST_CAL_UNSETTLED;
    }
    c->dip_deg = (float)dip_spread(cal);
    return cal->field_ut > EARTH_MAX_UT ? ST_CAL_STRONG : cal->field_ut < EARTH_MIN_UT ? ST_CAL_WEAK :
           cal->spread_ut > ST_COMPASS_STEADY_UT ? ST_CAL_UNSTEADY : c->dip_deg > DIP_DEG ? ST_CAL_UNSETTLED : ST_CAL_PASS;
}

/* ---- the last turn ----------------------------------------------------------------------------------------------- */

/* By the way it was turned, 10 degrees each, so that a rest on the way weighs no more than the rest of the turn */
#define WAYS 36
#define WAYS_MIN 24
static struct {
    float fwd, right, c, s;
    int n;
} s_way[WAYS];
static int s_ways;
static float s_fwd[3], s_right[3];          /* level, the way its back points and to the right of it: its own axes */

static void round_begin(void) {
    memset(s_way, 0, sizeof s_way);
    s_ways = 0;
}

static void round_keep(const st_compass_cal_t *cal, const float mag[3], const float up[3]) {
    float b[3];
    st_compass_correct(cal, mag, b);
    const float level = sqrtf(1 - fminf(up[2] * up[2], 0.99f));
    for (int i = 0; i < 3; i++) {
        s_fwd[i] = ((i == 2 ? -1.0f : 0.0f) + up[2] * up[i]) / level;
    }
    s_right[0] = s_fwd[1] * up[2] - s_fwd[2] * up[1];
    s_right[1] = s_fwd[2] * up[0] - s_fwd[0] * up[2];
    s_right[2] = s_fwd[0] * up[1] - s_fwd[1] * up[0];
    const int i = ((int)floorf(s_turned / (360.0f / WAYS)) % WAYS + WAYS) % WAYS;
    s_ways += s_way[i].n++ == 0;
    s_way[i].fwd += b[0] * s_fwd[0] + b[1] * s_fwd[1] + b[2] * s_fwd[2];
    s_way[i].right += b[0] * s_right[0] + b[1] * s_right[1] + b[2] * s_right[2];
    s_way[i].c += cosf(s_turned * (float)PI / 180);
    s_way[i].s += sinf(s_turned * (float)PI / 180);
}

/* The field stands still in the world as the station turns, what is fixed to it turns with it: that is taken into the
 * offset. Only what lies level can be told so, and only that turns a bearing */
static st_cal_step_t round_judged(st_cal_t *c) {
    double a[9][10] = {{0}}, m[9][10] = {{0}};
    for (int i = 0; i < WAYS; i++) {
        const float n = (float)s_way[i].n;
        if (n == 0) {
            continue;
        }
        const double co = (double)(s_way[i].c / n), si = (double)(s_way[i].s / n);
        const double row[2][5] = {{1, 0, co, si, (double)(s_way[i].fwd / n)}, {0, 1, -si, co, (double)(s_way[i].right / n)}};
        for (int k = 0; k < 2; k++) {
            for (int r = 0; r < 4; r++) {
                for (int q = 0; q < 5; q++) {
                    a[r][q] += row[k][r] * row[k][q] / WAYS;
                }
            }
        }
    }
    if (!solve(a, 4)) {
        return ST_CAL_UNSETTLED;
    }
    const double fwd = a[0][4], right = a[1][4], north = atan2(a[3][4], a[2][4]);
    for (int i = 0; i < WAYS; i++) {
        if (s_way[i].n > 0) {
            const float n = (float)s_way[i].n;
            const double is = -atan2((double)(s_way[i].right / n) - right, (double)(s_way[i].fwd / n) - fwd);
            const double off = remainder(is - atan2((double)s_way[i].s, (double)s_way[i].c) + north, 2 * PI) * 180 / PI;
            c->round_deg = fmaxf(c->round_deg, (float)fabs(off));
        }
    }
    const float *s = c->cal.shape;              /* the offset is taken off before the shape */
    const double shape[3][3] = {{(double)s[0], (double)s[3], (double)s[4]}, {(double)s[3], (double)s[1], (double)s[5]},
                                {(double)s[4], (double)s[5], (double)s[2]}};
    for (int i = 0; i < 3; i++) {
        memcpy(m[i], shape[i], sizeof shape[i]);
        m[i][3] = fwd * (double)s_fwd[i] + right * (double)s_right[i];
    }
    if (!solve(m, 3)) {
        return ST_CAL_UNSETTLED;
    }
    for (int i = 0; i < 3; i++) {
        c->cal.offset[i] += (float)m[i][3];
    }
    return c->round_deg > ST_COMPASS_ROUND_DEG ? ST_CAL_UNSTEADY : ST_CAL_PASS;
}

/* On a table and nowhere else: a hand, however steady, turns it by more than this */
#define HAND_DPS 0.6f
static bool still(st_cal_t *c, const st_cal_reading_t *r, bool held_so) {
    bool moved = !held_so;
    for (int i = 0; i < 3 && s_sums > 0; i++) {
        moved |= fabsf(r->gyro[i] - s_sum[i] / (float)s_sums) > HAND_DPS;
    }
    if (moved || !s_still_ms) {
        c->moved |= s_still_ms && r->ms - s_still_ms > QUIET_MS;
        s_still_ms = r->ms;
        s_sums = 0;
        memset(s_sum, 0, sizeof s_sum);
    }
    for (int i = 0; i < 3; i++) {
        s_sum[i] += r->gyro[i];
    }
    s_sums++;
    c->percent = (int)((r->ms - s_still_ms) * 100 / STILL_MS);
    if (c->percent < 100) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        c->zero[i] = s_sum[i] / (float)s_sums;
    }
    return true;
}

/* Stood upright, still, then turned: tipped over on the way, it is stood up again */
static bool last_turn(st_cal_t *c, const st_cal_reading_t *r, float dt) {
    const float g = st_compass_strength(r->acc);
    const float up[3] = {r->acc[0] / g, r->acc[1] / g, r->acc[2] / g};
    const bool upright = g > 0.5f && g < 1.5f && fabsf(up[1]) > 0.7f;       /* either way up: Settings, Upside down */
    if (c->step == ST_CAL_STAND) {
        if (!still(c, r, upright)) {
            return false;
        }
        next(c, ST_CAL_ROUND, r->ms);
        round_begin();
        return true;
    }
    if (!upright) {
        next(c, ST_CAL_STAND, r->ms);
        c->moved = true;
        return false;
    }
    for (int i = 0; i < 3; i++) {
        s_turned -= (r->gyro[i] - c->zero[i]) * up[i] * dt;                 /* clockwise from above */
    }
    if (r->mag && r->ms >= s_quiet_ms) {
        round_keep(&c->cal, r->mag, up);
    }
    const float done = fminf(fabsf(s_turned) * 100 / TURN_DEG, (float)s_ways * 100 / WAYS_MIN);     /* too fast: go on */
    c->percent = done > 100 ? 100 : (int)done;
    if (done < 100) {
        return false;
    }
    next(c, round_judged(c), r->ms);
    return true;
}

bool st_cal_step(st_cal_t *c, const st_cal_reading_t *r) {
    const float dt = s_last_ms && r->ms - s_last_ms < 200 ? (float)(r->ms - s_last_ms) / 1000 : 0;
    s_last_ms = r->ms;
    if (c->step == ST_CAL_STILL) {
        if (still(c, r, true)) {
            next(c, ST_CAL_WHEEL, r->ms);
            return true;
        }
        return false;
    }
    if (c->step == ST_CAL_STAND || c->step == ST_CAL_ROUND) {
        return last_turn(c, r, dt);
    }
    if (c->step < ST_CAL_WHEEL || c->step > ST_CAL_DOOR) {
        return false;
    }
    static const int AXES[] = {2, 0, 1};
    const int axis = AXES[c->step - ST_CAL_WHEEL];
    s_turned += (r->gyro[axis] - c->zero[axis]) * dt;
    const float g = st_compass_strength(r->acc);
    if (r->mag && r->ms >= s_quiet_ms && g > 0.5f && g < 1.5f) {
        keep(r->mag, (const float[3]){r->acc[0] / g, r->acc[1] / g, r->acc[2] / g});
    }
    const float done = fabsf(s_turned) * 100 / TURN_DEG;
    c->percent = done > 100 ? 100 : (int)done;
    if (done < 100) {
        return false;
    }
    next(c, c->step + 1, r->ms);
    if (c->step == ST_CAL_PASS) {
        const st_cal_step_t is = judged(c);
        next(c, is == ST_CAL_PASS ? ST_CAL_STAND : is, r->ms);
    }
    return true;
}
