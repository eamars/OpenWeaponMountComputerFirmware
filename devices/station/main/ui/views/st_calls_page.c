/*
 * 35.16 The calls: where the shots went on each target of a stage, told after it; what the match's calls say of the
 * rifle's velocity; and the same from one range, guided. Never used without Keep, and the Kestrel's own record stays as
 * it is.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_calls.h"
#include "st_data.h"
#include "st_frame.h"
#include "st_holds.h"
#include "st_kit.h"
#include "st_number.h"
#include "st_pictures.h"
#include "st_rifles.h"
#include "st_views.h"

#define STEP (ST_LIST_ROW_H + ST_GAP)
#define THIRD ((ST_DETAIL_W - 2 * ST_GAP) / 3)

static st_number_t s_by = {.field = -1};
static int s_open, s_stage;
static st_called_t s_pending;                   /* Low or High picked, how far still to be typed */


/* The targets that can be called: with a range and a drop */
static int targets_of(int stage, int at[ST_TARGETS_MAX], st_stage_t *st) {
    int n = 0;
    st_data_stage(stage, st);
    for (int i = 0; i < st->n; i++) {
        st_hold_t h;
        if (!st->t[i].pulled && st->t[i].range.set && !st->t[i].bad_range &&
            st_holds_for(match_range_m(st->t[i].range), st->t[i].inclination_deg, 0, 0, 0, &h)) {
            at[n++] = i;
        }
    }
    return n;
}

static bool by_kept(void) {
    if (s_by.field >= 0 && s_pending != ST_CALL_NONE) {
        st_stage_t st;
        int at[ST_TARGETS_MAX];
        const int n = targets_of(s_stage, at, &st);
        const double v = atof(s_by.typed);
        if (s_by.typed[0] && (v <= 0 || v > 20)) {
            st_copy(s_by.refused, sizeof s_by.refused, "0.1 to 20 mil");
            return false;
        }
        if (s_by.typed[0] && s_open < n) {
            st_call_set(s_stage, st.t[at[s_open]].t->id, (st_call_t){s_pending, v});
        }
    }
    s_pending = ST_CALL_NONE;
    st_number_open(&s_by, -1);
    return true;
}

static void row_tap(void *arg) {
    if (by_kept()) {
        s_open = (int)(intptr_t)arg;
    }
    st_nav_refresh();
}

static const char *open_id(void) {
    static ST_LARGE st_stage_t st;
    int at[ST_TARGETS_MAX];
    const int n = targets_of(s_stage, at, &st);
    return s_open < n ? st.t[at[s_open]].t->id : NULL;
}

static void go_next(void) {                     /* to the next target not called yet; where there is none, it stays */
    st_stage_t st;
    int at[ST_TARGETS_MAX];
    const int n = targets_of(s_stage, at, &st);
    for (int k = 1; k < n; k++) {
        const int i = (s_open + k) % n;
        if (st_call(s_stage, st.t[at[i]].t->id).call == ST_CALL_NONE) {
            s_open = i;
            return;
        }
    }
}

static void call_tap(void *arg) {
    const st_called_t c = (st_called_t)(intptr_t)arg;
    const char *id = open_id();
    if (!id) {
        return;
    }
    const st_call_t now = st_call(s_stage, id);
    st_number_clear(&s_by);
    if (now.call == c && s_pending == ST_CALL_NONE) {       /* tapped again: taken back */
        st_call_set(s_stage, id, (st_call_t){ST_CALL_NONE, 0});
        st_number_open(&s_by, -1);
    } else if (c == ST_CALL_HIT) {
        st_call_set(s_stage, id, (st_call_t){c, 0});
        s_pending = ST_CALL_NONE;
        st_number_open(&s_by, -1);
        go_next();
    } else {                                    /* how far: typed, kept at Enter */
        s_pending = c;
        st_number_open(&s_by, 0);
    }
    st_nav_refresh();
}

static void by_key(uint32_t k) {
    if (st_number_key(&s_by, k, true)) {
        return;
    }
    if (k == LV_KEY_ENTER) {
        const bool typed = s_by.typed[0] != 0;
        if (by_kept() && typed) {
            go_next();
        }
    } else {
        s_pending = ST_CALL_NONE;
        st_number_open(&s_by, -1);
    }
    st_nav_refresh();
}

static void done_tap(void *arg) {
    (void)arg;
    if (by_kept()) {
        st_nav_back();
    } else {
        st_nav_refresh();
    }
}

