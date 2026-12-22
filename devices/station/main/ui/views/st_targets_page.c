/*
 * 35.3 The stage's targets, in 35.18's frame: the unit's resolver at the station's size. The targets a list, the wind
 * its last row; beside the open row its detail: a target's direction, holds and the stage from above, or the wind's
 * values and its clock at T1. A number is typed in place, or on the numpad while the keyboard is missing. Aiming and
 * north are pages of their own.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_holds.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_number.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"

#define STEP (ST_LIST_ROW_H + ST_GAP)
#define HALF ((ST_DETAIL_W - ST_GAP) / 2)
#define PIC_Y (ST_BODY_Y + 96 + ST_GAP)

enum { F_RANGE, F_DIRECTION };                          /* a target's fields */
enum { F_WIND, F_GUST, F_FROM };                        /* the wind's */

/* Where the targets page is: kept while it is open, so a rebuild after each key shows the same place */
static struct {
    int stage;
    int open;                   /* the row open: a target, or the wind after them */
    int field;                  /* the field typed into; -1 none (the wind's until one is picked) */
    char typed[8];              /* what is typed, "" for nothing yet */
    bool emptied;               /* and the value it held taken away, by Backspace or Del */
    char shown[16];             /* what the open field shows: typed, else its value (the numpad's head) */
    bool pad;                   /* the numpad wanted while the keyboard is missing: until Cancel, and at the next field */
    bool pad_up;                /* the numpad as the page was made */
    int body;                   /* the page but the numpad: made again as a number is typed (st_nav_part) */
    bool aim_wind;              /* the aim page measures the wind, not the open target */
} s_t = {.stage = -1};

static void typed_clear(void) {
    s_t.typed[0] = 0;
    s_t.emptied = false;
}

/* The open field shows the value it held */
static bool typed_none(void) {
    return !s_t.typed[0] && !s_t.emptied;
}

static double wrap360(double d) {
    return fmod(fmod(d, 360) + 360, 360);
}

/* The reference line: the first target with a direction, as the unit takes it */
static bool reference(const st_stage_t *st, double *ref) {
    for (int i = 0; i < st->n; i++) {
        if (st->t[i].has_bearing) {
            *ref = st->t[i].bearing_deg;
            return true;
        }
    }
    return false;
}

/* The line the wind's clock is counted from: the reference, else the one the Kestrel read the wind against, which the
 * first target is then taken to be on; false with neither, and then north */
static bool wind_line(const st_stage_t *st, double *line) {
    if (reference(st, line)) {
        return true;
    }
    st_wind_t w = st_platform_wind();
    bool has = w.known && w.has_line;
    *line = has ? w.line_deg : 0;
    return has;
}

/* ... and its name, as the matchbook prints it ("T1", "Near", "KYL1"); the first target's before any has a direction */
static const char *ref_name(const st_stage_t *st) {
    for (int i = 0; i < st->n; i++) {
        if (st->t[i].has_bearing) {
            return st->t[i].t->id;
        }
    }
    return st->n > 0 ? st->t[0].t->id : "";
}

/* The names' column: as wide as the stage's widest name, so every range starts at one place */
static int name_w(const st_stage_t *st) {
    int w = 56;
    for (int i = 0; i < st->n; i++) {
        int tw = st_text_width(st->t[i].t->id, ST_VALUE);
        w = tw > w ? tw : w;
    }
    return w < 160 ? w : 160;
}

static void title_words(int stage, const char *what, char *out, int len) {
    const match_t *m = st_data_match();
    if (st_data_own()) {
        snprintf(out, len, "%s \xe2\x80\xa2 %s", what, m->name);
        return;
    }
    snprintf(out, len, "%s \xe2\x80\xa2 %s %s", what, match_word(m), m->stages[stage].id);
}

static void above_from(const st_stage_t *st, st_above_t *a, bool only_aimed) {
    memset(a, 0, sizeof *a);
    st_north_t n = st_platform_north();
    st_wind_t w = st_platform_wind();
    wind_line(st, &a->ref_deg);
    a->north = n.set;
    a->wind_known = w.known;
    a->wind_from_deg = w.from_deg;
    for (int i = 0; i < st->n && a->n < 32; i++) {
        const st_target_t *t = &st->t[i];
        if (!t->range.set || !t->has_bearing || (only_aimed && !t->aimed)) {
            continue;
        }
        st_mark_t *m = &a->marks[a->n++];
        st_copy(m->id, sizeof m->id, t->t->id);
        m->range_m = match_range_m(t->range);
        m->bearing_deg = t->bearing_deg;
    }
}

