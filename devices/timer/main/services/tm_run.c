/*
 * The timer's run (ADR-036, boards 36.2, 36.3 and 36.8): IPSC and PRS. Times are counted on the codec's sample clock
 * from the beep's first sample, so a shot's time is the samples between the two, whatever the tasks were doing.
 */
#include "tm_run.h"

#include <stddef.h>
#include <string.h>

#include "tm_platform.h"
#include "tm_settings.h"

#define TIME_BEEP_MS        1200        /* PRS: Time is a long beep */
#define WARN_BEEP_MS        150
#define PRS_GRACE_MS        300         /* PRS 3.3.11: a shot up to 0.3 s past the time counts */
#define PRS_AFTER_MS        5000        /* PRS: after Time the microphone listens 5 s more, for late shots */
#define FIXED_START_MS      3000
#define HIT_BUZZ_MS         60          /* a call felt */

static tm_run_t s_run;
static tm_run_changed_cb_t s_cb;
static void *s_cb_ctx;

static void changed(void) {
    if (s_cb) {
        s_cb(s_cb_ctx);
    }
}

static uint32_t ms_since(uint64_t from, uint64_t now) {
    return now > from ? (uint32_t)((now - from) * 1000 / TM_SAMPLE_RATE) : 0;
}

/* A button's click comes 3 to 14 ms before the press or the let-go is read (measured, 61 of them) */
#define PRESS_BEFORE_MS     25
#define PRESS_AFTER_MS      10
#define PRESSES_KEPT        8       /* a sound is told some 50 ms after it began: other presses may have come since */

static uint64_t s_pressed[PRESSES_KEPT];    /* on the sample clock (0: none) */
static unsigned s_pressed_next;
static tm_heard_t s_heard;

void tm_run_pressed(uint64_t at_sample) {
    s_pressed[s_pressed_next] = at_sample;
    s_pressed_next = (s_pressed_next + 1) % PRESSES_KEPT;
}

static bool at_a_press(uint64_t at_sample) {
    for (unsigned i = 0; i < PRESSES_KEPT; i++) {
        uint64_t p = s_pressed[i];
        if (p && (at_sample < p ? ms_since(at_sample, p) <= PRESS_BEFORE_MS
                                : ms_since(p, at_sample) <= PRESS_AFTER_MS)) {
            return true;
        }
    }
    return false;
}

const tm_heard_t *tm_run_heard(void) {
    return &s_heard;
}

/* The wait before the beep, by the timer's Start setting */
static void start_window(void) {
    const tm_settings_t *st = tm_settings();
    tm_start_t start = s_run.timer == TM_TIMER_PRS ? (tm_start_t)st->prs_start : (tm_start_t)st->ipsc_start;
    if (start == TM_START_BUTTON) {
        s_run.start_min_ms = 0;
        s_run.start_max_ms = 0;
    } else if (start == TM_START_FIXED) {
        s_run.start_min_ms = FIXED_START_MS;
        s_run.start_max_ms = FIXED_START_MS;
    } else if (s_run.timer == TM_TIMER_PRS) {   /* PRS 3.3.6: the beep within 1 to 3 s */
        s_run.start_min_ms = 1000;
        s_run.start_max_ms = 3000;
    } else {                                    /* IPSC 8.3.3: within 1 to 4 s */
        s_run.start_min_ms = 1000;
        s_run.start_max_ms = 4000;
    }
}

uint32_t tm_run_counted(const tm_run_t *r) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < r->shots; i++) {
        n += !r->shot[i].out;
    }
    return n;
}

tm_tally_t tm_run_tally(const tm_run_t *r) {
    tm_tally_t t = {0};
    for (uint32_t i = 0; i < r->shots; i++) {
        const tm_shot_t *s = &r->shot[i];
        if (s->out) {
            continue;
        }
        if (s->late) {
            t.late++;
        } else {
            t.in_time++;
            t.hits += s->hit;
            t.last_in_time_ms = s->at_ms;
        }
    }
    return t;
}

