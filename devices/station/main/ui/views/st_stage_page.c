/*
 * 35.2 A stage, in 35.18's frame: the dope in the matchbook's columns a table across the width, a row a target, its
 * header staying while the rows scroll; under it the stage's actions in the order a stage is worked, Change, Targets,
 * How to shoot, and last the step to the rifle in each of its states.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "match_view.h"
#include "st_aim.h"
#include "st_data.h"
#include "st_frame.h"
#include "st_holds.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_run.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"

#define HEAD_H 40                   /* the table: a header that stays, rows of 48 that scroll under it */
#define ROW_H_ 48
#define ROWS_Y (ST_BODY_Y + HEAD_H + 8)
#define TABLE_W (ST_CONTENT_W - ST_GAP - ST_SCROLL_W)

/* Target: its row on the rifle and its name, one fact ("A: T1"; targets with the same holds share a letter) */
enum { COL_TARGET, COL_RANGE, COL_SIZE, COL_DROP, COL_WIND, N_COLS };
static const int COL_W[N_COLS] = {300, 220, 200, 220, 284};      /* the table's width, 1224 */
static const char *const HEAD[N_COLS] = {"Target", "Range", "Size, mil", "Elevation, mil", "Wind, mil"};

void st_stage_title(int stage, char *out, int len) {
    const match_t *m = st_data_match();
    const match_stage_t *s = &m->stages[stage];
    if (s->no_id) {
        snprintf(out, len, "A %s with no number", match_word(m));
        out[2] = (char)(out[2] | 0x20);
    } else {
        snprintf(out, len, "%s %s", match_word(m), s->id);
    }
    if (s->name && s->name[0]) {
        size_t n = strlen(out);
        snprintf(out + n, len - n, " \xe2\x80\xa2 %s", s->name);
    }
}

void st_clock_words(double rel_deg, char *out, int len) {
    int halves = (int)lround(fmod(fmod(rel_deg, 360) + 360, 360) / 15) % 24;
    int h = halves / 2;
    snprintf(out, len, "%d:%s", h == 0 ? 12 : h, halves % 2 ? "30" : "00");
}

void st_wind_words(int stage, char *out, int len) {
    st_stage_t st;
    st_data_stage(stage, &st);
    const st_wind_t w = st.wind;
    if (!w.known) {
        snprintf(out, len, "No wind yet");
        return;
    }
    bool known;
    const int ref = st_aim_reference(&st);
    const double line = st_data_line(&st, -1, &known);
    if (st.n > 0 && known) {
        char clock[8];
        st_clock_words(w.from_deg - line, clock, sizeof clock);
        snprintf(out, len, "Wind %.1f / %.1f m/s from %s at %s", w.speed_ms, w.gust_ms, clock, st.t[ref < 0 ? 0 : ref].t->id);
    } else {
        snprintf(out, len, "Wind %.1f / %.1f m/s from %.0f\xc2\xb0", w.speed_ms, w.gust_ms, w.from_deg);
    }
}

/* ---- the dope ------------------------------------------------------------------------------------------------------ */

double st_plate_mm(const match_target_t *t) {
    if (t->w_mm > 0) {
        return t->w_mm;
    }
    double big = 0;
    for (int i = 0; i < t->n_parts; i++) {
        big = fmax(big, t->parts[i].w_mm);
    }
    return big;
}

static int col_x(int c) {
    int x = 0;
    for (int k = 0; k < c; k++) {
        x += COL_W[k];
    }
    return x;
}

/* A cell: its words from the left, 16 in, centred in the row's height; w past one column for words across several */
static lv_obj_t *cell(lv_obj_t *row, int c, int w) {
    lv_obj_t *b = st_box(row, col_x(c), 0, w ? w : COL_W[c], ROW_H_);
    lv_obj_set_event_bubble(b, true);
    lv_obj_set_overflow_visible(b, true);
    lv_obj_t *col = st_stacked(b, 16);
    lv_obj_set_style_pad_bottom(col, 6, 0);     /* the capitals in the row's middle: a line keeps room below them */
    return col;
}

static lv_obj_t *row_box(lv_obj_t *list, int i) {
    lv_obj_t *r = st_box(list, 0, i * ROW_H_, TABLE_W, ROW_H_);
    lv_obj_t *rule = st_box(r, 0, ROW_H_ - 2, TABLE_W, 2);
    lv_obj_set_style_bg_color(rule, st_c->card, 0);
    lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
    return r;
}

