/*
 * The timer's face (ADR-036, boards 36.2, 36.3 and 36.8), in the Standard skin: what the run's state shows, and what
 * each button does in it, written on the rim beside it. Drawn only through LVGL, tm_run.h and tm_platform.h, so it
 * builds on a PC too (tools/sim).
 */
#pragma once

/* The round's size and its place on the panel: 466 across, from column and row 1 of the 468 the CO5300 takes */
#define TM_ROUND_D      466
#define TM_ROUND_R      233
#define TM_ROUND_X      1

/* Builds the face and follows the run: call in the run's task (LVGL's), after tm_run_init() */
void tm_ui_start(void);
