/*
 * The timer's settings (ADR-036, boards 36.0, 36.2, 36.3, 36.5): which timer is in use and what each timer's menu
 * changes. A setting is kept the moment it is made (board 36.8). Plain C: the same file runs on a PC.
 */
#pragma once

#include <stdint.h>

typedef enum {
    TM_START_RANDOM = 0,        /* IPSC 1 to 4 s, PRS 1 to 3 s after Start */
    TM_START_FIXED = 1,         /* IPSC: 3 s after Start, for practice */
    TM_START_BUTTON = 2,        /* the beep on the press, for practice */
} tm_start_t;

typedef enum {
    TM_WARN_30_10 = 0,          /* PRS: a beep at 30 s and at 10 s left */
    TM_WARN_10 = 1,
    TM_WARN_NONE = 2,
} tm_warn_t;

typedef enum {
    TM_LOUD_FULL = 0,
    TM_LOUD_HALF = 1,
} tm_loudness_t;

/* Which gun is timed: how loud a sound must be to be a shot. By how loud the gun is where the timer is held: a .22 rifle
 * and a suppressed centrefire rifle are about the same there */
typedef enum {
    TM_GUN_UNSUPPRESSED = 0,
    TM_GUN_SUPPRESSED = 1,      /* or a .22 rifle */
    TM_GUN_SUPPRESSED_22 = 2,
    TM_GUNS,
} tm_gun_t;

typedef enum {
    TM_SKIN_STANDARD = 0,
    TM_SKIN_CLAUDE = 1,
    TM_SKIN_DEEPSEEK = 2,
    TM_SKINS,
} tm_skin_t;

typedef enum {
    TM_OFF_10_MIN = 0,
    TM_OFF_30_MIN = 1,
    TM_OFF_NEVER = 2,
} tm_off_after_t;

typedef enum {
    TM_DARK_1_MIN = 0,
    TM_DARK_5_MIN = 1,
    TM_DARK_10_MIN = 2,
    TM_DARK_NEVER = 3,
} tm_dark_after_t;

typedef enum {
    TM_APART_50_MS = 0,         /* the least the timer tells apart */
    TM_APART_80_MS = 1,
    TM_APART_120_MS = 2,
    TM_APART_250_MS = 3,
    TM_APARTS,
} tm_apart_t;

#define TM_LINE_MIN_DB      (-50)   /* the line by hand: a quiet room is near -55, the loudest the microphone hears 0 */
#define TM_LINE_MAX_DB      (-3)

#define TM_BRIGHT_MIN       10      /* percent */
#define TM_BRIGHT_MAX       100
#define TM_BRIGHT_STEP      10

#define TM_PAR_MIN_MS       500
#define TM_PAR_MAX_MS       60000
#define TM_PAR_STEP_MS      100

#define TM_STAGE_MIN_MS     10000
#define TM_STAGE_MAX_MS     600000
#define TM_STAGE_STEP_MS    5000

/* The stored format: it grows only by appending */
typedef struct {
    uint8_t timer;              /* tm_timer_t */
    uint8_t ipsc_start;         /* tm_start_t */
    uint8_t prs_start;          /* tm_start_t: random or on the button */
    uint8_t prs_warnings;       /* tm_warn_t */
    uint32_t prs_stage_ms;
    uint8_t loudness;           /* tm_loudness_t: every beep's */
    uint8_t gun;                /* tm_gun_t */
    uint8_t skin;               /* tm_skin_t */
    uint8_t brightness;         /* percent */
    uint8_t off_after;          /* tm_off_after_t: in Ready, on its battery, nothing done */
    uint16_t tone_hz;           /* the beep's tone, as found (36.4); 0: TM_BEEP_HZ */
    uint32_t par_ms;            /* IPSC, for practice: a beep this long after the start's; 0: none */
    uint8_t dark_after;         /* tm_dark_after_t: the screen, in Ready, nothing done */
    int8_t line_db[TM_GUNS];    /* the line set by hand for each gun, dBFS; 0: the gun's own */
    uint8_t apart;              /* tm_apart_t: a sound sooner after a shot than this is its echo */
} tm_settings_t;

/* The settings in use: read in the run's task */
const tm_settings_t *tm_settings(void);

/* The level at the microphone, dBFS, that a gun's shots reach and other sounds should not: as set by hand, or the gun's
 * own */
float tm_gun_line_db(tm_gun_t gun);
float tm_gun_own_line_db(tm_gun_t gun);

/* No press of the timer's own buttons is this loud (they read -16 to -18) */
#define TM_PRESS_MAX_DB     (-12.0f)

/* The least time between two shots, ms */
uint32_t tm_apart_ms(uint8_t apart);

/* The tone every beep is sounded at */
uint32_t tm_beep_hz(void);

/* Read them as kept (or the defaults); call once, before tm_run_init */
void tm_settings_load(void);

/* Change them: kept at once, only if they changed. tm_settings_try: in use at once, kept by the next tm_settings_set (a
 * sign held down changes a number many times) */
void tm_settings_set(const tm_settings_t *s);
void tm_settings_try(const tm_settings_t *s);
