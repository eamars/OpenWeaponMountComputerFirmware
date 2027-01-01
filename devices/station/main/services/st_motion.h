/*
 * Where the station points and how it is held, from its motion sensor (ADR-035, ADR-038): the Tab5's own, or the GNSS
 * module's with its compass. A source is taken whole or not at all, the first that starts; one that stops answering
 * gives its place to the next, and that is a start of the sensor like any other: the yaw has another zero.
 *
 * No ESP-IDF call: a PC runs it too (tools/compass). One task calls st_motion_step (the board's, 50 times a second) and
 * hands on what it gives; any task may ask (st_motion_ask), done at the next step.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "st_compass.h"
#include "st_platform.h"

/* In the station's frame (st_compass.h): g, degrees a second, uT */
typedef struct {
    const char *name;                       /* as Settings says it */
    const char *zero;                       /* the setting that keeps its gyroscope's zero */
    bool compass;
    bool (*start)(void);
    bool (*read)(float acc[3], float gyro[3], float mag[3], bool *mag_new);     /* mag only with a compass */
} st_motion_source_t;

/* What a step gives */
typedef struct {
    const char *source;                     /* its name; "" for none */
    st_attitude_t attitude;
    st_compass_t compass;
    st_cal_t cal;                           /* the calibration's routine, ST_CAL_OFF while none is asked for */
    bool zeroing;                           /* the gyroscope's zero is being taken (Settings) */
    bool beep;                              /* a step of the routine ended */
    float acc[3], gyro[3], mag[3], zero[3]; /* as read, for a test */
} st_motion_t;

/* Takes the first source that starts */
void st_motion_start(const st_motion_source_t *sources, int n);
void st_motion_step(int64_t ms, st_motion_t *out);

typedef enum {
    ST_MOTION_ZERO,                         /* the gyroscope's zero, held still for 2 s */
    ST_MOTION_CAL,                          /* the compass's routine, from its start; the zero of the sensor behind too */
    ST_MOTION_CAL_SAVE,                     /* keep what it found in a strong field */
    ST_MOTION_CAL_END,                      /* the routine left */
    ST_MOTION_PRETEND_OFF,
    ST_MOTION_ASKS
} st_motion_ask_t;
void st_motion_ask(st_motion_ask_t what);

/* For a test with no module: the Tab5's own sensor, with the field a module's compass would read made up from how it is
 * turned, the station pointing at this bearing now. Nothing of it is kept: its calibration is gone at the next start */
void st_motion_pretend(double bearing_deg);