/* A name wider than its column is cut there, never into the range */
static int name_w(const char *words) {
    int w = COL_W[COL_TARGET] - 16;
    return st_text_width(words, ST_VALUE) > w ? w : 0;
}

static void fade_step(void *obj, int32_t v) {
    lv_obj_set_style_bg_opa(obj, (lv_opa_t)v, 0);
}

/* A hold the wind moved, unasked: its cell lights and fades over 400 ms, so the change is seen (35.11) */
static void light(lv_obj_t *row, int x, int w) {
    lv_obj_t *l = st_box(row, x, 0, w, ROW_H_);
    lv_obj_set_style_bg_color(l, st_c->current, 0);
    lv_obj_set_style_radius(l, ST_RADIUS, 0);
    lv_obj_set_event_bubble(l, true);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, l);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_duration(&a, 400);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_set_exec_cb(&a, fade_step);
    lv_anim_start(&a);
}

#define NOTES_H 88                              /* two lines of them, at the words' size when they fit */

void st_notes_words(lv_obj_t *box, int x, int w, const char *words) {
    lv_point_t two;
    lv_text_get_size(&two, words, st_font(ST_BODY), 0, 0, w, LV_TEXT_FLAG_NONE);
    const bool large = two.y <= 2 * lv_font_get_line_height(st_font(ST_BODY));
    const int lh = large ? 38 : 32;
    lv_obj_t *t = st_text(box, x, 0, w, words, large ? ST_BODY : ST_CAP, st_c->ink, LV_TEXT_ALIGN_LEFT, lh);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_max_height(t, 2 * lh, 0);
    lv_obj_align(t, LV_ALIGN_LEFT_MID, x, 0);
}

static void table(lv_obj_t *scr, const st_stage_t *st, const st_row_t *holds, int h) {
    lv_obj_t *head = st_box(scr, ST_CONTENT_X, ST_BODY_Y, TABLE_W, HEAD_H);
    for (int c = 0; c < N_COLS; c++) {
        lv_obj_t *h = st_line(head, HEAD[c], ST_CAP, st_c->caption, COL_W[c] - 16);
        lv_obj_align(h, LV_ALIGN_LEFT_MID, col_x(c) + 16, 0);
    }
    lv_obj_t *list = st_scroller(scr, ST_CONTENT_X, ROWS_Y, TABLE_W, ST_BODY_Y + h - ROWS_Y,
                                 ST_CONTENT_X + ST_CONTENT_W - ST_SCROLL_W);
    char rifle[40] = "", line[64];
    st_holds_rifle(rifle, sizeof rifle, line, sizeof line);
    /* the holds shown last time on this stage, to light the ones the wind moved since */
    static char shown[ST_TARGETS_MAX][24];
    static const match_stage_t *shown_stage;
    bool same = shown_stage == st->s;
    for (int i = 0; i < st->n; i++) {
        const st_target_t *t = &st->t[i];
        lv_obj_t *row = row_box(list, i);
        char s[48];
        if (t->pulled) {                        /* pulled at the match: kept, struck through, no row on the rifle */
            lv_obj_t *id = st_line(cell(row, COL_TARGET, 0), t->t->id, ST_VALUE, st_c->caption, name_w(t->t->id));
            lv_obj_set_style_text_decor(id, LV_TEXT_DECOR_STRIKETHROUGH, 0);
            if (t->range.set) {
                st_data_range_words(t->range, false, s, sizeof s);
                lv_obj_t *r = st_line(cell(row, COL_RANGE, 0), s, ST_BODY, st_c->caption, 0);
                lv_obj_set_style_text_decor(r, LV_TEXT_DECOR_STRIKETHROUGH, 0);
            }
            st_tag(cell(row, COL_SIZE, TABLE_W - col_x(COL_SIZE)), "Pulled at the match", ST_CAP);
            continue;
        }
        if (same && holds[i].has && shown[i][0] && strcmp(shown[i], holds[i].key) != 0) {
            light(row, col_x(COL_DROP), COL_W[COL_DROP] + COL_W[COL_WIND]);
        }
        if (holds[i].has && holds[i].letter) {
            char name[4];
            st_data_row_name(holds[i].letter, name);
            snprintf(s, sizeof s, "%s: %s", name, t->t->id);
        } else {
            st_copy(s, sizeof s, t->t->id);
        }
        st_line(cell(row, COL_TARGET, 0), s, ST_VALUE, st_c->ink, name_w(s));
        if (!t->range.set) {
            st_tag(cell(row, COL_RANGE, 0), "Range?", ST_CAP);
            continue;
        }
        st_data_range_words(t->range, false, s, sizeof s);
        if (t->bad_range) {
            st_tag(cell(row, COL_RANGE, 0), s, ST_CAP);           /* kept as written, to be checked */
        } else {
            st_line(cell(row, COL_RANGE, 0), s, ST_BODY, st_c->ink, 0);
        }
        st_hold_t h;
        bool beyond = !holds[i].has && st_holds_present() && st_holds_air() &&
                      !st_holds_for(match_range_m(t->range), t->inclination_deg, 0, 0, 0, &h);
        if (!beyond && !t->bad_range) {
            const double mm = st_plate_mm(t->t);
            st_copy(s, sizeof s, "\xe2\x80\x93");               /* the matchbook gives none */
            if (mm > 0) {
                snprintf(s, sizeof s, "%.2f", mm / match_range_m(t->range));
            }
            st_line(cell(row, COL_SIZE, 0), s, ST_BODY, st_c->caption, 0);
        }
        if (holds[i].has) {
            st_data_elevation_words(holds[i].h.drop, s, sizeof s);
            st_line(cell(row, COL_DROP, 0), s, ST_VALUE, st_c->ink, 0);
            lv_obj_t *g = st_spans(cell(row, COL_WIND, 0), COL_W[COL_WIND] - 16, ST_VALUE, 1);
            st_data_hold_words(holds[i].h.right, holds[i].h.wind, s, sizeof s);
            st_span(g, s, st_c->ink, ST_VALUE);
            char gust[16];
            st_data_gust_words(&holds[i].h, gust, sizeof gust);
            snprintf(s, sizeof s, " /%s", gust);
            st_span(g, s, st_c->caption, ST_CAP);
            continue;
        }
        /* no hold it can stand behind: why, across the holds' columns */
        lv_obj_t *why = cell(row, COL_DROP, COL_W[COL_DROP] + COL_W[COL_WIND]);
        if (t->bad_range) {
            st_tag(why, "Range to check", ST_CAP);
        } else if (beyond) {
            snprintf(s, sizeof s, "Beyond %s", rifle);
            st_tag(why, s, ST_CAP);
        } else {
            st_line(why, "no dope yet", ST_CAP, st_c->caption, 0);
        }
    }
    st_nav_list(list, NULL);
    shown_stage = st->s;
    for (int i = 0; i < st->n && i < ST_TARGETS_MAX; i++) {
        st_copy(shown[i], sizeof shown[i], holds[i].has ? holds[i].key : "");
    }
}

