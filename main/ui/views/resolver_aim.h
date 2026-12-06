#ifndef RESOLVER_AIM_H_
#define RESOLVER_AIM_H_

#include <stdbool.h>

#include <lvgl.h>

// The aim screen of the stage card (ADR-023 step 4), full screen over it: a target's direction is a quick swing from
// A (aim at A and tap, swing to the target and tap Set), kept with the target's inclination; the wind's direction at
// A is the same swing into the wind, or set by hand in steps of 0:30. It stores what it sets itself. All calls with
// the LVGL lock held.

void resolver_aim_create(lv_obj_t * parent);
/** @brief Aim target `index` (0 is A: its inclination only) */
void resolver_aim_open_target(int index);
/** @brief Aim the stage wind's direction at A */
void resolver_aim_open_wind(void);
/** @brief Close it, keeping nothing (as Cancel); nothing happens when it is not open */
void resolver_aim_close(void);
void resolver_aim_set_rotation(bool portrait);

#endif  // RESOLVER_AIM_H_
