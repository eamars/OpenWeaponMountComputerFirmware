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

/* The frame (35.18), on every page: the rail, its actions from the top and its status lines from the foot; the
 * content, a title line (Back and the title) and the body under it */
#define ST_ACTION_X 16
#define ST_ACTION_W 208
#define ST_ACTION_H 96
#define ST_ACTIONS 4
#define ST_STATUS_ROW 40
#define ST_STATUS_ROWS 6
#define ST_GLASS_X 8                            /* the rail's glass, floating 8 px from the screen's edges */
#define ST_GLASS_Y 8
#define ST_GLASS_W 224
#define ST_GLASS_H 704
#define ST_CONTENT_X 240
#define ST_CONTENT_Y 16
#define ST_CONTENT_W 1024
#define ST_TITLE_H 96
#define ST_TITLE_X (ST_CONTENT_X + ST_BUTTON + ST_GAP)
#define ST_TITLE_W (ST_CONTENT_W - ST_BUTTON - ST_GAP)
#define ST_BODY_Y 128
#define ST_BODY_H 576
#define ST_SCROLL_W 8                           /* where a list stands, shown only when its rows don't fit */
#define ST_LIST_W 400                           /* a list beside its open row's detail */
#define ST_LIST_ROW_W (ST_LIST_W - ST_GAP - ST_SCROLL_W)
#define ST_LIST_ROW_H 96
#define ST_DETAIL_X (ST_CONTENT_X + ST_LIST_W + ST_GAP)
#define ST_DETAIL_W (ST_CONTENT_W - ST_LIST_W - ST_GAP)
#define ST_LABEL_H 72                           /* a label in the detail: its words and a second line */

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

/* The skins (ADR-035 "Skins", the unit's three, ADR-028): her colours by their meaning, her trim on the main action.
 * The yellow tag and green mean the same in every skin, so they stay. */
typedef enum { ST_SKIN_STANDARD, ST_SKIN_CLAUDE, ST_SKIN_DEEPSEEK, ST_SKINS } st_skin_t;

/* Wear a skin by its setting's name ("standard", "claude", "deepseek"); any other is Standard. Before the first page. */
void st_theme_use(const char *skin);
st_skin_t st_theme_skin(void);

/* The font at a size the boards use (24, 28, 30, 32, 36, 40, 48); the nearest below for any other */
const lv_font_t *st_font(int size);
