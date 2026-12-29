/*
 * Aiming with the station, by the rifle unit's rules (its resolver_aim.c and ballistics.c; ADR-038). A stage's
 * directions share one frame: from north, or, with no north, from wherever the station's yaw started. The yaw counts among
 * them once a target of the stage has lined it up, until the motion sensor starts again. After that a target that has a
 * direction keeps it and lines the yaw up, and one that has none waits for one that has.
 *
 * No ESP-IDF call: it runs on a PC too. In the screens' task.
 */
#pragma once

#include <stdbool.h>

#include "st_data.h"

/* What Set does with a target (its place in the stage), or with the wind (ST_AIM_WIND) */
#define ST_AIM_WIND (-1)
typedef enum {
    ST_AIM_SET,         /* gives it the way the station points; the first of a stage starts its frame */
    ST_AIM_AS_BEFORE,   /* the yaw started afresh: this target keeps its direction, and lines the yaw up */
    ST_AIM_OTHER_FIRST, /* the same, and this one has no direction: the reference first */
    ST_AIM_NO_TARGET,   /* the wind, while no target has a direction and north is not known */
    ST_AIM_NO_WAY,      /* the way the station points is not known: no motion sensor, or, for the compass, held too flat */
} st_aim_t;
st_aim_t st_aim_what(const st_stage_t *st, int target);

/* The stage's reference: its first target with a direction; -1 while none has one */
int st_aim_reference(const st_stage_t *st);

/* The way the station points now, among the stage's directions; false when it can't be told */
bool st_aim_now(const st_stage_t *st, double *deg);

/* Set: done only for ST_AIM_SET and ST_AIM_AS_BEFORE */
bool st_aim_target(int stage, int target);
bool st_aim_wind(int stage);

/* By hand: a target's direction (from north where the stage's are, else right of the reference), and the wind's, as
 * degrees right of the reference's line */
void st_aim_type(int stage, int target, double deg);
void st_aim_wind_at(int stage, double right_deg);

/* North by hand: the way the station points is this bearing. The directions lined up with it turn as one */
void st_aim_north(double this_way_deg);

/* The wind in use as this stage takes it: from_deg among the stage's directions. A Kestrel's wind is on the same side
 * of the reference's line as it was of its own (as the unit takes it); while no target has a direction, has_line and
 * line_deg are the line it was read against, which the targets are then taken to be on */
st_wind_t st_aim_wind_for(const st_stage_t *st, st_wind_t w);

/* The bearing the wind in use is from, for a page with no stage; false when only its side of a line is known */
bool st_aim_wind_bearing(const st_wind_t *w, double *deg);
