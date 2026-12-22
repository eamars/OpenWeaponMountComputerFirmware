/*
 * 35.10 How to shoot, in 35.18's frame: the dope says where each target is for this rifle in this weather; how to
 * shoot it is the shooter's call. The three ways a list with what each costs, what to dial before the start under
 * them; beside it each shot, its row on the rifle, its dial or its hold, each switched by a tap. Done keeps it.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_holds.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_views.h"

#define WAY_STEP 112                            /* a way's row and the gap under it */
#define STEP 92                                 /* a shot's row of 80 and the gap under it: five above Done */
#define SHOT_H 80
#define FIT ((ST_BODY_ACT_H + STEP - SHOT_H) / STEP)    /* the shots shown before they scroll */

/* The plan being made: kept until Done */
static struct {
    int stage;
    st_way_t way;
    bool dial[ST_SHOTS_MAX];
} s_p = {.stage = -1};

/* A way sets each shot to dial or hold */
static void apply_way(st_way_t way) {
    for (int i = 0; i < ST_SHOTS_MAX; i++) {
        s_p.dial[i] = way == ST_WAY_EACH || (way == ST_WAY_ONCE && i == 0);
    }
}

/* What a way costs: the turret's moves and the largest hold */
static void sums(const st_step_t *steps, int n, const bool *dial, int *moves, double *most) {
    *moves = 0;
    *most = 0;
    for (int i = 0; i < n; i++) {
        *moves += dial[i];
        *most = fmax(*most, fabs(steps[i].hold));
    }
}

static void way_facts(int stage, st_way_t way, char *out, int len) {
    static ST_LARGE st_step_t steps[ST_SHOTS_MAX];
    bool dial[ST_SHOTS_MAX];
    double most;
    int moves;
    for (int i = 0; i < ST_SHOTS_MAX; i++) {
        dial[i] = way == ST_WAY_EACH || (way == ST_WAY_ONCE && i == 0);
    }
    const int n = st_data_steps(stage, dial, steps, ST_SHOTS_MAX, NULL);
    sums(steps, n, dial, &moves, &most);
    char m[16];
    snprintf(m, sizeof m, moves == 0 ? "no moves" : moves == 1 ? "1 move" : "%d moves", moves);
    if (most > 0) {
        snprintf(out, len, "%s \xe2\x80\xa2 holds to %.1f", m, most);
    } else {
        snprintf(out, len, "%s \xe2\x80\xa2 no holds", m);
    }
}

static void done_tap(void *arg) {
    (void)arg;
    st_shot_t shots[ST_SHOTS_MAX];
    if (s_p.way != ST_WAY_NONE) {
        st_data_set_plan(s_p.stage, s_p.way, s_p.dial, st_data_shots(s_p.stage, shots, ST_SHOTS_MAX));
    }
    s_p.stage = -1;
    st_nav_back();
}

static void way_tap(void *arg) {
    s_p.way = (st_way_t)(intptr_t)arg;
    apply_way(s_p.way);
    st_nav_refresh();
}

static void shot_tap(void *arg) {
    int i = (int)(intptr_t)arg;
    s_p.dial[i] = !s_p.dial[i];             /* a way only sets each shot; any one can be switched */
    st_nav_refresh();
}

