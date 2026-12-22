/*
 * The station's look (ADR-035): every colour by its meaning and every size, as the boards draw them
 * (docs/developments_plans/ADR-035-planning_station/boards/station_boards.py, light theme, the Standard skin).
 */
#pragma once

#include "lvgl.h"

/* The screen, 1280 x 720 landscape, and the boards' grid */
#define ST_W 1280
#define ST_H 720
#define ST_GAP 16
#define ST_RADIUS 22
#define ST_BUTTON 96                            /* a button's short side, at least */

/* The frame (35.18, without the rail since 35.21): the top row (Back, the page's title, its status at the row's right
 * end) and the content under it, the whole width; a page's actions in a row at the content's foot, from its right end,
 * in the order the page is worked */
#define ST_CONTENT_X 16
#define ST_CONTENT_Y 16
#define ST_CONTENT_W 1248
#define ST_TITLE_H 96
#define ST_TITLE_X (ST_CONTENT_X + ST_BUTTON + ST_GAP)
#define ST_STATUS_COL 184                       /* a column of status lines: two lines, the battery first */
#define ST_STATUS_LINE 44
#define ST_BAND_H 128                           /* her band behind the top row, in the girls' skins */
#define ST_BODY_Y 128
#define ST_BODY_H 576
#define ST_ACT_W 300                            /* an action, in the row at the content's foot */
#define ST_ACT_H 96
#define ST_ACTIONS 4
#define ST_ACT_Y (ST_BODY_Y + ST_BODY_H - ST_ACT_H)
#define ST_BODY_ACT_H (ST_ACT_Y - ST_GAP - ST_BODY_Y)   /* the content above the actions: 464 */
#define ST_SCROLL_W 8                           /* where a list stands, shown only when its rows don't fit */
#define ST_LIST_W 480                           /* a list beside its open row's detail */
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
    uint32_t led;           /* the accent as an LED shows it, 0xRRGGBB: the keyboard's first light */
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
