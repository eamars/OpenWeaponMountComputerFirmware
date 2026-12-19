/*
 * 35.1 The match: the whole match from its matchbook, a card a stage, each saying how far its targets are and where
 * it stands with the rifle. Above, the match's name and what its stages are worked out with.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_data.h"
#include "st_holds.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_views.h"

#define HEAD_W (ST_CW - 220 - ST_GAP)
#define CARD_W ((ST_CW - 4 * ST_GAP) / 5)
#define GRID_Y 128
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
        if (st->t[i].range.set) {
            s->m[s->n++] = match_range_m(st->t[i].range);
        }
    }
    lv_obj_add_event_cb(o, strip_draw, LV_EVENT_DRAW_MAIN, s);
    lv_obj_add_event_cb(o, strip_free, LV_EVENT_DELETE, s);
}

/* Where a stage stands, the strongest words on its card after its name */
static void state_words(lv_obj_t *parent, const st_stage_t *st) {
    char t[24];
    switch (st->state) {
    case ST_STATE_ON:
        st_line(parent, "On the rifle", ST_BODY, st_c->ink, 0);
        break;
    case ST_STATE_AGAIN:
        st_line(parent, "On the rifle", ST_BODY, st_c->ink, 0);
        st_tag(parent, "Send again", ST_CAP);
        break;
    case ST_STATE_SENT:
        snprintf(t, sizeof t, "Sent %s", st->sent_at);
        st_line(parent, t, ST_CAP, st_c->caption, 0);
        break;
    case ST_STATE_FIND:
        st_tag(parent, "Ranges?", ST_BODY);
        break;
    case ST_STATE_TARGETS:
        st_tag(parent, "Targets?", ST_BODY);
        break;
    case ST_STATE_DROPS:
        st_line(parent, "Drops ready", ST_BODY, st_c->ink, 0);
        break;
    case ST_STATE_READY:
        st_line(parent, "Ready", ST_BODY, st_c->ink, 0);
        break;
    default:
        break;
    }
}

static void open_load(void *arg) {
    (void)arg;
    st_nav_go(&st_page_load, 0);
}

static void open_stage(void *arg) {
    st_nav_go(&st_page_stage, (int)(intptr_t)arg);
}