/* ---- the actions --------------------------------------------------------------------------------------------------- */

static void open_targets(void *arg) {
    st_nav_go(&st_page_ranges, (int)(intptr_t)arg);
}

static void open_plan(void *arg) {
    st_nav_go(&st_page_plan, (int)(intptr_t)arg);
}

static void open_calls(void *arg) {
    st_nav_go(&st_page_calls, (int)(intptr_t)arg);
}

static void open_squad(void *arg) {
    st_nav_go(&st_page_squad, (int)(intptr_t)arg);
}

static void open_change(void *arg) {
    st_nav_go(&st_page_change, (int)(intptr_t)arg);
}

static void open_weather(void *arg) {
    (void)arg;
    st_nav_go(&st_page_weather, 0);
}

static void open_link(void *arg) {
    (void)arg;
    st_nav_go(&st_page_rifle_link, 0);
}

static void open_wind(void *arg) {
    st_ranges_wind((int)(intptr_t)arg);
}

/* How far the holds moved since the stage was sent, in tenths of a mil: the most any target's moved */
static int moved_tenths(const st_stage_t *st) {
    const st_wind_t w = st->wind;
    double most = 0;
    for (int i = 0; i < st->n && w.known; i++) {
        const st_target_t *t = &st->t[i];
        double line = st_data_line(st, i, NULL);
        st_hold_t then, now;
        if (!t->range.set ||
            !st_holds_for(match_range_m(t->range), t->inclination_deg, st->sent_wind_ms, st->sent_gust_ms,
                          st->sent_from_deg - line, &then) ||
            !st_holds_for(match_range_m(t->range), t->inclination_deg, w.speed_ms, w.gust_ms, w.from_deg - line, &now)) {
            continue;
        }
        double sw = then.right ? then.wind : -then.wind, nw = now.right ? now.wind : -now.wind;
        most = fmax(most, fmax(fabs(round(sw * 10) - round(nw * 10)), fabs(round(then.drop * 10) - round(now.drop * 10))));
    }
    return (int)most;
}

