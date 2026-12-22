/*
 * The timer's sound on the StopWatch: the ES8311 (0x18) through esp_codec_dev, one I2S port in both directions at 48 kHz
 * (ADR-036). The codec's supply and the amplifier are on the expander. The ES8311 arms its capture only by a write to its
 * SYSTEM register while the I2S clock runs (M5Stack's finding, M5Unified): written three times after the start.
 *
 * A beep reaches the speaker only once the blocks queued before it have played, some 40 ms after its write, and that
 * wait is not fixed. So a beep's moment is where the microphone hears it, on the same sample clock as the shots: the
 * first sample within 12 dB of the peak in the 100 ms after its write. While the timer beeps, and 50 ms after, a sound
 * counts only when it is louder than that beep at the microphone.
 */
#include "tm_audio.h"

#include <inttypes.h>
#include <math.h>
#include <stdatomic.h>
#include <string.h>

#include "driver/i2s_std.h"
#include "es8311_codec.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tm_board.h"
#include "tm_log.h"

static const char *TAG = "tm_audio";

#define BLOCK               480                 /* 10 ms of samples */
#define DMA_BUFFERS         4                   /* 5 ms each: a fetch later than 15 ms loses the oldest */
#define DMA_SAMPLES         (BLOCK / 2)
#define CLIP                32700
#define HOLD_SAMPLES        (TM_AUDIO_RATE / 20)    /* a sound ends 50 ms after its last sample over the line */
#define RAMP_SAMPLES        (TM_AUDIO_RATE / 400)   /* a beep's edges, 2.5 ms, so it starts and ends without a click */
#define SWEEP_REPORT        (TM_AUDIO_RATE / 20)
/* The amplifier (AW8737A) on this many blocks before a tone's first sample: with 2, a beep's first 17 ms were quiet */
#define AMP_LEAD_BLOCKS     8
#define AMP_TAIL_MS         60
#define ONSET_WINDOW        (TM_AUDIO_RATE / 10)    /* a beep is looked for in the 100 ms after its write */
#define ONSET_MIN           1036                    /* -30 dBFS: a beep quieter at the microphone was not heard */
#define OWN_TAIL            (TM_AUDIO_RATE / 20)    /* the speaker's ring and the room's echo after a beep */
#define DRILL_LINE          1464                    /* -27 dBFS: a drill's clicks are far quieter than a shot */
#define CLICK_SAMPLES       (TM_AUDIO_RATE / 100)   /* a drill's click: 10 ms of the beep's tone */
#define TASK_STACK          6144
#define TASK_PRIO           18
/* Not Wi-Fi's core: its task goes before any other there, and joining a network held a fetch up for 40 ms. On this one
 * the sound goes before the screen's drawing */
#define TASK_CORE           1

static i2s_chan_handle_t s_tx;
static i2s_chan_handle_t s_rx;
static esp_codec_dev_handle_t s_codec;
static tm_audio_state_t s_state = {.out_volume = 85, .in_gain_db = 24.0f, .line_db = -12.0f, .floor_db = -120.0f,
                                   .peak_db = -120.0f};
static tm_sweep_point_t s_sweep[TM_SWEEP_POINTS];       /* the last sweep's, written by the audio task */
static atomic_int s_sweep_n;
static atomic_bool s_sweeping, s_sweep_stop;
static atomic_int s_level;              /* the loudest sample since tm_audio_level */
static tm_sound_cb_t s_sound_cb;
static void *s_sound_ctx;
static tm_beep_cb_t s_beep_cb;
static void *s_beep_ctx;

/* What the task is asked to play: written by the asker, taken by the task */
typedef struct {
    uint32_t hz_from;
    uint32_t hz_to;
    uint32_t samples;
    int volume;
    tm_tone_t tone;
    bool sweep;
    uint32_t clicks;        /* a drill: clicks after the beep, at every multiple of click_every from its first sample */
    uint32_t click_every;
} tone_req_t;

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static tone_req_t s_req;
static atomic_bool s_req_new;
static atomic_uint s_drill_clicks;     /* the next beep's drill, asked by tm_audio_drill */
static atomic_uint s_drill_every;
static atomic_uint s_listen_ms;         /* asked: how long to listen, from the next block */
static atomic_bool s_listen_new;

