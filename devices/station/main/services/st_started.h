/*
 * Why the station started, for its log and the remote control's `lastreset`: the resets the bootloader noted since it
 * last came up (st_boot.h), and, when it was switched on, how it had been switched off.
 */
#pragma once

#include <stdbool.h>

#include "st_platform.h"

/* Once, first thing after the settings' storage */
void st_started_read(void);

/* As a person reads it: "switched on after Switch off in Settings", "restarted as asked", ... */
const char *st_started_words(void);

/* As `lastreset` gives it: reason=..., resets=... (the chip's reasons, hex, oldest first: 1 is its power, c a restart
 * asked for), then for a switching on off=...: settings, menu, unused, battery, remote, or cut when the station did not;
 * after a crash the tasks waited for and the stored dump, as the unit's (crash_report.h);
 * and after a pass through the loader how long it took and until the touch answered it (0: it did not) */
const char *st_started_line(void);

/* The reason alone: POWERON, SW, ... */
const char *st_started_reason(void);

/* It is switched off now, for this reason: kept for the next start */
void st_started_off_now(st_off_t why);
