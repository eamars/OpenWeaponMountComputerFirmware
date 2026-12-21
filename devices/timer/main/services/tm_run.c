/*
 * The timer's run (ADR-036, boards 36.2, 36.3 and 36.8): IPSC and PRS. Times are counted on the codec's sample clock
 * from the beep's first sample, so a shot's time is the samples between the two, whatever the tasks were doing.
 */
#include "tm_run.h"

#include <stddef.h>
#include <string.h>

#include "tm_platform.h"

#define BEEP_HZ             2700
#define BEEP_MS             300
#define TIME_BEEP_MS        1200        /* PRS: Time is a long beep */
#define WARN_BEEP_MS        150
#define PRS_GRACE_MS        300         /* PRS 3.3.11: a shot up to 0.3 s past the time counts */
#define PRS_STAGE_MS        90000       /* the rules' example; set on the timer or by the station later */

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

static void start_window(void) {
    if (s_run.timer == TM_TIMER_PRS) {          /* PRS 3.3.6: the beep within 1 to 3 s */
        s_run.start_min_ms = 1000;
        s_run.start_max_ms = 3000;
    } else {                                    /* IPSC 8.3.3: within 1 to 4 s */
        s_run.start_min_ms = 1000;
        s_run.start_max_ms = 4000;
    }
}

/* The run saved as it stands: at the beep, each shot, each call, its end and a change of timer */
static void keep(tm_kept_run_t run) {
    static tm_kept_t k;
    k.timer = (uint8_t)s_run.timer;
    k.run = (uint8_t)run;
    k.shots = (uint16_t)s_run.shots;
    k.string_no = s_run.string_no;
    memcpy(k.shot, s_run.shot, s_run.shots * sizeof k.shot[0]);
    tm_platform_keep(&k, offsetof(tm_kept_t, shot) + s_run.shots * sizeof k.shot[0]);
}

/* A run kept before a restart, back in Ready: the shots as far as heard */
static void restore(void) {
    static tm_kept_t k;
    if (!tm_platform_kept(&k)) {
        return;
    }
    s_run.timer = k.timer == TM_TIMER_PRS ? TM_TIMER_PRS : TM_TIMER_IPSC;
    s_run.string_no = k.string_no;
    if (k.run == TM_KEPT_NONE || k.shots > TM_RUN_MAX_SHOTS) {
        return;
    }
    s_run.shots = k.shots;
    memcpy(s_run.shot, k.shot, k.shots * sizeof k.shot[0]);
    s_run.has_result = true;
    s_run.kept = true;
    s_run.cut_short = k.run == TM_KEPT_RUNNING;
    s_run.elapsed_ms = s_run.timer == TM_TIMER_PRS && !s_run.cut_short ? s_run.stage_ms
                     : s_run.shots ? s_run.shot[s_run.shots - 1].at_ms : 0;
}

const tm_run_t *tm_run_get(void) {
    return &s_run;
}

void tm_run_set_listener(tm_run_changed_cb_t cb, void *ctx) {
    s_cb = cb;
    s_cb_ctx = ctx;
}

void tm_run_init(tm_timer_t timer) {
    memset(&s_run, 0, sizeof s_run);
    s_run.timer = timer;
    s_run.stage_ms = PRS_STAGE_MS;
    restore();
    start_window();
    changed();
}

void tm_run_set_timer(tm_timer_t timer) {
    if (s_run.state != TM_STATE_READY) {
        return;                                 /* a timer is changed only in Ready */
    }
    s_run.timer = timer;
    s_run.has_result = false;
    s_run.kept = false;
    s_run.shots = 0;
    start_window();
    keep(TM_KEPT_NONE);
    changed();
}

