/*
 * 35.30 A list of targets made by hand, for a day with no match. Its targets a list, the wind its last row; the open
 * target's range typed in its row, its holds, which ask the resolver what if, and its plate's size beside it. It is sent
 * as any stage is.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_number.h"
#include "st_own.h"
#include "st_lists.h"
#include "st_views.h"

#define STEP (ST_LIST_ROW_H + ST_GAP)

enum { F_RANGE, F_SIZE };

static st_number_t s_n = {.field = -1};
static int s_open;                              /* the target open */

static void kept_words(const st_target_t *t, int field, char *out, size_t len) {
    out[0] = 0;
    if (field == F_RANGE && t->range.set) {
        snprintf(out, len, "%g", t->range.value);
    } else if (field == F_SIZE && t->t->w_mm > 0) {
        snprintf(out, len, "%g", t->t->w_mm);
    }
}

/* What is typed, kept; false when it can't be, and the field says why */
static bool keep_typed(const st_stage_t *st) {
    if (s_n.typed[0] && s_open < st->n) {
        const double v = atof(s_n.typed);
        if (s_n.field == F_RANGE && (v < 1 || v > 3000)) {
            st_copy(s_n.refused, sizeof s_n.refused, "1 to 3000 m");
            return false;
        }
        if (s_n.field == F_RANGE) {
            st_data_set_range(0, st->t[s_open].t->id, v, false);
        } else {
            st_lists_size(s_open, v);
        }
    }
    st_number_clear(&s_n);
    return true;
}

static void go(int target, int field) {
    st_stage_t st;
    st_data_stage(0, &st);
    if (keep_typed(&st)) {
        s_open = target < 0 ? st.n - 1 : target >= st.n ? 0 : target;
        st_number_open(&s_n, field);
    }
    st_nav_refresh();
}

static void row_tap(void *arg) {
    go((int)(intptr_t)arg, F_RANGE);
}

static void size_tap(void *arg) {
    (void)arg;
    go(s_open, F_SIZE);
}

static void wind_tap(void *arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(0, &st);
    if (keep_typed(&st)) {
        st_ranges_wind(0);
    }
}

static void add_tap(void *arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(0, &st);
    if (keep_typed(&st) && st_lists_add()) {
        s_open = st.n;                          /* the new one, its range typed at once */
        st_number_open(&s_n, F_RANGE);
    }
    st_nav_refresh();
}

static void calls_tap(void *arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(0, &st);
    if (keep_typed(&st)) {
        st_nav_go(&st_page_calls, 0);
    } else {
        st_nav_refresh();
    }
}

static void remove_tap(void *arg) {
    (void)arg;
    st_stage_t st;
    st_number_clear(&s_n);
    st_lists_remove(s_open);
    st_data_stage(0, &st);
    s_open = s_open < st.n ? s_open : st.n - 1;
    st_nav_refresh();
}

/* What if: the resolver, asked about the open target */
static void ask_tap(void *arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(0, &st);
    if (keep_typed(&st)) {
        st_data_stage(0, &st);
        const st_target_t *t = &st.t[s_open];
        st_resolver_ask(match_range_m(t->range), t->inclination_deg, t->t->w_mm, st_data_line(&st, s_open, NULL));
    } else {
        st_nav_refresh();
    }
}

static void send_tap(void *arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(0, &st);
    if (keep_typed(&st)) {
        st_number_open(&s_n, -1);
        st_data_send(0);                        /* not reached: the action then says so */
    }
    st_nav_refresh();
}

/* A range is typed that would be kept, and no other is missing: Send takes the stage as it stands on the screen */
static bool typed_enough(const st_stage_t *st) {
    const double v = atof(s_n.typed);
    bool enough = s_n.field == F_RANGE && v >= 1 && v <= 3000;
    for (int i = 0; i < st->n; i++) {
        enough &= i == s_open || st->t[i].range.set;
    }
    return enough;
}

/* A target's holds in the wind in use, at its range as it stands or as it is typed */
static bool holds_words(const st_stage_t *st, int i, double range_m, char *out, size_t len) {
    const st_wind_t w = st_data_wind();
    st_hold_t h;
    if (range_m <= 0 || !w.known || !st_holds_for(range_m, st->t[i].inclination_deg, w.speed_ms, w.gust_ms,
                                                  w.from_deg - st_data_line(st, i, NULL), &h)) {
        return false;
    }
    char up[16], wind[16];
    st_data_elevation_words(h.drop, up, sizeof up);
    st_data_hold_words(h.right, h.wind, wind, sizeof wind);
    snprintf(out, len, "%s\xc2\xa0\xc2\xa0%s", up, wind);
    return true;
}

