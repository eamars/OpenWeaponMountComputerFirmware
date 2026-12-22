/*
 * Which screen the StopWatch shows: the check (what works of the board, live) or the timer's face, its run owned by the
 * LVGL task (ADR-024). It starts on the face; `check` and `face` over the remote control switch.
 */
#pragma once

#include <stdbool.h>

#include "tm_run.h"

/* face: the timer; otherwise the check. Call in the LVGL task */
void tm_face_show(bool face);

/* The face is shown (the run listens and takes the buttons). Call in the LVGL task */
bool tm_face_shown(void);

/* For the remote control: a button pressed (held: Blue held 1 s, the press posted first), a shot heard now */
void tm_face_press(tm_button_t button, bool held);
void tm_face_shot(void);
