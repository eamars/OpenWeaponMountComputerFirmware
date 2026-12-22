/*
 * The timer's face in the Standard skin (ADR-036): one layout for every timer, as the boards draw it
 * (boards/timer_boards.py). The battery at the top where a run can start; a caption at 124; the one number in the middle,
 * its figures centred on the round's centre (or a word in its place before there is one); one line under it at 298;
 * the timer's name at the foot, which opens its menu; each button's job on the rim beside it, in an arc of its colour.
 * The screen is built again whenever the run changes, the face or the page open over it (tm_pages.c).
 */
#include "tm_ui.h"

#include <stdio.h>

#include "lvgl.h"
#include "plex_fonts.h"
#include "her_view.h"
#include "tm_her.h"
#include "tm_kit.h"
#include "tm_platform.h"
#include "tm_pages.h"
#include "tm_run.h"
#include "tm_settings.h"

#define RING_R          172             /* the PRS time ring, its stroke 14 */
#define CLOCK_MS        50              /* how often the PRS countdown is looked at; drawn only when it moves */
#define RING_STEP_DEG   2

static lv_timer_t *s_clock;
static int32_t s_clock_shown = -1;      /* what the countdown showed: its seconds and its ring's steps */

/* The PRS countdown as drawn: the figures' seconds and the ring's steps */
static int32_t countdown_key(const tm_run_t *r) {
    uint32_t left = r->elapsed_ms < r->stage_ms ? r->stage_ms - r->elapsed_ms : 0;
    int32_t ring = tm_her_on() ? tm_her_petals(left, r->stage_ms)
                   : r->stage_ms ? (int32_t)((uint64_t)360 * left / r->stage_ms) / RING_STEP_DEG : 0;
    return (int32_t)((left + 999) / 1000) * 1000 + ring;
}

/* When the beep comes, as the Start setting has it */
const char *tm_ui_start_words(const tm_run_t *r, bool after) {
    tm_start_t start = (tm_start_t)(r->timer == TM_TIMER_PRS ? tm_settings()->prs_start : tm_settings()->ipsc_start);
    if (start == TM_START_BUTTON) {
        return after ? "the beep on Start" : "the beep now";
    }
    if (start == TM_START_FIXED) {
        return after ? "the beep 3 s after Start" : "the beep in 3 s";
    }
    if (r->timer == TM_TIMER_PRS) {
        return after ? "the beep 1 to 3 s after Start" : "the beep in 1 to 3 s";
    }
    return after ? "the beep 1 to 4 s after Start" : "the beep in 1 to 4 s";
}

const char *tm_ui_par_words(void) {
    static char a[24];
    const uint32_t ms = tm_settings()->par_ms;
    if (!ms) {
        return NULL;
    }
    snprintf(a, sizeof a, "par %u.%u s", (unsigned)(ms / 1000), (unsigned)(ms % 1000 / 100));
    return a;
}

/* "IPSC", with the par when there is one */
static void ipsc_caption(void) {
    char a[40];
    const char *par = tm_ui_par_words();
    snprintf(a, sizeof a, par ? "IPSC \xC2\xB7 %s" : "IPSC", par);
    tk_caption(TK_CAP_Y, a);
}

static void standby(const tm_run_t *r) {
    tk_text(TM_ROUND_R - 40, "Standby", &plex_64, TK_WHITE, 80);
    tk_working(TK_LINE_Y, tm_ui_start_words(r, false));
    tk_hints(NULL, TK_JOB_NONE, "Cancel", TK_JOB_RUN);
}

/* ---- IPSC (board 36.2) ---------------------------------------------------------------------------------------------- */

