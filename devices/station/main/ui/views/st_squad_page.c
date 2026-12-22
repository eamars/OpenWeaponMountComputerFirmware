/*
 * 35.15 The squad on a stage: its shooters a list, the open one's time and hits beside it; a run timed by the station's
 * own clock, or its time typed as the official timer shows it; and on a stage shot on the move the score by zones.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_number.h"
#include "st_platform.h"
#include "st_run.h"
#include "st_squad.h"
#include "st_views.h"

#define STEP (ST_LIST_ROW_H + ST_GAP)
#define HALF ((ST_DETAIL_W - ST_GAP) / 2)

static ST_LARGE st_shooter_t s_squad[ST_SQUAD_MAX];      /* read again as each page is made */
static int s_n, s_open;                         /* the shooter open */
static st_number_t s_time = {.field = -1, .hundredths = true};
static struct {
    bool open;                                  /* a shooter's name is typed */
    char words[ST_SQUAD_NAME];
} s_name;

static void squad_read(int stage) {
    s_n = st_squad(stage, s_squad, ST_SQUAD_MAX);
    s_open = s_open < s_n ? s_open : 0;
}

static bool done(const st_shooter_t *s) {
    return s->time_s > 0;
}

/* The next to shoot after one, round the list: -1 when all have */
static int next_after(int i) {
    for (int k = 1; k <= s_n; k++) {
        if (!done(&s_squad[(i + k) % s_n])) {
            return (i + k) % s_n;
        }
    }
    return -1;
}

static void hits_words(const st_shooter_t *s, int stage, char *out, size_t len) {
    const int of = st_squad_rounds(stage);
    if (s->hits < 0) {
        st_copy(out, len, "\xe2\x80\x93");
    } else if (of > 0) {
        snprintf(out, len, "%d of %d", s->hits, of);
    } else {
        snprintf(out, len, "%d", s->hits);
    }
}

/* ---- the open shooter's time, typed ---------------------------------------------------------------------------------- */

static int s_stage;                             /* the stage the pages are on */

static bool time_kept(void) {
    if (s_time.typed[0]) {
        const double v = atof(s_time.typed);
        if (v <= 0 || v > 3600) {
            st_copy(s_time.refused, sizeof s_time.refused, "a time in seconds");
            return false;
        }
        s_squad[s_open].time_s = v;
        st_squad_set(s_stage, &s_squad[s_open]);
    }
    st_number_open(&s_time, -1);
    return true;
}

static void open_shooter(void *arg) {
    if (time_kept()) {
        s_open = (int)(intptr_t)arg;
    }
    st_nav_refresh();
}

static void time_tap(void *arg) {
    (void)arg;
    st_number_open(&s_time, 0);
    st_nav_refresh();
}

static void time_key(uint32_t k) {
    if (st_number_key(&s_time, k, true)) {
        return;
    }
    if (k == LV_KEY_ENTER) {
        time_kept();
    } else {
        st_number_open(&s_time, -1);
    }
    st_nav_refresh();
}

static void hits_step(void *arg) {
    st_shooter_t *s = &s_squad[s_open];
    const int of = st_squad_rounds(s_stage), by = (int)(intptr_t)arg;
    const int most = of > 0 ? of : 99;
    s->hits = s->hits < 0 ? (by > 0 ? (of > 0 ? of : 1) : 0) : s->hits + by;     /* from a clean stage down: fewer taps */
    s->hits = s->hits < 0 ? 0 : s->hits > most ? most : s->hits;
    st_squad_set(s_stage, s);
    st_nav_refresh();
}

/* ---- a shooter more, or one less --------------------------------------------------------------------------------------- */

static void name_done(void) {
    size_t n = strlen(s_name.words);
    while (n > 0 && s_name.words[n - 1] == ' ') {
        s_name.words[--n] = 0;
    }
    if (n > 0 && st_squad_add(s_name.words)) {
        squad_read(s_stage);
        s_open = s_n - 1;
    }
    s_name.open = false;
    st_nav_refresh();
}

