/* The station's skin art (ADR-035 "Skins"): her trim on the main action. Generated arrays in st_skin_art.c
 * (tools/skins/make_station_skins.py); her pictures under the screen are in st_backdrop_art.c. */
#pragma once

#include "lvgl.h"
#include "st_theme.h"

typedef struct {
    lv_image_dsc_t trim;        /* each image is none (no data) in the Standard skin */
    int16_t right, top;         /* the trim's place in the button's top right corner, as on the unit's buttons */
} st_art_t;

extern const st_art_t st_art[ST_SKINS];