static atomic_uint s_fetch_max_us;      /* the longest between two fetches since tm_audio_fetch_max_us */
static atomic_uint s_overrun;           /* buffers the driver dropped, not fetched in time, since the last fetch */

static float db(float v) {
    return v > 0.5f ? 20.0f * log10f(v / 32768.0f) : -120.0f;
}

/* ---- the codec ------------------------------------------------------------------------------------------------------ */

static bool overrun_cb(i2s_chan_handle_t rx, i2s_event_data_t *event, void *ctx) {
    (void)rx;
    (void)event;
    (void)ctx;
    atomic_fetch_add(&s_overrun, 1);
    return false;
}

static esp_err_t i2s_start(void) {
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.auto_clear = true;                     /* silence, not the last block again, when nothing is written */
    chan.dma_desc_num = DMA_BUFFERS;
    chan.dma_frame_num = DMA_SAMPLES;
    esp_err_t err = i2s_new_channel(&chan, &s_tx, &s_rx);
    if (err != ESP_OK) {
        return err;
    }
    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(TM_AUDIO_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = TM_I2S_MCLK,
            .bclk = TM_I2S_BCLK,
            .ws = TM_I2S_WS,
            .dout = TM_I2S_DOUT,
            .din = TM_I2S_DIN,
        },
    };
    std.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    err = i2s_channel_init_std_mode(s_tx, &std);
    if (err == ESP_OK) {
        err = i2s_channel_init_std_mode(s_rx, &std);
    }
    if (err == ESP_OK) {
        const i2s_event_callbacks_t cbs = {.on_recv_q_ovf = overrun_cb};
        err = i2s_channel_register_event_callback(s_rx, &cbs, NULL);
    }
    return err;
}

static esp_err_t codec_start(void) {
    audio_codec_i2c_cfg_t i2c_cfg = {.port = TM_I2C_PORT, .addr = ES8311_CODEC_DEFAULT_ADDR,
                                     .bus_handle = tm_board_i2c()};
    const audio_codec_ctrl_if_t *ctrl = audio_codec_new_i2c_ctrl(&i2c_cfg);
    const audio_codec_gpio_if_t *gpio = audio_codec_new_gpio();
    audio_codec_i2s_cfg_t i2s_cfg = {.port = I2S_NUM_0, .rx_handle = s_rx, .tx_handle = s_tx};
    const audio_codec_data_if_t *data = audio_codec_new_i2s_data(&i2s_cfg);
    if (!ctrl || !gpio || !data) {
        return ESP_ERR_NO_MEM;
    }
    es8311_codec_cfg_t es = {
        .ctrl_if = ctrl,
        .gpio_if = gpio,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH,
        .pa_pin = -1,                           /* the amplifier is on the expander: switched here */
        .use_mclk = true,
        .master_mode = false,
    };
    const audio_codec_if_t *codec_if = es8311_codec_new(&es);
    if (!codec_if) {
        return ESP_FAIL;
    }
    esp_codec_dev_cfg_t dev = {.dev_type = ESP_CODEC_DEV_TYPE_IN_OUT, .codec_if = codec_if, .data_if = data};
    s_codec = esp_codec_dev_new(&dev);
    if (!s_codec) {
        return ESP_FAIL;
    }
    esp_codec_dev_sample_info_t fs = {.bits_per_sample = 16, .channel = 1, .sample_rate = TM_AUDIO_RATE};
    if (esp_codec_dev_open(s_codec, &fs) != ESP_CODEC_DEV_OK) {
        return ESP_FAIL;
    }
    esp_codec_dev_set_out_vol(s_codec, s_state.out_volume);
    esp_codec_dev_set_in_gain(s_codec, s_state.in_gain_db);
    if (tm_audio_set_analog_gain(0) != ESP_OK) {    /* after the open, which sets 30 dB */
        return ESP_FAIL;
    }
    for (int i = 0; i < 3; i++) {               /* the capture armed while the clock runs */
        vTaskDelay(pdMS_TO_TICKS(30));
        esp_codec_dev_write_reg(s_codec, 0x0D, 0x01);
    }
    return ESP_OK;
}

