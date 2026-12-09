#ifndef SKIN_TRIMS_H_
#define SKIN_TRIMS_H_

#include "lvgl.h"

// The skins' button trims (ADR-026): the small pictures her edition's boards draw on a button, over its fill and
// under its words, as tools/skins/make_button_trims.py renders them from the boards. `trim` is the look the button
// shows (ui_look_t), or UI_LOOK_COUNT while it is pressed. Draws nothing where the skin has no trim for it (Standard
// has none). Called from a button's LV_EVENT_DRAW_MAIN_END, in the LVGL task
void skin_trim_draw(lv_layer_t * layer, int skin, int trim, const lv_area_t * button, int32_t radius);

#endif  // SKIN_TRIMS_H_
