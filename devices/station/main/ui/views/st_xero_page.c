/*
 * 35.34 A rifle's velocity from the Garmin Xero (ADR-040): the Xero paired once, by a number on both screens; and its
 * sessions, read when the page opens, the open one's shots beside them and what their average is sure to. Use gives the rifle
 * in use that average, beside the Kestrel's record, which stays as it is.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_frame.h"
#include "st_kit.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_rifles.h"
#include "st_views.h"
#include "st_xero.h"

#define STEP (ST_LIST_ROW_H + ST_GAP)
#define HALF ((ST_DETAIL_W - ST_GAP) / 2)
#define WIDE ((ST_CONTENT_W - ST_GAP) / 2)

static uint32_t xero_now(void) {
    st_xero_status_t x;
    st_xero_status(&x);
    return x.seq;
}

/* "Today", "28 Dec"; "28 Dec 2024" of another year, and while the station does not know the date */
static void day_words(const char *iso, char *out, size_t len) {
    char today[11];
    st_platform_date(today);
    st_rifles_day(iso, out, (int)len);
    if (strcmp(out, "today") == 0) {
        out[0] = 'T';
    } else if (out[0] && strncmp(today, iso, 4) != 0) {
        snprintf(out + strlen(out), len - strlen(out), " %.4s", iso);
    }
}

/* ---- pairing one ------------------------------------------------------------------------------------------------------ */

static bool s_done;                             /* paired here: the page is left once */

static void answer_tap(void *arg) {
    st_xero_answer(arg != NULL);
    st_nav_refresh();
}

static void pair_tap(void *arg) {
    (void)arg;
    st_xero_pair();
    st_nav_refresh();
}

static void done_later(void *arg) {
    (void)arg;
    if (st_nav_current(NULL) == &st_page_xero_pair) {
        st_nav_back();
    }
}

static void build_pair(lv_obj_t *scr, int arg) {
    (void)arg;
    st_xero_status_t x;
    char number[12];
    if (!st_nav_again()) {
        s_done = false;
        st_xero_pair();
    }
    st_nav_watch(scr, xero_now, 250);
    st_xero_status(&x);
    st_frame(scr, "Pair a Xero", ST_FRAME_BACK);
    if (x.state == ST_X_DONE && !s_done) {      /* back to where pairing was wanted: Settings, or the rifle's sessions */
        s_done = true;
        lv_async_call(done_later, NULL);
    }
    lv_obj_t *col = lv_obj_create(st_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_CONTENT_W, ST_BODY_ACT_H));
    lv_obj_remove_style_all(col);
    lv_obj_set_clickable(col, false);
    lv_obj_set_size(col, ST_CONTENT_W, LV_SIZE_CONTENT);
    lv_obj_center(col);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(col, 16, 0);
    if (x.state == ST_X_NUMBER) {
        snprintf(number, sizeof number, "%03u %03u", (unsigned)(x.number / 1000 % 1000), (unsigned)(x.number % 1000));
        st_line(col, x.answered ? "Answer on the Xero" ST_DOTS : "On the Xero, the same number?", ST_BODY, st_c->caption, 0);
        st_line(col, number, ST_HOLD, st_c->ink, 0);
        if (!x.answered) {
            st_on_tap(st_action(scr, 0, 2, "No", NULL, false), answer_tap, NULL);
            st_on_tap(st_action(scr, 1, 2, "Yes", NULL, true), answer_tap, (void *)1);
        }
    } else if (x.state == ST_X_FAILED) {
        const bool refused = x.why == ST_XF_REFUSED, radio = x.why == ST_XF_RADIO;
        st_line(col, refused ? "Not paired" : radio ? "Bluetooth does not answer" : "No Xero offers to pair", ST_BODY, st_c->ink, 0);
        st_line(col, refused ? "Both have to say yes to the same number" : "On the Xero: Settings, Connectivity, Pair phone", ST_BODY,
                st_c->caption, 0);
        st_on_tap(st_action(scr, 0, 1, "Try again", NULL, true), pair_tap, NULL);
    } else {
        st_line(col, "On the Xero: Settings, Connectivity, Pair phone", ST_BODY, st_c->caption, 0);
        st_line(col, x.state == ST_X_DONE ? "Paired" : "Looking for it" ST_DOTS, ST_BODY, st_c->ink, 0);
    }
}

