/*
 * 35.3 The stage's targets: the unit's resolver at the station's size. Each target's range and direction, typed on
 * paper or aimed in the field; the wind; north. And the pages it opens: aiming at a target, the wind, north.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_data.h"
#include "st_holds.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"

#define ROW_TOP 128
#define ROW_STEP 104
#define ROW_H 96
#define LW 560                                  /* the rows' width; the right side is the open field's */
#define KX (ST_X0 + LW + ST_GAP)
#define KW (ST_CW - LW - ST_GAP)

/* Where the targets page is: kept while it is open, so a rebuild after each key shows the same place */
static struct {
    int stage;
    int open;                   /* the target open */
    bool direction;             /* typing its direction; else its range */
    char typed[8];              /* digits typed, "" for none yet */
    bool keypad;                /* the screen's keypad shown in place of the right side */
} s_t = {.stage = -1};

static void back_tap(void *arg) {
    (void)arg;
    st_nav_back();
}

static double wrap360(double d) {
    return fmod(fmod(d, 360) + 360, 360);
}

/* T1's line: the first target with a direction, as the unit takes it */
static bool reference(const st_stage_t *st, double *ref) {
    for (int i = 0; i < st->n; i++) {
        if (st->t[i].has_bearing) {
            *ref = st->t[i].bearing_deg;
            return true;
        }
    }
    return false;
}

static void title_words(int stage, const char *what, char *out, int len) {
    const match_t *m = st_data_match();
    snprintf(out, len, "%s \xe2\x80\xa2 %s %s", what, match_word(m), m->stages[stage].id);
}

static void target_words(const st_target_t *t, char *out, int len) {
    snprintf(out, len, "%s%g %s", t->range.approx ? "\xe2\x89\x88" : "", t->range.value, t->range.yards ? "yd" : "m");
}