static void to_standby(void) {
    uint32_t span = s_run.start_max_ms - s_run.start_min_ms;
    uint32_t wait = s_run.start_min_ms + (span ? tm_platform_random() % (span + 1) : 0);
    s_run.state = TM_STATE_STANDBY;
    s_run.standby_until = tm_platform_samples() + (uint64_t)wait * TM_SAMPLE_RATE / 1000;
    s_run.beep_heard_pending = false;
    s_run.has_result = false;
    s_run.shots = 0;
    s_run.elapsed_ms = 0;
    s_run.warned = 0;
    s_run.kept = false;
    s_run.cut_short = false;
    changed();
}

static void to_ready(bool result) {
    s_run.state = TM_STATE_READY;
    s_run.has_result = result;
    if (result && s_run.timer == TM_TIMER_IPSC) {
        s_run.elapsed_ms = s_run.shots ? s_run.shot[s_run.shots - 1].at_ms : 0;   /* 9.2.1: the time is the last shot */
    }
    if (result) {
        keep(TM_KEPT_ENDED);
    }
    changed();
}

void tm_run_button(tm_button_t button, bool held) {
    if (held && !(s_run.state == TM_STATE_RUNNING && s_run.timer == TM_TIMER_PRS)) {
        return;     /* a hold matters only where a press does nothing: PRS's Stop. Its press came first */
    }
    switch (s_run.state) {
    case TM_STATE_READY:
        if (button == TM_BUTTON_BLUE) {
            s_run.string_no++;
            to_standby();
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
        } else if (s_run.timer == TM_TIMER_PRS && button == TM_BUTTON_YELLOW && s_run.shots) {
            s_run.shot[s_run.shots - 1].hit = true;     /* the spotter's Hit, on the latest shot */
            keep(TM_KEPT_RUNNING);
            changed();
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

void tm_run_sound(uint64_t at_sample) {
    if (s_run.state != TM_STATE_RUNNING || at_sample < s_run.beep_sample) {
        return;
    }
    uint32_t at = ms_since(s_run.beep_sample, at_sample);
    if (s_run.shots >= TM_RUN_MAX_SHOTS) {
        return;
    }
    tm_shot_t *s = &s_run.shot[s_run.shots++];
    s->at_ms = at;
    s->hit = false;
    s->late = s_run.timer == TM_TIMER_PRS && at > s_run.stage_ms + PRS_GRACE_MS;
    keep(TM_KEPT_RUNNING);
    changed();
}

void tm_run_tick(void) {
    uint64_t now = tm_platform_samples();
    if (s_run.state == TM_STATE_STANDBY) {
        if (!s_run.beep_heard_pending && now >= s_run.standby_until) {
            s_run.beep_heard_pending = true;
            tm_platform_beep(BEEP_HZ, BEEP_MS);
        }
        return;
    }
    if (s_run.state != TM_STATE_RUNNING) {
        return;
    }
    uint32_t was = s_run.elapsed_ms;
    s_run.elapsed_ms = ms_since(s_run.beep_sample, now);
    if (s_run.timer == TM_TIMER_PRS) {
        uint32_t left = s_run.elapsed_ms < s_run.stage_ms ? s_run.stage_ms - s_run.elapsed_ms : 0;
        if (left <= 30000 && !(s_run.warned & 1) && s_run.stage_ms > 30000) {
            s_run.warned |= 1;
            tm_platform_beep(BEEP_HZ, WARN_BEEP_MS);
        }
        if (left <= 10000 && !(s_run.warned & 2)) {
            s_run.warned |= 2;
            tm_platform_beep(BEEP_HZ, WARN_BEEP_MS);
        }
        if (left == 0 && !(s_run.warned & 4)) {
            s_run.warned |= 4;
            tm_platform_beep(BEEP_HZ, TIME_BEEP_MS);    /* Time */
        }
        if (s_run.elapsed_ms >= s_run.stage_ms + PRS_GRACE_MS + 1000) {
            s_run.elapsed_ms = s_run.stage_ms;          /* the stage is over, its late shots kept */
            to_ready(true);
            return;
        }
    }
    if (s_run.elapsed_ms / 10 != was / 10) {            /* the face shows hundredths */
        changed();
    }
}