static void ipsc(const tm_run_t *r) {
    char a[64], b[16];
    if (r->state == TM_STATE_STANDBY) {
        standby(r);
        return;
    }
    uint32_t counted = tm_run_counted(r);
    const tm_shot_t *last = tm_run_last(r);
    if (r->state == TM_STATE_RUNNING) {
        tk_working(TK_CAP_Y, "Listening");
        if (r->shots) {
            uint32_t at = r->shot[r->shots - 1].at_ms;
            uint32_t split = r->shots > 1 ? at - r->shot[r->shots - 2].at_ms : at;
            tk_seconds(a, sizeof a, at);
            tk_number(a, TK_WHITE);
            tk_seconds(b, sizeof b, split);
            snprintf(a, sizeof a, "%u shot%s \xC2\xB7 split %s", (unsigned)r->shots, r->shots == 1 ? "" : "s", b);
            tk_body(TK_LINE_Y, a);
        } else {
            tk_number("0.00", TK_CAPTION);
        }
        tk_hints(NULL, TK_JOB_NONE, "Stop", TK_JOB_RUN);
        return;
    }
    tk_battery();
    if (r->state == TM_STATE_ARMED) {           /* made ready: Start is the RO's call */
        ipsc_caption();
        tk_middle("Ready");
        tk_caption(TK_LINE_Y, tm_ui_start_words(r, true));
        tk_hints("Back", TK_JOB_RUN, "Start", TK_JOB_RUN);
        return;
    }
    tk_pill("IPSC");
    if (!r->has_result) {
        ipsc_caption();
        tk_number("0.00", TK_CAPTION);
        tk_caption(TK_LINE_Y, "Ready, then Start");
        tk_hints(NULL, TK_JOB_NONE, "Ready", TK_JOB_RUN);
        return;
    }
    snprintf(a, sizeof a, "String %u%s", (unsigned)r->string_no, r->kept ? ", kept" : "");
    tk_caption(TK_CAP_Y, a);
    if (!last) {
        tk_tag_words(TM_ROUND_R - 22, "No shots heard");
        tk_hints("Microphone", TK_JOB_MICROPHONE, "Ready", TK_JOB_RUN);
        return;
    }
    tk_seconds(a, sizeof a, r->elapsed_ms);
    tk_number(a, TK_WHITE);
    const tm_shot_t *first = r->shot;
    while (first->out) {
        first++;
    }
    tk_seconds(b, sizeof b, first->at_ms);
    if (r->cut_short) {
        snprintf(a, sizeof a, "%u shot%s, then a restart", (unsigned)counted, counted == 1 ? "" : "s");
    } else {
        snprintf(a, sizeof a, "%u shot%s \xC2\xB7 first %s", (unsigned)counted, counted == 1 ? "" : "s", b);
    }
    tk_body(TK_LINE_Y, a);
    tk_hints("Review", TK_JOB_REVIEW, "Ready", TK_JOB_RUN);
}

/* ---- PRS (board 36.3) ----------------------------------------------------------------------------------------------- */

const char *tm_ui_warn_words(void) {
    switch ((tm_warn_t)tm_settings()->prs_warnings) {
    case TM_WARN_10: return "warns at 10 s left";
    case TM_WARN_NONE: return "no warnings";
    default: return "warns at 30 s and 10 s left";
    }
}

