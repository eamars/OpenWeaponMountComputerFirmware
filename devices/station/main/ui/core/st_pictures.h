/*
 * The station's pictures (35.3): drawn, not built of objects. Each sits on a panel, a lighter shade of the page
 * (35.18), so it never looks like a button or a choice.
 */
#pragma once

#include <stdbool.h>

#include "lvgl.h"
#include "st_platform.h"

/* A panel at a place; the picture goes inside it */
lv_obj_t *st_panel(lv_obj_t *parent, int x, int y, int w, int h);

/* A target on From above: where it is from the shooter */
typedef struct {
    char id[12];
    double range_m;
    double bearing_deg;
} st_mark_t;

typedef struct {
    st_mark_t marks[32];
    int n;
    double ref_deg;             /* T1's line: up the picture */
    bool wind_known;
    double wind_from_deg;
    bool north;                 /* north known: the N drawn, its way from ref_deg */
    bool needle;                /* the station's live direction while aiming */
    st_mark_t aim;
} st_above_t;

/* The stage from above, down T1's line, as the unit's From above: each target placed, the wind coming in, north */
void st_from_above(lv_obj_t *panel, const st_above_t *what);

/* Where the wind is from, as the clock at the reference target `ref` (the first with a direction, as the matchbook
 * names it): a ring round the shooter, its line at 12, the hours on the ring. The
 * ring is the control: a press or a drag picks the hour (0:30 steps), and `picked` is called with the clock in
 * degrees (0 down T1's line, clockwise). */
void st_wind_ring(lv_obj_t *panel, const char *ref, double clock_deg, void (*picked)(double clock_deg));

/* Where the wind came from, north up: each reading a dot at its bearing, as far out as it was strong; those in the
 * window in use solid, older ones faint; the average the orange line. It never joins readings. */
void st_wind_dial(lv_obj_t *panel, const st_reading_t *r, int n, double window_min, bool mean_known, double mean_from);

/* How the station is held and turned for its compass (35.33), as the unit's pictures: set down on a table, then turned
 * about each of its axes, and stood up; round it a ring, filling. The ring's percent may change while it stands */
typedef enum { ST_TURN_NONE, ST_TURN_WHEEL, ST_TURN_OVER, ST_TURN_DOOR, ST_TURN_STAND } st_turn_t;
void st_turn_picture(lv_obj_t *panel, st_turn_t turn, int percent);
void st_turn_percent(lv_obj_t *panel, int percent);

/* The field's strength (35.33): under its name its uT and the unit's word for it, Clear, Some or Strong; beside them the
 * Earth's range on a bar, and a mark where it reads. 96 high */
void st_field_gauge(lv_obj_t *parent, int x, int y, int w, const char *name, double ut);

/* Speed over the last ten minutes: a meter's every second as a line, a Kestrel's readings as dots (hollow with no
 * bearing); the window in use shaded */
void st_speed_strip(lv_obj_t *box, const st_reading_t *r, int n, double window_min);