/* "4 min ago", "just now", or the time it was given */
static void ago(const char *at, char *out, int len) {
    char now[8];
    st_platform_clock(now);
    int h1, m1, h2, m2;
    if (sscanf(at, "%d:%d", &h1, &m1) != 2 || sscanf(now, "%d:%d", &h2, &m2) != 2) {
        st_copy(out, len, at);
        return;
    }
    int d = (h2 * 60 + m2) - (h1 * 60 + m1);
    if (d < 1) {
        snprintf(out, len, "just now");
    } else if (d < 60) {
        snprintf(out, len, "%d min ago", d);
    } else {
        snprintf(out, len, "at %s", at);
    }
}

static void north_words(char *out, int len) {
    st_north_t n = st_platform_north();
    char when[24];
    ago(n.at, when, sizeof when);
    snprintf(out, len, "%s \xe2\x80\xa2 %s", n.how, when);
}

/* A value read, not touched: its name over it, no fill (35.18) */
/* ---- the targets ------------------------------------------------------------------------------------------------- */

static void open_row(void *arg);
static void open_aim(void *arg);
static void open_north(void *arg);

static bool wind_open(const st_stage_t *st) {
    return s_t.open >= st->n;
}

/* A number is typed into this field: it is the open one, and there is something to type with */
static bool typed_into(int field) {
    return s_t.field == field && (s_t.pad_up || st_platform_keyboard());
}

/* What is typed into a field, or its value as kept: the digits alone, the unit apart */
static void shown(char *out, int len, bool typing, double kept, bool has, const char *fmt) {
    if (typing && !typed_none()) {
        st_copy(out, len, s_t.typed);
    } else if (has) {
        snprintf(out, len, fmt, kept);
    } else {
        out[0] = 0;
    }
    if (typing) {
        st_copy(s_t.shown, sizeof s_t.shown, out);
    }
}

