/*
 * The picture's colours, as the boards draw them (ADR-035, station_boards.py): each colour by its meaning.
 */
#pragma once

#include "lvgl.h"
#include "match_model.h"
#include "match_view.h"

#define MV_INK lv_color_hex(0x161616)               /* words, titles, values */
#define MV_CAPTION lv_color_hex(0x5c5c5c)           /* a caption, a value's source */
#define MV_PANEL lv_color_hex(0xffffff)             /* a picture of the stage */
#define MV_STEEL lv_color_hex(0x5c5c5c)             /* in a picture: steel */
#define MV_PAPER lv_color_hex(0xc9a77a)             /* in a picture: paper or card */
#define MV_PROP lv_color_hex(0x9a9a96)              /* in a picture: what is not shot at */

/* Text in a box: one line cut with "…" or wrapped; returns the label. */
lv_obj_t *mv_text(lv_obj_t *parent, int x, int y, int w, int h, const char *text, const lv_font_t *font,
                  lv_color_t colour, bool wrap);

/* The stage's picture: from above (a map with a scale), as drawn (no scale) or along the range. */
match_picture_t mv_picture_kind(const match_stage_t *s);
void mv_picture(lv_obj_t *panel, const match_stage_t *s, const match_view_opts_t *o);