static void target_row(lv_obj_t *list, const st_stage_t *st, int i) {
    const st_target_t *t = &st->t[i];
    const bool open = i == s_open, typing = open && st_number_typing(&s_n, F_RANGE);
    lv_obj_t *r = st_card(list, 0, i * STEP, ST_LIST_ROW_W, ST_LIST_ROW_H, open ? st_c->current : st_c->card, true);
    st_on_tap(r, row_tap, (void *)(intptr_t)i);
    lv_obj_align(st_line(r, t->t->id, ST_VALUE, st_c->ink, 0), LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_t *mid = st_box(r, 92, 0, ST_LIST_ROW_W - 92 - 20, ST_LIST_ROW_H);
    lv_obj_set_event_bubble(mid, true);
    lv_obj_t *col = st_stacked(mid, 0);
    lv_obj_set_style_pad_row(col, 2, 0);
    char v[16], words[40];
    kept_words(t, F_RANGE, v, sizeof v);
    if (typing) {
        st_input_within(col, st_number_shown(&s_n, F_RANGE, v), " m", "", ST_BODY, st_number_kept(&s_n));
    } else if (t->range.set) {
        st_data_range_words(t->range, false, words, sizeof words);
        st_line(col, words, ST_BODY, st_c->ink, 0);
    } else {
        st_tag(col, "Range?", ST_CAP);
    }
    if (typing && s_n.refused[0]) {
        st_tag(col, s_n.refused, ST_CAP);
    } else if (t->range.set && holds_words(st, i, match_range_m(t->range), words, sizeof words)) {
        st_line(col, words, ST_CAP, st_c->caption, 0);
    }
}

static void wind_row(lv_obj_t *list, const st_stage_t *st) {
    const st_wind_t w = st_data_wind();
    char words[48] = "none yet";
    if (w.known) {
        char clock[8];
        st_clock_words(w.from_deg - st_data_line(st, 0, NULL), clock, sizeof clock);
        snprintf(words, sizeof words, "%.1f / %.1f m/s from %s", w.speed_ms, w.gust_ms, clock);
    }
    lv_obj_t *r = st_card(list, 0, st->n * STEP, ST_LIST_ROW_W, ST_LIST_ROW_H, st_c->card, true);
    lv_obj_t *col = st_stacked(r, 20);
    lv_obj_set_style_pad_row(col, 2, 0);
    st_line(col, "Wind", ST_BODY, st_c->ink, 0);
    st_line(col, words, ST_CAP, st_c->caption, 0);
    st_on_tap(r, wind_tap, NULL);
}

static void make_body(lv_obj_t *scr, int arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(0, &st);
    const st_target_t *t = &st.t[s_open];
    char sub[32], v[16];

    /* the actions: the open target away, another, then the step to the rifle */
    const bool remove = st.n > 1, add = st.n < ST_LIST_TARGETS_MAX, calls = st.sent;
    const int n = remove + add + calls + 1;
    if (remove) {
        st_on_tap(st_action(scr, 0, n, "Remove", t->t->id, false), remove_tap, NULL);
    }
    if (add) {
        st_on_tap(st_action(scr, remove, n, "Add", "a target", !typed_enough(&st)), add_tap, NULL);
    }
    if (calls) {                                /* once it was on the rifle: where the shots went */
        st_on_tap(st_action(scr, remove + add, n, "The calls", "where it hit", false), calls_tap, NULL);
    }
    if (typed_enough(&st)) {
        st_on_tap(st_action(scr, n - 1, n, "Send", "to the rifle", true), send_tap, NULL);
    } else {
        st_send_action(scr, 0, n);
    }

    lv_obj_t *list = st_list(scr, ST_BODY_Y, st_list_foot(n));
    for (int i = 0; i < st.n; i++) {
        target_row(list, &st, i);
    }
    wind_row(list, &st);
    st_nav_list(list, lv_obj_get_child(list, s_open));

    /* the open target's holds, as its range is typed too, and its plate */
    const double m = s_n.field == F_RANGE && s_n.typed[0] ? atof(s_n.typed) : t->range.set ? match_range_m(t->range) : 0;
    char name[48] = "Holds, mil", holds[40] = "\xe2\x80\x93";
    if (m > 0) {
        snprintf(name, sizeof name, "Holds, mil \xe2\x80\xa2 at %g m", m);
        if (!holds_words(&st, s_open, m, holds, sizeof holds)) {        /* what they wait for */
            st_copy(holds, sizeof holds, !st_holds_present() ? "no rifle in use" : !st_holds_air() ? "no weather yet" :
                    !st_data_wind().known ? "no wind yet" : "beyond its reach");
        }
    }
    if (m > 0) {
        st_on_tap(st_holds_button(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, name, holds), ask_tap, NULL);
    } else {
        st_value_box(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, name, holds);
    }
    kept_words(t, F_SIZE, v, sizeof v);
    const bool typing = st_number_typing(&s_n, F_SIZE);
    const double mm = atof(st_number_shown(&s_n, F_SIZE, v));
    snprintf(sub, sizeof sub, "%.2f mil", m > 0 ? mm / m : 0);
    lv_obj_t *size = st_input(scr, ST_DETAIL_X, ST_BODY_Y + STEP, ST_DETAIL_W, 96, &(st_input_t){
        .caption = "Plate's width", .value = st_number_shown(&s_n, F_SIZE, v), .unit = v[0] || typing ? " mm" : NULL,
        .hint = typing ? NULL : "not given", .sub = mm > 0 && m > 0 && !typing ? sub : NULL, .open = typing,
        .kept = st_number_kept(&s_n), .held = typing});
    st_on_tap(size, size_tap, NULL);
    kept_words(t, s_n.field == F_SIZE ? F_SIZE : F_RANGE, v, sizeof v);
    st_number_pad_typed(&s_n, v);
}

static void key(uint32_t k);

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_own_leave();                             /* from the dope card: the list again */
    if (!st_data_match() || !st_data_match()->by_hand) {        /* none in use: Targets has what there is */
        st_nav_place(&st_page_targets);
        return;
    }
    st_nav_watch(scr, st_holds_ready, 500);
    st_stage_t st;
    st_data_stage(0, &st);
    if (!st_nav_again()) {                      /* the first target that lacks its range, typed at once */
        s_open = 0;
        st_number_open(&s_n, -1);
        for (int i = 0; i < st.n && s_n.field < 0; i++) {
            if (!st.t[i].range.set) {
                s_open = i;
                st_number_open(&s_n, F_RANGE);
            }
        }
        if (s_n.field < 0 && st_platform_keyboard()) {
            st_number_open(&s_n, F_RANGE);
        }
    }
    s_open = s_open < st.n ? s_open : 0;
    st_frame(scr, st_data_match()->name, ST_FRAME_BACK | st_stage_mood(0));
    st_number_body(scr, &s_n, make_body, arg);
    char what[40], v[16];
    kept_words(&st.t[s_open], s_n.field, v, sizeof v);
    snprintf(what, sizeof what, "%s \xe2\x80\xa2 %s", st.t[s_open].t->id, s_n.field == F_SIZE ? "Plate's width" : "Range");
    st_number_pad(scr, &s_n, what, v, s_n.field == F_SIZE ? " mm" : " m", key);
}

