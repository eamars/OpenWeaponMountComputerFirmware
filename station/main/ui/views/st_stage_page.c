/*
 * 35.2 A stage: the dope in the matchbook's columns, each target's row on the rifle's card, the holds biggest; the
 * course of fire as printed beside it; the step to the rifle in the corner. And the course of fire whole, a page of
 * its own.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_data.h"
#include "st_holds.h"
#include "st_icons.h"
#include "match_view.h"
#include "st_kit.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"

#define CARD_ROWS 12                /* the rifle's dope card: 10, 12 (its default) or 15 rows, named A, B, C... */
#define TABLE_Y 192
#define ROW0 224
#define ROW_STEP 80
#define ROW_H 72

enum { COL_RIFLE, COL_TARGET, COL_RANGE, COL_SIZE, COL_DROP, COL_WIND, N_COLS };
static const int COL_W_BOARD[N_COLS] = {76, 100, 128, 116, 120, 216};
static int COL_W[N_COLS];             /* this page's: Range widens to hold its Range? tag */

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
    st_wind_t w = st_platform_wind();
    st_stage_t st;
    st_data_stage(stage, &st);
    if (!w.known) {
        snprintf(out, len, "No wind yet");
        return;
    }
    bool known;
    double t1 = st_data_line(&st, 0, &known);
    if (st.n > 0 && known) {
        char clock[8];
        st_clock_words(w.from_deg - t1, clock, sizeof clock);
        snprintf(out, len, "Wind %.1f / %.1f m/s from %s at %s", w.speed_ms, w.gust_ms, clock, st.t[0].t->id);
    } else {
        snprintf(out, len, "Wind %.1f / %.1f m/s from %.0f\xc2\xb0", w.speed_ms, w.gust_ms, w.from_deg);
    }
}

/* ---- the dope ------------------------------------------------------------------------------------------------------ */

typedef struct {
    bool has;
    st_hold_t h;
    char key[24];                   /* the holds as shown: targets with the same share a row of the rifle's card */
    char letter;
} row_holds_t;

static double target_mm(const match_target_t *t) {
    if (t->w_mm > 0) {
        return t->w_mm;
    }
    double big = 0;
    for (int i = 0; i < t->n_parts; i++) {
        big = fmax(big, t->parts[i].w_mm);
    }
    return big;
}

static int work_out(const st_stage_t *st, row_holds_t *rows) {
    st_wind_t w = st_platform_wind();
    int used = 0;
    for (int i = 0; i < st->n; i++) {
        row_holds_t *r = &rows[i];
        memset(r, 0, sizeof *r);
        const st_target_t *t = &st->t[i];
        double line = st_data_line(st, i, NULL);
        if (!w.known || !t->range.set || t->pulled ||
            !st_holds_for(match_range_m(t->range), w.speed_ms, w.gust_ms, w.from_deg - line, &r->h)) {
            continue;
        }
        r->has = true;
        snprintf(r->key, sizeof r->key, "%.1f %c%.1f %.1f", r->h.drop, r->h.right ? 'R' : 'L', r->h.wind, r->h.gust);
        for (int k = 0; k < i && !r->letter; k++) {
            if (rows[k].has && strcmp(rows[k].key, r->key) == 0) {
                r->letter = rows[k].letter;
            }
        }
        if (!r->letter) {
            r->letter = (char)('A' + used++);
        }
    }
    return used;
}

static lv_obj_t *cell(lv_obj_t *row, int x, int w, int h) {
    lv_obj_t *c = st_box(row, x, 0, w, h);
    lv_obj_set_event_bubble(c, true);
    return st_stacked(c, 16);
}

