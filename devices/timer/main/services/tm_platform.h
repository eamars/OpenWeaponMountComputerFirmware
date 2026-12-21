/*
 * What the timer's run and its screens read from the hardware (ADR-036 step 4), the same on the StopWatch (*_esp.c) and
 * on a PC (tools/sim/timer): the sample clock, the beep, the battery, chance. Nothing else of the device's is reached
 * from services/tm_run.c or ui/ but through here, so both build on a PC.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tm_run.h"

#define TM_SAMPLE_RATE  48000           /* the codec's sample clock: every time of a run is counted on it */

/* The sample clock now: samples since the codec started */
uint64_t tm_platform_samples(void);

/* A beep: its first sample, where it is heard, is reported to the run (tm_run_beep_started); the timer's own beeps
 * are never reported as sounds */
void tm_platform_beep(uint32_t hz, uint32_t ms);

/* The battery, 0 to 100, or -1 when unknown */
int tm_platform_battery_pct(void);

/* A random number, for the random start */
uint32_t tm_platform_random(void);

/* Keep the run (its first `size` bytes): returns at once, the saving is done apart; the latest asked is saved */
void tm_platform_keep(const tm_kept_t *kept, size_t size);

/* The run kept before the restart: false when there is none */
bool tm_platform_kept(tm_kept_t *kept);