static void truing_tap(void *arg) {
    (void)arg;
    if (by_kept()) {
        st_nav_go(&st_page_truing, 0);
    } else {
        st_nav_refresh();
    }
}

static void call_words(st_call_t c, char *out, size_t len) {
    if (c.call == ST_CALL_NONE) {
        out[0] = 0;
    } else if (c.call == ST_CALL_HIT) {
        st_copy(out, len, "Hit");
    } else {
        snprintf(out, len, "%s %.1f", c.call == ST_CALL_LOW ? "Low" : "High", c.by);
    }
}

static void make_calls(lv_obj_t *scr, int stage) {
    st_stage_t st;
    int at[ST_TARGETS_MAX], stages;
    char words[64], sub[32], range[24];
    const int n = targets_of(stage, at, &st);
    if (n == 0) {
        st_label(scr, ST_CONTENT_X, ST_BODY_Y, ST_CONTENT_W, "Nothing to call yet", ST_BODY,
                 "A target needs its range, and the station its rifle and weather", false);
        return;
    }
    s_open = s_open < n ? s_open : 0;
    const int calls = st_calls_count(&stages);
    if (calls > 0) {
        snprintf(sub, sizeof sub, "%d call%s", calls, calls == 1 ? "" : "s");
        st_on_tap(st_action(scr, 0, 2, "Truing", sub, false), truing_tap, NULL);
    }
    st_on_tap(st_action(scr, calls > 0, 1 + (calls > 0), "Done", NULL, true), done_tap, NULL);
    lv_obj_t *list = st_list(scr, ST_BODY_Y, st_list_foot(2));
    for (int i = 0; i < n; i++) {
        const st_target_t *t = &st.t[at[i]];
        st_data_range_words(t->range, false, range, sizeof range);
        snprintf(words, sizeof words, "%s  %s", t->t->id, range);
        call_words(st_call(stage, t->t->id), sub, sizeof sub);
        st_on_tap(st_list_row(list, i, words, sub[0] ? sub : "not called", false, i == s_open), row_tap, (void *)(intptr_t)i);
    }
    st_nav_list(list, lv_obj_get_child(list, s_open));
    /* the open one: where the shots went, against what the station gave */
    const st_target_t *t = &st.t[at[s_open]];
    const st_call_t c = st_call(stage, t->t->id);
    const st_called_t shown = s_pending != ST_CALL_NONE ? s_pending : c.call;
    static const char *const NAMES[] = {"", "Hit", "Low", "High"};
    for (int i = ST_CALL_HIT; i <= ST_CALL_HIGH; i++) {
        lv_obj_t *b = st_choice(scr, ST_DETAIL_X + (i - 1) * (THIRD + ST_GAP), ST_BODY_Y, THIRD, 96, NAMES[i], shown == (st_called_t)i, ST_BODY);
        st_on_tap(b, call_tap, (void *)(intptr_t)i);
        st_focus_add(b, i == ST_CALL_HIT);
    }
    char v[16] = "";
    if (c.call == shown && c.call != ST_CALL_HIT && c.call != ST_CALL_NONE) {
        snprintf(v, sizeof v, "%.1f", c.by);
    }
    if (shown == ST_CALL_LOW || shown == ST_CALL_HIGH) {
        const bool typing = st_number_typing(&s_by, 0);
        const char *by = st_number_shown(&s_by, 0, v);
        lv_obj_t *box = st_input(scr, ST_DETAIL_X, ST_BODY_Y + STEP, ST_DETAIL_W, 96, &(st_input_t){
            .caption = "By", .value = by, .unit = by[0] || typing ? " mil" : NULL, .hint = typing ? NULL : "how far",
            .refused = typing && s_by.refused[0] ? s_by.refused : NULL, .open = typing, .kept = st_number_kept(&s_by), .held = typing});
        st_on_tap(box, call_tap, (void *)(intptr_t)shown);
    } else if (shown == ST_CALL_NONE) {
        st_label(scr, ST_DETAIL_X + 20, ST_BODY_Y + STEP, ST_DETAIL_W - 40, "Where did it hit?", ST_BODY,
                 "in the reticle, against the drop you held", false);
    }
    st_number_pad_typed(&s_by, v);
}

