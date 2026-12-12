#ifndef RESOLVER_OVERVIEW_H_
#define RESOLVER_OVERVIEW_H_

#include <stdbool.h>

#include <lvgl.h>

#include "ballistics.h"

// The overview (ADR-027 step 8, board 27.2): the stage from above, opened from the target card's Overview row. It
// draws what the card holds and changes nothing. All calls with the LVGL lock held.

/** @brief Build it on `parent`, hidden; `closed` is called after Back closes it */
void resolver_overview_create(lv_obj_t * parent, void (*closed)(void));
void resolver_overview_open(void);
void resolver_overview_close(void);
bool resolver_overview_is_open(void);
/** @brief Draw `stage` (its first `count` targets) with `wind`, the wind's line as the card shows it */
void resolver_overview_show(const ballistics_stage_t * stage, int count, const char * wind);
void resolver_overview_set_rotation(bool portrait);

#endif  // RESOLVER_OVERVIEW_H_