static void name_key(uint32_t k) {
    const size_t n = strlen(s_name.words);
    if (k == LV_KEY_ENTER) {
        name_done();
        return;
    }
    if (k == LV_KEY_ESC) {
        s_name.open = false;
        st_nav_refresh();
        return;
    }
    if (k == LV_KEY_BACKSPACE && n > 0) {
        s_name.words[n - 1] = 0;
    } else if (k >= ' ' && k < 0x7f && n + 1 < sizeof s_name.words && (n > 0 || k != ' ')) {
        s_name.words[n] = n == 0 && k >= 'a' && k <= 'z' ? (char)(k - 'a' + 'A') : (char)k;     /* a name starts large */
        s_name.words[n + 1] = 0;
    }
    if (st_platform_keyboard()) {
        st_nav_refresh();
    } else {
        st_keyboard_typed(s_name.words);
    }
}

static void add_tap(void *arg) {
    (void)arg;
    if (time_kept()) {
        s_name.open = true;
        s_name.words[0] = 0;
    }
    st_nav_refresh();
}

static void add_done_tap(void *arg) {
    (void)arg;
    name_done();
}

static void add_cancel_tap(void *arg) {
    (void)arg;
    name_key(LV_KEY_ESC);
}

static void remove_now(void *arg) {
    (void)arg;
    st_squad_remove(s_squad[s_open].name);
    st_nav_refresh();
}

static void remove_tap(void *arg) {
    char title[48];
    snprintf(title, sizeof title, "Take %s out of the squad?", s_squad[s_open].name);
    st_ask(title, "At every stage of this match.", "Take out", remove_now, arg);
}

/* ---- the steps ----------------------------------------------------------------------------------------------------------- */

static void start_tap(void *arg) {
    (void)arg;
    st_nav_go(&st_page_squad_run, s_stage);
}

static void again_now(void *arg) {
    st_shooter_t *s = &s_squad[s_open];
    s->time_s = 0;
    s->hits = -1;
    s->scored = false;
    memset(s->zone, 0, sizeof s->zone);
    st_squad_set(s_stage, s);
    start_tap(arg);
}

static void again_tap(void *arg) {
    char title[48], lost[64];
    snprintf(title, sizeof title, "Time %s again?", s_squad[s_open].name);
    snprintf(lost, sizeof lost, "%.2f s and what was hit are lost.", s_squad[s_open].time_s);
    st_ask(title, lost, "Time again", again_now, arg);
}

static void score_tap(void *arg) {
    (void)arg;
    st_nav_go(&st_page_squad_score, s_stage);
}

static void shooter_row(lv_obj_t *list, int stage, int i, int up_next, bool moves) {
    const st_shooter_t *s = &s_squad[i];
    char t[48] = "", h[24];
    lv_obj_t *r = st_card(list, 0, i * STEP, ST_LIST_ROW_W, ST_LIST_ROW_H, i == s_open ? st_c->current : st_c->card, true);
    st_on_tap(r, open_shooter, (void *)(intptr_t)i);
    if (done(s) && moves && s->scored) {
        snprintf(t, sizeof t, "%.2f s \xe2\x80\xa2 hit factor %.4f", s->time_s, st_squad_hit_factor(s));
    } else if (done(s) && s->hits >= 0) {
        hits_words(s, stage, h, sizeof h);
        snprintf(t, sizeof t, "%.2f s \xe2\x80\xa2 %s", s->time_s, h);
    } else if (done(s)) {
        snprintf(t, sizeof t, "%.2f s", s->time_s);
    } else if (i == up_next) {
        st_copy(t, sizeof t, "up next");
    }
    lv_obj_t *col = st_stacked(r, 20);
    lv_obj_set_style_pad_row(col, 2, 0);
    st_line(col, s->name, ST_BODY, st_c->ink, ST_LIST_ROW_W - 40);
    if (t[0]) {
        st_line(col, t, ST_CAP, st_c->caption, ST_LIST_ROW_W - 40);
    }
}