static void build_calls(lv_obj_t *scr, int stage) {
    char title[64];
    if (!st_data_has_stage(stage)) {
        st_frame(scr, "The calls", ST_FRAME_BACK);
        return;
    }
    s_stage = stage;
    st_nav_watch(scr, st_holds_ready, 500);
    if (!st_nav_again()) {
        s_open = 0;
        s_pending = ST_CALL_NONE;
        st_number_open(&s_by, -1);
        const char *id = open_id();
        if (id && st_call(stage, id).call != ST_CALL_NONE) {
            go_next();
        }
    }
    if (st_data_own()) {
        snprintf(title, sizeof title, "The calls \xe2\x80\xa2 %s", st_data_match()->name);
    } else {
        snprintf(title, sizeof title, "The calls \xe2\x80\xa2 %s %s", match_word(st_data_match()), st_data_match()->stages[stage].id);
    }
    st_frame(scr, title, ST_FRAME_BACK);
    st_number_body(scr, &s_by, make_calls, stage);
    const char *id = open_id();
    char what[40];
    snprintf(what, sizeof what, "%s \xe2\x80\xa2 %s by", id ? id : "", s_pending == ST_CALL_HIGH ? "high" : "low");
    st_number_pad(scr, &s_by, what, "", " mil", by_key);
}

static bool key_calls(uint32_t k, int stage) {
    (void)stage;
    if (s_by.field >= 0 && (st_number_types(k) || k == LV_KEY_ENTER || k == LV_KEY_ESC)) {
        by_key(k);
        return true;
    }
    if (k == LV_KEY_UP || k == LV_KEY_DOWN) {
        st_stage_t st;
        int at[ST_TARGETS_MAX];
        const int n = targets_of(s_stage, at, &st);
        if (n > 0) {
            row_tap((void *)(intptr_t)((s_open + (k == LV_KEY_UP ? n - 1 : 1)) % n));
        }
        return true;
    }
    return false;
}

const st_page_t st_page_calls = {.name = "calls", .build = build_calls, .key = key_calls};

/* ---- what they say --------------------------------------------------------------------------------------------------------- */

static ST_LARGE st_truing_t s_t;

typedef struct {
    st_truing_t t;
    double far, high;                           /* the picture's edges */
} chart_t;

static void chart_draw(lv_event_t *e) {
    const chart_t *c = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    const int x0 = a.x1 + 40, x1 = a.x2 - 40, y0 = a.y1 + 44, y1 = a.y2 - 60, mid = (y0 + y1) / 2;
#define CX(m) (x0 + (float)((m) / c->far) * (float)(x1 - x0))
#define CY(off) ((float)mid - (float)((off) / c->high) * (float)(mid - y0))
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    lv_draw_label_dsc_t w;
    lv_draw_label_dsc_init(&w);
    w.font = st_font(ST_CAP);
    w.color = st_c->caption;
    w.text_local = 1;                           /* the words are this call's own */
    char t[24];
    for (int i = -1; i <= 1; i++) {             /* high, on it, low */
        const float y = CY(i * c->high);
        l.color = st_c->caption;
        l.width = i ? 1 : 3;
        l.p1.x = x0;
        l.p2.x = x1;
        l.p1.y = l.p2.y = y;
        lv_draw_line(layer, &l);
        if (i) {
            snprintf(t, sizeof t, "%.1f %s", c->high, i > 0 ? "high" : "low");
            w.text = t;
            const lv_area_t at = {x0, (int)y - (i > 0 ? 32 : -4), x0 + 200, (int)y + (i > 0 ? 0 : 36)};
            lv_draw_label(layer, &w, &at);
        }
    }
    const double step = c->far <= 150 ? 50 : c->far <= 400 ? 100 : c->far <= 900 ? 200 : 400;
    w.align = LV_TEXT_ALIGN_CENTER;
    for (double m = step; m <= c->far; m += step) {
        snprintf(t, sizeof t, "%g m", m);
        w.text = t;
        const lv_area_t at = {(int)CX(m) - 60, y1 + 24, (int)CX(m) + 60, y1 + 58};
        lv_draw_label(layer, &w, &at);
    }
    l.color = st_c->accent;                     /* where shots go at the velocity they fit */
    l.width = 4;
    for (int i = 0; i + 1 < ST_CURVE; i++) {
        l.p1.x = CX(c->t.curve_m[i]);
        l.p1.y = CY(c->t.curve[i]);
        l.p2.x = CX(c->t.curve_m[i + 1]);
        l.p2.y = CY(c->t.curve[i + 1]);
        lv_draw_line(layer, &l);
    }
    dot.bg_color = st_c->ink;
    dot.radius = LV_RADIUS_CIRCLE;
    for (int i = 0; i < c->t.n; i++) {
        const int x = (int)CX(c->t.range_m[i]), y = (int)CY(c->t.off[i]);
        const lv_area_t at = {x - 9, y - 9, x + 8, y + 8};
        lv_draw_rect(layer, &dot, &at);
    }
#undef CX
#undef CY
}