static void prs(const tm_run_t *r) {
    char a[64], b[16];
    if (r->state == TM_STATE_STANDBY) {
        standby(r);
        return;
    }
    const tm_tally_t c = tm_run_tally(r);
    if (r->state == TM_STATE_RUNNING) {
        uint32_t left = r->elapsed_ms < r->stage_ms ? r->stage_ms - r->elapsed_ms : 0;
        tk_arc(RING_R, 14, 0, 360, TK_RING_BACK, false);
        if (left) {
            tk_arc(RING_R, 14, 0, (int)((uint64_t)360 * left / r->stage_ms), TK_WHITE, true);
        }
        tk_caption(TK_CAP_Y, "time left");
        if (left <= 10000) {
            tk_figures_tag();
        }
        tk_mmss(a, sizeof a, left + 999, false);          /* 0:00 only at Time */
        tk_number(a, TK_WHITE);
        snprintf(a, sizeof a, "%u shot%s \xC2\xB7 %u hit%s", (unsigned)c.in_time, c.in_time == 1 ? "" : "s",
                 (unsigned)c.hits, c.hits == 1 ? "" : "s");
        tk_body(TK_LINE_Y, a);
        tk_hints("Hit", TK_JOB_RUN, "Hold to stop", TK_JOB_RUN);
        return;
    }
    tk_battery();
    if (r->state == TM_STATE_ARMED) {           /* made ready: Start is the RO's call */
        tk_caption(TK_CAP_Y, "Ready");
        tk_mmss(a, sizeof a, tm_settings()->prs_stage_ms, false);
        tk_number(a, TK_WHITE);
        tk_caption(TK_LINE_Y, tm_ui_start_words(r, true));
        tk_hints("Back", TK_JOB_RUN, "Start", TK_JOB_RUN);
        return;
    }
    tk_pill("PRS");
    if (!r->has_result) {
        tk_caption(TK_CAP_Y, "Stage time");
        tk_mmss(a, sizeof a, tm_settings()->prs_stage_ms, false);
        tk_number(a, TK_WHITE);
        tk_caption(TK_LINE_Y, tm_ui_warn_words());
        tk_hints(NULL, TK_JOB_NONE, "Ready", TK_JOB_RUN);
        return;
    }
    const char *cap = r->cut_short ? "Kept" : r->kept ? "Time, kept" : "Time";
    if (c.late) {                               /* "Time" and the late shots' tag on one line */
        snprintf(b, sizeof b, "%u late", (unsigned)c.late);
        tk_caption_tag(TK_CAP_Y - 10, cap, b);
    } else {
        tk_caption(TK_CAP_Y, cap);
    }
    snprintf(a, sizeof a, "%u", (unsigned)c.hits);
    tk_number(a, TK_WHITE);
    tk_mmss(b, sizeof b, c.last_in_time_ms, true);
    if (r->cut_short) {
        snprintf(a, sizeof a, "hits of %u, then a restart", (unsigned)c.in_time);
    } else {
        snprintf(a, sizeof a, "hits of %u \xC2\xB7 last %s", (unsigned)c.in_time, b);
    }
    tk_body(TK_LINE_Y, a);
    tk_hints("Review", TK_JOB_REVIEW, "Ready", TK_JOB_RUN);
}

/* ---- the screen dark while nothing is done ---------------------------------------------------------------------------- */

static uint32_t s_idle_ms;              /* a time in the setting's place: 0, none */
static lv_obj_t *s_night;               /* over everything while dark: black, so nothing is drawn, and it takes the
                                         * touch that wakes, until that finger is lifted */
static bool s_dark;
static uint32_t s_fade_at;              /* the fade to dark began: 0, none */
static uint32_t s_off_at;               /* going off */

static bool wake(bool finger);

static void night_cb(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
        wake(true);
    } else if (!s_dark && !s_fade_at && s_night) {      /* the finger lifted, or slid off */
        lv_obj_delete_async(s_night);
        s_night = NULL;
    }
}

/* The light's fade: after LIGHT_WAIT_MS (she grows sleepy) down to dark in LIGHT_FADE_MS */
#define LIGHT_WAIT_MS   1200
#define LIGHT_FADE_MS   1000

/* True when it has reached dark */
static bool fade(uint32_t since) {
    uint32_t t = lv_tick_elaps(since);
    if (t < LIGHT_WAIT_MS) {
        return false;
    }
    t -= LIGHT_WAIT_MS;
    uint32_t left = t < LIGHT_FADE_MS ? LIGHT_FADE_MS - t : 0;
    tm_platform_brightness((uint8_t)(tm_settings()->brightness * left / LIGHT_FADE_MS));
    return left == 0;
}