static void above_from(const st_stage_t *st, st_above_t *a, bool only_aimed) {
    memset(a, 0, sizeof *a);
    st_north_t n = st_platform_north();
    st_wind_t w = st_platform_wind();
    reference(st, &a->ref_deg);
    a->north = n.set;
    a->wind_known = w.known;
    a->wind_from_deg = w.from_deg;
    for (int i = 0; i < st->n && a->n < 32; i++) {
        const st_target_t *t = &st->t[i];
        if (!t->range.set || !t->has_bearing || (only_aimed && !t->aimed)) {
            continue;
        }
        st_mark_t *m = &a->marks[a->n++];
        snprintf(m->id, sizeof m->id, "%s", t->t->id);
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
        snprintf(out, len, "%s", at);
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

/* ---- the targets ------------------------------------------------------------------------------------------------- */

static void open_target(void *arg);
static void open_aim(void *arg);
static void open_wind(void *arg);
static void open_north(void *arg);

static void target_row(lv_obj_t *parent, int y, const st_stage_t *st, int i, double ref, bool has_ref) {
    const st_target_t *t = &st->t[i];
    bool open = i == s_t.open;
    st_north_t north = st_platform_north();
    st_wind_t w = st_platform_wind();
    lv_obj_t *r = st_card(parent, 0, y, LW, ROW_H, open ? st_c->current : st_c->card, true);
    st_on_tap(r, open_target, (void *)(intptr_t)i);
    lv_obj_t *id = st_line(r, t->t->id, ST_VALUE, st_c->ink, 0);
    lv_obj_align(id, LV_ALIGN_LEFT_MID, 20, 0);

    /* its holds, on its own line (on T1's when not aimed) */
    st_hold_t h;
    double line = t->has_bearing ? t->bearing_deg : ref;
    /* a range being typed shows its holds as it is typed */
    match_range_t range = t->range;
    if (open && !s_t.direction && s_t.typed[0]) {
        range.set = true;
        range.value = atof(s_t.typed);
    }
    bool holds = range.set && range.value > 0 && w.known &&
                 st_holds_for(match_range_m(range), w.speed_ms, w.gust_ms, w.from_deg - line, &h);
    int holds_w = 0;
    if (holds) {
        char hw[32];
        snprintf(hw, sizeof hw, "%.1f\xc2\xa0\xc2\xa0%c%.1f", h.drop, h.right ? 'R' : 'L', h.wind);
        lv_obj_t *hl = st_line(r, hw, ST_VALUE, st_c->ink, 0);
        lv_obj_align(hl, LV_ALIGN_RIGHT_MID, -20, 0);
        holds_w = st_text_width(hw, ST_VALUE) + 16;
    }

    lv_obj_t *mid = st_box(r, 20 + 56 + 16, 0, LW - 20 - 56 - 16 - 20 - holds_w, ROW_H);
    lv_obj_set_event_bubble(mid, true);
    lv_obj_t *col = st_stacked(mid, 0);
    char first[48] = "", where[24] = "", how[40] = "", second[64];
    if (t->has_bearing && north.set) {
        snprintf(where, sizeof where, " \xe2\x80\xa2 %.0f\xc2\xb0", t->bearing_deg);
    }
    snprintf(how, sizeof how, "%s", !t->has_bearing ? "not aimed" : t->aimed ? "aimed" : "typed");
    if (t->has_bearing && !north.set && has_ref) {
        double d = wrap360(t->bearing_deg - ref + 180) - 180;
        if (fabs(d) < 0.5) {
            snprintf(how, sizeof how, "T1's line");
        } else {
            snprintf(how, sizeof how, "%.0f\xc2\xb0 %s of T1", fabs(d), d > 0 ? "right" : "left");
        }
    }
    if (open && !s_t.direction) {
        /* the range being typed: what is typed so far, the cursor, the unit */
        lv_obj_t *g = lv_spangroup_create(col);
        lv_obj_remove_style_all(g);
        lv_obj_set_size(g, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        char value[16];
        if (s_t.typed[0]) {
            snprintf(value, sizeof value, "%s", s_t.typed);
        } else if (t->range.set) {
            snprintf(value, sizeof value, "%g", t->range.value);
        } else {
            value[0] = 0;
        }
        st_span(g, value, st_c->ink, ST_BODY);
        st_span(g, "|", st_c->main, ST_BODY);
        snprintf(first, sizeof first, " %s%s", t->range.set && t->range.yards ? "yd" : "m", where);
        st_span(g, first, st_c->ink, ST_BODY);
    } else if (t->range.set) {
        target_words(t, first, sizeof first);
        strncat(first, where, sizeof first - strlen(first) - 1);
        st_line(col, first, ST_BODY, st_c->ink, 0);
    } else {
        st_tag(col, "Range?", ST_CAP);
    }
    if (range.set && w.known) {
        char clock[8];
        st_clock_words(w.from_deg - line, clock, sizeof clock);
        snprintf(second, sizeof second, "%s \xe2\x80\xa2 Wind %s", how, clock);
    } else {
        snprintf(second, sizeof second, "%s", how);
    }
    st_line(col, second, ST_CAP, st_c->caption, LW - 200);
}

static void keep_typed(void) {
    if (!s_t.typed[0]) {
        return;
    }
    st_stage_t st;
    st_data_stage(s_t.stage, &st);
    if (s_t.open < 0 || s_t.open >= st.n) {
        return;
    }
    const st_target_t *t = &st.t[s_t.open];
    double v = atof(s_t.typed);
    if (s_t.direction) {
        st_north_t n = st_platform_north();
        double ref = 0;
        bool has_ref = reference(&st, &ref);
        /* typed, a bearing from north; before north, degrees right of T1 */
        double b = n.set || !has_ref ? v : ref + v;
        st_data_set_bearing(s_t.stage, t->t->id, b, false, 0);
    } else if (v > 0) {
        st_data_set_range(s_t.stage, t->t->id, v, t->range.set && t->range.yards);
    }
    s_t.typed[0] = 0;
}

static void next_target(void) {
    keep_typed();
    st_stage_t st;
    st_data_stage(s_t.stage, &st);
    s_t.open = st.n > 0 ? (s_t.open + 1) % st.n : 0;
    s_t.direction = false;
    st_nav_refresh();
}

static void open_target(void *arg) {
    keep_typed();
    s_t.open = (int)(intptr_t)arg;
    s_t.direction = false;
    st_nav_refresh();
}

static void type_key(uint32_t key) {
    if (key >= '0' && key <= '9') {
        size_t n = strlen(s_t.typed);
        if (n + 1 < sizeof s_t.typed && !(n == 0 && key == '0' && !s_t.direction)) {
            s_t.typed[n] = (char)key;
            s_t.typed[n + 1] = 0;
        }
    } else if (key == LV_KEY_BACKSPACE) {
        size_t n = strlen(s_t.typed);
        if (n > 0) {
            s_t.typed[n - 1] = 0;
        }
    } else if (key == LV_KEY_ENTER) {
        /* the range, then its direction, then the next target */
        if (!s_t.direction) {
            keep_typed();
            s_t.direction = true;
        } else {
            next_target();
            return;
        }
    }
    st_nav_refresh();
}

static void next_tap(void *arg) {
    (void)arg;
    next_target();
}

static void keypad_tap(void *arg) {
    (void)arg;
    s_t.keypad = !s_t.keypad;
    st_nav_refresh();
}

static void direction_tap(void *arg) {
    (void)arg;
    keep_typed();
    s_t.direction = true;
    st_nav_refresh();
}

static void build_targets(lv_obj_t *scr, int stage) {
    const match_t *m = st_data_match();
    st_rail(scr, ST_PART_MATCH);
    if (!m || stage < 0 || stage >= m->n_stages) {
        return;
    }
    if (s_t.stage != stage) {
        s_t.stage = stage;
        s_t.direction = false;
        s_t.typed[0] = 0;
        s_t.open = 0;
        st_stage_t st0;
        st_data_stage(stage, &st0);
        for (int i = 0; i < st0.n; i++) {               /* open the first that lacks its range */
            if (!st0.t[i].range.set) {
                s_t.open = i;
                break;
            }
        }
    }
    if (!st_platform_keyboard()) {
        s_t.keypad = true;                              /* the keypad is on until the keyboard answers */
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    if (st.n == 0) {
        return;
    }
    s_t.open = s_t.open < st.n ? s_t.open : 0;
    const st_target_t *t = &st.t[s_t.open];
    double ref = 0;
    bool has_ref = reference(&st, &ref);
    st_north_t north = st_platform_north();
    st_wind_t w = st_platform_wind();

    char title[64];
    title_words(stage, "Targets", title, sizeof title);
    st_on_tap(st_back(scr, ST_X0, ST_EDGE), back_tap, NULL);
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, LW - 96 - ST_GAP, title, st.s->name, 32);

    /* the targets, then the wind; more targets than fit scroll above the wind */
    int list_h = 4 * ROW_STEP - ST_GAP / 2;
    lv_obj_t *list = st_box(scr, ST_X0, ROW_TOP, LW, list_h);
    lv_obj_set_scrollable(list, st.n > 4);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < st.n; i++) {
        target_row(list, i * ROW_STEP, &st, i, ref, has_ref);
    }
    if (s_t.open >= 4) {
        lv_obj_scroll_to_y(list, (s_t.open - 3) * ROW_STEP, LV_ANIM_OFF);
    }
    char wv[32] = "", ws[32] = "";
    if (w.known) {
        snprintf(wv, sizeof wv, "%.1f / %.1f m/s", w.speed_ms, w.gust_ms);
        if (north.set || !has_ref) {
            snprintf(ws, sizeof ws, "from %.0f\xc2\xb0", w.from_deg);
        } else {
            char clock[8];
            st_clock_words(w.from_deg - ref, clock, sizeof clock);
            snprintf(ws, sizeof ws, "from %s at T1", clock);
        }
    }
    lv_obj_t *wind = st_field_row(scr, ST_X0, ROW_TOP + 4 * ROW_STEP, LW, ROW_H, "Wind", w.known ? wv : "", ws, false,
                                  false);
    st_on_tap(wind, open_wind, (void *)(intptr_t)stage);

    /* what is being typed, big, and the button for the screen's keypad */
    lv_obj_t *field = st_box(scr, KX, ST_EDGE, KW - 196, 96);
    lv_obj_t *fc = st_stacked(field, 20);
    char cap[48], value[16];
    snprintf(cap, sizeof cap, "%s \xe2\x80\xa2 %s", t->t->id, s_t.direction ? "Direction" : "Range");
    st_line(fc, cap, ST_CAP, st_c->caption, 0);
    if (s_t.direction) {
        if (s_t.typed[0]) {
            snprintf(value, sizeof value, "%s", s_t.typed);
        } else if (t->has_bearing) {
            snprintf(value, sizeof value, "%.0f", north.set || !has_ref ? t->bearing_deg : wrap360(t->bearing_deg - ref));
        } else {
            value[0] = 0;
        }
        st_typed(fc, value, "\xc2\xb0", 40, true);
    } else {
        if (s_t.typed[0]) {
            snprintf(value, sizeof value, "%s", s_t.typed);
        } else if (t->range.set) {
            snprintf(value, sizeof value, "%g", t->range.value);
        } else {
            value[0] = 0;
        }
        st_typed(fc, value, t->range.set && t->range.yards ? " yd" : " m", 40, true);
    }
    lv_obj_t *kb = st_button(scr, KX + KW - 180, ST_EDGE, 180, 96, s_t.keypad ? "Close" : "Keypad", NULL);
    st_on_tap(kb, keypad_tap, NULL);

    if (s_t.keypad) {
        st_keypad(scr, KX, ROW_TOP, KW, 112, true, type_key);
    } else {
        char dv[16] = "";
        if (t->has_bearing) {
            if (north.set || !has_ref) {
                snprintf(dv, sizeof dv, "%.0f\xc2\xb0", t->bearing_deg);
            } else {
                snprintf(dv, sizeof dv, "%.0f\xc2\xb0", wrap360(t->bearing_deg - ref));
            }
        }
        lv_obj_t *dir = st_field_row(scr, KX, ROW_TOP, KW - 160 - ST_GAP, 96, "Direction", dv,
                                     t->has_bearing ? (t->aimed ? "aimed" : "typed") : "", s_t.direction, false);
        st_on_tap(dir, direction_tap, NULL);
        lv_obj_t *aim = st_button(scr, KX + KW - 160, ROW_TOP, 160, 96, "Aim", NULL);
        st_on_tap(aim, open_aim, (void *)(intptr_t)stage);
        st_above_t above;
        above_from(&st, &above, !north.set);
        /* a number typed lands on From above at once: the open target at the range or direction being typed */
        if (s_t.typed[0] && above.n < 32) {
            st_target_t now = *t;
            if (s_t.direction) {
                now.has_bearing = true;
                now.bearing_deg = north.set || !has_ref ? atof(s_t.typed) : ref + atof(s_t.typed);
            } else {
                now.range = (match_range_t){.set = true, .value = atof(s_t.typed), .yards = t->range.yards};
            }
            int k = 0;
            while (k < above.n && strcmp(above.marks[k].id, t->t->id) != 0) {
                k++;
            }
            if (now.range.set && now.has_bearing && now.range.value > 0) {
                snprintf(above.marks[k].id, sizeof above.marks[k].id, "%s", t->t->id);
                above.marks[k].range_m = match_range_m(now.range);
                above.marks[k].bearing_deg = now.bearing_deg;
                above.n = k == above.n ? above.n + 1 : above.n;
            }
        }
        st_from_above(st_panel(scr, KX, 240, KW, 288), &above);
        lv_obj_t *nb = st_card(scr, KX, 544, 248, 96, st_c->card, true);
        lv_obj_t *nc = st_stacked(nb, 20);
        st_line(nc, "North", ST_BODY, st_c->ink, 0);
        if (north.set) {
            char nw[48];
            north_words(nw, sizeof nw);
            st_line(nc, nw, ST_CAP, st_c->caption, 0);
        } else {
            st_tag(nc, "not set", ST_CAP);
        }
        st_on_tap(nb, open_north, NULL);
        char then[24];
        snprintf(then, sizeof then, "then %s", st.t[(s_t.open + 1) % st.n].t->id);
        lv_obj_t *next = st_card(scr, KX + 248 + ST_GAP, 544, KW - 248 - ST_GAP, 96, st_c->main, true);
        st_centred(next, "Next", 30, st_c->on, then, st_c->on_soft, ST_CAP);
        st_on_tap(next, next_tap, NULL);
        st_focus_add(next, true);
    }

    if (!st_platform_keyboard()) {
        lv_obj_t *warn = st_box(scr, ST_X0, ST_KEYS_Y, ST_CW, 48);
        lv_obj_align(st_tag(warn, "Keyboard not answering: the keypad is on until it answers", ST_BODY),
                     LV_ALIGN_LEFT_MID, 0, 0);
    } else {
        const char *keys[] = {"Enter", "keep it, next", "A", "aim", "\xe2\x86\x91 \xe2\x86\x93", "targets", "Esc",
                              "back", NULL};
        st_key_strip(scr, keys);
    }
}

static bool key_targets(uint32_t key, int stage) {
    if ((key >= '0' && key <= '9') || key == LV_KEY_BACKSPACE || key == LV_KEY_ENTER) {
        type_key(key);
        return true;
    }
    if (key == LV_KEY_UP || key == LV_KEY_DOWN) {
        st_stage_t st;
        st_data_stage(stage, &st);
        keep_typed();
        if (st.n > 0) {
            s_t.open = (s_t.open + (key == LV_KEY_UP ? st.n - 1 : 1)) % st.n;
        }
        s_t.direction = false;
        st_nav_refresh();
        return true;
    }
    if (key == 'a' || key == 'A') {
        open_aim((void *)(intptr_t)stage);
        return true;
    }
    if (key == LV_KEY_ESC) {
        keep_typed();
        s_t.stage = -1;                                 /* opened again, it starts at its first missing range */
        return false;
    }
    return false;
}

const st_page_t st_page_targets = {.name = "targets", .part = ST_PART_MATCH, .build = build_targets,
                                   .key = key_targets};

/* ---- aiming at a target ------------------------------------------------------------------------------------------ */

static void set_aim(void *arg) {
    int stage = (int)(intptr_t)arg;
    st_attitude_t a = st_platform_attitude();
    st_north_t n = st_platform_north();
    st_stage_t st;
    st_data_stage(stage, &st);
    if (!a.known || s_t.open >= st.n) {
        return;
    }
    /* the station upright, its back to the target: its yaw is the target's direction */
    st_data_set_bearing(stage, st.t[s_t.open].t->id, a.yaw_deg + (n.set ? n.offset_deg : 0), true, a.inclination_deg);
    st_nav_back();
}

static void open_aim(void *arg) {
    keep_typed();
    st_nav_go(&st_page_aim, (int)(intptr_t)arg);
}

static void build_aim(lv_obj_t *scr, int stage) {
    st_rail(scr, ST_PART_MATCH);
    st_stage_t st;
    st_data_stage(stage, &st);
    if (st.n == 0) {
        return;
    }
    const st_target_t *t = &st.t[s_t.open < st.n ? s_t.open : 0];
    st_attitude_t a = st_platform_attitude();
    st_north_t n = st_platform_north();
    double ref = 0;
    bool has_ref = reference(&st, &ref);
    double bearing = a.yaw_deg + (n.set ? n.offset_deg : 0);
    char title[40], sub[24] = "", big[40] = "\xe2\x80\x93", incl[24] = "\xe2\x80\x93";
    snprintf(title, sizeof title, "Aim at %s", t->t->id);
    if (t->range.set) {
        target_words(t, sub, sizeof sub);
    }
    st_on_tap(st_back(scr, ST_X0, ST_EDGE), back_tap, NULL);
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, ST_CW - 96 - 300 - 2 * ST_GAP, title, sub, 32);
    lv_obj_t *set = st_card(scr, ST_X0 + ST_CW - 300, ST_EDGE, 300, 96, st_c->main, true);
    st_centred(set, "Set", 30, st_c->on, NULL, st_c->on, ST_CAP);
    st_on_tap(set, set_aim, (void *)(intptr_t)stage);
    st_focus_add(set, true);
    if (a.known) {
        if (n.set) {
            snprintf(big, sizeof big, "%.0f\xc2\xb0", wrap360(bearing));
        } else if (has_ref) {
            double d = wrap360(bearing - ref + 180) - 180;
            snprintf(big, sizeof big, "%.0f\xc2\xb0 %s of T1", fabs(d), d >= 0 ? "right" : "left");
        } else {
            snprintf(big, sizeof big, "T1's line");
        }
        snprintf(incl, sizeof incl, "%.0f\xc2\xb0 %s", fabs(a.inclination_deg), a.inclination_deg >= 0 ? "up" : "down");
    }
    lv_obj_t *d = st_stacked(st_box(scr, ST_X0, 128, 440, 160), 20);
    st_line(d, "Direction", ST_CAP, st_c->caption, 0);
    st_line(d, big, n.set ? ST_HOLD : ST_VALUE, st_c->ink, 0);
    lv_obj_t *i = st_stacked(st_box(scr, ST_X0, 304, 440, 160), 20);
    st_line(i, "Inclination", ST_CAP, st_c->caption, 0);
    st_line(i, incl, ST_VALUE, st_c->ink, 0);
    st_above_t above;
    above_from(&st, &above, !n.set);                    /* a typed bearing needs north to be placed */
    if (!has_ref) {
        above.ref_deg = bearing;
    }
    if (a.known) {
        above.needle = true;
        snprintf(above.aim.id, sizeof above.aim.id, "%s", t->t->id);
        above.aim.range_m = t->range.set ? match_range_m(t->range) : 100;
        above.aim.bearing_deg = bearing;
    }
    st_from_above(st_panel(scr, ST_X0 + 440 + ST_GAP, 128, ST_CW - 440 - ST_GAP, 512), &above);
    const char *keys[] = {"Enter", "set", "Esc", "cancel", NULL};
    st_key_strip(scr, keys);
}

const st_page_t st_page_aim = {.name = "aim", .part = ST_PART_MATCH, .build = build_aim};

/* ---- the wind -------------------------------------------------------------------------------------------------- */

static struct {
    int field;                  /* 0 the wind, 1 the gust, 2 where it is from */
    char typed[8];
    double speed, gust, from;
    bool started;
} s_w;

static void wind_keep(void) {
    if (s_w.typed[0]) {
        double v = atof(s_w.typed);
        if (s_w.field == 0) {
            s_w.speed = v;
        } else if (s_w.field == 1) {
            s_w.gust = v;
        } else {
            s_w.from = wrap360(v);
        }
        s_w.typed[0] = 0;
    }
    st_platform_set_wind(s_w.speed, s_w.gust, s_w.from);
}

static void wind_field_tap(void *arg) {
    wind_keep();
    s_w.field = (int)(intptr_t)arg;
    st_nav_refresh();
}

static int s_wind_stage;

static void wind_picked(double clock_deg) {
    st_stage_t st;
    st_data_stage(s_wind_stage, &st);
    double ref = 0;
    reference(&st, &ref);
    s_w.typed[0] = 0;
    s_w.from = wrap360(ref + clock_deg);
    s_w.field = 2;
    wind_keep();
    st_nav_refresh();
}

static void open_wind(void *arg) {
    keep_typed();
    s_w.started = false;
    st_nav_go(&st_page_wind, (int)(intptr_t)arg);
}

static void build_wind(lv_obj_t *scr, int stage) {
    st_rail(scr, ST_PART_MATCH);
    s_wind_stage = stage;
    st_wind_t w = st_platform_wind();
    if (!s_w.started) {
        s_w.started = true;
        s_w.field = 2;
        s_w.typed[0] = 0;
        s_w.speed = w.known ? w.speed_ms : 0;
        s_w.gust = w.known ? w.gust_ms : 0;
        s_w.from = w.known ? w.from_deg : 0;
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    double ref = 0;
    reference(&st, &ref);
    char title[64];
    title_words(stage, "Wind", title, sizeof title);
    st_on_tap(st_back(scr, ST_X0, ST_EDGE), back_tap, NULL);
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, LW - 96 - ST_GAP, title, NULL, 32);
    char v[3][16];
    double vals[3] = {s_w.speed, s_w.gust, s_w.from};
    static const char *const CAPS[3] = {"Wind", "Gust", "From"};
    for (int i = 0; i < 3; i++) {
        bool typing = i == s_w.field;
        const char *unit = i < 2 ? " m/s" : "\xc2\xb0";
        if (typing && s_w.typed[0]) {
            snprintf(v[i], sizeof v[i], "%s%s", s_w.typed, unit);
        } else {
            snprintf(v[i], sizeof v[i], i < 2 ? "%.1f%s" : "%.0f%s", vals[i], unit);
        }
        lv_obj_t *r = st_field_row(scr, ST_X0, ROW_TOP + i * ROW_STEP, LW, ROW_H, CAPS[i], v[i], NULL, typing,
                                   typing && i == 2);
        st_on_tap(r, wind_field_tap, (void *)(intptr_t)i);
    }
    st_button(scr, ST_X0, ROW_TOP + 3 * ROW_STEP, LW, ROW_H, "Aim into the wind", NULL);
    st_button(scr, ST_X0, ROW_TOP + 4 * ROW_STEP, LW, ROW_H, "Read the Kestrel", NULL);
    char clock[8], from[24];
    st_clock_words(s_w.from - ref, clock, sizeof clock);
    snprintf(from, sizeof from, "from %s", clock);
    lv_obj_t *at = st_stacked(st_box(scr, KX, ST_EDGE, KW, 96), 20);
    st_line(at, "at T1", ST_CAP, st_c->caption, 0);
    st_line(at, from, ST_VALUE, st_c->ink, 0);
    st_wind_ring(st_panel(scr, KX, 128, KW, 512), wrap360(s_w.from - ref), wind_picked);
    const char *keys[] = {"0 \xe2\x80\xa6 9", "a bearing", "\xe2\x86\x90 \xe2\x86\x92", "0:30 round the clock", "Enter",
                          "keep it", "Esc", "back", NULL};
    st_key_strip(scr, keys);
}

static bool key_wind(uint32_t key, int stage) {
    (void)stage;
    if (key >= '0' && key <= '9') {
        size_t n = strlen(s_w.typed);
        if (n + 1 < sizeof s_w.typed) {
            s_w.typed[n] = (char)key;
            s_w.typed[n + 1] = 0;
        }
    } else if (key == '.' && s_w.field < 2 && !strchr(s_w.typed, '.')) {
        strcat(s_w.typed, ".");
    } else if (key == LV_KEY_BACKSPACE) {
        size_t n = strlen(s_w.typed);
        if (n > 0) {
            s_w.typed[n - 1] = 0;
        }
    } else if (key == LV_KEY_LEFT || key == LV_KEY_RIGHT) {
        s_w.typed[0] = 0;
        s_w.from = wrap360(s_w.from + (key == LV_KEY_RIGHT ? 15 : -15));
        s_w.field = 2;
        wind_keep();
    } else if (key == LV_KEY_UP || key == LV_KEY_DOWN) {
        wind_keep();
        s_w.field = (s_w.field + (key == LV_KEY_UP ? 2 : 1)) % 3;
    } else if (key == LV_KEY_ENTER) {
        wind_keep();
        st_nav_back();
        return true;
    } else {
        return false;
    }
    st_nav_refresh();
    return true;
}

const st_page_t st_page_wind = {.name = "wind", .part = ST_PART_MATCH, .build = build_wind, .key = key_wind};

/* ---- north ----------------------------------------------------------------------------------------------------- */

static struct {
    char typed[8];              /* This way is: a bearing for the way the station points */
} s_n;

/* Set: the bearing typed for the way the station points; with none typed, north stays as it was */
static void north_set(void *arg) {
    (void)arg;
    st_attitude_t a = st_platform_attitude();
    if (s_n.typed[0] && a.known) {
        st_platform_set_north(wrap360(atof(s_n.typed) - a.yaw_deg), "typed");
    }
    st_nav_back();
}

/* Line up with the rifle: the station beside it, pointing the same way, takes the unit's heading. The heading comes
 * with the rifle's link (step 5); until then the row is there and takes nothing. */
static void north_line_up(void *arg) {
    (void)arg;
}

static void open_north(void *arg) {
    (void)arg;
    keep_typed();
    s_n.typed[0] = 0;
    st_nav_go(&st_page_north, s_t.stage);
}

static void build_north(lv_obj_t *scr, int stage) {
    st_rail(scr, ST_PART_MATCH);
    st_north_t n = st_platform_north();
    char sub[48] = "not set";
    if (n.set) {
        north_words(sub, sizeof sub);
    }
    st_on_tap(st_back(scr, ST_X0, ST_EDGE), back_tap, NULL);
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, LW - 96 - ST_GAP, "North", sub, 32);
    lv_obj_t *set = st_card(scr, ST_X0 + ST_CW - 300, ST_EDGE, 300, 96, st_c->main, true);
    st_centred(set, "Set", 30, st_c->on, NULL, st_c->on, ST_CAP);
    st_on_tap(set, north_set, NULL);
    st_focus_add(set, true);
    lv_obj_t *line_up = st_card(scr, ST_X0, ROW_TOP, LW, ROW_H, st_c->card, true);
    lv_obj_align(st_line(line_up, "Line up with the rifle", ST_BODY, st_c->ink, 0), LV_ALIGN_LEFT_MID, 20, 0);
    if (n.set && strcmp(n.how, "rifle") == 0) {
        lv_obj_align(st_icon(line_up, &st_icon_check, st_c->ink), LV_ALIGN_RIGHT_MID, -20, 0);
    }
    st_on_tap(line_up, north_line_up, NULL);
    char v[16];
    snprintf(v, sizeof v, "%s\xc2\xb0", s_n.typed[0] ? s_n.typed : "0");
    st_field_row(scr, ST_X0, ROW_TOP + ROW_STEP, LW, ROW_H, "This way is", v, NULL, true, true);
    st_stage_t st;
    st_data_stage(stage, &st);
    st_above_t above;
    above_from(&st, &above, false);
    st_from_above(st_panel(scr, KX, 128, KW, 512), &above);
    const char *keys[] = {"0 \xe2\x80\xa6 9", "a bearing", "Enter", "set", "Esc", "back", NULL};
    st_key_strip(scr, keys);
}

static bool key_north(uint32_t key, int stage) {
    (void)stage;
    if (key >= '0' && key <= '9') {
        size_t n = strlen(s_n.typed);
        if (n + 1 < 4) {
            s_n.typed[n] = (char)key;
            s_n.typed[n + 1] = 0;
        }
    } else if (key == LV_KEY_BACKSPACE) {
        size_t n = strlen(s_n.typed);
        if (n > 0) {
            s_n.typed[n - 1] = 0;
        }
    } else if (key == LV_KEY_ENTER) {
        north_set(NULL);
        return true;
    } else {
        return false;
    }
    st_nav_refresh();
    return true;
}

const st_page_t st_page_north = {.name = "north", .part = ST_PART_MATCH, .build = build_north, .key = key_north};
