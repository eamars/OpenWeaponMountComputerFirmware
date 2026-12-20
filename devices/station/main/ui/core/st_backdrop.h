/*
 * The picture under the whole screen and the rail's (35.18): one picture behind a thick wash under every page, the rail
 * glass on it; in a girl's skin, the rail her own picture. Made once for the skin worn, stretched from small pictures
 * into memory, so a page draws them at a copy's cost.
 */
#pragma once

#include <stdint.h>

#include "lvgl.h"
#include "st_theme.h"

/* A skin's pictures as stored (st_backdrop_art.c, made by tools/skins/make_station_skins.py): a small one 8 bits a
 * colour (RGB), stretched here; one at the rail's size as the panel takes it (RGB565) */
typedef struct {
    const uint8_t *page;        /* the page's picture, small: stretched to the screen */
    uint16_t page_w, page_h;
    const uint8_t *rail;        /* the rail's: small and stretched, or at the rail's size */
    uint16_t rail_w, rail_h;
    uint32_t edge;              /* the rail's edge: its colour (0xrrggbb), width and opacity */
    uint8_t edge_w, edge_opa;
} st_backdrop_art_t;

extern const st_backdrop_art_t st_backdrop_art[ST_SKINS];

/* Made for the skin worn (st_theme_use calls it) */
void st_backdrop_make(void);

/* The page's picture, the screen's size, and the rail's, the rail's size; NULL when they could not be made */
const lv_image_dsc_t *st_backdrop_page(void);
const lv_image_dsc_t *st_backdrop_rail(void);