static void target_row(lv_obj_t *list, const st_stage_t *st, int i, double ref, bool has_ref, int id_w) {
    const st_target_t *t = &st->t[i];
    bool open = i == s_t.open;
    st_north_t north = st_platform_north();
    st_wind_t w = st_platform_wind();
    lv_obj_t *r = st_card(list, 0, i * STEP, ST_LIST_ROW_W, ST_LIST_ROW_H, open ? st_c->current : st_c->card, true);
    st_on_tap(r, open_row, (void *)(intptr_t)i);
    bool cut = st_text_width(t->t->id, ST_VALUE) > id_w;
    lv_obj_align(st_line(r, t->t->id, ST_VALUE, st_c->ink, cut ? id_w : 0), LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_t *mid = st_box(r, 20 + id_w + 16, 0, ST_LIST_ROW_W - 20 - id_w - 16 - 20, ST_LIST_ROW_H);
    lv_obj_set_event_bubble(mid, true);
    lv_obj_t *col = st_stacked(mid, 0);
    lv_obj_set_style_pad_row(col, 2, 0);
    char where[24] = "", how[40], second[64], v[16];
    if (t->has_bearing && north.set) {
        snprintf(where, sizeof where, " \xe2\x80\xa2 %.0f\xc2\xb0", t->bearing_deg);
    }
    st_copy(how, sizeof how, !t->has_bearing ? "not aimed" : t->aimed ? "aimed" : "typed");
    if (t->has_bearing && !north.set && has_ref) {
        double d = wrap360(t->bearing_deg - ref + 180) - 180;
        if (fabs(d) < 0.5) {
            snprintf(how, sizeof how, "%s's line", ref_name(st));
        } else {
            snprintf(how, sizeof how, "%.0f\xc2\xb0 %s of %s", fabs(d), d > 0 ? "right" : "left", ref_name(st));
        }
    }
    const char *unit = t->range.set && t->range.yards ? " yd" : " m";
    if (open && typed_into(F_RANGE)) {                  /* the range typed in place */
        shown(v, sizeof v, true, t->range.value, t->range.set, "%g");
        st_input_within(col, v, unit, where, ST_BODY, typed_none());
    } else if (t->range.set) {
        char first[48], range[24];
        st_data_range_words(t->range, false, range, sizeof range);
        snprintf(first, sizeof first, "%s%s", range, where);
        st_line(col, first, ST_BODY, st_c->ink, 0);
    } else {
        st_tag(col, "Range?", ST_CAP);
    }
    if (t->range.set && w.known) {
        char clock[8];
        st_clock_words(w.from_deg - st_data_line(st, i, NULL), clock, sizeof clock);
        snprintf(second, sizeof second, "%s \xe2\x80\xa2 Wind %s", how, clock);
    } else {
        st_copy(second, sizeof second, how);
    }
    st_line(col, second, ST_CAP, st_c->caption, ST_LIST_ROW_W - 140);
}

static void wind_row(lv_obj_t *list, const st_stage_t *st) {
    double line = 0;
    bool has_line = wind_line(st, &line);
    st_wind_t w = st_platform_wind();
    st_north_t north = st_platform_north();
    lv_obj_t *r = st_card(list, 0, st->n * STEP, ST_LIST_ROW_W, ST_LIST_ROW_H,
                          wind_open(st) ? st_c->current : st_c->card, true);
    st_on_tap(r, open_row, (void *)(intptr_t)st->n);
    lv_obj_t *col = st_stacked(r, 20);
    lv_obj_set_style_pad_row(col, 2, 0);
    if (!w.known) {
        st_line(col, "Wind", ST_BODY, st_c->ink, 0);
        st_line(col, "none yet", ST_CAP, st_c->caption, 0);
        return;
    }
    char a[32], b[32];
    snprintf(a, sizeof a, "Wind %.1f / %.1f m/s", w.speed_ms, w.gust_ms);
    if (north.set || !has_line) {
        snprintf(b, sizeof b, "from %.0f\xc2\xb0", w.from_deg);
    } else {
        char clock[8];
        st_clock_words(w.from_deg - line, clock, sizeof clock);
        snprintf(b, sizeof b, "from %s at %s", clock, ref_name(st));
    }
    st_line(col, a, ST_BODY, st_c->ink, 0);
    st_line(col, b, ST_CAP, st_c->caption, 0);
}

/* Keeps what is typed in the field it was typed into */
static void keep_typed(void) {
    if (!s_t.typed[0] || s_t.stage < 0) {
        typed_clear();
        return;
    }
    st_stage_t st;
    st_data_stage(s_t.stage, &st);
    double v = atof(s_t.typed);
    typed_clear();
    if (wind_open(&st)) {
        st_wind_t w = st_platform_wind();
        double speed = w.known ? w.speed_ms : 0, gust = w.known ? w.gust_ms : 0, from = w.known ? w.from_deg : 0;
        speed = s_t.field == F_WIND ? v : speed;
        gust = s_t.field == F_GUST ? v : gust;
        from = s_t.field == F_FROM ? wrap360(v) : from;
        st_platform_set_wind(speed, gust, from, w.has_line && s_t.field != F_FROM, w.line_deg);
        return;
    }
    if (s_t.open < 0 || s_t.open >= st.n) {
        return;
    }
    const st_target_t *t = &st.t[s_t.open];
    if (s_t.field == F_DIRECTION) {
        st_north_t n = st_platform_north();
        double ref = 0;
        bool has_ref = reference(&st, &ref);
        /* typed, a bearing from north; before north, degrees right of T1 */
        st_data_set_bearing(s_t.stage, t->t->id, n.set || !has_ref ? v : ref + v, false, 0);
    } else if (v > 0) {
        st_data_set_range(s_t.stage, t->t->id, v, t->range.set && t->range.yards);
    }
}

static void go_row(int row) {
    keep_typed();
    st_stage_t st;
    st_data_stage(s_t.stage, &st);
    s_t.open = (row + st.n + 1) % (st.n + 1);           /* the targets, then the wind */
    s_t.field = wind_open(&st) ? -1 : F_RANGE;
    st_nav_refresh();
}

static void open_row(void *arg) {
    s_t.pad = true;
    go_row((int)(intptr_t)arg);
}

static void next_tap(void *arg) {
    (void)arg;
    go_row(s_t.open + 1);
}

static void field_tap(void *arg) {
    keep_typed();
    s_t.field = (int)(intptr_t)arg;
    s_t.pad = true;
    st_nav_refresh();
}

/* The numpad over the detail: only while the keyboard is missing, else a field is typed into where it stands */
static bool pad_wanted(void) {
    return s_t.pad && !st_platform_keyboard() && s_t.field >= 0;
}

static void type_key(uint32_t key) {
    size_t n = strlen(s_t.typed);
    int field = s_t.field;
    st_stage_t st;
    st_data_stage(s_t.stage, &st);
    if (wind_open(&st) && s_t.field < 0) {
        s_t.field = F_WIND;                             /* a number typed with no field picked: the wind's speed */
    }
    bool point = wind_open(&st) ? s_t.field != F_FROM : s_t.field == F_RANGE;
    if (key >= '0' && key <= '9') {
        if (n + 1 < sizeof s_t.typed) {
            s_t.typed[n] = (char)key;
            s_t.typed[n + 1] = 0;
        }
    } else if (key == '.' && point && !strchr(s_t.typed, '.') && n + 1 < sizeof s_t.typed) {
        s_t.typed[n] = '.';
        s_t.typed[n + 1] = 0;
    } else if (st_key_deletes(key)) {
        st_typed_delete(s_t.typed, &s_t.emptied, key);
    } else if (key == LV_KEY_ESC) {
        typed_clear();                               /* the value as it was */
    } else if (key == LV_KEY_ENTER) {
        if (wind_open(&st)) {
            keep_typed();
        } else if (s_t.field == F_RANGE) {              /* the range, then its direction, then the next target */
            keep_typed();
            s_t.field = F_DIRECTION;
        } else {
            go_row(s_t.open + 1);
            return;
        }
    }
    bool same = key != LV_KEY_ENTER && key != LV_KEY_ESC && s_t.field == field && pad_wanted() == s_t.pad_up;
    if (same) {
        st_nav_part_again(s_t.body);                    /* a number typed: the page but its numpad, its keys kept */
    } else {
        st_nav_refresh();
    }
}

static void wind_picked(double clock_deg) {
    st_stage_t st;
    st_data_stage(s_t.stage, &st);
    double line = 0;
    wind_line(&st, &line);
    st_wind_t w = st_platform_wind();
    typed_clear();
    st_platform_set_wind(w.known ? w.speed_ms : 0, w.known ? w.gust_ms : 0, wrap360(line + clock_deg),
                         w.has_line, w.line_deg);
    st_nav_refresh();
}

/* The numpad's keys: as the keyboard's, but Cancel also closes it */
static void pad_key(uint32_t key) {
    s_t.pad = key != LV_KEY_ESC;
    type_key(key);
}

static void target_detail(lv_obj_t *scr, const st_stage_t *st, double ref, bool has_ref) {
    const st_target_t *t = &st->t[s_t.open];
    st_north_t north = st_platform_north();
    st_wind_t w = st_platform_wind();
    bool typing = typed_into(F_DIRECTION);
    double kept = t->has_bearing ? (north.set || !has_ref ? t->bearing_deg : wrap360(t->bearing_deg - ref)) : 0;
    char v[16];
    shown(v, sizeof v, typing, kept, t->has_bearing, "%.0f");
    lv_obj_t *dir = st_input(scr, ST_DETAIL_X, ST_BODY_Y, HALF, 96, &(st_input_t){
        .caption = "Direction", .value = v, .unit = v[0] || typing ? "\xc2\xb0" : NULL,
        .sub = t->has_bearing && !typing ? (t->aimed ? "aimed" : "typed") : NULL, .open = typing,
        .kept = typed_none(), .held = true});
    st_on_tap(dir, field_tap, (void *)(intptr_t)F_DIRECTION);
    /* its holds, on its own line (on T1's when not aimed); a range being typed shows them as it is typed */
    match_range_t range = t->range;
    if (s_t.field == F_RANGE && s_t.typed[0]) {
        range.set = true;
        range.value = atof(s_t.typed);
    }
    st_hold_t h;
    char hw[32] = "\xe2\x80\x93";
    if (range.set && range.value > 0 && w.known &&
        st_holds_for(match_range_m(range), t->inclination_deg, w.speed_ms, w.gust_ms,
                     w.from_deg - st_data_line(st, s_t.open, NULL), &h)) {
        char wind[16];
        st_data_hold_words(h.right, h.wind, wind, sizeof wind);
        snprintf(hw, sizeof hw, "%.1f\xc2\xa0\xc2\xa0%s", h.drop, wind);
    }
    st_value_box(scr, ST_DETAIL_X + HALF + ST_GAP, ST_BODY_Y, HALF, "Holds, mil", hw);

    /* the stage from above; a number typed lands on it at once */
    st_above_t above;
    above_from(st, &above, !north.set);
    st_target_t now = *t;
    if (s_t.typed[0]) {
        if (s_t.field == F_DIRECTION) {
            now.has_bearing = true;
            now.bearing_deg = north.set || !has_ref ? atof(s_t.typed) : ref + atof(s_t.typed);
        } else {
            now.range = (match_range_t){.set = true, .value = atof(s_t.typed), .yards = t->range.yards};
        }
    }
    int k = 0;
    while (k < above.n && strcmp(above.marks[k].id, t->t->id) != 0) {
        k++;
    }
    if (s_t.typed[0] && now.range.set && now.has_bearing && now.range.value > 0 && k < 32) {
        st_copy(above.marks[k].id, sizeof above.marks[k].id, t->t->id);
        above.marks[k].range_m = match_range_m(now.range);
        above.marks[k].bearing_deg = now.bearing_deg;
        above.n = k == above.n ? above.n + 1 : above.n;
    }
    st_from_above(st_panel(scr, ST_DETAIL_X, PIC_Y, ST_DETAIL_W, ST_BODY_Y + ST_BODY_ACT_H - PIC_Y), &above);
}

static void wind_detail(lv_obj_t *scr, double ref, const char *ref_id) {
    st_wind_t w = st_platform_wind();
    st_north_t north = st_platform_north();
    static const char *const NAMES[2] = {"Wind", "Gust"};
    double vals[2] = {w.speed_ms, w.gust_ms};
    for (int i = 0; i < 2; i++) {
        bool typing = typed_into(i);
        char v[16];
        shown(v, sizeof v, typing, vals[i], w.known, "%.1f");
        lv_obj_t *f = st_input(scr, ST_DETAIL_X + i * (HALF + ST_GAP), ST_BODY_Y, HALF, 96, &(st_input_t){
            .caption = NAMES[i], .value = v, .unit = v[0] || typing ? " m/s" : NULL, .open = typing,
            .kept = typed_none(), .held = true});
        st_on_tap(f, field_tap, (void *)(intptr_t)i);
    }
    lv_obj_t *panel = st_panel(scr, ST_DETAIL_X, PIC_Y, ST_DETAIL_W, ST_BODY_Y + ST_BODY_ACT_H - PIC_Y);
    st_wind_ring(panel, ref_id, wrap360(w.from_deg - ref), wind_picked);
    /* where it is from, said once: the bearing typed or picked, and its clock at T1, in the ring's corner */
    lv_obj_t *corner = st_box(scr, ST_DETAIL_X + 20, PIC_Y + 16, 200, 96);
    lv_obj_t *col = st_stacked(corner, 0);
    lv_obj_set_style_pad_row(col, 2, 0);
    char clock[8], at[24], v[16];
    st_clock_words(w.from_deg - ref, clock, sizeof clock);
    snprintf(at, sizeof at, "%s at %s", clock, ref_id);
    bool typing = typed_into(F_FROM);
    if (north.set || typing) {
        shown(v, sizeof v, typing, w.from_deg, w.known, "%.0f");
        if (typing) {
            st_input_within(col, v, "\xc2\xb0", NULL, ST_VALUE, typed_none());
        } else {
            st_typed(col, v, "\xc2\xb0", NULL, ST_VALUE, ST_TYPED_CLOSED);
        }
        st_line(col, at, ST_CAP, st_c->caption, 0);
    } else {
        st_line(col, clock, ST_VALUE, st_c->ink, 0);
        char at_ref[24];
        snprintf(at_ref, sizeof at_ref, "at %s", ref_id);
        st_line(col, at_ref, ST_CAP, st_c->caption, 0);
    }
    st_on_tap(corner, field_tap, (void *)(intptr_t)F_FROM);
}

static void read_wind(void *arg) {
    (void)arg;
    if (st_platform_read_wind_state() != ST_READ_WORKING) {
        st_stage_t st;
        st_data_stage(s_t.stage, &st);
        double ref = 0;
        bool has_ref = reference(&st, &ref);
        typed_clear();
        st_platform_read_wind(has_ref, ref);
        st_nav_refresh();
    }
}

/* All but the numpad: the actions, the targets and the wind, the open one's detail; typed, it is made again (a
 * part) */
static void make_body(lv_obj_t *scr, int stage) {
    st_stage_t st;
    st_data_stage(stage, &st);
    double ref = 0;
    bool has_ref = reference(&st, &ref);
    st_north_t north = st_platform_north();

    /* the actions: for a target Aim, North, then Next, the page's next step; for the wind Read, Aim and North */
    char sub[48], next[24];   /* the north's way (16) and when (24) */
    if (north.set) {
        north_words(sub, sizeof sub);
    } else {
        st_copy(sub, sizeof sub, "not set");
    }
    if (wind_open(&st)) {
        st_read_t r = st_platform_read_wind_state();
        st_on_tap(st_action(scr, 0, 3, "Read", r == ST_READ_WORKING ? "reading" ST_DOTS : r == ST_READ_FAILED ?
                            "no answer" : "the Kestrel", false), read_wind, NULL);
        st_on_tap(st_action(scr, 1, 3, "Aim", "into the wind", false), open_aim, (void *)(intptr_t)-1);
        st_on_tap(st_action(scr, 2, 3, "North", sub, false), open_north, NULL);
    } else {
        st_on_tap(st_action(scr, 0, 3, "Aim", st.t[s_t.open].t->id, false), open_aim, (void *)(intptr_t)s_t.open);
        st_on_tap(st_action(scr, 1, 3, "North", sub, false), open_north, NULL);
        snprintf(next, sizeof next, "then %s", s_t.open + 1 < st.n ? st.t[s_t.open + 1].t->id : "the wind");
        st_on_tap(st_action(scr, 2, 3, "Next", next, true), next_tap, NULL);
    }

    /* the targets, then the wind, above the actions */
    lv_obj_t *list = st_list(scr, ST_BODY_Y, st_list_foot(3));
    int id_w = name_w(&st);
    for (int i = 0; i < st.n; i++) {
        target_row(list, &st, i, ref, has_ref, id_w);
    }
    wind_row(list, &st);
    st_nav_list(list, lv_obj_get_child(list, s_t.open));

    if (wind_open(&st)) {
        double line = 0;
        wind_line(&st, &line);
        wind_detail(scr, line, ref_name(&st));
    } else {
        target_detail(scr, &st, ref, has_ref);
    }
    if (s_t.pad_up) {
        st_numpad_typed(s_t.shown, NULL, typed_none());                     /* drawn after this, as a part of its own */
    }
}

static void build_targets(lv_obj_t *scr, int stage) {
    if (!st_data_has_stage(stage)) {
        st_frame(scr, "", ST_FRAME_BACK);
        return;
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    if (s_t.stage != stage) {
        s_t.stage = stage;
        typed_clear();
        s_t.open = 0;
        for (int i = 0; i < st.n; i++) {                /* open the first that lacks its range */
            if (!st.t[i].range.set) {
                s_t.open = i;
                break;
            }
        }
        s_t.field = st.n > 0 ? F_RANGE : -1;
        s_t.pad = true;
    }
    s_t.open = s_t.open <= st.n ? s_t.open : 0;
    s_t.shown[0] = 0;
    char title[64];
    title_words(stage, "Targets", title, sizeof title);
    st_frame(scr, title, ST_FRAME_BACK);
    s_t.pad_up = pad_wanted();
    s_t.body = st_nav_part(scr, make_body, stage);

    /* the keyboard missing: the numpad over the detail, the field it types into named at its top */
    if (s_t.pad_up) {
        static const char *const TARGET[2] = {"Range", "Direction"}, *const WIND[3] = {"Wind", "Gust", "From"};
        char what[40], v[16];
        bool w_ = wind_open(&st);
        snprintf(what, sizeof what, "%s \xe2\x80\xa2 %s", w_ ? "Wind" : st.t[s_t.open].t->id,
                 w_ ? WIND[s_t.field] : TARGET[s_t.field]);
        st_copy(v, sizeof v, s_t.shown);
        const char *unit = w_ ? (s_t.field == F_FROM ? "\xc2\xb0" : " m/s") : (s_t.field == F_DIRECTION ? "\xc2\xb0" : " m");
        st_numpad(scr, what, v, unit, NULL, pad_key);
    }
}

static bool key_targets(uint32_t key, int stage) {
    st_stage_t st;
    st_data_stage(stage, &st);
    if (st_number_types(key) || key == LV_KEY_ENTER) {
        type_key(key);
        return true;
    }
    if (key == LV_KEY_ESC && !typed_none()) {            /* Esc puts the value back; again, Back */
        type_key(key);
        return true;
    }
    if (key == LV_KEY_UP || key == LV_KEY_DOWN) {
        go_row(s_t.open + (key == LV_KEY_UP ? -1 : 1));
        return true;
    }
    if ((key == LV_KEY_LEFT || key == LV_KEY_RIGHT) && wind_open(&st)) {     /* 0:30 round the clock */
        st_wind_t w = st_platform_wind();
        typed_clear();
        st_platform_set_wind(w.known ? w.speed_ms : 0, w.known ? w.gust_ms : 0,
                             wrap360((w.known ? w.from_deg : 0) + (key == LV_KEY_RIGHT ? 15 : -15)),
                             w.has_line, w.line_deg);
        st_nav_refresh();
        return true;
    }
    if (key == 'a' || key == 'A') {
        open_aim((void *)(intptr_t)(wind_open(&st) ? -1 : s_t.open));
        return true;
    }
    if (key == LV_KEY_ESC) {
        s_t.stage = -1;                                 /* opened again, it starts at its first missing range */
    }
    return false;
}

const st_page_t st_page_targets = {.name = "targets", .build = build_targets, .key = key_targets};

void st_targets_wind(int stage) {
    st_stage_t st;
    st_data_stage(stage, &st);
    keep_typed();
    s_t.stage = stage;
    s_t.open = st.n;
    s_t.field = -1;
    typed_clear();
    s_t.pad = true;
    st_nav_go(&st_page_targets, stage);
}

/* ---- aiming at a target, or into the wind ------------------------------------------------------------------------ */

static void set_aim(void *arg) {
    int stage = (int)(intptr_t)arg;
    st_attitude_t a = st_platform_attitude();
    st_north_t n = st_platform_north();
    st_stage_t st;
    st_data_stage(stage, &st);
    if (!a.known) {
        return;
    }
    /* the station upright, its back to the target: its yaw is the target's direction; into the wind, the wind's */
    double bearing = wrap360(a.yaw_deg + (n.set ? n.offset_deg : 0));
    if (s_t.aim_wind) {
        st_wind_t w = st_platform_wind();
        st_platform_set_wind(w.known ? w.speed_ms : 0, w.known ? w.gust_ms : 0, bearing, false, 0);
    } else if (s_t.open < st.n) {
        st_data_set_bearing(stage, st.t[s_t.open].t->id, bearing, true, a.inclination_deg);
    }
    st_nav_back();
}

static void open_aim(void *arg) {
    keep_typed();
    s_t.aim_wind = (int)(intptr_t)arg < 0;
    st_nav_go(&st_page_aim, s_t.stage);
}

static void build_aim(lv_obj_t *scr, int stage) {
    st_stage_t st;
    st_data_stage(stage, &st);
    bool wind = s_t.aim_wind || st.n == 0;
    const st_target_t *t = wind ? NULL : &st.t[s_t.open < st.n ? s_t.open : 0];
    st_attitude_t a = st_platform_attitude();
    st_north_t n = st_platform_north();
    double ref = 0;
    bool has_ref = reference(&st, &ref);
    double bearing = a.yaw_deg + (n.set ? n.offset_deg : 0);
    char title[40], sub[32] = "", big[40] = "\xe2\x80\x93", incl[24] = "\xe2\x80\x93";
    if (wind) {
        snprintf(title, sizeof title, "Aim into the wind");
        snprintf(sub, sizeof sub, "where it is from");
    } else {
        snprintf(title, sizeof title, "Aim at %s", t->t->id);
        snprintf(sub, sizeof sub, "%s", t->t->id);
        if (t->range.set) {
            snprintf(sub, sizeof sub, "%s, %g %s", t->t->id, t->range.value, t->range.yards ? "yd" : "m");
        }
    }
    st_frame(scr, title, ST_FRAME_BACK);
    st_on_tap(st_action(scr, 0, 1, "Set", sub, true), set_aim, (void *)(intptr_t)stage);
    if (a.known) {
        if (n.set) {
            snprintf(big, sizeof big, "%.0f\xc2\xb0", wrap360(bearing));
        } else if (has_ref) {
            double d = wrap360(bearing - ref + 180) - 180;
            snprintf(big, sizeof big, "%.0f\xc2\xb0 %s of %s", fabs(d), d >= 0 ? "right" : "left", ref_name(&st));
        } else {
            snprintf(big, sizeof big, "%s's line", ref_name(&st));
        }
        snprintf(incl, sizeof incl, "%.0f\xc2\xb0 %s", fabs(a.inclination_deg), a.inclination_deg >= 0 ? "up" : "down");
    }
    st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, 296, "Direction", big);
    st_value_box(scr, ST_CONTENT_X, ST_BODY_Y + 112, 296, "Inclination", incl);
    st_above_t above;
    above_from(&st, &above, !n.set);                    /* a typed bearing needs north to be placed */
    if (!has_ref) {
        above.ref_deg = bearing;
    }
    if (a.known && t) {
        above.needle = true;
        st_copy(above.aim.id, sizeof above.aim.id, t->t->id);
        above.aim.range_m = t->range.set ? match_range_m(t->range) : 100;
        above.aim.bearing_deg = bearing;
    }
    st_from_above(st_panel(scr, ST_CONTENT_X + 312, ST_BODY_Y, ST_CONTENT_W - 312, ST_BODY_ACT_H), &above);
}

const st_page_t st_page_aim = {.name = "aim", .build = build_aim};

/* ---- north ----------------------------------------------------------------------------------------------------- */

static struct {
    bool bearing;               /* a bearing typed for the way the station points; else lined up with the rifle */
    char typed[8];
    bool pad;                   /* the numpad wanted while the keyboard is missing: until Cancel, or Bearing again */
    bool pad_up;                /* the numpad as the page was made */
    int body;                   /* the page but the numpad (st_nav_part) */
} s_n = {.bearing = true};

/* Set: lined up with the rifle, the station takes the unit's heading, which the unit does not tell yet (link.md,
 * `heading`): until then north stays as it was, and the page says so. A bearing typed for the way the station points sets it now. With nothing to set
 * it by, the page stays: its action says what is missing. */
static void north_set(void *arg) {
    (void)arg;
    st_attitude_t a = st_platform_attitude();
    if (!s_n.bearing || !s_n.typed[0] || !a.known) {
        return;
    }
    st_platform_set_north(wrap360(atof(s_n.typed) - a.yaw_deg), "typed");
    st_nav_back();
}

static void north_pick(void *arg) {
    s_n.bearing = (bool)(intptr_t)arg;
    s_n.pad = true;
    st_nav_refresh();
}

static void open_north(void *arg) {
    (void)arg;
    keep_typed();
    st_north_t n = st_platform_north();
    s_n.bearing = !(n.set && strcmp(n.how, "rifle") == 0);     /* lined up with the rifle needs its link */
    s_n.typed[0] = 0;
    s_n.pad = true;
    st_nav_go(&st_page_north, s_t.stage);
}

static bool north_pad_wanted(void) {
    return s_n.bearing && s_n.pad && !st_platform_keyboard();
}

static void north_key(uint32_t key) {
    size_t n = strlen(s_n.typed);
    if (key >= '0' && key <= '9' && n + 1 < 4) {
        s_n.typed[n] = (char)key;
        s_n.typed[n + 1] = 0;
    } else if (st_key_deletes(key)) {
        st_words_key(s_n.typed, sizeof s_n.typed, key);
    } else if (key == LV_KEY_ESC) {
        s_n.typed[0] = 0;
    } else if (key == LV_KEY_ENTER) {
        north_set(NULL);
        return;
    }
    if (key != LV_KEY_ESC && north_pad_wanted() == s_n.pad_up) {
        st_nav_part_again(s_n.body);                    /* a number typed: the page but its numpad, its keys kept */
    } else {
        st_nav_refresh();
    }
}

/* The numpad's keys: as the keyboard's, but Cancel also closes it */
static void north_pad_key(uint32_t key) {
    s_n.pad = key != LV_KEY_ESC;
    north_key(key);
}

/* All but the numpad; typed, it is made again (a part) */
static void make_north(lv_obj_t *scr, int stage) {
    char sub[28] = "the rifle can't say yet";
    if (s_n.bearing && s_n.typed[0]) {
        snprintf(sub, sizeof sub, "%s\xc2\xb0 this way", s_n.typed);
    } else if (s_n.bearing) {
        st_copy(sub, sizeof sub, "type a bearing");
    } else if (st_platform_link(ST_LINK_RIFLE) == ST_LINK_OFF) {
        st_copy(sub, sizeof sub, "rifle not connected");
    }
    st_on_tap(st_action(scr, 0, 1, "Set", sub, true), north_set, NULL);
    st_on_tap(st_choice(scr, ST_CONTENT_X, ST_BODY_Y, 208, 96, "Rifle", !s_n.bearing, ST_BODY), north_pick,
              (void *)(intptr_t)false);
    st_on_tap(st_choice(scr, ST_CONTENT_X + 224, ST_BODY_Y, 208, 96, "Bearing", s_n.bearing, ST_BODY), north_pick,
              (void *)(intptr_t)true);
    if (s_n.bearing) {                                  /* the bearing of the way the station points, typed in place */
        st_on_tap(st_input(scr, ST_CONTENT_X, ST_BODY_Y + 112, 432, 96, &(st_input_t){
            .caption = "This way is", .value = s_n.typed, .unit = "\xc2\xb0",
            .open = s_n.pad_up || st_platform_keyboard(), .held = true}), north_pick, (void *)(intptr_t)true);
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    st_above_t above;
    above_from(&st, &above, false);
    st_from_above(st_panel(scr, ST_CONTENT_X + 448, ST_BODY_Y, ST_CONTENT_W - 448, ST_BODY_ACT_H), &above);
    if (s_n.pad_up) {
        st_numpad_typed(s_n.typed, NULL, false);                     /* drawn after this, as a part of its own */
    }
}

static void build_north(lv_obj_t *scr, int stage) {
    st_frame(scr, "North", ST_FRAME_BACK);
    s_n.pad_up = north_pad_wanted();
    s_n.body = st_nav_part(scr, make_north, stage);
    if (s_n.pad_up) {
        char v[8];
        st_copy(v, sizeof v, s_n.typed);
        st_numpad(scr, "This way is", v, "\xc2\xb0", NULL, north_pad_key);
    }
}

static bool key_north(uint32_t key, int stage) {
    (void)stage;
    if (s_n.bearing && ((key >= '0' && key <= '9') || ((st_key_deletes(key) || key == LV_KEY_ESC) && s_n.typed[0]))) {
        north_key(key);
        return true;
    }
    if (key == LV_KEY_ENTER) {
        north_set(NULL);
        return true;
    }
    return false;
}

const st_page_t st_page_north = {.name = "north", .build = build_north, .key = key_north};