static void send_tap(void *arg) {
    st_data_send((int)(intptr_t)arg);           /* not reached: the action stays and says so */
    st_nav_refresh();
}

/* What took the step to the rifle's place, when the stage is not ready to send: How to shoot, Change, or nothing */
typedef enum { MAIN_SEND, MAIN_PLAN, MAIN_CHANGE, MAIN_NONE } main_t;

/* The stage's next step towards the rifle: what its action says, and her band's mood with it (35.20) */
typedef enum {
    STEP_NONE,      /* nothing to send: printed only, sent and done, no targets, beyond reach */
    STEP_CHANGE,    /* can't be planned: change it */
    STEP_RANGES,    /* a range missing, or one nobody can shoot */
    STEP_WEATHER,   /* no temperature or no pressure: no holds */
    STEP_WIND,
    STEP_ROWS,      /* more rows than the rifle's card: how to shoot first */
    STEP_WAITING,   /* offered, the rifle to Pull */
    STEP_NOLINK,    /* no rifle linked, or it is not connected */
    STEP_ON,
    STEP_AGAIN,
    STEP_SEND,
} step_t;

static step_t next_step(const st_stage_t *st, int used, int stage) {
    if (st->state == ST_STATE_PLAN && st_holds_present() && !st_holds_air()) {
        return STEP_WEATHER;
    }
    if (st->state == ST_STATE_PLAN || st->state == ST_STATE_SENT || st->state == ST_STATE_TARGETS ||
        st->state == ST_STATE_BEYOND) {
        return STEP_NONE;
    }
    if (st->state == ST_STATE_CANT) {
        return STEP_CHANGE;
    }
    if (st->state == ST_STATE_FIND || st->state == ST_STATE_CHECK) {
        return STEP_RANGES;
    }
    if (!st_data_wind().known) {
        return STEP_WIND;
    }
    if (used > st_platform_rifle_card().rows) {
        return STEP_ROWS;
    }
    if (st_data_waiting() == stage) {
        return STEP_WAITING;
    }
    if (st_platform_link(ST_LINK_RIFLE) == ST_LINK_OFF) {
        return STEP_NOLINK;
    }
    return st->state == ST_STATE_ON ? STEP_ON : st->state == ST_STATE_AGAIN ? STEP_AGAIN : STEP_SEND;
}

/* Glad once the stage is on the rifle; worried at what only the shooter can put right */
static unsigned mood(const st_stage_t *st, step_t step) {
    if (step == STEP_ON) {
        return ST_FRAME_SENT;
    }
    bool wrong = step == STEP_CHANGE || step == STEP_NOLINK || (step == STEP_RANGES && st->state == ST_STATE_CHECK);
    return wrong ? ST_FRAME_WORRIED : 0;
}

/* What takes the step to the rifle's place, before it is made: the row's other actions follow from it */
static main_t main_of(step_t step) {
    return step == STEP_NONE ? MAIN_NONE : step == STEP_CHANGE ? MAIN_CHANGE : step == STEP_ROWS ? MAIN_PLAN : MAIN_SEND;
}

/* The step to the rifle, the last of the row's n actions, in each of the stage's states (35.2); what it opens instead,
 * when the stage is not ready to send. It is the page's next step: the keys' ring starts on it. */