static void chart_free(lv_event_t *e) {
    lv_free(lv_event_get_user_data(e));
}

static void chart(lv_obj_t *scr, const st_truing_t *t) {
    chart_t *c = lv_malloc(sizeof *c);
    if (!c) {
        return;
    }
    c->t = *t;
    c->far = c->high = 0;
    for (int i = 0; i < t->n; i++) {
        c->far = fmax(c->far, t->range_m[i] * 1.1);
        c->high = fmax(c->high, fabs(t->off[i]));
    }
    for (int i = 0; i < ST_CURVE; i++) {
        c->high = fmax(c->high, fabs(t->curve[i]));
    }
    c->far = fmax(c->far, 50);
    c->high = ceil(fmax(c->high * 1.15, 0.2) * 10) / 10;
    lv_obj_t *p = st_panel(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, ST_BODY_ACT_H);
    lv_obj_add_event_cb(p, chart_draw, LV_EVENT_DRAW_MAIN_END, c);
    lv_obj_add_event_cb(p, chart_free, LV_EVENT_DELETE, c);
}

static void keep_now(void *arg) {
    (void)arg;
    st_rifle_t r;
    if (st_rifles_in_use(&r)) {
        st_rifles_true(r.name, s_t.fits_ms);
    }
    st_nav_back();
}

static void not_now(void *arg) {
    (void)arg;
    st_nav_back();
}

/* As sure as it can be: never better than 2 m/s, what one lot of ammunition or a warm barrel moves it by */
static double sure(const st_truing_t *t) {
    return fmax(t->sure_ms, 2);
}

/* Whether the calls say another velocity more surely than they may be wrong; and what to do when not, in words */
static bool worth(const st_truing_t *t) {
    return fabs(t->fits_ms - t->was_ms) >= sure(t);
}

static void velocity_words(const st_truing_t *t, char *out, size_t len) {
    const double by = round(t->fits_ms) - round(t->was_ms);
    if (by == 0) {
        snprintf(out, len, "%.0f m/s", t->fits_ms);
    } else {
        snprintf(out, len, "%.0f m/s  %s%.0f", t->fits_ms, by > 0 ? "+" : "\xe2\x88\x92", fabs(by));
    }
}

static void keep_action(lv_obj_t *scr, const st_truing_t *t) {
    char keep[32], was[32];
    snprintf(keep, sizeof keep, "Keep %.0f m/s", t->fits_ms);
    snprintf(was, sizeof was, "was %.0f m/s", t->was_ms);
    st_on_tap(st_action(scr, 0, 2, "Not now", NULL, false), not_now, NULL);
    st_on_tap(st_action(scr, 1, 2, keep, was, true), keep_now, NULL);
}

static void build_truing(lv_obj_t *scr, int arg) {
    (void)arg;
    char title[80], t[64];
    st_rifle_t r;
    const bool rifle = st_rifles_in_use(&r);
    snprintf(title, sizeof title, "Truing \xe2\x80\xa2 %s", rifle ? r.name : "no rifle in use");
    st_frame(scr, title, ST_FRAME_BACK);
    if (!st_nav_again() || s_t.n == 0) {
        s_t.n = 0;
        if (!st_calls_fit(&s_t)) {
            st_label(scr, ST_CONTENT_X, ST_BODY_Y, ST_CONTENT_W, "No calls to work from yet", ST_BODY,
                     "Tell where the shots went, after a stage or a list of targets", false);
            return;
        }
    }
    velocity_words(&s_t, t, sizeof t);
    st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_ROW_W, "The calls fit", t);
    snprintf(t, sizeof t, "%d on %d stage%s", s_t.n, s_t.stages, s_t.stages == 1 ? "" : "s");
    st_value_box(scr, ST_CONTENT_X, ST_BODY_Y + STEP, ST_LIST_ROW_W, "Calls", t);
    snprintf(t, sizeof t, "sure to about %.0f m/s", sure(&s_t));
    if (worth(&s_t)) {
        st_label(scr, ST_CONTENT_X + 16, ST_BODY_Y + 2 * STEP, ST_LIST_ROW_W - 16, "Enough to go by", ST_BODY, t, false);
        keep_action(scr, &s_t);
    } else {
        st_label(scr, ST_CONTENT_X + 16, ST_BODY_Y + 2 * STEP, ST_LIST_ROW_W - 16, "Not enough to change it", ST_CAP, t, true);
        st_text(scr, ST_CONTENT_X + 16, ST_BODY_Y + 3 * STEP - 16, ST_LIST_ROW_W - 16, "Calls from farther away tell more.", ST_CAP,
                st_c->caption, LV_TEXT_ALIGN_LEFT, 30);
        st_on_tap(st_action(scr, 0, 1, "Done", NULL, true), not_now, NULL);
    }
    chart(scr, &s_t);
}

