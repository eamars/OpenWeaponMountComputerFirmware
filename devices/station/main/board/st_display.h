/* The station's screen (ADR-035): the Tab5's 720 x 1280 panel, drawn landscape by LVGL */
#pragma once

#include "lvgl.h"

/* From here each part LVGL draws goes to the panel turned by the PPA, while LVGL draws the next; the port's own flush
 * (the PPA, then a copy) stays if the panel or the PPA cannot be had. Called with the display made, before it draws. */
void st_display_flush_start(lv_display_t *disp, int panel_w, int panel_h);
