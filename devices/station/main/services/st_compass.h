/*
 * The GNSS module's compass worked out (ADR-038): what the station's own iron does to the field, taken out by the unit's
 * calibration routine (ADR-025, ADR-026), and the bearing of the station's back. The unit's sensor does this by itself;
 * the module's two chips only give readings.
 *
 * Held to compass_sim.py on a PC (tools/compass). No ESP-IDF call; for one task (st_motion.c's). The station's frame: x
 * to the right of the screen, y up it, z out of it; it points with its back, -z.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A calibration: the field as read, less the offset, times the shape, is the field where the station stands */
typedef struct {
    bool known;
    float offset[3];            /* uT */
    float shape[6];             /* symmetric: xx, yy, zz, xy, xz, yz */
    float field_ut;             /* the strength it settled on */
    float spread_ut;            /* and how far the strength stayed from that as the station turned, RMS */
} st_compass_cal_t;

/* The most the strength may stay from it: more is no calibration (ADR-038's table of bearings) */
#define ST_COMPASS_STEADY_UT 2.5f
/* The most a bearing may be off as it turns upright: what the unit's are held to (ADR-025) */
#define ST_COMPASS_ROUND_DEG 20.0f

/* From readings all round; false when they do not make one (too few, or all of one side) */
bool st_compass_fit(const float (*mag)[3], int n, st_compass_cal_t *out);

/* A reading put right; as it is while there is no calibration */
void st_compass_correct(const st_compass_cal_t *cal, const float raw[3], float out[3]);
float st_compass_strength(const float mag[3]);

/* The bearing of the station's back from magnetic north, up being where gravity is not; false when it is held so far
 * up or down that it has none, as the unit takes it: within 20 degrees of straight up or down */
bool st_compass_bearing(const float mag[3], const float up[3], double *deg);
bool st_compass_upright(const float up[3]);

/* How good its bearings are, as the unit's: 3 High, 2 Medium, less Low */
int st_compass_accuracy(const st_compass_cal_t *cal);

/* As the settings keep it, and back; false when the words are no calibration */
void st_compass_words(const st_compass_cal_t *cal, char *out, size_t len);
bool st_compass_read(const char *words, st_compass_cal_t *out);

/* ---- the routine ------------------------------------------------------------------------------------------------- */

/* The unit's: set down for 3 s, then three full turns, each done at 330 degrees either way round; then judged once. Then
 * the station's own: stood where it is used, still for 3 s, and turned once more. What it stands on and beside is not what
 * it was held in, and the gyroscope says what the bearings should have done */
typedef enum {
    ST_CAL_OFF,
    ST_CAL_STILL,               /* set down: the gyroscope's zero too */
    ST_CAL_WHEEL,               /* a steering wheel: about the way out of the screen */
    ST_CAL_OVER,                /* a somersault: about its left-right axis */
    ST_CAL_DOOR,                /* a revolving door: about its long way up */
    ST_CAL_PASS,
    ST_CAL_STRONG,              /* a strong field: not kept unless the shooter says so */
    ST_CAL_UNSETTLED,           /* the compass and the motion sensor disagree; or no calibration comes of the readings */
    ST_CAL_UNSTEADY,            /* the field was another as it turned */
    ST_CAL_RESTARTED,           /* the sensor started again on the way */
    ST_CAL_WEAK,                /* less than the Earth's anywhere */
    ST_CAL_STAND,               /* stood upright, still: after the three turns, when they made a calibration */
    ST_CAL_ROUND,               /* and turned all the way round so */
} st_cal_step_t;

static inline bool st_cal_runs(st_cal_step_t step) {
    return (step >= ST_CAL_STILL && step <= ST_CAL_DOOR) || step == ST_CAL_STAND || step == ST_CAL_ROUND;
}

typedef struct {
    st_cal_step_t step;
    int percent;                /* of this step */
    bool moved;                 /* set down, and moved since */
    st_compass_cal_t cal;       /* once judged */
    float dip_deg;              /* how far the field's angle to gravity went as it turned, RMS; 0: no calibration */
    float round_deg;            /* the furthest a bearing was off in the last turn, once put right; 0: not turned */
    float zero[3];              /* the gyroscope's, from the set-down */
} st_cal_t;

/* One reading: g, degrees a second as read (the set-down gives their zero), uT (NULL: no new one) */
typedef struct {
    int64_t ms;
    const float *acc, *gyro, *mag;
} st_cal_reading_t;

void st_cal_begin(st_cal_t *c);
/* True when a step ends: the beep, and for 300 ms no reading of the field, which the speaker moves */
bool st_cal_step(st_cal_t *c, const st_cal_reading_t *r);