/* A target pulled at the match: kept in the table, struck through, with no row on the rifle */
static void pulled_row(lv_obj_t *list, int y, int table_w, const st_target_t *t, const bool cols[N_COLS]) {
    lv_obj_t *row = st_box(list, 0, y, table_w, ROW_H);
    int cx = 0;
    for (int c = 0; c < N_COLS; c++) {
        if (!cols[c]) {
            continue;
        }
        if (c >= COL_SIZE) {                    /* the rest of the row says why */
            lv_obj_t *col = cell(row, cx, table_w - cx, ROW_H);
            st_tag(col, "Pulled at the match", ST_CAP);
            break;
        }
        lv_obj_t *col = cell(row, cx, COL_W[c], ROW_H);
        lv_obj_t *l = NULL;
        char r[24];
        if (c == COL_RIFLE) {
            l = st_line(col, "\xe2\x80\x93", ST_VALUE, st_c->caption, 0);
        } else if (c == COL_TARGET) {
            l = st_line(col, t->t->id, ST_VALUE, st_c->caption, 0);
        } else if (c == COL_RANGE && t->range.set) {
            snprintf(r, sizeof r, "%g %s", t->range.value, t->range.yards ? "yd" : "m");
            l = st_line(col, r, 32, st_c->caption, 0);
        }
        if (l && c != COL_RIFLE) {
            lv_obj_set_style_text_decor(l, LV_TEXT_DECOR_STRIKETHROUGH, 0);
        }
        cx += COL_W[c];
    }
}

static void open_targets(void *arg);

static void fade_step(void *obj, int32_t v) {
    lv_obj_set_style_bg_opa(obj, (lv_opa_t)v, 0);
}