const st_page_t st_page_xero_pair = {.name = "xero_pair", .build = build_pair, .left = st_xero_stop};

/* ---- the one paired --------------------------------------------------------------------------------------------------- */

static void forget_now(void *arg) {
    (void)arg;
    st_xero_forget();
    st_nav_back();
}

static void forget_tap(void *arg) {
    (void)arg;
    st_ask("Forget the " ST_XERO_NAME "?", NULL, "Forget", forget_now, NULL);
}

static void build_xero(lv_obj_t *scr, int arg) {
    (void)arg;
    st_xero_status_t x;
    char on[20];
    st_xero_status(&x);
    st_frame(scr, x.paired ? ST_XERO_NAME : "No Xero", ST_FRAME_BACK);
    if (!x.paired) {
        return;
    }
    day_words(x.paired_on, on, sizeof on);
    st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, WIDE, "Paired", on[0] ? on : "Yes");
    st_on_tap(st_action(scr, 0, 1, "Forget", NULL, false), forget_tap, NULL);
}

const st_page_t st_page_xero = {.name = "xero", .build = build_xero};

/* ---- its sessions ------------------------------------------------------------------------------------------------------- */

static int64_t s_open;                          /* the one open beside the list, by its first shot; 0: the newest */

/* The shots in the order they were fired; the line is their average */
static void shots_draw(lv_event_t *e) {
    const xero_session_t *v = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    const int n = LV_MIN(v->shots, XERO_SHOTS_KEPT), x0 = a.x1 + 92, x1 = a.x2 - 32, y0 = a.y1 + 40, y1 = a.y2 - 56;
    const float apart = n > 1 ? (float)(x1 - x0 - 48) / (float)(n - 1) : 0, range = v->fastest - v->slowest;
    const int r = n > 1 ? (int)LV_CLAMP(3, apart / 2, 9) : 9, high = lv_font_get_line_height(st_font(ST_CAP));
#define SX(i) (n > 1 ? (float)(x0 + 24) + (float)(i) * apart : (float)(x0 + x1) / 2)
#define SY(s) (range > 0 ? (float)y1 - ((s) - v->slowest) / range * (float)(y1 - y0) : (float)(y0 + y1) / 2)
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.p1.x = x0;
    l.p2.x = x1;
    lv_draw_label_dsc_t w;
    lv_draw_label_dsc_init(&w);
    w.font = st_font(ST_CAP);
    w.color = st_c->caption;
    w.text_local = 1;                           /* the words are this call's own */
    char t[16];
    w.text = t;
    for (int i = 0; i < (range > 0 ? 2 : 1); i++) {     /* the slowest and the fastest */
        const float s = i ? v->fastest : v->slowest;
        l.color = st_c->line;
        l.width = 2;
        l.p1.y = l.p2.y = SY(s);
        lv_draw_line(layer, &l);
        snprintf(t, sizeof t, "%.0f", s);
        w.align = LV_TEXT_ALIGN_RIGHT;
        const lv_area_t at = {a.x1 + 4, (int)SY(s) - high / 2, x0 - 16, (int)SY(s) + high / 2};
        lv_draw_label(layer, &w, &at);
    }
    l.color = st_c->accent;
    l.width = 4;
    l.p1.y = l.p2.y = SY(v->average);
    lv_draw_line(layer, &l);
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = st_c->ink;
    dot.radius = LV_RADIUS_CIRCLE;
    w.align = LV_TEXT_ALIGN_CENTER;
    for (int i = 0; i < n; i++) {
        const int x = (int)SX(i), y = (int)SY(v->speed[i]);
        const lv_area_t at = {x - r, y - r, x + r - 1, y + r - 1};
        lv_draw_rect(layer, &dot, &at);
        if (n <= 9 || i == 0 || i == n / 2 - 1 || i == n - 1) {
            snprintf(t, sizeof t, "%d", i + 1);
            const lv_area_t under = {x - 32, y1 + 20, x + 32, y1 + 20 + high};
            lv_draw_label(layer, &w, &under);
        }
    }
#undef SX
#undef SY
}

static void shots_free(lv_event_t *e) {
    lv_free(lv_event_get_user_data(e));
}

