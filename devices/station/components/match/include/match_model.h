/*
 * A match file (owmc-match/2) read into plain structures: what is on each stage and how it is shot.
 *
 * Read leniently: a field or a look this code does not know is left out and named in `ignored`, so a file from a
 * newer station still draws. A file that is not a match file at all is refused whole, with the first problem.
 * Nothing here knows a discipline: a stage is its targets, places, props and steps.
 *
 * The strings point into the JSON tree the match keeps; match_free() releases both. No LVGL in this half.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MATCH_PROBLEM_LEN 160

typedef enum { MATCH_SHAPE_NONE, MATCH_SHAPE_ROUND, MATCH_SHAPE_RECT, MATCH_SHAPE_OTHER } match_shape_t;

typedef enum {
    MATCH_TARGET_OTHER, MATCH_TARGET_PLATE, MATCH_TARGET_RACK, MATCH_TARGET_SPINNER, MATCH_TARGET_STAR,
    MATCH_TARGET_POPPER, MATCH_TARGET_RINGS, MATCH_TARGET_FIGURE, MATCH_TARGET_CLAY,
} match_target_look_t;

typedef enum { MATCH_ROLE_SHOOT, MATCH_ROLE_NO_SHOOT, MATCH_ROLE_STOP } match_role_t;

typedef enum { MATCH_PLACE_OTHER, MATCH_PLACE_AREA, MATCH_PLACE_POINT } match_place_look_t;

typedef enum {
    MATCH_PROP_OTHER, MATCH_PROP_WALL, MATCH_PROP_FAULT_LINE, MATCH_PROP_BARRICADE, MATCH_PROP_PORT, MATCH_PROP_BARREL,
    MATCH_PROP_TYRE, MATCH_PROP_TABLE, MATCH_PROP_VEHICLE, MATCH_PROP_START,
} match_prop_look_t;

typedef enum { MATCH_FRAME_NONE, MATCH_FRAME_M, MATCH_FRAME_YD, MATCH_FRAME_DRAWING } match_frame_t;

typedef enum { MATCH_SIDE_NONE, MATCH_SIDE_LEFT, MATCH_SIDE_RIGHT, MATCH_SIDE_CENTRE } match_side_t;

typedef struct {
    bool set;
    double x, y;                /* in the stage's frame: x across (right +), y downrange */
} match_point_t;

typedef struct {
    bool set;
    double value;               /* in its own unit, as printed */
    bool yards;
    bool approx;
} match_range_t;

typedef struct {
    bool has_s;
    double s;
    const char *text;
} match_time_t;

typedef struct {                /* a plate of a target, or a scoring zone */
    const char *name;
    match_shape_t shape;
    double w_mm, h_mm;          /* 0 when not given */
    const char *colour;
} match_part_t;

typedef struct {
    const char *id, *label, *size_text, *colour;
    match_target_look_t look;
    const char *look_name;      /* the look as written, also when this code does not know it */
    match_shape_t shape;
    double w_mm, h_mm;
    match_part_t *parts;
    int n_parts;
    match_part_t *zones;
    int n_zones;
    match_role_t role;
    match_range_t range;
    match_point_t at;
    match_side_t side;
    bool has_angle;
    double angle_deg;
    bool moves;
    const char *motion_text, *activated_by;
} match_target_t;

typedef struct {
    const char *id, *label, *on, *text;
    match_place_look_t look;
    match_point_t at;
    match_point_t *outline;
    int n_outline;
    match_range_t range;
} match_place_t;

typedef struct {
    const char *id, *label, *text;
    match_prop_look_t look;
    match_point_t at;
    match_point_t *line;
    int n_line;
    match_point_t *outline;
    int n_outline;
} match_prop_t;

typedef struct {
    const char *target, *part;
    int rounds, hits;           /* -1 when not given */
    bool until_hit;
} match_engage_t;

typedef struct {
    const char *place;
    match_engage_t *engage;
    int n_engage;
    bool any_order;
    match_time_t time;
    int exposures;              /* -1 when none */
    double exposure_s;
    int repeat;                 /* -1 when not given */
    bool counts;
    const char *shooter, *firearm, *text;
} match_step_t;

/* Something wrong with the matchbook, for the shooter to check on the paper */
typedef struct {
    const char *what, *printed, *did;
} match_error_t;

typedef struct {
    const char *who;
    match_time_t time;
    int rounds;
    const char *text;
} match_variant_t;

typedef struct {
    const char *id, *name, *group, *start, *ready, *equipment, *places_text, *brief;
    match_time_t time;
    int rounds;                 /* -1 when not given */
    bool has_points;
    double points;
    match_frame_t frame;
    match_place_t *places;
    int n_places;
    match_target_t *targets;
    int n_targets;
    match_prop_t *props;
    int n_props;
    match_step_t *steps;
    int n_steps;
    bool steps_complete;
    bool no_id;                 /* the file gives it no id: `id` is "?" */
    match_variant_t *variants;
    int n_variants;
    const char **pictures;
    int n_pictures;
    int n_notes;
    match_error_t *errors;
    int n_errors;
} match_stage_t;

typedef struct {
    void *json;                 /* the tree every string points into */
    const char *name, *date, *word;
    bool by_hand;               /* a list of targets typed on the station: one stage, its targets and nothing more */
    match_stage_t *stages;
    int n_stages;
    match_error_t *errors;      /* the match's as a whole; each stage has its own */
    int n_errors;
    char **ignored;             /* where each unknown field or look was, "stages[2].targets[0].look: hexapod" */
    int n_ignored;
} match_t;

/* Reads a match file. NULL when it is not one; `problem` then says why and where ("line 12: ..."). */
match_t *match_read(const char *json_text, size_t len, char problem[MATCH_PROBLEM_LEN]);
void match_free(match_t *m);

/* The stage's word for its parts ("Stage" unless the match says "Serial", "Match"...). */
const char *match_word(const match_t *m);

const match_target_t *match_find_target(const match_stage_t *s, const char *id);
const match_place_t *match_find_place(const match_stage_t *s, const char *id);

/* The range from a place to a target: the place's own range when the matchbook gives one, else the target's. */
match_range_t match_range_from(const match_stage_t *s, const match_place_t *place, const match_target_t *t);

/* The range in metres (yards converted, for working out only; it is shown as printed). */
double match_range_m(match_range_t r);

#ifdef __cplusplus
}
#endif
