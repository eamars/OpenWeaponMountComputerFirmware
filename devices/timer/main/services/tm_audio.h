/*
 * The timer's sound (ADR-036): the ES8311's speaker and microphone on one I2S port, so a beep played and a sound heard
 * are on one sample clock. One task owns the codec; the beep, the sweep and the listening are asked of it.
 *
 * What it logs (one line each, the tag "tm_audio"), times in ms of the sample clock from the listening's start:
 *   sound t=<ms> peak=<dBFS> rise_us=<to the peak> clip_ms=<at full scale> len_ms=<above the line>
 *   floor rms=<dBFS> peak=<dBFS>          each second of listening
 *   beep t=<ms> hz=<hz> ms=<ms> heard=<0|1> late_ms=<from its write> mic=<dBFS>
 *                                         100 ms after a beep's write: where the microphone heard it (its moment, as
 *                                         the run takes it), or, not heard, the last heard beep's lateness after the write
 *   lost ms=<ms> at=<ms>                  samples dropped before they were fetched: the clock goes on over them, so the
 *                                         times after them are right, but a sound in them is not heard
 *   sweep hz=<hz> mic=<dBFS>              every 50 ms of a sweep: what the microphone hears of the speaker
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "tm_tone.h"

#define TM_AUDIO_RATE   48000

typedef enum {
    TM_TONE_SQUARE = 0,     /* the loudest for its peak, as commercial timers' beeps */
    TM_TONE_SINE = 1,
} tm_tone_t;

typedef struct {
    bool up;                /* the codec answered and its I2S runs */
    bool listening;
    uint32_t listen_left_ms;
    float line_db;          /* what counts as a sound */
    uint32_t sounds;        /* sounds heard in this listening */
    float floor_db;         /* the last second's RMS */
    float peak_db;          /* the last second's peak */
    int out_volume;         /* 0 to 100 */
    float in_gain_db;
    uint64_t samples;       /* read since start: the sample clock */
    uint32_t lost_ms;       /* of them, dropped before they were fetched, in all */
} tm_audio_state_t;

/* A sound heard, for the timer's own use (the run's task) */
typedef void (*tm_sound_cb_t)(uint64_t at_sample, float peak_db, uint32_t clip_samples, void *ctx);

esp_err_t tm_audio_start(void);

/* A beep: hz, ms, volume 0 to 100 of full scale, square or sine. Returns at once; the audio task plays it */
esp_err_t tm_audio_beep(uint32_t hz, uint32_t ms, int volume, tm_tone_t tone);

/* A drill, to prove the times: the next beep is followed by `clicks` short clicks of its tone, at every multiple of
 * every_ms (500 to 5000) from its first sample, in the same stream, so each is heard as a shot at exactly that time */
esp_err_t tm_audio_drill(uint32_t clicks, uint32_t every_ms);

/* A sweep from hz_from to hz_to over ms, logged as the microphone hears it */
esp_err_t tm_audio_sweep(uint32_t hz_from, uint32_t hz_to, uint32_t ms, int volume);

/* The sweep's points as the microphone heard them so far, at most `max`; running: it goes on. And stopped */
int tm_audio_sweep_points(tm_sweep_point_t *out, int max, bool *running);
void tm_audio_sweep_stop(void);

/* Listen for s seconds (0 stops), a sound being anything over line_db (dBFS) */
void tm_audio_listen(uint32_t seconds, float line_db);

void tm_audio_set_out_volume(int volume);
void tm_audio_set_in_gain(float db);

/* The microphone's analog gain, before the converter: 0 to 30 dB in steps of 3. It is 0: at the driver's 30 the timer's
 * own beep overloads the converter, and a press and a shot read the same. The gain above only scales the result */
esp_err_t tm_audio_set_analog_gain(int db);

void tm_audio_set_sound_cb(tm_sound_cb_t cb, void *ctx);

/* A beep's moment: its first sample as the microphone heard it, on the sample clock, reported 100 ms after its write
 * (one listener: the run). The timer's own beep is never a sound: while it plays a sound must be louder than it */
typedef void (*tm_beep_cb_t)(uint64_t at_sample, void *ctx);
void tm_audio_set_beep_cb(tm_beep_cb_t cb, void *ctx);

/* The sample clock now */
uint64_t tm_audio_samples(void);

/* The loudest sample heard since the last call, dBFS (one reader: the Microphone page) */
float tm_audio_level(void);

/* The longest between two fetches of samples since the last call, in microseconds (one reader: the remote control). It is
 * 10 ms as a rule; more than 15 can lose some */
uint32_t tm_audio_fetch_max_us(void);

tm_audio_state_t tm_audio_state(void);