/* ---- the tone ------------------------------------------------------------------------------------------------------- */

typedef struct {
    tone_req_t req;
    uint32_t done;          /* samples written */
    uint32_t phase;         /* a whole turn is 2^32 */
    bool active;
    int lead;               /* blocks of silence still to write before the tone, the amplifier on */
    int64_t amp_off_us;     /* when the amplifier goes off after the last tone */
    uint32_t sweep_acc_n;
    float sweep_acc_peak;
} tone_t;

static uint32_t tone_hz(const tone_t *t) {
    if (!t->req.sweep || t->req.samples == 0) {
        return t->req.hz_from;
    }
    double k = (double)t->done / t->req.samples;    /* a log sweep: each octave the same time */
    return (uint32_t)(t->req.hz_from * pow((double)t->req.hz_to / t->req.hz_from, k));
}

/* One block of the tone: its pitch set once a block (a sweep steps every 10 ms), its phase in whole numbers (the
 * ESP32-S3 has no double-precision unit) */
static uint32_t tone_total(const tone_req_t *r) {
    return r->clicks ? r->clicks * r->click_every + CLICK_SAMPLES : r->samples;
}

/* How loud the tone is at its sample `done`, 0 to 1: the beep with ramped edges, then a drill's clicks, which start
 * at full level as a shot does */
static float tone_envelope(const tone_req_t *r, uint32_t done) {
    if (done >= r->samples) {
        uint32_t k = r->click_every ? done / r->click_every : 0;
        uint32_t at = r->click_every ? done % r->click_every : 0;
        if (k == 0 || k > r->clicks || at >= CLICK_SAMPLES) {
            return 0.0f;
        }
        uint32_t left = CLICK_SAMPLES - at;
        return left < RAMP_SAMPLES ? (float)left / RAMP_SAMPLES : 1.0f;
    }
    uint32_t left = r->samples - done;
    return done < RAMP_SAMPLES ? (float)done / RAMP_SAMPLES : left < RAMP_SAMPLES ? (float)left / RAMP_SAMPLES : 1.0f;
}

static void tone_fill(tone_t *t, int16_t *out, int n) {
    const float full = 32767.0f * (float)t->req.volume / 100.0f;
    const uint32_t step = (uint32_t)(((uint64_t)tone_hz(t) << 32) / TM_AUDIO_RATE);
    const uint32_t total = tone_total(&t->req);
    for (int i = 0; i < n; i++) {
        if (!t->active || t->done >= total) {
            out[i] = 0;
            t->active = false;
            continue;
        }
        float ramp = tone_envelope(&t->req, t->done);
        float v = t->req.tone == TM_TONE_SINE ? sinf((float)t->phase * (2.0f * (float)M_PI / 4294967296.0f))
                                              : (t->phase < 0x80000000u ? 1.0f : -1.0f);
        out[i] = (int16_t)(v * full * ramp);
        t->phase += step;   /* wraps at a whole turn */
        t->done++;
    }
}

/* ---- listening ------------------------------------------------------------------------------------------------------ */

typedef struct {
    bool on;
    uint64_t start;         /* the sample the listening began at */
    uint64_t end;
    int32_t line;
    uint64_t own_until;     /* the timer's own beep, heard until this sample: a sound must be louder than own_line */
    int32_t own_line;
    uint64_t drill_until;   /* a drill's clicks, until this sample: they need only DRILL_LINE */
    /* the sound being heard */
    bool in_sound;
    uint64_t s0;
    uint64_t peak_at;
    uint64_t last_above;
    int32_t peak;
    uint32_t clips;
    /* this second */
    uint64_t sum_sq;        /* a second of squares fits: 48000 x 2^30 */
    int32_t sec_peak;
    uint32_t sec_n;
} listen_t;

