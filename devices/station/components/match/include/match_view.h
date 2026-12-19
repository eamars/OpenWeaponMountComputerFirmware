/*
 * The station's match screens, made from a match file's elements (match_model.h) by a few rules, so a new kind of
 * match needs no new screen: a part is shown only when the stage holds its data, and room follows the amount.
 * Nothing here knows a discipline. What is drawn follows from what a stage has (targets with ranges or sizes, a
 * picture of where things stand, a course of fire, the brief) and from the shooter's choice of rifle.
 */
#pragma once

#include <stdbool.h>

#include "lvgl.h"
#include "match_model.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const lv_font_t *caption;   /* 24 px: what is not critical */
    const lv_font_t *body;      /* 32 px: what is acted on or warns, a row's name */
    const lv_font_t *value;     /* 40 px: values */
    const lv_font_t *hold;      /* 48 px: the holds */
} match_view_fonts_t;

typedef struct {
    match_view_fonts_t fonts;
    const char *rifle;          /* the rifle in use for this match; NULL with none (no holds: no ranges are asked) */
    bool resolver;              /* the build works out holds */
} match_view_opts_t;

/* What a stage page chose to show, for checks and for the reading: each part shown on the page, moved to its own
 * page (a button), or not there because the stage has no data for it. */
typedef enum { MATCH_PART_ABSENT, MATCH_PART_SHOWN, MATCH_PART_OWN_PAGE } match_part_state_t;

typedef enum { MATCH_PICTURE_NONE, MATCH_PICTURE_MAP, MATCH_PICTURE_DRAWING, MATCH_PICTURE_ALONG } match_picture_t;

typedef struct {
    match_part_state_t table, picture, course, brief;
    match_picture_t picture_kind;
    int table_rows, table_rows_shown;
    int course_rows, course_rows_shown;
    const char *main_action;    /* NULL when the stage has none */
} match_view_layout_t;

/* The whole screen, 1280 x 720: the rail, the match's first page. */
lv_obj_t *match_view_match_page(lv_obj_t *parent, const match_t *m, const match_view_opts_t *o);

/* The whole screen for one stage. `layout`, when given, is filled with what was chosen. */
lv_obj_t *match_view_stage_page(lv_obj_t *parent, const match_t *m, int stage, const match_view_opts_t *o,
                                match_view_layout_t *layout);

/* A stage's picture of where things stand, in a panel the caller made: its kind (none when the stage has nothing
 * to draw), then the picture with its title ("From above", "As drawn, no scale", "Along the range") */
match_picture_t match_view_picture_kind(const match_stage_t *s);
void match_view_picture(lv_obj_t *panel, const match_stage_t *s, const match_view_opts_t *o);

#ifdef __cplusplus
}
#endif