static void key(uint32_t k) {
    if (st_number_key(&s_n, k, s_n.field == F_RANGE)) {
        return;
    }
    if (k == LV_KEY_ESC) {                      /* the value as it was, the numpad away */
        st_number_open(&s_n, -1);
        st_nav_refresh();
    } else if (k == LV_KEY_ENTER) {
        st_stage_t st;
        st_data_stage(0, &st);
        if (keep_typed(&st)) {                  /* the next target without a range, else done */
            int next = -1;
            st_data_stage(0, &st);
            for (int i = 0; i < st.n && next < 0 && s_n.field == F_RANGE; i++) {
                next = !st.t[i].range.set ? i : -1;
            }
            s_open = next >= 0 ? next : s_open;
            st_number_open(&s_n, next >= 0 ? F_RANGE : -1);
        }
        st_nav_refresh();
    }
}

static bool page_key(uint32_t k, int arg) {
    (void)arg;
    if (!st_data_match() || !st_data_match()->by_hand) {
        return false;
    }
    const bool digit = st_number_types(k);
    if (digit && !st_key_deletes(k) && s_n.field < 0) {
        st_number_open(&s_n, F_RANGE);          /* a number typed with nothing open: the open target's range */
        st_nav_refresh();
        key(k);
        return true;
    }
    if (s_n.field >= 0 && (digit || k == LV_KEY_ENTER || (k == LV_KEY_ESC && (!st_number_kept(&s_n) || !st_platform_keyboard())))) {
        key(k);
        return true;
    }
    if (k == LV_KEY_UP || k == LV_KEY_DOWN) {
        go(s_open + (k == LV_KEY_UP ? -1 : 1), F_RANGE);
        return true;
    }
    return false;
}

const st_page_t st_page_list = {.name = "list", .build = build, .key = page_key};