const tm_shot_t *tm_run_last(const tm_run_t *r) {
    for (uint32_t i = r->shots; i > 0; i--) {
        if (!r->shot[i - 1].out) {
            return &r->shot[i - 1];
        }
    }
    return NULL;
}

/* A result's time: IPSC 9.2.1, the last shot that counts; PRS, the stage's time */
static void result_time(void) {
    if (s_run.timer == TM_TIMER_IPSC || s_run.cut_short) {
        const tm_shot_t *last = tm_run_last(&s_run);
        s_run.elapsed_ms = last ? last->at_ms : 0;
    } else {
        s_run.elapsed_ms = s_run.stage_ms;
    }
}

/* Strings are counted from 1 again on a new day: the first Start this long after the last run. No time of day is
 * known, only the time between */
#define NEW_DAY_S       (8 * 3600)

static uint32_t s_last_at;              /* the clock at the last run saved, 0 unknown */

static bool new_day(void) {
    uint32_t now = tm_platform_clock_s();
    return s_last_at && now && (now < s_last_at || now - s_last_at >= NEW_DAY_S);   /* less: the clock lost its power */
}

/* The run saved as it stands: at the beep, each shot, each call, its end and a change of timer */
static void keep(tm_kept_run_t run) {
    static tm_kept_t k;
    k.timer = (uint8_t)s_run.timer;
    k.run = (uint8_t)run;
    k.shots = (uint16_t)s_run.shots;
    k.string_no = s_run.string_no;
    k.at_s = s_last_at = tm_platform_clock_s();
    memcpy(k.shot, s_run.shot, s_run.shots * sizeof k.shot[0]);
    tm_platform_keep(&k, offsetof(tm_kept_t, shot) + s_run.shots * sizeof k.shot[0]);
}

/* A run kept before a restart, back in Ready: the shots as far as heard */
static void restore(void) {
    static tm_kept_t k;
    if (!tm_platform_kept(&k)) {
        return;
    }
    s_run.string_no = k.string_no;
    s_last_at = k.at_s;
    if (k.run == TM_KEPT_NONE || k.shots > TM_RUN_MAX_SHOTS || k.timer != s_run.timer) {
        return;
    }
    s_run.shots = k.shots;
    memcpy(s_run.shot, k.shot, k.shots * sizeof k.shot[0]);
    s_run.has_result = true;
    s_run.kept = true;
    s_run.cut_short = k.run == TM_KEPT_RUNNING;
    result_time();
}

const tm_run_t *tm_run_get(void) {
    return &s_run;
}

void tm_run_set_listener(tm_run_changed_cb_t cb, void *ctx) {
    s_cb = cb;
    s_cb_ctx = ctx;
}

void tm_run_init(void) {
    memset(&s_run, 0, sizeof s_run);
    s_run.timer = tm_settings()->timer == TM_TIMER_PRS ? TM_TIMER_PRS : TM_TIMER_IPSC;
    s_run.stage_ms = tm_settings()->prs_stage_ms;
    restore();
    start_window();
    changed();
}

void tm_run_set_timer(tm_timer_t timer) {
    if (s_run.state != TM_STATE_READY) {
        return;                                 /* a timer is changed only in Ready */
    }
    tm_settings_t st = *tm_settings();
    st.timer = (uint8_t)timer;
    tm_settings_set(&st);
    if (timer == s_run.timer) {
        return;
    }
    s_run.timer = timer;
    s_run.has_result = false;
    s_run.kept = false;
    s_run.shots = 0;
    s_run.late_until = 0;
    s_run.stage_ms = st.prs_stage_ms;
    start_window();
    keep(TM_KEPT_NONE);
    changed();
}

void tm_run_set_out(uint32_t shot, bool out) {
    if (s_run.state != TM_STATE_READY || shot >= s_run.shots) {
        return;
    }
    s_run.shot[shot].out = out;
    if (s_run.has_result) {
        result_time();
    }
    keep(s_run.cut_short ? TM_KEPT_RUNNING : TM_KEPT_ENDED);
    changed();
}