static void shots(lv_obj_t *scr, const xero_session_t *v) {
    xero_session_t *own = lv_malloc(sizeof *own);
    if (own) {
        *own = *v;
        lv_obj_t *p = st_panel(scr, ST_DETAIL_X, ST_BODY_Y + 2 * STEP, ST_DETAIL_W, ST_BODY_ACT_H - 2 * STEP);
        lv_obj_add_event_cb(p, shots_draw, LV_EVENT_DRAW_MAIN_END, own);
        lv_obj_add_event_cb(p, shots_free, LV_EVENT_DELETE, own);
    }
}

/* The open one's place in the list, and it in *v; -1 with none */
static int open_one(int n, xero_session_t *v) {
    for (int i = 0; i < n && s_open; i++) {
        if (st_xero_session(i, v) && v->when == s_open) {
            return i;
        }
    }
    return st_xero_session(0, v) ? 0 : -1;
}

static void open_tap(void *arg) {
    xero_session_t v;
    if (st_xero_session((int)(intptr_t)arg, &v)) {
        s_open = v.when;
    }
    st_nav_refresh();
}

static void use_tap(void *arg) {
    (void)arg;
    st_xero_status_t x;
    xero_session_t v;
    st_rifle_t r;
    st_xero_status(&x);
    if (open_one(x.sessions, &v) >= 0 && st_rifles_in_use(&r)) {
        st_rifles_measured(r.name, v.average, v.shots, v.when);
    }
    st_nav_back();
}

static void kestrels_tap(void *arg) {
    (void)arg;
    st_rifle_t r;
    if (st_rifles_in_use(&r)) {
        st_rifles_true(r.name, 0);
    }
    st_nav_refresh();
}

static void again_tap(void *arg) {
    (void)arg;
    st_xero_read(true);
    st_nav_refresh();
}

static void to_pair(void *arg) {
    (void)arg;
    st_nav_go(&st_page_xero_pair, 0);
}

/* A row that is read, not pressed: what goes on */
static void standing_row(lv_obj_t *list, int i, const char *words, const char *sub) {
    lv_obj_t *c = st_card(list, 0, i * STEP, ST_LIST_ROW_W, ST_LIST_ROW_H, st_c->card, false);
    lv_obj_t *col = st_stacked(c, 16);
    lv_obj_set_style_pad_row(col, 0, 0);
    st_line(col, words, ST_BODY, st_c->ink, ST_LIST_ROW_W - 32);
    st_line(col, sub, ST_CAP, st_c->caption, ST_LIST_ROW_W - 32);
}

static void values(lv_obj_t *scr, const xero_session_t *v) {
    char t[4][24];
    snprintf(t[0], sizeof t[0], "%.0f m/s", v->average);
    snprintf(t[1], sizeof t[1], v->sure > 0 ? "%.1f m/s" : "not known", v->sure);
    snprintf(t[2], sizeof t[2], v->shots > 1 ? "%.1f m/s" : "not known", v->sd);
    snprintf(t[3], sizeof t[3], "%d", v->shots);
    static const char *const NAMES[4] = {"Average", "Sure to about", "Spread, SD", "Shots"};
    for (int i = 0; i < 4; i++) {
        st_value_box(scr, ST_DETAIL_X + (i % 2) * (HALF + ST_GAP), ST_BODY_Y + (i / 2) * STEP, HALF, NAMES[i], t[i]);
    }
}