/* Clear until the light is gone: it only takes the touch that stops the fade */
static void night(lv_opa_t opa) {
    if (!s_night) {
        s_night = lv_obj_create(lv_layer_top());
        lv_obj_remove_style_all(s_night);
        lv_obj_set_size(s_night, lv_pct(100), lv_pct(100));
        lv_obj_set_style_bg_color(s_night, lv_color_black(), 0);
        lv_obj_set_scrollable(s_night, false);
        lv_obj_add_event_cb(s_night, night_cb, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(s_night, night_cb, LV_EVENT_RELEASED, NULL);
        lv_obj_add_event_cb(s_night, night_cb, LV_EVENT_PRESS_LOST, NULL);
    }
    lv_obj_set_style_bg_opa(s_night, opa, 0);
}

static void go_dark(void) {
    night(LV_OPA_COVER);
    s_fade_at = 0;
    s_dark = true;
    her_view_pause(true);
    tm_platform_dark(true);
}

/* finger: the touch that wakes it is still on the glass, so the black stays, clear, to take the rest of it */
static bool wake(bool finger) {
    lv_display_trigger_activity(lv_display_get_default());
    if (!s_dark && !s_fade_at) {
        return false;
    }
    if (finger) {
        lv_obj_set_style_bg_opa(s_night, LV_OPA_TRANSP, 0);
    } else if (s_night) {
        lv_obj_delete(s_night);
        s_night = NULL;
    }
    if (s_dark) {
        s_dark = false;
        her_view_pause(false);
        tm_platform_dark(false);
    }
    s_fade_at = 0;
    tm_platform_brightness(tm_settings()->brightness);
    tk_rebuild_soon();                      /* she is awake again */
    return true;
}

bool tm_ui_wake(void) {
    return wake(false);
}

bool tm_ui_dark(void) {
    return s_dark;
}

void tm_ui_idle_after(uint32_t ms) {
    s_idle_ms = ms;
    lv_display_trigger_activity(lv_display_get_default());
}

/* ---- going off ---------------------------------------------------------------------------------------------------------- */

#define EMPTY_FOR_MS    10000           /* the battery read empty this long */

void tm_ui_go_off(bool by_itself) {
    if (s_off_at) {
        return;
    }
    if (s_dark) {                           /* nobody is looking */
        s_off_at = lv_tick_get();
        tm_platform_power_off();
        return;
    }
    tk_close_all();
    tk_open(TK_PAGE_GOING_OFF, by_itself);
    s_off_at = lv_tick_get();
}

void tm_ui_going_off_page(void) {
    tk_hints(NULL, TK_JOB_NONE, NULL, TK_JOB_NONE);
    if (tm_her_on()) {
        tm_her_going_off();
    } else {
        tk_text(TM_ROUND_R - 40, "Going off", &plex_64, TK_WHITE, 80);
    }
}

/* A press while it goes off by itself: true, and it stays on */
static bool stay_on(void) {
    if (!s_off_at || !tk_page() || tk_page()->id != TK_PAGE_GOING_OFF || !tk_page()->arg) {
        return false;
    }
    s_off_at = 0;
    lv_display_trigger_activity(lv_display_get_default());
    tm_platform_brightness(tm_settings()->brightness);
    tk_close_all();
    return true;
}

static uint32_t off_after_ms(void) {
    switch ((tm_off_after_t)tm_settings()->off_after) {
    case TM_OFF_10_MIN: return 10 * 60 * 1000;
    case TM_OFF_NEVER: return 0;
    default: return 30 * 60 * 1000;
    }
}

/* In Ready alone, and on the battery alone: never in the middle of a run or of an update */
static void off_tick(uint32_t idle) {
    static uint32_t empty_at;
    static bool asked;
    if (s_off_at) {
        if (!asked && !s_dark && fade(s_off_at)) {
            asked = true;
            tm_platform_power_off();
        }
        return;
    }
    if (tm_platform_on_usb() || tm_platform_update().state == TM_UPDATE_INSTALLING) {
        empty_at = 0;
        return;
    }
    if (tm_platform_battery_pct() == 0) {
        empty_at = empty_at ? empty_at : lv_tick_get();
        if (lv_tick_elaps(empty_at) >= EMPTY_FOR_MS) {
            empty_at = 0;
            tm_ui_go_off(true);
            return;
        }
    } else {
        empty_at = 0;
    }
    uint32_t after = off_after_ms();
    if (after && idle >= after) {
        tm_ui_go_off(true);
    }
}

/* 0: never */
static uint32_t dark_after_ms(void) {
    if (s_idle_ms) {
        return s_idle_ms;
    }
    switch ((tm_dark_after_t)tm_settings()->dark_after) {
    case TM_DARK_1_MIN: return 60 * 1000;
    case TM_DARK_10_MIN: return 10 * 60 * 1000;
    case TM_DARK_NEVER: return 0;
    default: return 5 * 60 * 1000;
    }
}

static void idle_tick(void) {
    if (tm_run_get()->state != TM_STATE_READY) {
        tm_ui_wake();                       /* a run is seen, whatever started it; and the time counts from its end */
        return;
    }
    uint32_t idle = lv_display_get_inactive_time(lv_display_get_default()), after = dark_after_ms();
    off_tick(idle);                         /* first: due together, it goes off */
    if (!s_dark && !s_off_at) {
        if (s_fade_at) {
            if (fade(s_fade_at)) {
                go_dark();
            }
        } else if (after && idle >= after && tm_platform_update().state != TM_UPDATE_INSTALLING) {
            s_fade_at = lv_tick_get();
            night(LV_OPA_TRANSP);
            if (tm_her_on()) {
                tm_her_sleep();
            }
        }
    }
}

/* ---- the screen ----------------------------------------------------------------------------------------------------- */

static uint32_t s_battery_shown;        /* tk_battery_key(), as drawn */

void tk_rebuild(void) {
    if (!tk_round) {
        return;                             /* the face is not shown */
    }
    tm_pages_gone();
    tm_her_gone();
    lv_obj_clean(tk_round);
    const tm_run_t *r = tm_run_get();
    if (tk_page() && tk_page()->id != TK_PAGE_POWER && r->state != TM_STATE_READY) {
        tk_close_all();                     /* a page is for Ready: a run started from elsewhere takes the screen */
    }
    s_clock_shown = countdown_key(r);
    s_battery_shown = tk_battery_key();
    if (tk_page()) {
        if (tm_her_on() && tk_page()->id != TK_PAGE_GOING_OFF) {
            tm_her_page();
        }
        tm_pages_build(tk_page());
    } else if (tm_her_on()) {
        tm_her_face(r);
    } else if (r->timer == TM_TIMER_PRS) {
        prs(r);
    } else {
        ipsc(r);
    }
}

/* A change drawn as it comes, but not under a finger: drawn again, the screen would lose its tap */
#define SETTLED_MS      100

static bool battery_changed(void) {
    uint32_t now = tk_battery_key(), was = s_battery_shown;
    int by = (int)(now >> 1) - (int)(was >> 1);
    return (now & 1) != (was & 1) || by > 1 || by < -1;     /* a percent to and fro is not one */
}

static void clock_cb(lv_timer_t *t) {
    (void)t;
    idle_tick();
    if (s_dark) {
        return;
    }
    if (lv_display_get_inactive_time(lv_display_get_default()) >= SETTLED_MS) {
        tm_pages_follow();
    }
    tm_pages_tick();
    const tm_run_t *r = tm_run_get();
    if (r->state == TM_STATE_READY && !tk_page() && battery_changed()) {
        tk_rebuild_soon();
    }
    if (r->state == TM_STATE_RUNNING && r->timer == TM_TIMER_PRS && !tk_page() && countdown_key(r) != s_clock_shown) {
        tk_rebuild_soon();
    }
}

static void run_changed_cb(void *ctx) {
    (void)ctx;
    if (tk_page() && tk_page()->id == TK_PAGE_POWER) {
        return;                             /* it shows nothing of the run; drawn again, it would lose a tap under way */
    }
    tk_rebuild_soon();
}

void tm_ui_button(tm_button_t button, bool held) {
    if (s_off_at) {
        stay_on();
        return;
    }
    tk_job_t job = tk_job(button);
    if (held) {                             /* a hold is the run's alone: PRS's Stop */
        if (job == TK_JOB_RUN) {
            tm_run_button(button, true);
        }
        return;
    }
    switch (job) {
    case TK_JOB_RUN: tm_run_button(button, false); break;
    case TK_JOB_REVIEW: tk_open(TK_PAGE_REVIEW, 0); break;
    case TK_JOB_BACK:
        tm_pages_left(tk_page());
        tk_back();
        break;
    case TK_JOB_START: tk_close_all(); tm_run_button(TM_BUTTON_BLUE, false); break;
    case TK_JOB_DONE: tm_pages_done(tk_page()); tk_back(); break;
    case TK_JOB_MICROPHONE: tk_open(TK_PAGE_MICROPHONE, 0); break;
    case TK_JOB_NONE: break;
    }
}

void tm_ui_power_menu(void) {
    if (!tk_page() || tk_page()->id != TK_PAGE_POWER) {
        tk_open(TK_PAGE_POWER, 0);          /* a run goes on under it, and Back returns to it */
    }
}

static void her_tap_cb(lv_event_t *e);

void tm_ui_stop(void) {
    tm_ui_wake();
    if (s_night) {
        lv_obj_delete(s_night);
        s_night = NULL;
    }
    tm_her_stop();
    her_view_delete();
    lv_obj_remove_event_cb(lv_screen_active(), her_tap_cb);
    if (s_clock) {
        lv_timer_delete(s_clock);
        s_clock = NULL;
    }
    tm_run_set_listener(NULL, NULL);
    tm_pages_gone();
    tk_round = NULL;                        /* the screen's parts go with the screen's next owner */
}

/* Her face behind the timer's screens in her skin (tm_her.h) */
static bool s_her = true;

void tm_ui_her(bool on, uint8_t dim) {
    s_her = on;
    tm_her_half(dim);
    if (!tk_round) {
        return;
    }
    if (on && her_present()) {
        if (!her_view_shown()) {
            her_view_create(lv_obj_get_parent(tk_round), 0);
            tm_her_start();
        }
    } else {
        tm_her_stop();
        her_view_delete();
    }
    tk_rebuild();
}

/* A tap that nothing on the screen takes (no button word, row or capsule there) is a touch on her: she reacts, while
 * the timer is ready; never during a string or a stage */
static void her_tap_cb(lv_event_t *e) {
    (void)e;
    if (s_off_at) {
        stay_on();
        return;
    }
    lv_indev_t *indev = lv_indev_active();
    if (!indev || !her_view_shown() || tm_run_get()->state != TM_STATE_READY) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    her_view_touch(p.x - TM_ROUND_X, p.y - TM_ROUND_Y);
}

void tm_ui_start(void) {
    tm_ui_wake();
    lv_obj_t *scr = lv_screen_active();
    tk_skin_set(tm_settings()->skin);
    her_view_delete();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_hex(tk_colour(TK_ROLE_GROUND)), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(scr, false);
    lv_obj_remove_event_cb(scr, her_tap_cb);
    lv_obj_add_event_cb(scr, her_tap_cb, LV_EVENT_CLICKED, NULL);
    if (s_her && her_present()) {
        her_view_create(scr, 0);
    }
    tk_round = lv_obj_create(scr);
    lv_obj_remove_style_all(tk_round);
    lv_obj_set_size(tk_round, TM_ROUND_D, TM_ROUND_D);
    lv_obj_set_pos(tk_round, TM_ROUND_X, TM_ROUND_Y);
    /* no clip to the circle: the panel is round itself, and a clip draws every strip through a layer and a mask */
    lv_obj_set_scrollable(tk_round, false);
    lv_obj_set_clickable(tk_round, false);
    lv_obj_set_event_bubble(tk_round, true);
    tk_close_all();
    if (!s_clock) {
        s_clock = lv_timer_create(clock_cb, CLOCK_MS, NULL);
    }
    tm_run_set_listener(run_changed_cb, NULL);
    tm_her_start();
    tk_rebuild();
}