const st_page_t st_page_truing = {.name = "truing", .build = build_truing};

/* ---- from one range, guided ---------------------------------------------------------------------------------------------------- */

enum { G_RANGE, G_BY };
static st_number_t s_g = {.field = -1};
static double s_range, s_off;                   /* where it was shot; how far, mil */
static bool s_off_said;
static enum { SIDE_NONE, SIDE_LOW, SIDE_HIGH } s_side;          /* where the group went, once said */

static bool guided_kept(void) {
    if (s_g.typed[0]) {
        const double v = atof(s_g.typed);
        st_hold_t h;
        if (s_g.field == G_RANGE) {
            if (v < 10 || !st_holds_for(v, 0, 0, 0, 0, &h)) {
                st_copy(s_g.refused, sizeof s_g.refused, "beyond its reach");
                return false;
            }
            s_range = v;
        } else {
            if (v > 20) {
                st_copy(s_g.refused, sizeof s_g.refused, "at most 20 mil");
                return false;
            }
            s_off = v;
            s_off_said = true;
        }
    }
    st_number_open(&s_g, -1);
    return true;
}

static void guided_tap(void *arg) {
    if (guided_kept()) {
        st_number_open(&s_g, (int)(intptr_t)arg);
    }
    st_nav_refresh();
}

static void side_tap(void *arg) {
    s_side = arg ? SIDE_LOW : SIDE_HIGH;
    if (guided_kept() && !s_off_said) {
        st_number_open(&s_g, G_BY);
    }
    st_nav_refresh();
}

static void guided_key(uint32_t k) {
    if (st_number_key(&s_g, k, true)) {
        return;
    }
    const int was = s_g.field;
    if (k == LV_KEY_ENTER) {
        if (guided_kept() && was == G_RANGE && !s_off_said) {
            st_number_open(&s_g, G_BY);
        }
    } else {
        st_number_open(&s_g, -1);
    }
    st_nav_refresh();
}

static void back_to_kestrel(void *arg) {
    (void)arg;
    st_rifle_t r;
    if (st_rifles_in_use(&r)) {
        st_rifles_true(r.name, 0);
    }
    st_nav_refresh();
}

