/*
 * The check: the StopWatch's screen while its firmware is brought up (ADR-036 step 4), what works of it, live.
 */
#pragma once

/* Builds the check on the active screen; call in the LVGL task */
void tm_check_start(void);

/* Stops its refresh, before its screen is cleaned for another */
void tm_check_stop(void);
