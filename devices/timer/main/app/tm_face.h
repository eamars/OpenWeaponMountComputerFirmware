/*
 * Which screen the StopWatch shows: the check (what works of the board, live) or the timer's face, its run owned by the
 * LVGL task (ADR-024). While the board is brought up it starts on the check; `face` over the remote control switches.
 */
#pragma once

#include <stdbool.h>

#include "tm_run.h"

/* face: the timer; otherwise the check. Call in the LVGL task */
void tm_face_show(bool face);

/* For the remote control: a button pressed (held: Blue held 1 s, the press posted first), a shot heard now */
void tm_face_press(tm_button_t button, bool held);
void tm_face_shot(void);