static void send_action(lv_obj_t *scr, const st_stage_t *st, step_t step, int used, int stage, int n) {
    char t[32];
    int at = n - 1;
    /* a stage of the station's own is put right on its own page: why it can't go stands in Send's place */
    if (st_data_own() && (step == STEP_RANGES || step == STEP_ROWS || step == STEP_NONE)) {
        t[0] = 0;
        for (int i = 0; i < st->n && step == STEP_RANGES && !t[0]; i++) {
            if (!st->t[i].range.set || st->t[i].bad_range) {
                snprintf(t, sizeof t, "%s: range?", st->t[i].t->id);
            }
        }
        if (step == STEP_ROWS) {
            snprintf(t, sizeof t, "%d rows, %d at most", used, st_platform_rifle_card().rows);
        } else if (step == STEP_NONE) {
            snprintf(t, sizeof t, "%s", st->state == ST_STATE_BEYOND ? "beyond its reach" :
                     st_holds_present() ? "no holds yet" : "no rifle in use");
        }
        st_centred(st_standing(scr, at, n), "Send", ST_BODY, st_c->caption, t, st_c->caption, ST_CAP);
        return;
    }
    switch (step) {
    case STEP_NONE:
        return;
    case STEP_CHANGE:
        st_on_tap(st_action(scr, at, n, "Change", "to put it right", true), open_change, (void *)(intptr_t)stage);
        return;
    case STEP_RANGES:
        st_on_tap(st_action(scr, at, n, "Ranges", "then Send", true), open_targets, (void *)(intptr_t)stage);
        return;
    case STEP_WEATHER:
        st_on_tap(st_action(scr, at, n, "Weather", "then Send", true), open_weather, NULL);
        return;
    case STEP_WIND:
        st_on_tap(st_action(scr, at, n, "Wind", "then Send", true), open_wind, (void *)(intptr_t)stage);
        return;
    case STEP_ROWS:
        snprintf(t, sizeof t, "%d rows of %d", used, st_platform_rifle_card().rows);
        st_on_tap(st_action(scr, at, n, "How to shoot", t, true), open_plan, (void *)(intptr_t)stage);
        return;
    default:
        break;
    }
    if (step == STEP_WAITING) {
        /* offered: the rifle reads it at its Pull. The dots run, so the wait reads as work, not as stuck */
        lv_obj_t *b = st_standing(scr, n - 1, n);
        st_centred(b, "Waiting" ST_DOTS, ST_BODY, st_c->ink, "Rifle: swipe up, then Pull", st_c->caption, ST_CAP);
        st_focus_add(b, true);
        return;
    }
    if (step == STEP_NOLINK && !st_platform_rifle().linked) {
        st_on_tap(st_action(scr, at, n, "Link a rifle", "then Send", true), open_link, NULL);
        return;
    }
    if (step == STEP_NOLINK) {
        lv_obj_t *b = st_standing(scr, n - 1, n);
        st_centred(b, "Try again", ST_BODY, st_c->ink, st_platform_bluetooth() ? "rifle not connected" : "Bluetooth is off", st_c->caption, ST_CAP);
        st_on_tap(b, send_tap, (void *)(intptr_t)stage);
        st_focus_add(b, true);
        return;
    }
    if (step == STEP_ON) {
        lv_obj_t *b = st_standing(scr, n - 1, n);
        lv_obj_t *col = st_stacked(b, 0);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *line = st_run(col, 8);
        lv_obj_t *tick = st_icon(line, &st_icon_check, st_c->ink);
        if (st_data_landed() == stage) {
            st_fade_in(tick, 200);                  /* Pull pressed: the tick draws in, once */
        }
        st_line(line, "On the rifle", 28, st_c->ink, 0);
        if (st->sent_at[0]) {                       /* sent while the clock was not set: no time to say */
            snprintf(t, sizeof t, "since %s", st->sent_at);
            st_line(col, t, ST_CAP, st_c->caption, 0);
        }
        st_focus_add(b, true);
        return;
    }
    if (step == STEP_AGAIN) {
        if (st->change_unsent) {
            snprintf(t, sizeof t, "with the change");
        } else {
            snprintf(t, sizeof t, "holds moved %.1f", moved_tenths(st) / 10.0);
        }
        st_on_tap(st_action(scr, at, n, "Send again", t, true), send_tap, (void *)(intptr_t)stage);
        return;
    }
    if (st_data_dope()) {           /* the dope card: the wind its rows are for */
        snprintf(t, sizeof t, "wind %g m/s", st_data_wind().speed_ms);
    } else {
        snprintf(t, sizeof t, "to the rifle");
    }
    st_on_tap(st_action(scr, at, n, "Send", t, true), send_tap, (void *)(intptr_t)stage);
}

uint32_t st_holds_ready(void) {
    return 1 + st_holds_present() + 2 * st_holds_air();
}

void st_send_action(lv_obj_t *scr, int stage, int n) {
    st_stage_t st;
    st_row_t holds[ST_TARGETS_MAX];
    st_data_stage(stage, &st);
    const int used = st_data_rows(&st, holds);
    send_action(scr, &st, next_step(&st, used, stage), used, stage, n);
}

unsigned st_stage_mood(int stage) {
    st_stage_t st;
    st_row_t holds[ST_TARGETS_MAX];
    st_data_stage(stage, &st);
    return mood(&st, next_step(&st, st_data_rows(&st, holds), stage));
}

