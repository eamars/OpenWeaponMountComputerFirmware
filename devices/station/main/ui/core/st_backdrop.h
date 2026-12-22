/*
 * The picture under the whole screen and her band (35.18, 35.21): one picture behind a thick wash under every page; in
 * a girl's skin her world in landscape behind the top row. The page's made once for the skin worn, stretched from a
 * small picture into memory, so a page draws it at a copy's cost; her band stored at its size.
 */
#pragma once

#include <stdint.h>

#include "lvgl.h"
#include "st_theme.h"

/* A skin's pictures as stored (st_backdrop_art.c, made by tools/skins/make_station_skins.py): the page's small, 8 bits
 * a colour (RGB), stretched here; her band at its size (1280 x ST_BAND_H) as the panel takes it (RGB565), its foot
 * already faded into the page */
typedef struct {
    const uint8_t *page;        /* the page's picture, small: stretched to the screen */
    uint16_t page_w, page_h;
    const uint8_t *band[3];     /* her band ready, the stage on the rifle, something wrong (35.20); NULL on Standard,
                                 * whose top row is plain */
    uint32_t edge;              /* glass's edge (a dialog, a keypad): its colour (0xrrggbb), width and opacity */
    uint8_t edge_w, edge_opa;
} st_backdrop_art_t;

extern const st_backdrop_art_t st_backdrop_art[ST_SKINS];

/* Made for the skin worn, some tenths of a second: on any task, before a page draws it */
void st_backdrop_make(void);

/* Her band as the stage stands (35.20): ready, the stage on the rifle, something that needs the shooter */
typedef enum { ST_MOOD_READY, ST_MOOD_SENT, ST_MOOD_WORRIED } st_mood_t;

/* The page's picture, the screen's size; NULL when it could not be made */
const lv_image_dsc_t *st_backdrop_page(void);

/* The screen as it stands, blurred and dimmed, for behind a dialog: made once, whole, as it opens (35.18). LVGL's own
 * blur works within each part it draws, so on a screen drawn in parts it begins afresh at every edge. NULL when it
 * can't be made. The picture is the same one each time: the last asked for. */
const lv_image_dsc_t *st_backdrop_behind(void);

/* Her band in a mood, behind a title that ends at title_end (0: none): the page to there, then her picture coming in, so the
 * words are on the page and she stands after them. NULL on Standard. The picture is the same one each time: the last asked
 * for */
const lv_image_dsc_t *st_backdrop_band(st_mood_t mood, int title_end);
