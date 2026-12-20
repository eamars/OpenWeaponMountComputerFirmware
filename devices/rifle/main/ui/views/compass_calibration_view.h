#ifndef COMPASS_CALIBRATION_VIEW_H
#define COMPASS_CALIBRATION_VIEW_H

#include "lvgl.h"

// The compass's calibration by the user (ADR-025), on its own tile, entered from Settings, Compass

void create_compass_calibration_view(lv_obj_t * parent);
void enter_compass_calibration_mode(bool enable);

// Shared state, defined in compass_calibration_view.c
extern lv_obj_t * last_tile_before_enter_compass_calibration;

#endif  // COMPASS_CALIBRATION_VIEW_H