static void make_squad(lv_obj_t *scr, int stage) {
    char t[48], v[16];
    const bool moves = st_run_stage(stage);
    st_shooter_t *s = &s_squad[s_open];
    int first = -1;
    for (int i = 0; i < s_n && first < 0; i++) {
        first = done(&s_squad[i]) ? -1 : i;
    }
    if (s_name.open) {                          /* a name typed: the list, and its box beside it */
        st_on_tap(st_action(scr, 0, 2, "Cancel", NULL, false), add_cancel_tap, NULL);
        st_on_tap(st_action(scr, 1, 2, "Add", "to the squad", true), add_done_tap, NULL);
        st_input(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, 96, &(st_input_t){
            .caption = "Name", .over = true, .value = s_name.words, .open = true, .held = true});
    } else {
        /* another shooter; then what can be done with the open one, its next step last */
        const int next = done(s) ? next_after(s_open) : -1;
        const bool remove = !done(s) && strcmp(s->name, ST_SQUAD_ME) != 0;
        const int n = 1 + (remove || done(s)) + (done(s) && moves) + (!done(s) || next >= 0);
        int i = 0;
        st_on_tap(st_action(scr, i++, n, "Add", "a shooter", false), add_tap, NULL);
        if (remove) {
            st_on_tap(st_action(scr, i++, n, "Remove", s->name, false), remove_tap, NULL);
        }
        if (done(s)) {
            st_on_tap(st_action(scr, i++, n, "Time again", "asks first", false), again_tap, NULL);
        }
        if (done(s) && moves) {
            st_on_tap(st_action(scr, i++, n, "The score", s->scored ? "change it" : "the zones", !s->scored), score_tap, NULL);
        }
        if (!done(s)) {
            st_on_tap(st_action(scr, i++, n, "Start", "a beep, then the clock", true), start_tap, NULL);
        } else if (next >= 0) {
            snprintf(t, sizeof t, "Next: %s", s_squad[next].name);
            st_on_tap(st_action(scr, i++, n, t, "to shoot", true), open_shooter, (void *)(intptr_t)next);
        }
        /* the open one's time, typed as well as timed; its hits, or its score */
        const bool typing = st_number_typing(&s_time, 0);
        v[0] = 0;
        if (done(s)) {
            snprintf(v, sizeof v, "%.2f", s->time_s);
        }
        const char *shown = st_number_shown(&s_time, 0, v);
        lv_obj_t *time = st_input(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, 96, &(st_input_t){
            .caption = "Time", .value = shown, .unit = shown[0] || typing ? " s" : NULL, .hint = typing ? NULL : "not timed yet",
            .refused = typing && s_time.refused[0] ? s_time.refused : NULL, .open = typing, .kept = !s_time.typed[0], .held = typing});
        st_on_tap(time, time_tap, NULL);
        if (moves) {
            if (s->scored) {
                snprintf(t, sizeof t, "%d", st_squad_points(s));
                st_value_box(scr, ST_DETAIL_X, ST_BODY_Y + STEP, HALF, "Points", t);
                snprintf(t, sizeof t, "%.4f", st_squad_hit_factor(s));
                st_value_box(scr, ST_DETAIL_X + HALF + ST_GAP, ST_BODY_Y + STEP, HALF, "Hit factor", t);
            }
        } else {
            const int w = 2 * ST_BUTTON + 240;
            st_line(st_stacked(st_box(scr, ST_DETAIL_X, ST_BODY_Y + STEP, ST_DETAIL_W - w, 96), 20), "Hits", ST_BODY, st_c->ink, 0);
            hits_words(s, stage, t, sizeof t);
            st_stepper(scr, ST_DETAIL_X + ST_DETAIL_W - w, ST_BODY_Y + STEP, 240, t, ST_VALUE, hits_step, NULL);
        }
    }
    lv_obj_t *list = st_list(scr, ST_BODY_Y, st_list_foot(4));
    for (int i = 0; i < s_n; i++) {
        shooter_row(list, stage, i, first, moves);
    }
    st_nav_list(list, lv_obj_get_child(list, s_open));
    v[0] = 0;
    if (done(s)) {
        snprintf(v, sizeof v, "%.2f", s->time_s);
    }
    st_number_pad_typed(&s_time, v);
}

