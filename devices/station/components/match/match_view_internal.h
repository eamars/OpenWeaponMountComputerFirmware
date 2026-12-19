/*
 * The station's light theme and sizes, as the boards draw them (ADR-035, station_boards.py): each colour by its
 * meaning, so a skin or the dark theme is one table away.
 */
#pragma once

#include "lvgl.h"
#include "match_model.h"
#include "match_view.h"

#define MV_W 1280
#define MV_H 720
#define MV_EDGE 16
#define MV_GAP 16
#define MV_RAIL_W 168
#define MV_X0 (MV_EDGE + MV_RAIL_W + MV_GAP)        /* the content's left edge */
#define MV_CW (MV_W - MV_X0 - MV_EDGE)              /* the content's width */
#define MV_BUTTON 96                                /* every button at least this on its short side */
#define MV_RADIUS 22

#define MV_INK lv_color_hex(0x161616)               /* words, titles, values */
#define MV_CAPTION lv_color_hex(0x5c5c5c)           /* a caption, a value's source */
#define MV_PAGE lv_color_hex(0xf4f4f1)              /* the screen */
#define MV_CARD lv_color_hex(0xe2e2df)              /* a button, a row */
#define MV_CURRENT lv_color_hex(0xfbd9bb)           /* where you are */
#define MV_MAIN lv_color_hex(0xd84f00)              /* the one main action */
#define MV_ON lv_color_hex(0xffffff)                /* words on the main action */
#define MV_ON_SOFT lv_color_hex(0xffe9d9)
#define MV_TAG_BG lv_color_hex(0xffcf4d)            /* look here */
#define MV_PANEL lv_color_hex(0xffffff)             /* a picture of the stage */
#define MV_EDGE_LINE lv_color_hex(0xc4c4c0)
#define MV_STEEL lv_color_hex(0x5c5c5c)             /* in a picture: steel */
#define MV_PAPER lv_color_hex(0xc9a77a)             /* in a picture: paper or card */
#define MV_PROP lv_color_hex(0x9a9a96)              /* in a picture: what is not shot at */

/* Text in a box: one line cut with "…" or wrapped; returns the label. */
lv_obj_t *mv_text(lv_obj_t *parent, int x, int y, int w, int h, const char *text, const lv_font_t *font,
                  lv_color_t colour, bool wrap);
lv_obj_t *mv_box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, int radius);
lv_obj_t *mv_tag(lv_obj_t *parent, int x, int y, const char *text, const lv_font_t *font);

/* The stage's picture: from above (a map with a scale), as drawn (no scale) or along the range. */
match_picture_t mv_picture_kind(const match_stage_t *s);
void mv_picture(lv_obj_t *panel, const match_stage_t *s, const match_view_opts_t *o);