static void sound_end(listen_t *l) {
    float peak_db = db((float)l->peak);
    uint32_t t_ms = (uint32_t)((l->s0 - l->start) * 1000 / TM_AUDIO_RATE);
    tm_log(TAG, "sound t=%" PRIu32 " at=%" PRIu64 " peak=%.1f rise_us=%" PRIu32 " clip_ms=%.1f len_ms=%" PRIu32, t_ms,
             l->s0 * 1000 / TM_AUDIO_RATE, peak_db,
             (uint32_t)((l->peak_at - l->s0) * 1000000 / TM_AUDIO_RATE), l->clips * 1000.0f / TM_AUDIO_RATE,
             (uint32_t)((l->last_above - l->s0) * 1000 / TM_AUDIO_RATE));
    s_state.sounds++;
    if (s_sound_cb) {
        s_sound_cb(l->s0, peak_db, l->clips, s_sound_ctx);
    }
    l->in_sound = false;
}

static void listen_block(listen_t *l, const int16_t *in, int n, uint64_t first) {
    int32_t loudest = 0;
    for (int i = 0; i < n; i++) {
        int32_t a = in[i] < 0 ? -(int32_t)in[i] : in[i];
        uint64_t at = first + (uint64_t)i;
        l->sum_sq += (uint64_t)((uint32_t)a * (uint32_t)a);
        l->sec_peak = a > l->sec_peak ? a : l->sec_peak;
        loudest = a > loudest ? a : loudest;
        int32_t line = at < l->drill_until && DRILL_LINE < l->line ? DRILL_LINE : l->line;
        line = at < l->own_until && l->own_line > line ? l->own_line : line;
        if (a >= line) {
            if (!l->in_sound) {
                l->in_sound = true;
                l->s0 = at;
                l->peak = 0;
                l->clips = 0;
            }
            l->last_above = at;
        }
        if (l->in_sound) {
            if (a > l->peak) {
                l->peak = a;
                l->peak_at = at;
            }
            l->clips += a >= CLIP;
            if (at - l->last_above > HOLD_SAMPLES) {
                sound_end(l);
            }
        }
    }
    if (loudest > atomic_load(&s_level)) {      /* a read between the two loses at most this block */
        atomic_store(&s_level, loudest);
    }
    l->sec_n += (uint32_t)n;
    if (l->sec_n >= TM_AUDIO_RATE) {
        s_state.floor_db = db(sqrtf((float)(l->sum_sq / l->sec_n)));
        s_state.peak_db = db((float)l->sec_peak);
        if (l->on) {
            tm_log(TAG, "floor rms=%.1f peak=%.1f", s_state.floor_db, s_state.peak_db);
        }
        l->sum_sq = 0;
        l->sec_peak = 0;
        l->sec_n = 0;
    }
}

/* ---- the beep as heard ---------------------------------------------------------------------------------------------- */

typedef struct {
    bool on;                /* the microphone's samples after a beep's write being kept */
    bool beep;              /* a beep (its moment reported), not a sweep */
    uint64_t from;          /* the sample the write was at: the window's first */
    uint32_t n;
    uint32_t hz;
    uint32_t ms;
} onset_t;

static int16_t s_onset[ONSET_WINDOW];
static uint32_t s_late;                 /* the last heard beep's samples from its write to the microphone */
static int32_t s_own_line = CLIP;       /* during a beep, a sound must reach this: until one is heard, full scale */

static void onset_found(const onset_t *o, listen_t *l) {
    int32_t peak = 0;
    for (uint32_t i = 0; i < ONSET_WINDOW; i++) {
        int32_t a = s_onset[i] < 0 ? -(int32_t)s_onset[i] : s_onset[i];
        peak = a > peak ? a : peak;
    }
    bool heard = peak >= ONSET_MIN;
    if (heard) {
        uint32_t i = 0;
        while (i < ONSET_WINDOW && (s_onset[i] < 0 ? -(int32_t)s_onset[i] : s_onset[i]) < peak / 4) {
            i++;
        }
        s_late = i;
        if (o->beep) {
            s_own_line = peak * 2 < CLIP ? peak * 2 : CLIP;     /* 6 dB over the beep at the microphone */
            l->own_line = s_own_line;
        }
    }
    uint64_t at = o->from + s_late;
    if (o->beep && s_beep_cb) {
        s_beep_cb(at, s_beep_ctx);
    }
    uint32_t t_ms = l->on && at >= l->start ? (uint32_t)((at - l->start) * 1000 / TM_AUDIO_RATE) : 0;
    tm_log(TAG, "beep t=%" PRIu32 " hz=%" PRIu32 " ms=%" PRIu32 " heard=%d late_ms=%.1f mic=%.1f", t_ms, o->hz,
             o->ms, heard, s_late * 1000.0f / TM_AUDIO_RATE, db((float)peak));
}