static void build_squad(lv_obj_t *scr, int stage) {
    char title[64], what[40], v[16] = "";
    if (!st_data_has_stage(stage) || st_data_own()) {
        st_frame(scr, "Squad", ST_FRAME_BACK);
        return;
    }
    s_stage = stage;
    squad_read(stage);
    if (!st_nav_again()) {                      /* opened: on who is up */
        s_name.open = false;
        st_number_open(&s_time, -1);
        if (done(&s_squad[s_open])) {
            const int next = next_after(s_open);
            s_open = next >= 0 ? next : s_open;
        }
    }
    snprintf(title, sizeof title, "Squad \xe2\x80\xa2 %s %s", match_word(st_data_match()), st_data_match()->stages[stage].id);
    st_frame(scr, title, ST_FRAME_BACK);
    st_number_body(scr, &s_time, make_squad, stage);
    if (s_name.open && !st_platform_keyboard()) {
        st_keyboard(scr, "Name", s_name.words, "Add", name_key);
    }
    if (done(&s_squad[s_open])) {
        snprintf(v, sizeof v, "%.2f", s_squad[s_open].time_s);
    }
    if (strcmp(s_squad[s_open].name, ST_SQUAD_ME) == 0) {
        st_copy(what, sizeof what, "My time");
    } else {
        snprintf(what, sizeof what, "%s's time", s_squad[s_open].name);
    }
    st_number_pad(scr, &s_time, what, v, " s", time_key);
}

static bool key_squad(uint32_t k, int stage) {
    (void)stage;
    if (s_name.open) {
        if (k == LV_KEY_LEFT || k == LV_KEY_RIGHT || k == LV_KEY_UP || k == LV_KEY_DOWN || k == LV_KEY_NEXT) {
            return false;
        }
        name_key(k);
        return true;
    }
    if (s_time.field < 0 && ((k >= '1' && k <= '9'))) {     /* a number with nothing open: the open one's time */
        st_number_open(&s_time, 0);
        st_nav_refresh();
    }
    if (s_time.field >= 0 && ((k >= '0' && k <= '9') || k == '.' || k == LV_KEY_BACKSPACE || k == LV_KEY_ENTER || k == LV_KEY_ESC)) {
        time_key(k);
        return true;
    }
    if (k == LV_KEY_UP || k == LV_KEY_DOWN) {
        open_shooter((void *)(intptr_t)((s_open + (k == LV_KEY_UP ? s_n - 1 : 1)) % s_n));
        return true;
    }
    return false;
}

const st_page_t st_page_squad = {.name = "squad", .build = build_squad, .key = key_squad};

/* ---- a run, by the station's own clock --------------------------------------------------------------------------------- */

#define READY_MS 3000                           /* from Start to the beep: time to look up from the screen */
#define BEEP_HZ 2400

static struct {
    uint32_t from;                              /* the beep, in LVGL's milliseconds */
    bool beeped, over;                          /* the start said; the stage's time passed, said */
    bool on;
    lv_obj_t *clock, *line, *bar;
} s_run;

static double limit_s(int stage) {
    const match_time_t t = st_data_match()->stages[stage].time;
    return t.has_s ? t.s : 0;
}

static void run_tick(lv_timer_t *t) {
    (void)t;
    const int32_t ms = (int32_t)(lv_tick_get() - s_run.from);
    const double limit = limit_s(s_stage);
    char w[24];
    if (ms < 0) {
        snprintf(w, sizeof w, "%d", (int)(-ms / 1000) + 1);
        lv_label_set_text(s_run.clock, w);
        return;
    }
    if (!s_run.beeped) {
        s_run.beeped = true;
        st_platform_beep(BEEP_HZ, 400);
        lv_label_set_text(s_run.line, s_squad[s_open].name);
    }
    if (limit > 0 && !s_run.over && ms >= limit * 1000) {
        s_run.over = true;
        st_platform_beep(BEEP_HZ, 700);
        lv_label_set_text(s_run.line, "Time");
        lv_obj_set_style_bg_color(s_run.bar, st_c->danger, 0);
    }
    snprintf(w, sizeof w, "%.1f", floor(ms / 100.0) / 10);
    lv_label_set_text(s_run.clock, w);
    if (limit > 0) {
        const double part = ms / 1000.0 / limit;
        lv_obj_set_width(s_run.bar, (int32_t)(ST_CONTENT_W * (part > 1 ? 1 : part)) + 8);
    }
    if (ms / 1000 % 10 == 0) {
        lv_display_trigger_activity(NULL);      /* a run is watched, not touched: the screen stays lit */
    }
}