void tm_run_set_hit(uint32_t shot, bool hit) {
    if (s_run.state != TM_STATE_READY || shot >= s_run.shots) {
        return;
    }
    s_run.shot[shot].hit = hit;
    keep(s_run.cut_short ? TM_KEPT_RUNNING : TM_KEPT_ENDED);
    changed();
}

static void to_standby(void) {
    start_window();
    uint32_t span = s_run.start_max_ms - s_run.start_min_ms;
    uint32_t wait = s_run.start_min_ms + (span ? tm_platform_random() % (span + 1) : 0);
    const uint32_t lead = tm_platform_beep_lead_ms();
    wait = wait > lead ? wait - lead : 0;           /* the beep heard within the window, not asked for in it */
    s_run.state = TM_STATE_STANDBY;
    s_run.standby_until = tm_platform_samples() + (uint64_t)wait * TM_SAMPLE_RATE / 1000;
    s_run.beep_heard_pending = false;
    s_run.has_result = false;
    s_run.shots = 0;
    s_run.elapsed_ms = 0;
    s_run.warned = 0;
    s_run.kept = false;
    s_run.cut_short = false;
    s_run.late_until = 0;
    s_run.stage_ms = tm_settings()->prs_stage_ms;
    changed();
}

static void to_ready(bool result) {
    s_run.state = TM_STATE_READY;
    s_run.has_result = result;
    if (result) {
        result_time();
        keep(TM_KEPT_ENDED);
    }
    changed();
}

/* PRS's Hit: the latest shot, if it is not yet a hit; with none waiting, a shot the timer did not hear, now */
static void prs_hit(void) {
    tm_shot_t *latest = s_run.shots ? &s_run.shot[s_run.shots - 1] : NULL;
    if (latest && !latest->hit && !latest->out) {
        latest->hit = true;
    } else if (s_run.shots < TM_RUN_MAX_SHOTS) {
        tm_shot_t *s = &s_run.shot[s_run.shots++];
        memset(s, 0, sizeof *s);
        s->at_ms = s_run.elapsed_ms;
        s->hit = true;
    }
    tm_platform_buzz(HIT_BUZZ_MS);
    keep(TM_KEPT_RUNNING);
    changed();
}

void tm_run_button(tm_button_t button, bool held) {
    if (held && !(s_run.state == TM_STATE_RUNNING && s_run.timer == TM_TIMER_PRS)) {
        return;     /* a hold matters only where a press does nothing: PRS's Stop. Its press came first */
    }
    switch (s_run.state) {
    case TM_STATE_READY:
        if (button == TM_BUTTON_BLUE) {         /* Make ready; in PRS after Time, it ends the listening for late shots */
            s_run.state = TM_STATE_ARMED;
            s_run.late_until = 0;
            changed();
        }
        break;
    case TM_STATE_ARMED:                        /* Start, on the RO's call; or Back */
        if (button == TM_BUTTON_BLUE) {
            s_run.string_no = new_day() ? 1 : s_run.string_no + 1;
            to_standby();
        } else {
            s_run.state = TM_STATE_READY;
            changed();
        }
        break;
    case TM_STATE_STANDBY:
        if (button == TM_BUTTON_BLUE) {         /* Cancel: back to Ready, the string not counted */
            s_run.string_no--;
            to_ready(false);
        }
        break;
    case TM_STATE_RUNNING:
        if (s_run.timer == TM_TIMER_IPSC && button == TM_BUTTON_BLUE) {
            to_ready(true);
        } else if (s_run.timer == TM_TIMER_PRS && button == TM_BUTTON_BLUE && held) {
            to_ready(true);
        } else if (s_run.timer == TM_TIMER_PRS && button == TM_BUTTON_YELLOW) {
            prs_hit();
        }
        break;
    }
}