static void build_read(lv_obj_t *scr, int arg) {
    (void)arg;
    st_xero_status_t x;
    static xero_session_t v, row;
    st_rifle_t r;
    char words[80], sub[48], date[11], clock[6], day[20];
    const bool rifle = st_rifles_in_use(&r);
    if (!st_nav_again()) {                      /* opened, or come back to with a Xero paired anew */
        s_open = 0;
        st_xero_read(false);
    }
    st_nav_watch(scr, xero_now, 250);
    st_xero_status(&x);
    snprintf(words, sizeof words, "From the Xero \xe2\x80\xa2 %s", rifle ? r.name : "no rifle in use");
    st_frame(scr, words, ST_FRAME_BACK);
    const bool running = x.state == ST_X_LOOKING || x.state == ST_X_READING, failed = x.state == ST_X_FAILED;
    const int open = open_one(x.sessions, &v);

    if (open < 0 && !running) {
        const bool forgotten = failed && x.why == ST_XF_FORGOTTEN, radio = failed && x.why == ST_XF_RADIO;
        st_label(scr, ST_CONTENT_X + 20, ST_BODY_Y, ST_CONTENT_W - 40,
                 forgotten ? "The Xero does not know this station any more" : radio ? "Bluetooth does not answer" :
                 failed ? "The Xero does not answer" : "No sessions on the Xero", ST_BODY,
                 forgotten ? "Pair it again: a new number on both" : radio || !failed ? NULL : "Is it on, and near?", false);
        st_on_tap(st_action(scr, 0, 1, forgotten ? "Pair it again" : "Try again", NULL, true), forgotten ? to_pair : again_tap, NULL);
        return;
    }

    /* the actions: the way back to the Kestrel's velocity, the sessions that did not come, and the next step: Use */
    const double now = !rifle ? 0 : r.trued_ms > 0 ? r.trued_ms : r.velocity_ms;
    const bool used = open >= 0 && rifle && r.measured_shots && r.measured_at == v.when;
    const bool kestrels = rifle && r.trued_ms > 0, use = open >= 0 && rifle && !used;
    const int n_acts = open < 0 ? 0 : kestrels + failed + use;
    int a = 0;
    if (open >= 0 && kestrels) {
        snprintf(sub, sizeof sub, "%.0f m/s", r.velocity_ms);
        st_on_tap(st_action(scr, a++, n_acts, "Back to the Kestrel's", sub, false), kestrels_tap, NULL);
    }
    if (open >= 0 && failed) {
        snprintf(sub, sizeof sub, "%d of %d read", x.read, x.listed);
        st_on_tap(st_action(scr, a++, n_acts, "Try again", sub, !use), again_tap, NULL);
    }
    if (use) {
        snprintf(words, sizeof words, "Use %.0f m/s", v.average);
        snprintf(sub, sizeof sub, "was %.0f m/s", now);
        st_on_tap(st_action(scr, a++, n_acts, words, sub, true), use_tap, NULL);
    }

    lv_obj_t *list = st_list(scr, ST_BODY_Y, st_list_foot(n_acts)), *open_row = NULL;
    int rows = 0;
    for (int i = 0; i < x.sessions; i++) {
        if (!st_xero_session(i, &row)) {
            continue;
        }
        st_platform_when(row.when, date, clock);
        day_words(date, day, sizeof day);
        snprintf(words, sizeof words, "%s, %s", day, clock);
        snprintf(sub, sizeof sub, "%d shot%s \xe2\x80\xa2 %.0f m/s", row.shots, row.shots == 1 ? "" : "s", row.average);
        const bool ticked = rifle && r.measured_shots && r.measured_at == row.when;
        lv_obj_t *o = st_list_row(list, rows++, words, sub, ticked, i == open);
        st_list_on_tap(o, i == open, open_tap, (void *)(intptr_t)i, use ? use_tap : NULL, NULL);
        st_focus_add(o, !use && i == open);
        open_row = i == open ? o : open_row;
    }
    if (running) {
        const bool looking = x.state == ST_X_LOOKING;
        snprintf(sub, sizeof sub, "%d of %d", x.read, x.listed);
        standing_row(list, rows, looking ? "Looking for the Xero" ST_DOTS : "Reading the sessions" ST_DOTS, looking ? "on, and near" : sub);
    }
    st_nav_list(list, open_row);
    if (open >= 0) {
        values(scr, &v);
        shots(scr, &v);
    }
}

static bool key_read(uint32_t k, int arg) {
    (void)arg;
    st_xero_status_t x;
    xero_session_t v;
    st_xero_status(&x);
    const int at = open_one(x.sessions, &v);
    if ((k != LV_KEY_UP && k != LV_KEY_DOWN) || at < 0) {
        return false;
    }
    open_tap((void *)(intptr_t)((at + (k == LV_KEY_UP ? x.sessions - 1 : 1)) % x.sessions));
    return true;
}

const st_page_t st_page_xero_read = {.name = "xero_read", .build = build_read, .key = key_read, .left = st_xero_stop};