/* ---- the task ------------------------------------------------------------------------------------------------------- */

/* What the microphone gave, in order: the clock goes on by it, and it is listened to */
static void hear(listen_t *l, onset_t *o, const int16_t *in, uint32_t n) {
    uint64_t first = s_state.samples;
    s_state.samples += n;
    listen_block(l, in, (int)n, first);
    if (o->on) {
        uint32_t take = ONSET_WINDOW - o->n < n ? ONSET_WINDOW - o->n : n;
        memcpy(&s_onset[o->n], in, take * sizeof in[0]);
        o->n += take;
        if (o->n >= ONSET_WINDOW) {
            o->on = false;
            onset_found(o, l);
        }
    }
}

/* Samples dropped before they were fetched, as silence: a sound in them is not heard, but every time after them is right */
static void hear_lost(listen_t *l, onset_t *o, uint32_t lost) {
    static const int16_t SILENCE[BLOCK];
    s_state.lost_ms += lost * 1000 / TM_AUDIO_RATE;
    tm_log(TAG, "lost ms=%" PRIu32 " at=%" PRIu64, lost * 1000 / TM_AUDIO_RATE, s_state.samples * 1000 / TM_AUDIO_RATE);
    while (lost) {
        uint32_t n = lost < BLOCK ? lost : BLOCK;
        hear(l, o, SILENCE, n);
        lost -= n;
    }
}

