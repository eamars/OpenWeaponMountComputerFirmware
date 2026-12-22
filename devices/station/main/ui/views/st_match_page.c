/*
 * 35.1 The match, in 35.18's frame: a card a stage, each saying how far its targets are and where it stands with the
 * rifle; under them Load a match, then the next stage to shoot, where the keys start. Two rows of five in view; more
 * rows scroll.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_own.h"
#include "st_run.h"
#include "st_squad.h"
#include "st_views.h"

#define GRID_W (ST_CONTENT_W - ST_GAP - ST_SCROLL_W)
#define CARD_W ((GRID_W - 4 * ST_GAP) / 5)
#define CARD_H ((ST_BODY_ACT_H - ST_GAP) / 2)    /* two rows above the actions */
#define STRIP_H 52

/* The range line's end: the match's farthest target, rounded up to a tick */
static void scale_end(double farthest, int *far, int *step) {
    *step = farthest <= 500 ? 100 : farthest <= 1500 ? 250 : 500;
    int end = (int)ceil(farthest / *step) * *step;
    *far = end > 2 * *step ? end : 2 * *step;
}

typedef struct {
    int n;
    double m[ST_TARGETS_MAX];
    int far, step;
} strip_t;

static void strip_draw(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target_obj(e);
    const strip_t *s = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    int w = lv_area_get_width(&a);
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    lv_opa_t opa = lv_obj_get_style_opa_recursive(obj, LV_PART_MAIN);   /* a sent stage's card is drawn quieter */
    line.color = st_c->line;
    line.opa = opa;
    line.width = 2;
    line.p1.x = a.x1 + 4;
    line.p2.x = a.x1 + w - 4;
    line.p1.y = line.p2.y = a.y1 + 14;
    lv_draw_line(layer, &line);
    double px = (w - 8.0) / s->far;
    int every = (int)ceil(64 / (px * s->step));     /* a label needs about 64 px */
    every = every < 1 ? 1 : every;
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.font = st_font(ST_CAP);
    label.color = st_c->caption;
    label.align = LV_TEXT_ALIGN_CENTER;
    label.opa = opa;
    for (int k = 0, m = 0; m <= s->far; k++, m += s->step) {
        float x = a.x1 + 4 + (float)(px * m);
        line.p1.x = line.p2.x = x;
        line.p1.y = a.y1 + 7;
        line.p2.y = a.y1 + 21;
        lv_draw_line(layer, &line);
        if (m > 0 && m < s->far && k % every == 0) {
            char t[16];
            snprintf(t, sizeof t, "%d", m);
            label.text = t;
            label.text_local = 1;
            lv_area_t ta = {(int32_t)x - 40, a.y1 + 48 - 24, (int32_t)x + 40, a.y1 + 48 + 6};
            lv_draw_label(layer, &label, &ta);
        }
    }
    for (int i = 0; i < s->n; i++) {
        lv_draw_arc_dsc_t dot;
        lv_draw_arc_dsc_init(&dot);
        dot.color = st_c->ink;
        dot.opa = opa;
        dot.center.x = a.x1 + 4 + (int32_t)lround(px * s->m[i]);
        dot.center.y = a.y1 + 14;
        dot.radius = 8;
        dot.width = 8;
        dot.start_angle = 0;
        dot.end_angle = 360;
        lv_draw_arc(layer, &dot);
    }
}

static void strip_free(lv_event_t *e) {
    lv_free(lv_event_get_user_data(e));
}

/* A stage's targets on the match's own scale, its ticks labelled: how far, and how spread, at a glance */
static void range_strip(lv_obj_t *parent, int w, const st_stage_t *st, int far, int step) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, STRIP_H);
    lv_obj_set_event_bubble(o, true);
    lv_obj_set_clickable(o, false);
    strip_t *s = lv_malloc(sizeof *s);
    s->n = 0;
    s->far = far;
    s->step = step;
    for (int i = 0; i < st->n; i++) {
        if (st->t[i].range.set && !st->t[i].bad_range) {
            s->m[s->n++] = match_range_m(st->t[i].range);
        }
    }
    lv_obj_add_event_cb(o, strip_draw, LV_EVENT_DRAW_MAIN, s);
    lv_obj_add_event_cb(o, strip_free, LV_EVENT_DELETE, s);
}

/* The next stage to shoot: not yet sent; one shot on the move, never sent, not yet timed */
static int next_stage(void) {
    static ST_LARGE int order[256];
    const int n = st_data_order(order, 256);
    int next = st_data_next();
    if (next < 0 || !st_run_stage(next)) {
        return next;
    }
    for (int k = 0; k < n; k++) {
        if (st_run_stage(order[k]) && st_squad_my_time(order[k]) <= 0) {
            return order[k];
        }
    }
    return -1;
}