static void stage_card(lv_obj_t *scr, int x, int y, int h, int i, const st_stage_t *st, int far, int step) {
    lv_obj_t *c = st_card(scr, x, y, CARD_W, h, st_c->card, true);
    lv_obj_t *col = lv_obj_create(c);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, LV_PCT(100), LV_PCT(100));
    lv_obj_set_event_bubble(col, true);
    lv_obj_set_clickable(col, false);
    lv_obj_set_style_pad_top(col, 14, 0);
    lv_obj_set_style_pad_bottom(col, 14, 0);
    lv_obj_set_style_pad_left(col, 18, 0);
    lv_obj_set_style_pad_right(col, 14, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    if (st->state == ST_STATE_SENT) {
        lv_obj_set_style_opa(col, (lv_opa_t)(0.62 * 255), 0);      /* shot and done: drawn quieter */
    }
    lv_obj_t *name = st_spans(col, CARD_W - 32, ST_BODY, 2);
    lv_obj_set_style_text_line_space(name, 34 - lv_font_get_line_height(st_font(ST_BODY)), 0);
    st_span(name, st->s->id, st_c->caption, ST_BODY);
    char t[96];
    snprintf(t, sizeof t, "\xc2\xa0 %s", st->s->name ? st->s->name : "");
    st_span(name, t, st_c->ink, ST_BODY);
    lv_obj_t *mid = lv_obj_create(col);
    lv_obj_remove_style_all(mid);
    lv_obj_set_width(mid, LV_PCT(100));
    lv_obj_set_flex_grow(mid, 1);
    lv_obj_set_event_bubble(mid, true);
    lv_obj_set_flex_flow(mid, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(mid, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (far > 0 && h >= 200) {                         /* a card too short for it says its state alone (35.9) */
        range_strip(mid, CARD_W - 32, st, far, step);
    }
    lv_obj_t *bottom = lv_obj_create(col);
    lv_obj_remove_style_all(bottom);
    lv_obj_set_size(bottom, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_event_bubble(bottom, true);
    lv_obj_set_flex_flow(bottom, LV_FLEX_FLOW_COLUMN);
    state_words(bottom, st);
    st_on_tap(c, open_stage, (void *)(intptr_t)i);
    st_focus_add(c, i == st_data_next());
}

/* The match's name whole (two lines when long), and under it its stages, the rifle and the wind in use */
static void match_head(lv_obj_t *scr, const match_t *m, int rounds) {
    lv_obj_t *b = st_box(scr, ST_X0, ST_EDGE, HEAD_W, 96);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    if (st_text_width(m->name, 32) <= HEAD_W) {
        st_line(b, m->name, 32, st_c->ink, HEAD_W);
    } else {
        lv_obj_t *l = st_text(b, 0, 0, HEAD_W, m->name, 28, st_c->ink, LV_TEXT_ALIGN_LEFT, 31);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(l, 62);
    }
    /* the stages, the rifle, the wind, the rounds: the last ones dropped while it is too wide */
    char parts[4][64];
    int n = 0;
    char rifle[40] = "", line[64];
    char word[24];
    st_copy(word, sizeof word, match_word(m));
    word[0] = (char)(word[0] | 0x20);                  /* "10 stages", "7 serials" */
    snprintf(parts[n++], 64, "%d %ss", m->n_stages, word);
    if (st_holds_rifle(rifle, sizeof rifle, line, sizeof line)) {
        st_copy(parts[n++], 64, rifle);
    }
    st_wind_t w = st_platform_wind();
    if (w.known) {
        snprintf(parts[n++], 64, "wind %.1f / %.1f m/s from %.0f\xc2\xb0", w.speed_ms, w.gust_ms, w.from_deg);
    }
    if (rounds > 0) {
        snprintf(parts[n++], 64, "%d rounds", rounds);
    }
    char sub[4 * 64 + 4 * 5];
    for (;;) {
        sub[0] = 0;
        for (int i = 0; i < n; i++) {
            if (i) {
                strcat(sub, " \xe2\x80\xa2 ");
            }
            strcat(sub, parts[i]);                      /* four parts of 64 and their dots always fit */
        }
        if (n <= 1 || st_text_width(sub, ST_CAP) <= HEAD_W) {
            break;
        }
        n--;
    }
    st_line(b, sub, ST_CAP, st_c->caption, HEAD_W);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_rail(scr, ST_PART_MATCH);
    const match_t *m = st_data_match();
    lv_obj_t *load = st_button(scr, ST_X0 + ST_CW - 220, ST_EDGE, 220, 96, "Load a match", NULL);
    st_on_tap(load, open_load, NULL);
    if (!m) {
        return;
    }
    int rounds = 0;
    double farthest = 0;
    st_stage_t st;
    for (int i = 0; i < m->n_stages; i++) {
        st_data_stage(i, &st);
        rounds += st.s->rounds > 0 ? st.s->rounds : 0;
        for (int k = 0; k < st.n; k++) {
            if (st.t[k].range.set) {
                farthest = fmax(farthest, match_range_m(st.t[k].range));
            }
        }
    }
    match_head(scr, m, rounds);
    int far = 0, step = 0;
    if (farthest > 0) {
        scale_end(farthest, &far, &step);
    }
    /* ten stages in two rows of five, fifteen in three, twenty in four; more go in pages */
    int rows = m->n_stages <= 10 ? 2 : m->n_stages <= 15 ? 3 : 4;
    int card_h = (640 - GRID_Y - (rows - 1) * ST_GAP) / rows;
    int shown = m->n_stages <= 20 ? m->n_stages : 19;
    for (int i = 0; i < shown; i++) {
        st_data_stage(i, &st);
        stage_card(scr, ST_X0 + (i % 5) * (CARD_W + ST_GAP), GRID_Y + (i / 5) * (card_h + ST_GAP), card_h, i, &st,
                   far, step);
    }
    char enter[32];
    int next = st_data_next();
    snprintf(enter, sizeof enter, "open %s %s", "stage", next >= 0 ? m->stages[next].id : "");
    const char *keys[] = {"Enter", enter, "\xe2\x86\x90 \xe2\x86\x92 \xe2\x86\x91 \xe2\x86\x93", "stages", "W R S",
                          "the other parts", NULL};
    st_key_strip(scr, keys);
}

const st_page_t st_page_match = {.name = "match", .part = ST_PART_MATCH, .build = build};