static void build(lv_obj_t *scr, int stage) {
    if (!st_data_has_stage(stage)) {
        st_frame(scr, "", ST_FRAME_BACK);
        return;
    }
    if (st_data_to_decide(stage)) {             /* its one question first: which order is the stage's */
        st_decide(scr, stage);
        return;
    }
    if (st_run_stage(stage)) {
        st_run_view(scr, stage);
        return;
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    st_row_t holds[ST_TARGETS_MAX];
    int used = st_data_rows(&st, holds);
    char title[96];
    st_stage_title(stage, title, sizeof title);
    step_t step = next_step(&st, used, stage);
    st_frame(scr, title, ST_FRAME_BACK | mood(&st, step));

    /* the actions, in the order a stage is worked: Change, Targets, How to shoot, then the step to the rifle. Once it is
     * on the rifle, where the shots went takes How to shoot's place, and once it is shot the squad's times too */
    main_t main = main_of(step);
    const bool on = st.state == ST_STATE_ON || st.state == ST_STATE_AGAIN, shot = st.state == ST_STATE_SENT;
    bool plan = !on && !shot && st_holds_present() && st_holds_air() && st.state != ST_STATE_TARGETS && st.state != ST_STATE_CANT &&
                st.state != ST_STATE_BEYOND && st.state != ST_STATE_FIND && st.state != ST_STATE_CHECK;
    bool change = main != MAIN_CHANGE, how = plan && main != MAIN_PLAN;
    int n = change + 1 + how + on + 2 * shot + (main != MAIN_NONE), i = 0;
    if (change) {
        st_on_tap(st_action(scr, i++, n, "Change", "the stage", false), open_change, (void *)(intptr_t)stage);
    }
    st_on_tap(st_action(scr, i++, n, "Ranges", "and aim", false), open_targets, (void *)(intptr_t)stage);
    if (how) {
        static const char *const WAY_WORDS[ST_WAYS] = {"dial each", "dial once, then hold", "hold everything"};
        bool dial[ST_SHOTS_MAX];
        st_way_t way = st_data_plan(stage, dial, ST_SHOTS_MAX);
        lv_obj_t *b = st_action(scr, i++, n, "How to shoot", way == ST_WAY_NONE ? "no plan yet" : WAY_WORDS[way], false);
        st_on_tap(b, open_plan, (void *)(intptr_t)stage);
    }
    if (shot) {
        st_on_tap(st_action(scr, i++, n, "Squad", "time and hits", false), open_squad, (void *)(intptr_t)stage);
    }
    if (on || shot) {
        st_on_tap(st_action(scr, i++, n, "The calls", "where it hit", shot), open_calls, (void *)(intptr_t)stage);
    }
    send_action(scr, &st, step, used, stage, n);

    /* what the matchbook prints wrong about it, over the actions; the content over that: why it can't be planned; else
     * the dope; else, with no ranges, the stage's picture */
    int h = ST_BODY_ACT_H;
    h -= st_matchbook_button(scr, stage, ST_BODY_Y + h);
    if (st.state == ST_STATE_CANT && st.cant[0]) {
        lv_obj_t *b = st_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_CONTENT_W, 2 * ST_LABEL_H);
        lv_obj_t *col = st_stacked(b, 0);
        lv_obj_set_style_pad_row(col, 8, 0);
        st_tag(col, "Can't be planned", ST_CAP);
        st_line(col, st.cant, ST_BODY, st_c->ink, ST_CONTENT_W);
        return;
    }
    const char *notes = st_data_notes(stage);
    if (notes[0]) {                             /* the shooter's own words, above that: read at the line */
        h -= NOTES_H + ST_GAP;
        lv_obj_t *b = st_panel(scr, ST_CONTENT_X, ST_BODY_Y + h + ST_GAP, ST_CONTENT_W, NOTES_H);
        st_notes_words(b, 16, ST_CONTENT_W - 32, notes);
    }
    bool any_range = false;
    for (int k = 0; k < st.n; k++) {
        any_range |= st.t[k].range.set;
    }
    if (!any_range && match_view_picture_kind(st.s) != MATCH_PICTURE_NONE) {
        const match_view_opts_t opts = {.fonts = {st_font(24), st_font(32), st_font(40), st_font(48)}};
        match_view_picture(st_panel(scr, ST_CONTENT_X, ST_BODY_Y, ST_CONTENT_W, h), st.s, &opts);
    } else if (st.n > 0) {
        table(scr, &st, holds, h);
    }
}

static bool key(uint32_t k, int stage) {
    return st_run_stage(stage) && st_run_view_key(k);
}

const st_page_t st_page_stage = {.name = "stage", .build = build, .key = key};
