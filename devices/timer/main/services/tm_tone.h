/*
 * The beep's tone, found by the timer itself (ADR-036, board 36.4): the speaker sweeps, the timer's own microphone
 * measures it, and each tone is weighed by what an earmuff lets through, so the pick is the loudest at a covered ear.
 * Plain C: the same file runs on a PC.
 */
#pragma once

#include <stdint.h>

#define TM_TONE_MIN_HZ  1000
#define TM_TONE_MAX_HZ  5000
#define TM_SWEEP_MS     5000
#define TM_SWEEP_POINTS 128

typedef struct {
    uint16_t hz;
    float db;                   /* at the microphone, dBFS */
} tm_sweep_point_t;

/* A point as a covered ear has it: a passive earmuff cuts 28 dB at 1 kHz and 38 dB at 4 kHz, 5 dB more an octave */
float tm_tone_at_ear(tm_sweep_point_t p);

/* The tone to beep at, to the nearest 100 Hz; 0 when the sweep was hardly heard */
uint32_t tm_tone_pick(const tm_sweep_point_t *p, int n);