/* Where a stage stands, the strongest words on its card after its name; a question it waits on comes before the rest */
static void state_words(lv_obj_t *parent, const st_stage_t *st, int stage) {
    char t[24];
    const bool to_decide = st_data_to_decide(stage);
    if (!to_decide && st_run_stage(stage)) {                /* shot on the move: its plan, never a range */
        static ST_LARGE st_run_t runs[ST_RUNS_MAX];                  /* the LVGL task's */
        int used;
        const double mine = st_squad_my_time(stage);
        if (mine > 0) {
            snprintf(t, sizeof t, "Shot, %.2f s", mine);
            st_line(parent, t, ST_CAP, st_c->caption, 0);
            return;
        }
        if (st_run_list(stage, runs, ST_RUNS_MAX, &used) == 0) {
            st_tag_tight(parent, "Plan?", ST_BODY);
            return;
        }
        if (runs[used].from == ST_RUN_AGENT) {
            snprintf(t, sizeof t, "Plan %c", runs[used].title[0]);
        } else {
            snprintf(t, sizeof t, "%s", runs[used].from == ST_RUN_OWN ? "My plan" : "Ready");
        }
        st_line(parent, t, ST_BODY, st_c->ink, 0);
        return;
    }
    if (to_decide && st->state != ST_STATE_SENT) {
        if (st->state == ST_STATE_ON || st->state == ST_STATE_AGAIN) {
            st_line(parent, "On the rifle", ST_BODY, st_c->ink, 0);
        }
        st_tag_tight(parent, "Keep change?", ST_BODY);
        return;
    }
    switch (st->state) {
    case ST_STATE_ON:
        st_line(parent, "On the rifle", ST_BODY, st_c->ink, 0);
        break;
    case ST_STATE_AGAIN:
        st_line(parent, "On the rifle", ST_BODY, st_c->ink, 0);
        st_tag_tight(parent, "Send again", ST_CAP);
        break;
    case ST_STATE_SENT:
        snprintf(t, sizeof t, "Sent%s%s", st->sent_at[0] ? " " : "", st->sent_at);    /* no time: clock not set */
        st_line(parent, t, ST_CAP, st_c->caption, 0);
        break;
    case ST_STATE_FIND:
        st_tag_tight(parent, "Ranges?", ST_BODY);
        break;
    case ST_STATE_TARGETS:
        st_tag_tight(parent, "Targets?", ST_BODY);
        break;
    case ST_STATE_DROPS:
        st_line(parent, "Drops ready", ST_BODY, st_c->ink, 0);
        break;
    case ST_STATE_READY:
        st_line(parent, "Ready", ST_BODY, st_c->ink, 0);
        break;
    case ST_STATE_CANT:
        st_tag_tight(parent, "Can't plan", ST_BODY);
        break;
    case ST_STATE_CHECK:
        st_tag_tight(parent, "Check range", ST_BODY);
        break;
    case ST_STATE_BEYOND:
        st_line(parent, "Beyond reach", ST_CAP, st_c->caption, 0);   /* the header says it once, by the rifle */
        break;
    default:
        break;
    }
}

static void open_load(void *arg) {
    (void)arg;
    st_nav_go(&st_page_load, 0);
}

/* The squad, on the stage the rifle holds, else the next to shoot */
static void open_squad(void *arg) {
    st_nav_go(&st_page_squad, (int)(intptr_t)arg);
}

static void open_stage(void *arg) {
    st_nav_go(&st_page_stage, (int)(intptr_t)arg);
}