/* It waits for the microphone and for nothing else that can be slow: its lines go through tm_log, what it hears is posted */
static void audio_task(void *arg) {
    (void)arg;
    static int16_t in[BLOCK];
    static int16_t out[BLOCK];
    tone_t tone = {0};
    listen_t l = {0};
    onset_t o = {0};
    int64_t fetched_us = 0;
    for (;;) {
        size_t got = 0;
        if (i2s_channel_read(s_rx, in, sizeof in, &got, 100) != ESP_OK || got == 0) {
            continue;
        }
        const uint32_t n = got / sizeof in[0], overrun = atomic_exchange(&s_overrun, 0);
        const int64_t now = esp_timer_get_time();
        if (fetched_us) {                       /* the first fetch: what was dropped before it is no loss */
            const uint32_t late = (uint32_t)(now - fetched_us);
            if (late > atomic_load(&s_fetch_max_us)) {
                atomic_store(&s_fetch_max_us, late);
            }
            if (overrun) {
                hear_lost(&l, &o, overrun * DMA_SAMPLES);
            }
        }
        fetched_us = now;

        if (atomic_exchange(&s_listen_new, false)) {
            uint32_t ms = atomic_load(&s_listen_ms);
            l.on = ms > 0;
            l.start = s_state.samples;
            l.end = l.start + (uint64_t)ms * TM_AUDIO_RATE / 1000;
            l.line = (int32_t)(32768.0f * powf(10.0f, s_state.line_db / 20.0f));
            l.in_sound = false;
            s_state.sounds = 0;
            s_state.listening = l.on;
        }
        hear(&l, &o, in, n);
        if (l.on && s_state.samples >= l.end) {
            if (l.in_sound) {
                sound_end(&l);
            }
            l.on = false;
            s_state.listening = false;
            tm_log(TAG, "listen done sounds=%" PRIu32, s_state.sounds);
        }
        s_state.listen_left_ms = l.on ? (uint32_t)((l.end - s_state.samples) * 1000 / TM_AUDIO_RATE) : 0;

        if (atomic_exchange(&s_req_new, false)) {
            portENTER_CRITICAL(&s_lock);
            tone.req = s_req;
            portEXIT_CRITICAL(&s_lock);
            tone.done = 0;
            tone.phase = 0;
            tone.sweep_acc_n = 0;
            tone.sweep_acc_peak = 0;
            tm_board_ioe_write(TM_IOE_AMPLIFIER, true);     /* never a wait here: the microphone's blocks keep coming */
            tone.amp_off_us = 0;
            tone.lead = AMP_LEAD_BLOCKS;
            tone.active = true;
        }
        if (tone.active && tone.lead > 0) {
            memset(out, 0, (size_t)n * sizeof out[0]);
            size_t wrote = 0;
            i2s_channel_write(s_tx, out, (size_t)n * sizeof out[0], &wrote, 50);
            if (--tone.lead == 0) {                         /* the next block written is the tone's first */
                o = (onset_t){.on = true, .beep = !tone.req.sweep, .from = s_state.samples, .hz = tone.req.hz_from,
                              .ms = tone.req.samples * 1000 / TM_AUDIO_RATE};
                if (o.beep) {
                    l.own_until = o.from + ONSET_WINDOW + tone.req.samples + OWN_TAIL;
                    l.own_line = s_own_line;
                    if (tone.req.clicks) {
                        l.drill_until = o.from + (uint64_t)(tone.req.clicks + 1) * tone.req.click_every;
                    }
                }
            }
        } else if (tone.active) {
            if (tone.req.sweep && atomic_exchange(&s_sweep_stop, false)) {
                tone.done = tone_total(&tone.req);
            }
            uint32_t hz = tone_hz(&tone);
            tone_fill(&tone, out, (int)n);
            size_t wrote = 0;
            i2s_channel_write(s_tx, out, (size_t)n * sizeof out[0], &wrote, 50);
            if (tone.req.sweep) {
                int32_t p = 0;
                for (uint32_t i = 0; i < n; i++) {
                    int32_t a = in[i] < 0 ? -(int32_t)in[i] : in[i];
                    p = a > p ? a : p;
                }
                tone.sweep_acc_peak = (float)p > tone.sweep_acc_peak ? (float)p : tone.sweep_acc_peak;
                tone.sweep_acc_n += n;
                if (tone.sweep_acc_n >= SWEEP_REPORT) {
                    tm_log(TAG, "sweep hz=%" PRIu32 " mic=%.1f", hz, db(tone.sweep_acc_peak));
                    int k = atomic_load(&s_sweep_n);
                    if (k < TM_SWEEP_POINTS) {
                        s_sweep[k] = (tm_sweep_point_t){.hz = (uint16_t)hz, .db = db(tone.sweep_acc_peak)};
                        atomic_store(&s_sweep_n, k + 1);
                    }
                    tone.sweep_acc_n = 0;
                    tone.sweep_acc_peak = 0;
                }
            }
            if (!tone.active) {
                atomic_store(&s_sweeping, false);
                tone.amp_off_us = esp_timer_get_time() + AMP_TAIL_MS * 1000;
            }
        } else if (tone.amp_off_us && esp_timer_get_time() >= tone.amp_off_us) {
            tm_board_ioe_write(TM_IOE_AMPLIFIER, false);
            tone.amp_off_us = 0;
        }
    }
}

/* ---- the asking side ------------------------------------------------------------------------------------------------ */

static esp_err_t ask_tone(const tone_req_t *r) {
    if (!s_state.up) {
        return ESP_ERR_INVALID_STATE;
    }
    portENTER_CRITICAL(&s_lock);
    s_req = *r;
    portEXIT_CRITICAL(&s_lock);
    atomic_store(&s_req_new, true);
    return ESP_OK;
}

esp_err_t tm_audio_beep(uint32_t hz, uint32_t ms, int volume, tm_tone_t tone) {
    if (hz < 100 || hz > 12000 || ms == 0 || ms > 5000 || volume < 0 || volume > 100) {
        return ESP_ERR_INVALID_ARG;
    }
    tone_req_t r = {.hz_from = hz, .hz_to = hz, .samples = ms * (TM_AUDIO_RATE / 1000), .volume = volume,
                    .tone = tone, .clicks = atomic_exchange(&s_drill_clicks, 0)};
    r.click_every = atomic_load(&s_drill_every) * (TM_AUDIO_RATE / 1000);
    return ask_tone(&r);
}