static void make_guided(lv_obj_t *scr, int arg) {
    (void)arg;
    char t[64], v[16];
    st_rifle_t r;
    st_hold_t h;
    static double far;
    if (!st_holds_air() || !st_rifles_in_use(&r)) {
        st_label(scr, ST_CONTENT_X, ST_BODY_Y, ST_CONTENT_W, "Weather first", ST_BODY, "The drop needs a temperature and a pressure", false);
        return;
    }
    if (s_range <= 0) {
        far = st_calls_far_enough();
        s_range = far > 0 ? far : 100;
    }
    const double range = s_g.field == G_RANGE && s_g.typed[0] ? atof(s_g.typed) : s_range;
    const double off = s_g.field == G_BY && s_g.typed[0] ? atof(s_g.typed) : s_off;
    const bool drop = range >= 10 && st_holds_for(range, 0, 0, 0, 0, &h);
    /* what to do, in its order */
    snprintf(t, sizeof t, "1  Shoot at %.0f m", range);
    st_label(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_ROW_W, t, ST_BODY,
             range < far ? "farther would tell more" : "far enough to tell", false);
    st_data_elevation_words(drop ? h.drop : 0, v, sizeof v);
    snprintf(t, sizeof t, "2  Hold %s mil", v);
    st_label(scr, ST_CONTENT_X, ST_BODY_Y + STEP, ST_LIST_ROW_W, drop ? t : "2  Hold its drop", ST_BODY, "no wind, or a hold for it", false);
    st_label(scr, ST_CONTENT_X, ST_BODY_Y + 2 * STEP, ST_LIST_ROW_W, "3  Say where the group went", ST_BODY, "low or high, and by how much", false);
    bool typing = st_number_typing(&s_g, G_RANGE);
    snprintf(v, sizeof v, "%g", s_range);
    st_on_tap(st_input(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, 96, &(st_input_t){
        .caption = "Range", .value = st_number_shown(&s_g, G_RANGE, v), .unit = " m",
        .refused = typing && s_g.refused[0] ? s_g.refused : NULL, .open = typing, .kept = st_number_kept(&s_g), .held = typing}),
              guided_tap, (void *)G_RANGE);
    const int hw = (ST_DETAIL_W - ST_GAP) / 2;
    st_on_tap(st_choice(scr, ST_DETAIL_X, ST_BODY_Y + STEP, hw / 2 - ST_GAP / 2, 96, "Low", s_side == SIDE_LOW, ST_BODY), side_tap, (void *)1);
    st_on_tap(st_choice(scr, ST_DETAIL_X + hw / 2 + ST_GAP / 2, ST_BODY_Y + STEP, hw / 2 - ST_GAP / 2, 96, "High", s_side == SIDE_HIGH, ST_BODY), side_tap, NULL);
    typing = st_number_typing(&s_g, G_BY);
    v[0] = 0;
    if (s_off_said) {
        snprintf(v, sizeof v, "%g", s_off);
    }
    const char *by = st_number_shown(&s_g, G_BY, v);
    st_on_tap(st_input(scr, ST_DETAIL_X + hw + ST_GAP, ST_BODY_Y + STEP, hw, 96, &(st_input_t){
        .caption = "By", .value = by, .unit = by[0] || typing ? " mil" : NULL, .hint = typing ? NULL : "how far",
        .refused = typing && s_g.refused[0] ? s_g.refused : NULL, .open = typing, .kept = st_number_kept(&s_g), .held = typing}),
              guided_tap, (void *)G_BY);
    const bool said = s_off_said || (s_g.field == G_BY && s_g.typed[0]);
    const bool trued = r.trued_ms > 0;
    if (said && s_side && drop && off > 0 && st_calls_fit_one(range, s_side == SIDE_LOW ? -off : off, &s_t)) {
        velocity_words(&s_t, t, sizeof t);
        st_value_box(scr, ST_DETAIL_X, ST_BODY_Y + 2 * STEP, ST_DETAIL_W, "The velocity it fits", t);
        keep_action(scr, &s_t);
    } else if (trued) {
        snprintf(t, sizeof t, "%.0f m/s", r.velocity_ms);
        st_on_tap(st_action(scr, 0, 1, "Back to the Kestrel's", t, false), back_to_kestrel, NULL);
    }
    snprintf(v, sizeof v, "%g", s_g.field == G_RANGE ? s_range : s_off);
    st_number_pad_typed(&s_g, s_g.field == G_BY && !s_off_said ? "" : v);
}

static void build_guided(lv_obj_t *scr, int arg) {
    char title[80];
    st_rifle_t r;
    if (!st_nav_again()) {
        s_range = s_off = 0;
        s_off_said = false;
        s_side = SIDE_NONE;
        st_number_open(&s_g, -1);
    }
    st_nav_watch(scr, st_holds_ready, 500);
    snprintf(title, sizeof title, "True the velocity \xe2\x80\xa2 %s", st_rifles_in_use(&r) ? r.name : "no rifle");
    st_frame(scr, title, ST_FRAME_BACK);
    st_number_body(scr, &s_g, make_guided, arg);
    char v[16] = "";
    if (s_g.field == G_RANGE || s_off_said) {
        snprintf(v, sizeof v, "%g", s_g.field == G_RANGE ? s_range : s_off);
    }
    st_number_pad(scr, &s_g, s_g.field == G_RANGE ? "Range" : s_side == SIDE_LOW ? "Low by" : s_side == SIDE_HIGH ? "High by" : "By", v, s_g.field == G_BY ? " mil" : " m", guided_key);
}

static bool key_guided(uint32_t k, int arg) {
    (void)arg;
    if (s_g.field >= 0 && (st_number_types(k) || k == LV_KEY_ENTER || k == LV_KEY_ESC)) {
        guided_key(k);
        return true;
    }
    return false;
}

const st_page_t st_page_true = {.name = "true", .build = build_guided, .key = key_guided};
