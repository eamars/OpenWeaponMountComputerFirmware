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
#include "tm_tone.h"

#define TM_SAMPLE_RATE  48000           /* the codec's sample clock: every time of a run is counted on it */

/* The sample clock now: samples since the codec started */
uint64_t tm_platform_samples(void);

/* A beep: its first sample, where it is heard, is reported to the run (tm_run_beep_started); the timer's own beeps
 * are never reported as sounds */
void tm_platform_beep(uint32_t hz, uint32_t ms);

/* From a beep asked for to its first sample heard: a beep due at a moment is asked for this much before it */
uint32_t tm_platform_beep_lead_ms(void);

/* The battery, 0 to 100, or -1 when unknown: evened out over some seconds, as its voltage sags with every beep */
int tm_platform_battery_pct(void);

/* On a USB supply, so nothing is taken from the battery */
bool tm_platform_on_usb(void);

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

/* The beep's tone looked for: the speaker sweeps and the microphone hears it (tm_tone.h); its points so far */
void tm_platform_sweep(bool start);             /* false: stopped */
int tm_platform_sweep_points(tm_sweep_point_t *out, int max, bool *running);

/* Seconds on a clock that goes on while the timer is off, from some moment of its own; 0 when unknown */
uint32_t tm_platform_clock_s(void);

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

/* The firmware's update (ADR-015, ADR-029): looked for once the network is joined, and when asked */
typedef enum {
    TM_UPDATE_IDLE,             /* not looked yet: no network */
    TM_UPDATE_CHECKING,
    TM_UPDATE_NONE,             /* nothing newer */
    TM_UPDATE_NO_ANSWER,
    TM_UPDATE_WIFI_OFF,
    TM_UPDATE_NOT_SET_UP,       /* no network given to it */
    TM_UPDATE_OFFERED,
    TM_UPDATE_INSTALLING,
    TM_UPDATE_INSTALLED,        /* a restart runs it */
    TM_UPDATE_FAILED,           /* this firmware stays */
} tm_update_state_t;

typedef struct {
    tm_update_state_t state;
    int percent;                /* installing: -1 when not known */
    char version[32];           /* the one offered, "" when none */
} tm_update_t;

tm_update_t tm_platform_update(void);
void tm_platform_update_check(void);
void tm_platform_update_install(void);

/* A press felt: the vibration motor for ms; returns at once */
void tm_platform_buzz(uint32_t ms);
