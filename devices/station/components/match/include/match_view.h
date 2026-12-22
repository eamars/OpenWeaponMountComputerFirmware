/*
 * A stage's picture of where things stand, drawn from a match file's elements (match_model.h): from above when its
 * places and targets are measured, as the matchbook draws them, or along the range. Nothing here knows a discipline.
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

/* The shooter's way through a stage, over its picture: the places in their order, numbered and joined, `here` (from 0,
 * -1 for none) filled in the mark's colour; the targets no place takes yet ringed in it, a bit a target */
#define MATCH_ROUTE_MAX 12
typedef struct {
    int n, here;
    match_point_t at[MATCH_ROUTE_MAX];
    uint64_t missing;
} match_route_t;

typedef struct {
    match_view_fonts_t fonts;
    const match_route_t *route; /* or NULL */
    lv_color_t mark;            /* the route's one colour: where one is now, what is missing */
    const lv_font_t *number;    /* its numbers */
} match_view_opts_t;

typedef enum { MATCH_PICTURE_NONE, MATCH_PICTURE_MAP, MATCH_PICTURE_DRAWING, MATCH_PICTURE_ALONG } match_picture_t;

/* A stage's picture of where things stand, in a panel the caller made: its kind (none when the stage has nothing
 * to draw), then the picture with its title ("From above", "As drawn, no scale", "Along the range") */
match_picture_t match_view_picture_kind(const match_stage_t *s);
void match_view_picture(lv_obj_t *panel, const match_stage_t *s, const match_view_opts_t *o);

/* What a touch at x, y on such a picture means: a target (its index), a place of the route, or where in the stage's frame
 * it is (*at). -1 for no target and no place */
void match_view_touched(lv_obj_t *panel, const match_stage_t *s, const match_route_t *route, int x, int y, int *target,
                        int *place, match_point_t *at);

#ifdef __cplusplus
}
#endif