esp_err_t tm_audio_drill(uint32_t clicks, uint32_t every_ms) {
    if (clicks == 0 || clicks > 20 || every_ms < 500 || every_ms > 5000) {
        return ESP_ERR_INVALID_ARG;
    }
    atomic_store(&s_drill_every, every_ms);
    atomic_store(&s_drill_clicks, clicks);
    return ESP_OK;
}

esp_err_t tm_audio_sweep(uint32_t hz_from, uint32_t hz_to, uint32_t ms, int volume) {
    if (hz_from < 100 || hz_to > 16000 || hz_to <= hz_from || ms < 200 || ms > 20000 || volume < 0 || volume > 100) {
        return ESP_ERR_INVALID_ARG;
    }
    tone_req_t r = {.hz_from = hz_from, .hz_to = hz_to, .samples = ms * (TM_AUDIO_RATE / 1000), .volume = volume,
                    .tone = TM_TONE_SINE, .sweep = true};
    atomic_store(&s_sweep_n, 0);
    atomic_store(&s_sweep_stop, false);
    atomic_store(&s_sweeping, true);
    esp_err_t err = ask_tone(&r);
    if (err != ESP_OK) {
        atomic_store(&s_sweeping, false);
    }
    return err;
}

int tm_audio_sweep_points(tm_sweep_point_t *out, int max, bool *running) {
    *running = atomic_load(&s_sweeping);
    int n = atomic_load(&s_sweep_n);
    n = n < max ? n : max;
    memcpy(out, s_sweep, (size_t)n * sizeof out[0]);
    return n;
}

void tm_audio_sweep_stop(void) {
    if (atomic_load(&s_sweeping)) {
        atomic_store(&s_sweep_stop, true);
    }
}

void tm_audio_listen(uint32_t seconds, float line_db) {
    s_state.line_db = line_db;
    atomic_store(&s_listen_ms, seconds * 1000);
    atomic_store(&s_listen_new, true);
}

void tm_audio_set_out_volume(int volume) {
    s_state.out_volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
    if (s_codec) {
        esp_codec_dev_set_out_vol(s_codec, s_state.out_volume);
    }
}

void tm_audio_set_in_gain(float gain_db) {
    s_state.in_gain_db = gain_db;
    if (s_codec) {
        esp_codec_dev_set_in_gain(s_codec, gain_db);
    }
}

esp_err_t tm_audio_set_analog_gain(int db) {
    if (!s_codec || db < 0 || db > 30 || db % 3) {
        return ESP_ERR_INVALID_ARG;
    }
    return esp_codec_dev_write_reg(s_codec, 0x14, 0x10 | (db / 3)) == ESP_CODEC_DEV_OK ? ESP_OK : ESP_FAIL;
}

void tm_audio_set_sound_cb(tm_sound_cb_t cb, void *ctx) {
    s_sound_cb = cb;
    s_sound_ctx = ctx;
}

void tm_audio_set_beep_cb(tm_beep_cb_t cb, void *ctx) {
    s_beep_cb = cb;
    s_beep_ctx = ctx;
}

float tm_audio_level(void) {
    return db((float)atomic_exchange(&s_level, 0));
}

uint32_t tm_audio_fetch_max_us(void) {
    return atomic_exchange(&s_fetch_max_us, 0);
}

uint64_t tm_audio_samples(void) {
    return s_state.samples;
}

tm_audio_state_t tm_audio_state(void) {
    return s_state;
}

esp_err_t tm_audio_start(void) {
    esp_err_t err = tm_board_ioe_write(TM_IOE_AUDIO_POWER, true);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "the codec's supply did not switch on: %s", esp_err_to_name(err));
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    err = i2s_start();
    if (err == ESP_OK) {
        err = codec_start();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "the codec did not start: %s", esp_err_to_name(err));
        return err;
    }
    s_state.up = true;
    if (xTaskCreatePinnedToCore(audio_task, "tm_audio", TASK_STACK, NULL, TASK_PRIO, NULL, TASK_CORE) != pdPASS) {
        s_state.up = false;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "codec up, %d Hz, volume %d, microphone gain %.0f dB", TM_AUDIO_RATE, s_state.out_volume,
             s_state.in_gain_db);
    return ESP_OK;
}