static lv_obj_t *stage_card(lv_obj_t *grid, int x, int y, int i, const st_stage_t *st, int far, int step) {
    lv_obj_t *c = st_card(grid, x, y, CARD_W, CARD_H, st_c->card, true);
    lv_obj_set_overflow_visible(c, true);      /* "Drops ready" may touch its edge */
    lv_obj_t *col = lv_obj_create(c);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, LV_PCT(100), LV_PCT(100));
    lv_obj_set_clickable(col, false);
    /* 10 above and below: a name of two lines (68), the range line (52) and where it stands (84) in a card 224 high */
    lv_obj_set_style_pad_top(col, 10, 0);
    lv_obj_set_style_pad_bottom(col, 10, 0);
    lv_obj_set_style_pad_left(col, 18, 0);
    lv_obj_set_style_pad_right(col, 14, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_overflow_visible(col, true);    /* its words may run into the padding */
    if (st->state == ST_STATE_SENT) {
        lv_obj_set_style_opa(col, (lv_opa_t)(0.62 * 255), 0);      /* shot and done: drawn quieter */
    }
    /* its number and name, two lines of 34 px at most */
    lv_obj_t *name = st_spans(col, CARD_W - 32, ST_BODY, 2);
    lv_obj_set_style_text_line_space(name, 34 - lv_font_get_line_height(st_font(ST_BODY)), 0);
    lv_obj_set_style_min_height(name, 68, 0);              /* two lines' place, one line or two */
    st_span(name, st->s->no_id ? "\xe2\x80\x93" : st->s->id, st_c->caption, ST_BODY);     /* no number: a dash */
    char t[96];
    snprintf(t, sizeof t, "\xc2\xa0 %s", st->s->name ? st->s->name : "");
    st_span(name, t, st_c->ink, ST_BODY);
    lv_obj_t *mid = lv_obj_create(col);
    lv_obj_remove_style_all(mid);
    lv_obj_set_width(mid, LV_PCT(100));
    lv_obj_set_flex_grow(mid, 1);
    lv_obj_set_clickable(mid, false);
    lv_obj_set_flex_flow(mid, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(mid, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (far > 0) {
        range_strip(mid, CARD_W - 32, st, far, step);
    }
    /* where it stands, at the card's foot */
    lv_obj_t *bottom = lv_obj_create(col);
    lv_obj_remove_style_all(bottom);
    lv_obj_set_size(bottom, CARD_W - 18, 84);              /* to the card's edge: the words may use its padding */
    lv_obj_set_clickable(bottom, false);
    lv_obj_set_flex_flow(bottom, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(bottom, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_overflow_visible(bottom, true);
    lv_obj_set_style_pad_bottom(bottom, 6, 0);              /* the board's line of 40 around words of 34 */
    state_words(bottom, st, i);
    st_on_tap(c, open_stage, (void *)(intptr_t)i);
    st_focus_add(c, false);
    return c;
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_own_leave();                             /* from Practice or the dope card: the match again */
    const match_t *m = st_data_match();
    if (!m) {                                   /* no match: the first page says so, with Load a match */
        st_nav_place(&st_page_home);
        return;
    }
    st_frame(scr, m->name, ST_FRAME_BACK);
    static ST_LARGE st_summary_t checks;
    st_data_checks(&checks);
    int next = next_stage(), at = next;
    st_stage_t st;
    char sub[24] = "";
    if (checks.n_checks > 0) {
        snprintf(sub, sizeof sub, "%d to check", checks.n_checks);
    }
    for (int i = 0; i < m->n_stages; i++) {     /* the stage being shot: the one the rifle holds, else the next */
        st_data_stage(i, &st);
        at = st.state == ST_STATE_ON || st.state == ST_STATE_AGAIN ? i : at;
    }
    at = at < 0 && m->n_stages > 0 ? 0 : at;
    /* Load a match, the squad on the stage being shot, then the next stage to shoot: the page's next step */
    const int n_acts = 1 + (at >= 0) + (next >= 0);
    st_on_tap(st_action(scr, 0, n_acts, "Load a match", sub, false), open_load, NULL);
    if (at >= 0) {
        char on[32];
        snprintf(on, sizeof on, "%s %.12s", "stage", m->stages[at].id);
        st_on_tap(st_action(scr, 1, n_acts, "Squad", on, false), open_squad, (void *)(intptr_t)at);
    }
    if (next >= 0) {
        char words[40];
        snprintf(words, sizeof words, "Next: %s %s", "stage", m->stages[next].id);
        st_data_stage(next, &st);
        lv_obj_t *b = st_action(scr, n_acts - 1, n_acts, words, st.s->name, true);
        st_on_tap(b, open_stage, (void *)(intptr_t)next);
    }
    double farthest = 0;
    for (int i = 0; i < m->n_stages; i++) {
        st_data_stage(i, &st);
        for (int k = 0; k < st.n; k++) {
            if (st.t[k].range.set && !st.t[k].bad_range) {
                farthest = fmax(farthest, match_range_m(st.t[k].range));
            }
        }
    }
    int far = 0, step = 0;
    if (farthest > 0) {
        scale_end(farthest, &far, &step);
    }
    lv_obj_t *grid = st_scroller(scr, ST_CONTENT_X, ST_BODY_Y, GRID_W, ST_BODY_ACT_H,
                                 ST_CONTENT_X + ST_CONTENT_W - ST_SCROLL_W);
    static ST_LARGE int order[256];
    int n = st_data_order(order, 256);
    int next_row = 0;
    for (int k = 0; k < n; k++) {
        st_data_stage(order[k], &st);
        stage_card(grid, (k % 5) * (CARD_W + ST_GAP), (k / 5) * (CARD_H + ST_GAP), order[k], &st, far, step);
        next_row = order[k] == next ? k / 5 : next_row;
    }
    lv_obj_update_layout(grid);                 /* opened anew: the next stage's row at the top */
    lv_obj_scroll_to_y(grid, next_row * (CARD_H + ST_GAP), LV_ANIM_OFF);
    st_nav_list(grid, NULL);
}

const st_page_t st_page_match = {.name = "match", .build = build};
