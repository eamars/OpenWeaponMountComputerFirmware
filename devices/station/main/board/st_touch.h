/* The station's touch screen (ADR-035): read in its own task, so no tap is lost while LVGL draws */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "lvgl.h"

/* From here the touch controller is read at each of its reports by a task of its own, and each press, move and release
 * is queued for LVGL in order: a tap that begins and ends while LVGL draws is still a tap. Called with the display
 * up and LVGL locked; the port's own reading stays if the touch cannot be had. */
void st_touch_start(void);

/* For the remote control's test: a press or a release at a point of the landscape screen, queued as a report's */
void st_touch_inject(bool down, int x, int y);

/* What the touch has done since start, for the remote control: reports read, presses and releases seen, presses LVGL
 * took, samples dropped (the queue full) */
void st_touch_status(char *out, size_t len);