static void stop_tap(void *arg) {
    (void)arg;
    const int32_t ms = (int32_t)(lv_tick_get() - s_run.from);
    if (ms > 0) {
        s_squad[s_open].time_s = ms / 10 / 100.0;
        st_squad_set(s_stage, &s_squad[s_open]);
    }
    s_run.on = false;
    st_nav_back();
}

static void build_run(lv_obj_t *scr, int stage) {
    char title[64], t[32];
    if (!st_data_has_stage(stage) || st_data_own()) {
        st_frame(scr, "Squad", ST_FRAME_BACK);
        return;
    }
    s_stage = stage;
    squad_read(stage);
    snprintf(title, sizeof title, "%.19s \xe2\x80\xa2 %.12s %.12s", s_squad[s_open].name, match_word(st_data_match()),
             st_data_match()->stages[stage].id);
    st_frame(scr, title, ST_FRAME_BACK);
    if (!s_run.on) {
        s_run.on = true;
        s_run.beeped = s_run.over = false;
        s_run.from = lv_tick_get() + READY_MS;
    }
    s_run.line = st_text(scr, ST_CONTENT_X, ST_BODY_Y + 8, ST_CONTENT_W, s_run.beeped ? s_squad[s_open].name : "Stand by",
                         ST_BODY, st_c->caption, LV_TEXT_ALIGN_CENTER, 0);
    s_run.clock = st_text(scr, ST_CONTENT_X, ST_BODY_Y + 52, ST_CONTENT_W, "3", 140, st_c->ink, LV_TEXT_ALIGN_CENTER, 0);
    const double limit = limit_s(stage);
    lv_obj_t *track = st_box(scr, ST_CONTENT_X, ST_BODY_Y + 236, ST_CONTENT_W, 12);
    lv_obj_set_style_bg_color(track, st_c->card, 0);
    lv_obj_set_style_bg_opa(track, limit > 0 ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(track, 6, 0);
    s_run.bar = st_box(track, 0, 0, 8, 12);
    lv_obj_set_style_bg_color(s_run.bar, st_c->ink, 0);
    lv_obj_set_style_bg_opa(s_run.bar, limit > 0 ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(s_run.bar, 6, 0);
    if (limit > 0) {
        snprintf(t, sizeof t, "%g s", limit);
        st_text(scr, ST_CONTENT_X, ST_BODY_Y + 256, ST_CONTENT_W, t, ST_CAP, st_c->caption, LV_TEXT_ALIGN_RIGHT, 0);
    }
    /* one key, the whole width: found without looking */
    lv_obj_t *stop = st_main(scr, ST_CONTENT_X, ST_BODY_Y + 312, ST_CONTENT_W, ST_BODY_H - 312);
    st_centred(stop, "Stop", 48, st_c->on, NULL, st_c->on, ST_CAP);
    st_on_tap(stop, stop_tap, NULL);
    st_focus_add(stop, true);
    st_timer(s_run.clock, run_tick, 50, NULL);  /* the clock's own: gone with it, the page's frame stays */
    run_tick(NULL);
}

static void run_left(void) {
    s_run.on = false;                           /* Back: nothing is kept of it */
}

static bool key_run(uint32_t k, int stage) {
    (void)stage;
    if (k == LV_KEY_ENTER || k == ' ') {
        stop_tap(NULL);
        return true;
    }
    return false;
}

const st_page_t st_page_squad_run = {.name = "timing", .build = build_run, .key = key_run, .left = run_left};

/* ---- the score by zones -------------------------------------------------------------------------------------------------- */

static void zone_step(int zone, int by) {
    st_shooter_t *s = &s_squad[s_open];
    s->scored = true;
    s->zone[zone] += by;
    s->zone[zone] = s->zone[zone] < 0 ? 0 : s->zone[zone] > 99 ? 99 : s->zone[zone];
    st_squad_set(s_stage, s);
    st_nav_refresh();
}

#define ZONE_STEP(name, zone) static void name(void *arg) { zone_step(zone, (int)(intptr_t)arg); }
ZONE_STEP(step_a, ST_ZONE_A)
ZONE_STEP(step_c, ST_ZONE_C)
ZONE_STEP(step_d, ST_ZONE_D)
ZONE_STEP(step_miss, ST_ZONE_MISS)
ZONE_STEP(step_no_shoot, ST_ZONE_NO_SHOOT)
ZONE_STEP(step_procedural, ST_ZONE_PROCEDURAL)

static void power_tap(void *arg) {
    s_squad[s_open].major = arg != NULL;
    s_squad[s_open].scored = true;
    st_squad_set(s_stage, &s_squad[s_open]);
    st_nav_refresh();
}

static void score_done(void *arg) {
    (void)arg;
    st_nav_back();
}

static void build_score(lv_obj_t *scr, int stage) {
    static void (*const STEPS[ST_ZONES])(void *) = {step_a, step_c, step_d, step_miss, step_no_shoot, step_procedural};
    char t[64];
    if (!st_data_has_stage(stage) || st_data_own()) {
        st_frame(scr, "Squad", ST_FRAME_BACK);
        return;
    }
    s_stage = stage;
    squad_read(stage);
    const st_shooter_t *s = &s_squad[s_open];
    snprintf(t, sizeof t, "%.19s \xe2\x80\xa2 %.12s %.12s", s->name, match_word(st_data_match()), st_data_match()->stages[stage].id);
    st_frame(scr, t, ST_FRAME_BACK);
    const int next = next_after(s_open);
    snprintf(t, sizeof t, "next is %s", next >= 0 && next != s_open ? s_squad[next].name : "");
    st_on_tap(st_action(scr, 0, 1, "Done", next >= 0 && next != s_open ? t : NULL, true), score_done, NULL);
    const int vw = 220, sw = 2 * ST_BUTTON + vw;
    for (int i = 0; i < ST_ZONES; i++) {
        const int x = ST_CONTENT_X + i / 3 * (sw + 40), y = ST_BODY_Y + i % 3 * STEP;
        snprintf(t, sizeof t, "%s  %d", st_zone_names[i], s->zone[i]);
        st_stepper(scr, x, y, vw, t, ST_BODY, STEPS[i], NULL);
    }
    const int px = ST_CONTENT_X + 2 * (sw + 40), pw = ST_CONTENT_X + ST_CONTENT_W - px;
    st_on_tap(st_choice(scr, px, ST_BODY_Y, pw, 96, "Minor", !s->major, ST_BODY), power_tap, NULL);
    st_on_tap(st_choice(scr, px, ST_BODY_Y + STEP, pw, 96, "Major", s->major, ST_BODY), power_tap, (void *)1);
    /* the sums; the hits against the rounds the stage takes, a tag while they differ */
    const int y = ST_BODY_Y + 3 * STEP + 8, w = (ST_CONTENT_W - 3 * ST_GAP) / 4, of = st_squad_rounds(stage);
    const int hits = s->zone[ST_ZONE_A] + s->zone[ST_ZONE_C] + s->zone[ST_ZONE_D] + s->zone[ST_ZONE_MISS];
    snprintf(t, sizeof t, "%d", st_squad_points(s));
    st_value_box(scr, ST_CONTENT_X, y, w, "Points", t);
    snprintf(t, sizeof t, "%.2f s", s->time_s);
    st_value_box(scr, ST_CONTENT_X + w + ST_GAP, y, w, "Time", s->time_s > 0 ? t : "\xe2\x80\x93");
    snprintf(t, sizeof t, "%.4f", st_squad_hit_factor(s));
    st_value_box(scr, ST_CONTENT_X + 2 * (w + ST_GAP), y, w, "Hit factor", s->time_s > 0 ? t : "\xe2\x80\x93");
    snprintf(t, sizeof t, of > 0 ? "%d of %d" : "%d", hits, of);
    if (of > 0 && hits != of) {
        st_label(scr, ST_CONTENT_X + 3 * (w + ST_GAP) + 16, y + 8, w - 16, t, ST_CAP, "hits and misses", true);
    } else {
        st_value_box(scr, ST_CONTENT_X + 3 * (w + ST_GAP), y, w, "Hits and misses", t);
    }
}

const st_page_t st_page_squad_score = {.name = "score", .build = build_score};
