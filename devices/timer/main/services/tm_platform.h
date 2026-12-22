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
#include "tm_settings.h"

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

/* The settings: kept apart as the run is; read back, or false (then *s is the defaults) */
void tm_platform_settings_save(const tm_settings_t *s, size_t size);
bool tm_platform_settings_load(tm_settings_t *s, const tm_settings_t *defaults, size_t size);

/* The beep as a run sounds it, from the Sound page: not reported to the run */
void tm_platform_test_beep(void);

/* This timer's name, as the network knows it, and its firmware's version */
void tm_platform_identity(char *name, size_t name_size, char *version, size_t version_size);

/* The level a sound must reach to be told to the run (tm_run_sound), from now on */
void tm_platform_shot_line(float line_db);

/* The loudest the microphone has heard since the last call, dBFS */
float tm_platform_level(void);

/* The screen's brightness, percent, from now on */
void tm_platform_brightness(uint8_t percent);

/* Whether a skin can be worn: a girl's needs her face in the flash */
bool tm_platform_has_skin(uint8_t skin);

/* The screen's light off to save the battery, or on again */
void tm_platform_dark(bool dark);

/* Off, or started again, once what is being kept is written: returns at once, about 0.3 s before */
void tm_platform_power_off(void);
void tm_platform_reboot(void);

/* A press felt: the vibration motor for ms; returns at once */
void tm_platform_buzz(uint32_t ms);
