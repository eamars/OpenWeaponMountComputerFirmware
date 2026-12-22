/* Whether a finger is on the screen as the Tab5 is switched on: asked before the screen is started, which takes far
 * longer. *ms: how long the touch took to answer */
#pragma once

#include <stdbool.h>
#include <stdint.h>

bool finger_on_screen(uint32_t *ms);