void tm_run_beep_started(uint64_t at_sample) {
    if (s_run.state != TM_STATE_STANDBY || !s_run.beep_heard_pending) {
        return;
    }
    s_run.beep_sample = at_sample;
    s_run.beep_heard_pending = false;
    s_run.state = TM_STATE_RUNNING;
    keep(TM_KEPT_RUNNING);
    changed();
}

void tm_run_sound(uint64_t at_sample, float peak_db) {
    static uint64_t shot_at;            /* the last sound that counted */
    if (shot_at && at_sample >= shot_at && ms_since(shot_at, at_sample) < tm_apart_ms(tm_settings()->apart)) {
        return;                         /* its echo */
    }
    bool counts = peak_db >= TM_PRESS_MAX_DB || !at_a_press(at_sample);
    shot_at = counts ? at_sample : shot_at;
    s_heard = (tm_heard_t){.n = s_heard.n + 1, .peak_db = peak_db, .counts = counts};
    if (!counts) {
        return;
    }
    bool running = s_run.state == TM_STATE_RUNNING;
    bool after_time = s_run.state == TM_STATE_READY && s_run.has_result && at_sample < s_run.late_until;
    if ((!running && !after_time) || at_sample < s_run.beep_sample || s_run.shots >= TM_RUN_MAX_SHOTS) {
        return;
    }
    uint32_t at = ms_since(s_run.beep_sample, at_sample);
    tm_shot_t *s = &s_run.shot[s_run.shots++];
    memset(s, 0, sizeof *s);
    s->at_ms = at;
    s->late = s_run.timer == TM_TIMER_PRS && at > s_run.stage_ms + PRS_GRACE_MS;
    keep(running ? TM_KEPT_RUNNING : TM_KEPT_ENDED);
    changed();
}

/* PRS's warnings, by its setting, and Time: the stage ends there, its late shots still heard 5 s */
static void prs_tick(void) {
    uint32_t left = s_run.elapsed_ms < s_run.stage_ms ? s_run.stage_ms - s_run.elapsed_ms : 0;
    const uint32_t lead = tm_platform_beep_lead_ms();       /* each beep heard at its moment, not asked for then */
    tm_warn_t warn = (tm_warn_t)tm_settings()->prs_warnings;
    if (warn == TM_WARN_30_10 && left <= 30000 + lead && !(s_run.warned & 1) && s_run.stage_ms > 30000) {
        s_run.warned |= 1;
        tm_platform_beep(tm_beep_hz(), WARN_BEEP_MS);
    }
    if (warn != TM_WARN_NONE && left <= 10000 + lead && !(s_run.warned & 2) && s_run.stage_ms > 10000) {
        s_run.warned |= 2;
        tm_platform_beep(tm_beep_hz(), WARN_BEEP_MS);
    }
    if (left <= lead && !(s_run.warned & 4)) {              /* Time, called */
        s_run.warned |= 4;
        tm_platform_beep(tm_beep_hz(), TIME_BEEP_MS);
    }
    if (left == 0) {
        s_run.late_until = s_run.beep_sample + (uint64_t)(s_run.stage_ms + PRS_AFTER_MS) * TM_SAMPLE_RATE / 1000;
        to_ready(true);
    }
}

void tm_run_tick(void) {
    uint64_t now = tm_platform_samples();
    if (s_run.state == TM_STATE_STANDBY) {
        if (!s_run.beep_heard_pending && now >= s_run.standby_until) {
            s_run.beep_heard_pending = true;
            tm_platform_beep(tm_beep_hz(), TM_BEEP_MS);
        }
        return;
    }
    if (s_run.state != TM_STATE_RUNNING) {
        return;
    }
    s_run.elapsed_ms = ms_since(s_run.beep_sample, now);   /* the clock: read by the face, never a change */
    if (s_run.timer == TM_TIMER_PRS) {
        prs_tick();
    } else if (tm_settings()->par_ms && !(s_run.warned & 1) && s_run.elapsed_ms + tm_platform_beep_lead_ms() >= tm_settings()->par_ms) {
        s_run.warned |= 1;
        tm_platform_beep(tm_beep_hz(), TM_BEEP_MS);
    }
}
