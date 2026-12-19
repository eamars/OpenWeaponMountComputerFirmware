/*
 * The station's look (ADR-035): every colour by its meaning and every size, as the boards draw them
 * (docs/developments_plans/ADR-035-planning_station/boards/station_boards.py, light theme, the Standard skin).
 */
#pragma once

#include "lvgl.h"

/* The screen, 1280 x 720 landscape, and the boards' grid */
#define ST_W 1280
#define ST_H 720
#define ST_EDGE 16
#define ST_GAP 16
#define ST_RAIL_W 168
#define ST_X0 (ST_EDGE + ST_RAIL_W + ST_GAP)    /* the content's left edge */
#define ST_CW (ST_W - ST_X0 - ST_EDGE)          /* the content's width */
#define ST_KEYS_Y 656                           /* the key strip along the bottom */
#define ST_RADIUS 22
#define ST_BUTTON 96                            /* a button's short side, at least */

/* Type: no word under CAP; what is acted on BODY; values VALUE; the holds HOLD */
#define ST_CAP 24
#define ST_BODY 32
#define ST_VALUE 36
#define ST_HOLD 48

typedef struct {
    lv_color_t screen;      /* the page behind everything */
    lv_color_t card;        /* a button, a row */
    lv_color_t current;     /* where you are */
    lv_color_t main;        /* the one main action */
    lv_color_t accent;      /* icons, the chevron, a link connected and quiet */
    lv_color_t ink;         /* words */
    lv_color_t caption;     /* a caption, a value's source, a link not connected */
    lv_color_t soft;        /* secondary words */
    lv_color_t on;          /* words on the main action */
    lv_color_t on_soft;     /* the second line on the main action */
    lv_color_t tag;         /* look here: a filled tag */
    lv_color_t live;        /* messages flowing on a link: the one use of green */
    lv_color_t line;        /* the range line's ticks */
    lv_color_t panel;       /* a picture's panel */
    lv_color_t frame;       /* a picture's edge */
    lv_color_t danger;      /* can't be undone */
    lv_color_t amber;
} st_colours_t;

extern const st_colours_t *st_c;    /* the colours in use */

/* The font at a size the boards use (24, 28, 30, 32, 36, 40, 48); the nearest below for any other */
const lv_font_t *st_font(int size);
