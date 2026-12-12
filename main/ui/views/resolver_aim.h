#ifndef RESOLVER_AIM_H_
#define RESOLVER_AIM_H_

#include <stdbool.h>

#include <lvgl.h>

// The aim screen of the target card (ADR-023 step 4, ADR-027 board 27.2), full screen over it: one tap a target, its
// bearing in the stage's frame (ADR-025) kept with its inclination; the wind's direction is the same into the wind
// (ADR-027 step 7). It stores what it sets itself. All calls with the LVGL lock held.

/** @brief Build it on `parent`, hidden; `by_hand` is called when the wind's By hand is tapped, after it closes */
void resolver_aim_create(lv_obj_t * parent, void (*by_hand)(void));
/** @brief Aim target `index` */
void resolver_aim_open_target(int index);
/** @brief Aim the stage wind's direction */
void resolver_aim_open_wind(void);
/** @brief Whether it, or its question, is open */
bool resolver_aim_is_open(void);
/** @brief Close it, keeping nothing (as Cancel); nothing happens when it is not open */
void resolver_aim_close(void);
void resolver_aim_set_rotation(bool portrait);

#endif  // RESOLVER_AIM_H_
