/*
 * The timer's run (ADR-036, boards 36.8): which timer is in use, its state, and the run's record. A timer is always in
 * one state, and the state alone says what the face shows and what each button does:
 *   Ready      nothing running; the last run's result, if there is one
 *   Standby    Start pressed: the random wait before the beep (Blue cancels)
 *   Running    from the beep: IPSC hears shots until Blue stops it; PRS counts the stage's time down to Time
 * One task calls these functions (the run's owner); everything that notices something (a button, a sound, the beep
 * played, the clock) posts it there. Plain C, no ESP-IDF: the same file runs the timer on a PC.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define TM_RUN_MAX_SHOTS    99
#define TM_BEEP_HZ          2700        /* the start beep, and every beep the timer sounds */
#define TM_BEEP_MS          300

typedef enum {
    TM_TIMER_IPSC = 0,
    TM_TIMER_PRS = 1,
} tm_timer_t;

typedef enum {
    TM_STATE_READY = 0,
    TM_STATE_STANDBY = 1,
    TM_STATE_RUNNING = 2,
    TM_STATE_ARMED = 3,         /* made ready by a press of Blue: the next press starts (the RO's call) */
} tm_state_t;

typedef enum {
    TM_BUTTON_YELLOW = 0,
    TM_BUTTON_BLUE = 1,
} tm_button_t;

typedef struct {
    uint32_t at_ms;         /* from the beep */
    bool hit;               /* PRS: the spotter's call, by Yellow or in review */
    bool late;              /* PRS: after the stage's time and its 0.3 s grace */
    bool out;               /* "Not a shot", in review: an echo, a neighbour's; its row stays, struck */
} tm_shot_t;

typedef struct {
    tm_timer_t timer;
    tm_state_t state;
    uint32_t string_no;             /* the string or stage: 1 and up, counted since start */
    bool has_result;                /* a run ended and is shown in Ready */
    uint32_t shots;
    tm_shot_t shot[TM_RUN_MAX_SHOTS];
    uint32_t elapsed_ms;            /* Running: from the beep; a result: its end (IPSC: the last shot) */
    uint32_t stage_ms;              /* PRS: the stage's time */
    uint32_t start_min_ms;          /* the random start's window */
    uint32_t start_max_ms;
    uint64_t beep_sample;           /* the beep's first sample: the run's zero */
    bool beep_heard_pending;        /* Standby: the beep asked for, its first sample not yet reported */
    uint64_t standby_until;         /* Standby: the sample the beep is asked at */
    uint64_t late_until;            /* PRS after Time, in Ready: late shots still heard until this sample */
    uint32_t warned;                /* PRS: the warnings given, bit 0 at 30 s left, bit 1 at 10 s, bit 2 Time; IPSC: the
                                     * par's beep, bit 0 */
    bool kept;                      /* the result came back after a restart */
    bool cut_short;                 /* kept: the run had not ended when the timer restarted */
} tm_run_t;

/* What the timer keeps of a run across a restart, saved shot by shot (board 36.8): its stored format, saved only as
 * far as its shots. The state is not kept: a restart comes back in Ready with the run as far as it was heard. */
typedef enum {
    TM_KEPT_NONE = 0,               /* no run to show */
    TM_KEPT_RUNNING = 1,            /* from the beep: the shots so far */
    TM_KEPT_ENDED = 2,              /* a result */
} tm_kept_run_t;

typedef struct {
    uint8_t timer;                  /* tm_timer_t */
    uint8_t run;                    /* tm_kept_run_t */
    uint16_t shots;
    uint32_t string_no;
    uint32_t at_s;                  /* tm_platform_clock_s when it was saved, 0 unknown */
    tm_shot_t shot[TM_RUN_MAX_SHOTS];
} tm_kept_t;

/* The run as it stands, for the screens: read it in the run's task */
const tm_run_t *tm_run_get(void);

/* The run, from the settings (tm_settings_load first) and what was kept before a restart */
void tm_run_init(void);

/* Which timer is in use (a setting): only in Ready, and its result goes */
void tm_run_set_timer(tm_timer_t timer);

/* In review, in Ready: a shot taken out of the run ("Not a shot") or put back; PRS: its call */
void tm_run_set_out(uint32_t shot, bool out);
void tm_run_set_hit(uint32_t shot, bool hit);

/* The shots that count (not taken out), and the last of them (NULL when none) */
uint32_t tm_run_counted(const tm_run_t *r);
const tm_shot_t *tm_run_last(const tm_run_t *r);

/* PRS: a stage's score so far, of the shots that count */
typedef struct {
    uint32_t in_time;
    uint32_t hits;                  /* of those in time */
    uint32_t late;
    uint32_t last_in_time_ms;       /* 0 when none */
} tm_tally_t;
tm_tally_t tm_run_tally(const tm_run_t *r);

/* What the run is told */
/* A press, as it goes down; held: the same press still down 1 s later (it matters only for PRS's Stop) */
void tm_run_button(tm_button_t button, bool held);
/* A sound over the gun's line, its peak in dBFS; never the timer's own beep */
void tm_run_sound(uint64_t at_sample, float peak_db);
/* A button pressed or let go by a hand: its click is at the microphone. A sound at that moment is a shot only when it
 * is louder than any click, as an unsuppressed gun's is */
void tm_run_pressed(uint64_t at_sample);

/* The last sound over the line, whatever the state: what the Microphone page shows */
typedef struct {
    uint32_t n;                     /* one more with each */
    float peak_db;
    bool counts;                    /* a shot, in a run */
} tm_heard_t;
const tm_heard_t *tm_run_heard(void);
void tm_run_beep_started(uint64_t at_sample);          /* the beep's first sample, as the microphone heard it */
void tm_run_tick(void);                                /* the clock: call every 10 to 50 ms */

/* Called whenever the run changed (a state, a shot, a call), from the run's task (one listener: the screens). The
 * clock's going on is no change: a screen that shows it reads elapsed_ms as often as it draws it */
typedef void (*tm_run_changed_cb_t)(void *ctx);
void tm_run_set_listener(tm_run_changed_cb_t cb, void *ctx);