/* A hold the wind moved, unasked: its cell lights and fades over 400 ms, so the change is seen (35.11) */
static void light(lv_obj_t *row, int x, int w) {
    lv_obj_t *l = st_box(row, x, 0, w, ROW_H);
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

static void table(lv_obj_t *scr, int stage, const st_stage_t *st, const row_holds_t *holds, bool cols[N_COLS]) {
    static const char *const HEAD[N_COLS] = {"Rifle", "Target", "Range", "Size, mil", "Drop and wind, mil", ""};
    int x = ST_X0;
    for (int c = 0; c < N_COLS; c++) {
        if (!cols[c]) {
            continue;
        }
        if (c != COL_WIND) {
            int w = c == COL_DROP ? COL_W[COL_DROP] + COL_W[COL_WIND] - 16 : COL_W[c] - 16;
            st_text(scr, x + 16, TABLE_Y, w, HEAD[c], ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 30);
        }
        x += COL_W[c];
    }
    int table_w = x - ST_X0;
    /* past what fits, the last row says how many more and leads to them (35.9) */
    lv_obj_t *list = st_box(scr, ST_X0, ROW0, table_w, 640 - ROW0);
    int room = 640 - ROW0, fit = (room + 8) / ROW_STEP;
    if (st->n > fit) {
        fit = (room + 8 - 104) / ROW_STEP;
        lv_obj_t *more = st_card(list, 0, fit * ROW_STEP, table_w, 96, st_c->card, true);
        char words[32];
        snprintf(words, sizeof words, "%d more targets", st->n - fit);
        st_line(st_stacked(more, 16), words, ST_CAP, st_c->ink, 0);
        st_on_tap(more, open_targets, (void *)(intptr_t)stage);
        st_focus_add(more, false);
    }
    /* the holds shown last time on this stage, to light the ones the wind moved since */
    static char shown[ST_TARGETS_MAX][24];
    static const match_stage_t *shown_stage;
    bool same = shown_stage == st->s;
    int hold_x = 0;
    for (int c = 0; c < COL_DROP; c++) {
        hold_x += cols[c] ? COL_W[c] : 0;
    }
    for (int i = 0; i < st->n && i < fit; i++) {
        const st_target_t *t = &st->t[i];
        if (t->pulled) {
            pulled_row(list, i * ROW_STEP, table_w, t, cols);
            continue;
        }
        lv_obj_t *row = st_card(list, 0, i * ROW_STEP, table_w, ROW_H, st_c->card, false);
        if (same && holds[i].has && shown[i][0] && strcmp(shown[i], holds[i].key) != 0) {
            light(row, hold_x, COL_W[COL_DROP] + COL_W[COL_WIND]);
        }
        int cx = 0;
        char s[32];
        for (int c = 0; c < N_COLS; c++) {
            if (!cols[c]) {
                continue;
            }
            /* a row with no range has no size or holds: its Range? takes the rest of the row */
            int cw = COL_W[c];
            lv_obj_t *col = cell(row, cx, cw, ROW_H);
            switch (c) {
            case COL_RIFLE:
                snprintf(s, sizeof s, "%c", holds[i].letter);
                if (holds[i].has) {
                    st_line(col, s, ST_VALUE, st_c->ink, 0);
                }
                break;
            case COL_TARGET:
                st_line(col, t->t->id, ST_VALUE, st_c->ink, COL_W[c] - 24);
                break;
            case COL_RANGE:
                if (t->range.set) {
                    snprintf(s, sizeof s, "%s%g %s", t->range.approx ? "\xe2\x89\x88" : "", t->range.value,
                             t->range.yards ? "yd" : "m");
                    if (t->bad_range) {
                        st_tag(col, s, ST_BODY);            /* kept as written, to be checked */
                    } else {
                        st_line(col, s, 32, st_c->ink, 0);
                    }
                } else {
                    st_tag(col, "Range?", ST_CAP);
                }
                break;
            case COL_SIZE:
                if (t->range.set && target_mm(t->t) > 0) {
                    snprintf(s, sizeof s, "%.2f", target_mm(t->t) / match_range_m(t->range));
                    st_line(col, s, ST_BODY, st_c->caption, 0);
                }
                break;
            case COL_DROP:
                if (holds[i].has) {
                    snprintf(s, sizeof s, "%.1f", holds[i].h.drop);
                    st_line(col, s, ST_HOLD, st_c->ink, 0);
                } else if (t->range.set) {
                    /* no hold it can't stand behind: the reason across both holds' columns */
                    lv_obj_set_width(lv_obj_get_parent(col), COL_W[COL_DROP] + COL_W[COL_WIND]);
                    st_hold_t h;
                    char why[56], rifle[40] = "", line[64];
                    st_holds_rifle(rifle, sizeof rifle, line, sizeof line);
                    if (t->bad_range) {
                        st_tag(col, "Range to check", ST_CAP);
                    } else if (!st_holds_for(match_range_m(t->range), 0, 0, 0, &h)) {
                        snprintf(why, sizeof why, "Beyond %s", rifle);
                        st_tag(col, why, ST_CAP);
                    } else {
                        st_line(col, "no dope yet", ST_CAP, st_c->caption, 0);
                    }
                }
                break;
            case COL_WIND:
                if (holds[i].has) {
                    lv_obj_t *g = st_spans(col, COL_W[c] - 16, ST_HOLD, 1);
                    snprintf(s, sizeof s, "%c%.1f", holds[i].h.right ? 'R' : 'L', holds[i].h.wind);
                    st_span(g, s, st_c->ink, ST_HOLD);
                    snprintf(s, sizeof s, " /%.1f", holds[i].h.gust);
                    st_span(g, s, st_c->caption, ST_BODY);
                }
                break;
            default:
                break;
            }
            cx += COL_W[c];
        }
    }
    shown_stage = st->s;
    for (int i = 0; i < st->n && i < ST_TARGETS_MAX; i++) {
        st_copy(shown[i], sizeof shown[i], holds[i].has ? holds[i].key : "");
    }
}

/* ---- the header and the step to the rifle --------------------------------------------------------------------------- */

static void open_targets(void *arg) {
    st_nav_go(&st_page_targets, (int)(intptr_t)arg);
}

static void open_plan(void *arg) {
    st_nav_go(&st_page_plan, (int)(intptr_t)arg);
}

static void open_change(void *arg) {
    st_nav_go(&st_page_change, (int)(intptr_t)arg);
}

static void open_wind(void *arg) {
    st_nav_go(&st_page_wind, (int)(intptr_t)arg);
}

/* How far the holds moved since the stage was sent, in tenths of a mil: the most any target's moved */
static int moved_tenths(const st_stage_t *st) {
    st_wind_t w = st_platform_wind();
    double most = 0;
    for (int i = 0; i < st->n && w.known; i++) {
        const st_target_t *t = &st->t[i];
        double line = st_data_line(st, i, NULL);
        st_hold_t then, now;
        if (!t->range.set ||
            !st_holds_for(match_range_m(t->range), st->sent_wind_ms, st->sent_gust_ms, st->sent_from_deg - line, &then) ||
            !st_holds_for(match_range_m(t->range), w.speed_ms, w.gust_ms, w.from_deg - line, &now)) {
            continue;
        }
        double sw = then.right ? then.wind : -then.wind, nw = now.right ? now.wind : -now.wind;
        most = fmax(most, fmax(fabs(round(sw * 10) - round(nw * 10)), fabs(round(then.drop * 10) - round(now.drop * 10))));
    }
    return (int)most;
}

static void back_tap(void *arg) {
    (void)arg;
    st_nav_back();
}

static void open_brief(void *arg) {
    st_nav_go(&st_page_brief, (int)(intptr_t)arg);
}

static void send_tap(void *arg) {
    st_data_send((int)(intptr_t)arg);           /* not reached: the button stays and says so */
    st_nav_refresh();
}

/* The step to the rifle, in each of the stage's states; none where the stage has nothing to send */
static const char *send_action(lv_obj_t *scr, int x, const st_stage_t *st, int moved_tenths, int stage) {
    lv_obj_t *b = NULL;
    const char *enter = NULL;
    char t[32];
    if (st->state == ST_STATE_PLAN || st->state == ST_STATE_SENT) {
        return NULL;
    }
    if (st->state == ST_STATE_CANT) {
        b = st_action(scr, x, ST_EDGE, 300, 96, "Change the stage", "to put it right");
        enter = "change the stage";
        st_on_tap(b, open_change, (void *)(intptr_t)stage);
    } else if (st->state == ST_STATE_BEYOND) {
        char rifle[40] = "", line[64], tag[56];
        st_holds_rifle(rifle, sizeof rifle, line, sizeof line);
        lv_obj_t *box = st_box(scr, x, ST_EDGE, 300, 96);
        lv_obj_t *col = st_stacked(box, 0);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        snprintf(tag, sizeof tag, "Beyond %s", rifle);
        st_tag(col, tag, ST_CAP);
        st_line(col, "no dope to send", ST_CAP, st_c->caption, 0);
        return NULL;
    } else if (st->state == ST_STATE_TARGETS) {
        b = st_action(scr, x, ST_EDGE, 300, 96, "Add targets", "the matchbook names none");
        enter = "add targets";
    } else if (st->state == ST_STATE_FIND || st->state == ST_STATE_CHECK) {
        b = st_action(scr, x, ST_EDGE, 300, 96, "Find ranges", "at the stage");
        enter = "find ranges";
        st_on_tap(b, open_targets, (void *)(intptr_t)stage);
    } else if (!st_platform_wind().known) {
        b = st_action(scr, x, ST_EDGE, 300, 96, "Wind", "then Send");
        enter = "the wind";
        st_on_tap(b, open_wind, (void *)(intptr_t)stage);
    } else if (st_data_waiting() == stage) {
        /* offered: the rifle reads it at its Pull. The dots run, so the wait reads as work, not as stuck */
        b = st_card(scr, x, ST_EDGE, 300, 96, st_c->card, true);
        lv_obj_t *col = st_stacked(b, 0);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *line = lv_obj_create(col);
        lv_obj_remove_style_all(line);
        lv_obj_set_size(line, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        st_line(line, "Waiting for Pull", ST_BODY, st_c->ink, 0);
        st_dots(line, ST_BODY, st_c->ink);
        st_line(col, "press Pull on the rifle", ST_CAP, st_c->caption, 0);
        return NULL;
    } else if (st_platform_link(ST_LINK_RIFLE) == ST_LINK_OFF) {
        b = st_card(scr, x, ST_EDGE, 300, 96, st_c->card, true);
        lv_obj_t *col = st_stacked(b, 0);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        st_tag(col, "Rifle not connected", ST_CAP);
        st_line(col, "Try again", ST_BODY, st_c->ink, 0);
        enter = "try again";
        st_on_tap(b, send_tap, (void *)(intptr_t)stage);
    } else if (st->state == ST_STATE_ON) {
        b = st_card(scr, x, ST_EDGE, 300, 96, st_c->card, true);
        lv_obj_t *col = st_stacked(b, 0);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *line = lv_obj_create(col);
        lv_obj_remove_style_all(line);
        lv_obj_set_size(line, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(line, 8, 0);
        lv_obj_t *tick = st_icon(line, &st_icon_check, st_c->ink);
        if (st_data_landed() == stage) {
            st_fade_in(tick, 200);                  /* Pull pressed: the tick draws in, once */
        }
        st_line(line, "On the rifle", 28, st_c->ink, 0);
        snprintf(t, sizeof t, "since %s", st->sent_at);
        st_line(col, t, ST_CAP, st_c->caption, 0);
    } else if (st->state == ST_STATE_AGAIN) {
        if (st->change_unsent) {
            snprintf(t, sizeof t, "the change, then Pull");
        } else {
            snprintf(t, sizeof t, "holds moved %.1f", moved_tenths / 10.0);
        }
        b = st_action(scr, x, ST_EDGE, 300, 96, "Send again", t);
        enter = "send again";
        st_on_tap(b, send_tap, (void *)(intptr_t)stage);
    } else {
        b = st_action(scr, x, ST_EDGE, 300, 96, "Send to the rifle", "then Pull on the rifle");
        enter = "send to the rifle";
        st_on_tap(b, send_tap, (void *)(intptr_t)stage);
    }
    if (b) {
        st_focus_add(b, true);
    }
    return enter;
}

static void build(lv_obj_t *scr, int stage) {
    const match_t *m = st_data_match();
    st_rail(scr, ST_PART_MATCH);
    if (!m || stage < 0 || stage >= m->n_stages) {
        return;
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    row_holds_t holds[ST_TARGETS_MAX];
    int used = work_out(&st, holds);

    /* the header: back, the stage, How to shoot, the step to the rifle */
    char title[96], sub[96] = "", t[48];
    st_stage_title(stage, title, sizeof title);
    if (st.s->rounds >= 0) {
        snprintf(sub, sizeof sub, "%d rounds", st.s->rounds);
    }
    if (st.s->time.has_s) {
        size_t n = strlen(sub);
        snprintf(sub + n, sizeof sub - n, "%s%g s", n ? " \xe2\x80\xa2 " : "", st.s->time.s);
    } else if (st.s->time.text) {
        size_t n = strlen(sub);
        snprintf(sub + n, sizeof sub - n, "%s%s", n ? " \xe2\x80\xa2 " : "", st.s->time.text);
    }
    lv_obj_t *back = st_back(scr, ST_X0, ST_EDGE);
    st_on_tap(back, back_tap, NULL);
    bool holds_here = st_holds_present() && st.state != ST_STATE_TARGETS;
    bool plan = holds_here && st.state != ST_STATE_CANT && st.state != ST_STATE_BEYOND &&
                st.state != ST_STATE_FIND && st.state != ST_STATE_CHECK;
    int tw = ST_CW - 96 - (plan ? 220 + ST_GAP : 0) - 300 - 2 * ST_GAP;
    /* a name too long for the title is cut with ... and given whole at the top of the brief (35.9) */
    int size = st_text_width(title, 32) <= tw ? 32 : 28;
    char whole_name[96] = "";
    if (size == 28 && st_text_width(title, 28) > tw) {
        st_copy(whole_name, sizeof whole_name, title);
        size_t n = strlen(title);
        while (n > 0 && st_text_width(title, 28) > tw - st_text_width("\xe2\x80\xa6", 28)) {
            while (n > 0 && title[n - 1] != ' ') {
                n--;
            }
            while (n > 0 && title[n - 1] == ' ') {
                n--;
            }
            title[n] = 0;
        }
        strcat(title, "\xe2\x80\xa6");          /* cut at a word: at most 96 bytes, three spare */
    }
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, tw, title, sub, size);
    if (plan) {
        lv_obj_t *how = st_card(scr, ST_X0 + ST_CW - 300 - ST_GAP - 220, ST_EDGE, 220, 96, st_c->card, true);
        static const char *const WAY_WORDS[ST_WAYS] = {"dial each", "dial once, then hold", "hold everything"};
        bool dial[ST_SHOTS_MAX];
        st_way_t way = st_data_plan(stage, dial, ST_SHOTS_MAX);
        st_centred(how, "How to shoot", ST_BODY, st_c->ink, way == ST_WAY_NONE ? "no plan yet" : WAY_WORDS[way],
                   st_c->caption, ST_CAP);
        st_on_tap(how, open_plan, (void *)(intptr_t)stage);
    }
    const char *enter = send_action(scr, ST_X0 + ST_CW - 300, &st, moved_tenths(&st), stage);

    /* what the dope is worked out from, and how much of the rifle's card it takes */
    lv_obj_t *wl = st_box(scr, ST_X0, 136, ST_CW, 44);
    if (holds_here) {
        char rifle[40] = "", line[64];
        st_holds_rifle(rifle, sizeof rifle, line, sizeof line);
        st_wind_t w = st_platform_wind();
        st_wind_words(stage, t, sizeof t);
        lv_obj_t *left = st_spans(wl, ST_CW - 220, ST_BODY, 1);
        st_span(left, t, st_c->ink, ST_BODY);
        char more[80];
        snprintf(more, sizeof more, " \xe2\x80\xa2 %s \xe2\x80\xa2 the last %d min", rifle, w.window_min);
        st_span(left, more, st_c->caption, ST_CAP);
        lv_obj_align(left, LV_ALIGN_LEFT_MID, 0, 0);
        if (used > CARD_ROWS) {
            snprintf(t, sizeof t, "%d rows: the rifle's card takes %d", used, CARD_ROWS);
            lv_obj_align(st_tag(wl, t, ST_CAP), LV_ALIGN_RIGHT_MID, 0, 0);
        } else if (used > 0) {
            snprintf(t, sizeof t, "%d of %d rows", used, CARD_ROWS);
            lv_obj_align(st_line(wl, t, ST_CAP, st_c->caption, 0), LV_ALIGN_RIGHT_MID, 0, 0);
        }
    } else if (!st_holds_present() && st.n > 0) {
        /* what the holds lack, said as it is */
        const char *why = !st_holds_resolver() ? "Holds need the ballistic resolver" : "Holds need a rifle: choose one in Rifles";
        lv_obj_align(st_line(wl, why, ST_CAP, st_c->caption, 0), LV_ALIGN_LEFT_MID, 0, 0);
    }

    /* the dope: a column only where the stage has its data */
    bool cols[N_COLS] = {holds_here, true, false, false, holds_here, holds_here};
    memcpy(COL_W, COL_W_BOARD, sizeof COL_W);
    for (int i = 0; i < st.n; i++) {
        if (!st.t[i].range.set) {
            int tag = st_text_width("Range?", ST_BODY) + 24 + 32;
            COL_W[COL_RANGE] = tag > COL_W[COL_RANGE] ? tag : COL_W[COL_RANGE];
        }
    }
    int longest = 0;
    for (int i = 0; i < st.n; i++) {
        cols[COL_RANGE] = true;
        cols[COL_SIZE] |= st.t[i].range.set && target_mm(st.t[i].t) > 0;
        int w = st_text_width(st.t[i].t->id, ST_VALUE) + 36;
        longest = w > longest ? w : longest;
    }
    COL_W[COL_TARGET] = longest < COL_W[COL_TARGET] ? COL_W[COL_TARGET] : longest > 160 ? 160 : longest;
    int table_w = 0;
    for (int c = 0; c < N_COLS; c++) {
        table_w += cols[c] ? COL_W[c] : 0;
    }
    if (cols[COL_SIZE] && COL_W[COL_TARGET] > COL_W_BOARD[COL_TARGET]) {     /* long names: Size goes first */
        cols[COL_SIZE] = false;
        table_w -= COL_W[COL_SIZE];
    }
    /* the dope when its targets have ranges or sizes, else the stage's picture (match_file.md), else the words alone */
    bool any_range = false;
    for (int i = 0; i < st.n; i++) {
        any_range |= st.t[i].range.set;
    }
    bool picture = !any_range && match_view_picture_kind(st.s) != MATCH_PICTURE_NONE;
    if (picture) {
        const match_view_opts_t opts = {.fonts = {st_font(24), st_font(32), st_font(40), st_font(48)}};
        table_w = 756;
        match_view_picture(st_panel(scr, ST_X0, TABLE_Y, table_w, 640 - TABLE_Y), st.s, &opts);
    } else if (st.n > 0) {
        table(scr, stage, &st, holds, cols);
    }

    /* the matchbook's words, and what is done to it: its Targets and Change */
    int bx = st.n > 0 || picture ? ST_X0 + table_w + ST_GAP : ST_X0;
    int bw = ST_X0 + ST_CW - bx, bh = 640 - TABLE_Y - 96 - ST_GAP - (st.s->n_notes ? 96 + ST_GAP : 0);
    if (st.cant[0]) {
        lv_obj_t *why = st_stacked(st_box(scr, ST_X0, 640 - 168, table_w, 168), 20);
        lv_obj_set_style_pad_row(why, 8, 0);
        st_tag(why, "Can't be planned", ST_CAP);
        st_line(why, st.cant, ST_CAP, st_c->soft, table_w - 40);
    }
    if (st.s->n_notes) {
        lv_obj_t *notes = st_card(scr, bx, TABLE_Y + bh + ST_GAP, bw, 96, st_c->card, true);
        char n[32];
        snprintf(n, sizeof n, "%d reading note%s", st.s->n_notes, st.s->n_notes == 1 ? "" : "s");
        lv_obj_align(st_line(notes, n, ST_CAP, st_c->ink, 0), LV_ALIGN_LEFT_MID, 20, 0);
        st_on_tap(notes, open_brief, (void *)(intptr_t)stage);
        st_focus_add(notes, false);
    }
    lv_obj_t *brief = st_card(scr, bx, TABLE_Y, bw, bh, st_c->card, true);
    int clip = (bh - 72) / 32 * 32;
    lv_obj_t *words = st_box(brief, 20, 14, bw - 40, clip);
    lv_obj_set_event_bubble(words, true);
    lv_obj_set_flex_flow(words, LV_FLEX_FLOW_COLUMN);
    /* the matchbook's words as printed; a change made at the match under them, never in their place */
    lv_obj_t *g = st_spans(words, bw - 40, ST_CAP, st.changed ? clip / 32 - 4 : clip / 32);
    lv_obj_set_style_text_line_space(g, 32 - lv_font_get_line_height(st_font(ST_CAP)), 0);
    st_span(g, "Course of fire\n", st_c->caption, ST_CAP);
    if (whole_name[0]) {
        strcat(whole_name, ". ");
        st_span(g, whole_name, st_c->soft, ST_CAP);
    }
    st_span(g, st.s->brief ? st.s->brief : "", st_c->soft, ST_CAP);
    if (st.changed) {
        char at[24];
        snprintf(at, sizeof at, "Changed %s", st.changed_at);
        lv_obj_set_style_margin_top(st_tag(words, at, ST_CAP), 10, 0);
        lv_obj_t *note = st_text(words, 0, 0, bw - 40, st.change_note, ST_CAP, st_c->ink, LV_TEXT_ALIGN_LEFT, 30);
        lv_obj_set_style_max_height(note, 60, 0);
    }
    lv_obj_t *whole = st_line(brief, "Read it whole", ST_CAP, st_c->ink, 0);
    lv_obj_align(whole, LV_ALIGN_BOTTOM_RIGHT, -20, -12 - 6);
    st_on_tap(brief, open_brief, (void *)(intptr_t)stage);
    int half = (bw - ST_GAP) / 2;
    lv_obj_t *targets = st_button(scr, bx, 640 - 96, half, 96, "Targets", "range, aim");
    st_on_tap(targets, open_targets, (void *)(intptr_t)stage);
    lv_obj_t *change = st_button(scr, bx + half + ST_GAP, 640 - 96, half, 96, "Change", "the stage");
    st_on_tap(change, open_change, (void *)(intptr_t)stage);
    st_focus_add(brief, false);
    st_focus_add(targets, false);
    st_focus_add(change, false);

    const char *keys[] = {"Enter", enter, "\xe2\x86\x91 \xe2\x86\x93", "targets", "Tab", "the next part", "Esc",
                          "the match", NULL};
    st_key_strip(scr, enter ? keys : keys + 2);
}

const st_page_t st_page_stage = {.name = "stage", .part = ST_PART_MATCH, .build = build};

/* ---- the course of fire, whole --------------------------------------------------------------------------------------- */

static void build_brief(lv_obj_t *scr, int stage) {
    const match_t *m = st_data_match();
    st_rail(scr, ST_PART_MATCH);
    if (!m || stage < 0 || stage >= m->n_stages) {
        return;
    }
    char title[96];
    st_stage_title(stage, title, sizeof title);
    lv_obj_t *back = st_back(scr, ST_X0, ST_EDGE);
    st_on_tap(back, back_tap, NULL);
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, ST_CW - 96 - ST_GAP, title, "the course of fire, as printed", 32);
    lv_obj_t *box = st_box(scr, ST_X0, 128, ST_CW, 512);
    lv_obj_set_scrollable(box, true);
    lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_OFF);
    st_text(box, 28, 20, ST_CW - 56, m->stages[stage].brief, ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 43);
    const char *keys[] = {"\xe2\x86\x91 \xe2\x86\x93", "scroll", "Esc", "back to the stage", NULL};
    st_key_strip(scr, keys);
}

const st_page_t st_page_brief = {.name = "brief", .part = ST_PART_MATCH, .build = build_brief};