static void build(lv_obj_t *scr, int stage) {
    if (!st_data_has_stage(stage)) {
        st_frame(scr, "", ST_FRAME_BACK);
        return;
    }
    if (s_p.stage != stage) {
        s_p.stage = stage;
        s_p.way = st_data_plan(stage, s_p.dial, ST_SHOTS_MAX);
        if (s_p.way == ST_WAY_NONE) {
            s_p.way = ST_WAY_ONCE;          /* shown, not kept until Done */
            apply_way(s_p.way);
        }
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    char title[48];
    snprintf(title, sizeof title, "How to shoot stage %s", st.s->id);
    st_frame(scr, title, ST_FRAME_BACK);
    st_on_tap(st_action(scr, 0, 1, "Done", NULL, true), done_tap, NULL);

    /* the three ways, each with what it costs; the one picked ticked and open */
    lv_obj_t *ways = st_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_ROW_W, ST_WAYS * WAY_STEP - ST_GAP);
    for (int i = 0; i < ST_WAYS; i++) {
        char facts[48];
        way_facts(stage, (st_way_t)i, facts, sizeof facts);
        lv_obj_t *c = st_list_row(ways, i, st_way_names[i], facts, (int)s_p.way == i, (int)s_p.way == i);
        st_on_tap(c, way_tap, (void *)(intptr_t)i);
        st_focus_add(c, false);
    }
    static ST_LARGE st_step_t steps[ST_SHOTS_MAX];
    const int n = st_data_steps(stage, s_p.dial, steps, ST_SHOTS_MAX, NULL);
    int first = -1;
    for (int i = 0; i < n && first < 0; i++) {
        first = s_p.dial[i] ? i : -1;
    }
    char b[24];
    if (first >= 0 && steps[first].known) {
        snprintf(b, sizeof b, "Dial %.1f", steps[first].turret);
    } else {
        snprintf(b, sizeof b, "Turret at zero");
    }
    lv_obj_t *before = st_stacked(st_box(scr, ST_CONTENT_X, ST_BODY_Y + ST_WAYS * WAY_STEP, ST_LIST_ROW_W, 96), 20);
    lv_obj_set_style_pad_row(before, 2, 0);
    st_line(before, "Before the start", ST_CAP, st_c->caption, 0);
    st_line(before, b, ST_VALUE, st_c->ink, 0);

    /* each shot: its row on the rifle (equal holds share one), the turret, the hold; a tap switches dial and hold */
    int rw = n > FIT ? ST_DETAIL_W - ST_GAP - ST_SCROLL_W : ST_DETAIL_W;
    const int cols[4] = {64, 208, 120, rw - 392};
    const int xs[4] = {0, cols[0], cols[0] + cols[1], cols[0] + cols[1] + cols[2]};
    lv_obj_t *list = st_scroller(scr, ST_DETAIL_X, ST_BODY_Y, rw, ST_BODY_ACT_H, ST_CONTENT_X + ST_CONTENT_W - ST_SCROLL_W);
    for (int i = 0; i < n; i++) {
        const st_step_t *r = &steps[i];
        lv_obj_t *row = st_card(list, 0, i * STEP, rw, SHOT_H, st_c->card, true);
        st_on_tap(row, shot_tap, (void *)(intptr_t)i);
        st_focus_add(row, false);
        lv_obj_t *cells[4];
        for (int k = 0; k < 4; k++) {
            cells[k] = st_box(row, xs[k], 0, cols[k], SHOT_H);
            lv_obj_set_event_bubble(cells[k], true);
        }
        char wind[16] = "", dope[40], what[40], letter[4] = "\xe2\x80\x93";
        if (r->known) {
            st_data_hold_words(r->dope.right, r->dope.wind, wind, sizeof wind);
            st_data_row_name((char)('A' + r->row), letter);
        }
        st_line(st_stacked(cells[0], 16), letter, ST_VALUE, st_c->ink, 0);
        lv_obj_t *c1 = st_stacked(cells[1], 8);
        lv_obj_set_style_pad_row(c1, 0, 0);
        snprintf(what, sizeof what, "%s \xc3\x97%d \xe2\x80\xa2 %.0f m", r->shot.target, r->shot.rounds, r->range_m);
        st_line(c1, what, ST_BODY, st_c->ink, cols[1] - 16);
        if (r->known) {
            snprintf(dope, sizeof dope, "dope %.1f \xe2\x80\xa2 %s", r->dope.drop, wind);
            st_line(c1, dope, ST_CAP, st_c->caption, 0);
        }
        lv_obj_t *c2 = st_stacked(cells[2], 8);
        if (s_p.dial[i] && r->known) {
            char d[16];
            snprintf(d, sizeof d, "Dial %.1f", r->turret);
            st_line(c2, d, ST_BODY, st_c->ink, 0);
        } else {
            st_line(c2, "stays", ST_BODY, st_c->caption, 0);
        }
        if (r->known) {
            char h[32];
            if (r->hold == 0) {
                snprintf(h, sizeof h, "dialled \xe2\x80\xa2 %s", wind);
            } else {
                snprintf(h, sizeof h, "%.1f %s \xe2\x80\xa2 %s", fabs(r->hold), r->hold > 0 ? "up" : "down", wind);
            }
            st_line(st_stacked(cells[3], 8), h, ST_VALUE, r->hold == 0 ? st_c->caption : st_c->ink, cols[3] - 16);
        }
    }
    st_nav_list(list, NULL);
}

static bool key(uint32_t k, int stage) {
    (void)stage;
    if (k == LV_KEY_ESC) {
        s_p.stage = -1;
    }
    return false;
}

const st_page_t st_page_plan = {.name = "plan", .build = build, .key = key};
