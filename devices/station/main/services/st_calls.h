/*
 * The calls (35.16): where the shots went on each target against the drop the station gave, and the velocity that would
 * have put them on it. A call keeps the drop, the range, the angle and the air it was given in, so it stands whatever
 * comes after. Kept beside the match under its stage ("calls", by target), for the rifle in use then. In the screens'
 * task.
 */
#pragma once

#include <stdbool.h>

#include "st_data.h"

typedef enum { ST_CALL_NONE, ST_CALL_HIT, ST_CALL_LOW, ST_CALL_HIGH } st_called_t;

typedef struct {
    st_called_t call;
    double by;                  /* mil, how far low or high */
} st_call_t;

st_call_t st_call(int stage, const char *target);

/* Kept with the drop as it is given now, or taken away (ST_CALL_NONE); false when there is no drop to call against */
bool st_call_set(int stage, const char *target, st_call_t c);

/* How many there are in the match in use for the rifle in use, and on how many stages */
int st_calls_count(int *stages);

/* What the calls say of the rifle's velocity */
#define ST_CALLS_MAX 64
#define ST_CURVE 16
typedef struct {
    int n, stages;
    double range_m[ST_CALLS_MAX], off[ST_CALLS_MAX];    /* each call: where, and how high (+) or low (-) it went, mil */
    double was_ms, fits_ms;     /* the velocity in use, and the one the calls fit */
    double sure_ms;             /* how far off that may well be: the calls are read to about 0.1 mil */
    double curve_m[ST_CURVE], curve[ST_CURVE];          /* where shots go at the velocity they fit, held as now */
} st_truing_t;

/* Worked out from the match's calls; false with none, or without a rifle */
bool st_calls_fit(st_truing_t *out);

/* The same from one range: a group so many mil high (+) or low (-) of the drop given now */
bool st_calls_fit_one(double range_m, double off_mil, st_truing_t *out);

/* The nearest range at which one part in a hundred of velocity moves the drop by 0.1 mil: far enough to true at; 0 when
 * the rifle has none in its reach */
double st_calls_far_enough(void);
