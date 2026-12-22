/*
 * The timer's face (ADR-036, boards 36.2, 36.3 and 36.8), in the Standard skin: what the run's state shows, and what
 * each button does in it, written on the rim beside it. Drawn only through LVGL, tm_run.h and tm_platform.h, so it
 * builds on a PC too (tools/sim).
 */
#pragma once

#include <stdbool.h>

#include "tm_run.h"
#include "tm_screen.h"     /* the round's size and its place on the frame */

/* Builds the face and follows the run: call in the run's task (LVGL's), after tm_run_init() */
void tm_ui_start(void);

/* The face no longer shown: it stops following the run (before the screen is cleaned for another) */
void tm_ui_stop(void);

/* The screen fades and goes dark after a while (the setting Dark after) in Ready with no touch and no press, as the rifle
 * unit's; never in a run, nor once made ready. The touch or the press that wakes it, or stops the fade, does nothing else */
void tm_ui_idle_after(uint32_t ms);         /* another time in the setting's place, until the timer starts again */
bool tm_ui_dark(void);
bool tm_ui_wake(void);                      /* a press: true when it only woke the screen */

/* Going off: said, the light fading, then off. by_itself: a press calls it off (Off after, an empty battery) */
void tm_ui_go_off(bool by_itself);
void tm_ui_going_off_page(void);            /* its page */

/* The red button held 1 s: the Power menu, as the rifle unit's */
void tm_ui_power_menu(void);

/* Her face behind the screens, or not; dim 0 (none) to 255 */
void tm_ui_her(bool on, uint8_t dim);

/* When the beep comes, as the Start setting has it: before Start is pressed, or after; and PRS's warnings */
const char *tm_ui_start_words(const tm_run_t *r, bool after);
const char *tm_ui_warn_words(void);
const char *tm_ui_par_words(void);          /* "par 2.5 s"; NULL when none */

/* A button pressed (held: Blue held 1 s, after its press): it does what its word on the rim says. In the run's task */
void tm_ui_button(tm_button_t button, bool held);
