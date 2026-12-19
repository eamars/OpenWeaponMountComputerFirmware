/* The station's skin art (ADR-035 "Skins"): her trim on the main action. Generated arrays in st_skin_art.c. */
#pragma once

#include "lvgl.h"
#include "st_theme.h"

typedef struct {
    lv_image_dsc_t image;       /* none (no data) in the Standard skin */
    int16_t right, top;         /* its place in the button's top right corner, as on the unit's buttons */
} st_trim_t;

extern const st_trim_t st_trims[ST_SKINS];
