/*
 * 35.13 The dope card: the rifle's holds for many ranges, as a printed range card has them. From, To, Step and the wind
 * it is sent with, each typed; under them the table, the wind straight across at 1 to 4 m/s. Send puts it on the
 * rifle's card, Save on the SD card as a page to print.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_number.h"
#include "st_own.h"
#include "st_views.h"

#define FIELD_W ((ST_CONTENT_W - 3 * ST_GAP) / 4)
#define TABLE_Y (ST_BODY_Y + 96 + ST_GAP)
#define HEAD_H 40
#define ROW_H 48
#define TABLE_W (ST_CONTENT_W - ST_GAP - ST_SCROLL_W)
#define COL_RANGE 200
#define COL_WIND ((TABLE_W - 2 * COL_RANGE) / 4)

enum { F_FROM, F_TO, F_STEP, F_WIND, FIELDS };
static const char *const NAMES[FIELDS] = {"From", "To", "Step", "Wind"};

static st_number_t s_n = {.field = -1};

static double *value_of(st_own_card_t *c, int field) {
    return field == F_FROM ? &c->from_m : field == F_TO ? &c->to_m : field == F_STEP ? &c->step_m : &c->wind_ms;
}

static bool keep_typed(void) {
    if (s_n.typed[0]) {
        st_own_card_t c = st_own_card();
        *value_of(&c, s_n.field) = atof(s_n.typed);
        if (s_n.field == F_WIND && c.wind_ms > 20) {
            st_copy(s_n.refused, sizeof s_n.refused, "at most 20 m/s");
            return false;
        }
        const double least = (c.to_m - c.from_m) / (ST_TARGETS_MAX - 1);
        while (s_n.field != F_STEP && c.step_m < least) {   /* a longer card keeps its rows: a wider step */
            c.step_m += 5;
        }
        if (st_own_card_ranges(&c, s_n.refused, sizeof s_n.refused) < 1 || !st_own_set_card(&c)) {
            return false;
        }
    }
    st_number_clear(&s_n);
    return true;
}

static void field_tap(void *arg) {
    if (keep_typed()) {
        st_number_open(&s_n, (int)(intptr_t)arg);
    }
    st_nav_refresh();
}

static void save_tap(void *arg) {
    (void)arg;
    char name[96], words[200];
    if (!keep_typed()) {
        st_nav_refresh();
        return;
    }
    if (st_own_print(name, sizeof name)) {
        snprintf(words, sizeof words, "It is on the SD card: %s. Open it on a computer to print it.", name);
        st_tell("Saved to print", words, "OK", NULL);
    } else {
        st_tell("Not saved", "Check that the SD card is in and has room.", "OK", NULL);
    }
}

static void cell(lv_obj_t *row, int x, const char *words, int size, lv_color_t c) {
    lv_obj_align(st_line(row, words, size, c, 0), LV_ALIGN_LEFT_MID, x + 16, 0);
}

static int col_x(int c) {
    return c < 2 ? c * COL_RANGE : 2 * COL_RANGE + (c - 2) * COL_WIND;
}

static void table(lv_obj_t *scr, const st_own_card_t *c, int rows) {
    char t[24];
    lv_obj_t *head = st_box(scr, ST_CONTENT_X, TABLE_Y, TABLE_W, HEAD_H);
    cell(head, col_x(0), "Range", ST_CAP, st_c->caption);
    cell(head, col_x(1), "Elevation, mil", ST_CAP, st_c->caption);
    for (int w = 0; w < 4; w++) {
        snprintf(t, sizeof t, "%g m/s across", st_own_winds[w]);
        cell(head, col_x(2 + w), t, ST_CAP, st_c->caption);
    }
    const int y = TABLE_Y + HEAD_H + 8;
    const int h = (ST_BODY_Y + ST_BODY_ACT_H - y) / ROW_H * ROW_H;           /* its last row whole */
    lv_obj_t *list = st_scroller(scr, ST_CONTENT_X, y, TABLE_W, h,
                                 ST_CONTENT_X + ST_CONTENT_W - ST_SCROLL_W);
    for (int i = 0; i < rows; i++) {
        const double m = c->from_m + i * c->step_m;
        lv_obj_t *r = st_box(list, 0, i * ROW_H, TABLE_W, ROW_H), *rule = st_box(r, 0, ROW_H - 2, TABLE_W, 2);
        lv_obj_set_style_bg_color(rule, st_c->card, 0);
        lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
        snprintf(t, sizeof t, "%g m", m);
        cell(r, col_x(0), t, ST_BODY, st_c->ink);
        st_hold_t h;
        if (!st_holds_for(m, 0, 0, 0, 0, &h)) {
            cell(r, col_x(1), "beyond the rifle's reach", ST_CAP, st_c->caption);
            continue;
        }
        st_data_elevation_words(h.drop, t, sizeof t);
        cell(r, col_x(1), t, ST_VALUE, st_c->ink);
        for (int w = 0; w < 4; w++) {
            if (st_holds_for(m, 0, st_own_winds[w], st_own_winds[w], 90, &h)) {
                snprintf(t, sizeof t, "%.1f", h.wind);
                cell(r, col_x(2 + w), t, ST_BODY, st_c->ink);
            }
        }
    }
    st_nav_list(list, NULL);
}

static void open_rifles(void *arg) {
    (void)arg;
    st_nav_go(&st_page_rifles, 0);
}

static void open_weather(void *arg) {
    (void)arg;
    st_nav_go(&st_page_weather, 0);
}

static void make_body(lv_obj_t *scr, int arg) {
    (void)arg;
    st_own_card_t c = st_own_card();
    char why[32], v[16];
    const int rows = st_own_card_ranges(&c, why, sizeof why);
    for (int i = 0; i < FIELDS; i++) {
        const bool typing = st_number_typing(&s_n, i);
        snprintf(v, sizeof v, "%g", *value_of(&c, i));
        lv_obj_t *f = st_input(scr, ST_CONTENT_X + i * (FIELD_W + ST_GAP), ST_BODY_Y, FIELD_W, 96, &(st_input_t){
            .caption = NAMES[i], .over = true, .value = st_number_shown(&s_n, i, v), .unit = i == F_WIND ? " m/s" : " m",
            .refused = typing && s_n.refused[0] ? s_n.refused : NULL, .open = typing, .kept = st_number_kept(&s_n), .held = typing});
        st_on_tap(f, field_tap, (void *)(intptr_t)i);
        st_focus_add(f, false);
    }
    if (!st_holds_present() || !st_holds_air()) {           /* no holds yet: what they wait for, and the way to it */
        const bool rifle = st_holds_present();
        st_label(scr, ST_CONTENT_X + 16, TABLE_Y, ST_CONTENT_W - 32, rifle ? "Weather?" : "Rifle?", ST_CAP,
                 rifle ? "The holds need a temperature and a pressure" :
                 st_holds_resolver() ? "The holds need a rifle in use" : "This station works out no holds", true);
        if (rifle || st_holds_resolver()) {
            st_on_tap(st_action(scr, 0, 1, rifle ? "Weather" : "Rifles", "then the card", true),
                      rifle ? open_weather : open_rifles, NULL);
        }
    } else {
        st_on_tap(st_action(scr, 0, 2, "Save", "to print", false), save_tap, NULL);
        st_send_action(scr, 0, 2);
        table(scr, &c, rows);
    }
    snprintf(v, sizeof v, "%g", s_n.field >= 0 ? *value_of(&c, s_n.field) : 0);
    st_number_pad_typed(&s_n, v);
}

static void key(uint32_t k) {
    if (st_number_key(&s_n, k, s_n.field == F_WIND)) {
        return;
    }
    if (k == LV_KEY_ESC) {
        st_number_open(&s_n, -1);
    } else if (k == LV_KEY_ENTER && keep_typed()) {         /* kept, then the next one, and after the last none */
        st_number_open(&s_n, s_n.field + 1 < FIELDS ? s_n.field + 1 : -1);
    }
    st_nav_refresh();
}

static void build(lv_obj_t *scr, int arg) {
    char title[80] = "Dope card", rifle[40] = "", line[64];
    if (!st_own_open(ST_OWN_DOPE)) {
        st_frame(scr, title, ST_FRAME_BACK | ST_FRAME_WORRIED);
        st_label(scr, ST_CONTENT_X, ST_BODY_Y, ST_CONTENT_W, "The card did not take it", ST_BODY,
                 "Check that the SD card is in and has room", true);
        return;
    }
    st_nav_watch(scr, st_holds_ready, 500);
    if (!st_nav_again()) {
        st_number_open(&s_n, -1);
    }
    if (st_holds_rifle(rifle, sizeof rifle, line, sizeof line)) {
        snprintf(title, sizeof title, "Dope card \xe2\x80\xa2 %s", rifle);
    }
    st_frame(scr, title, ST_FRAME_BACK | st_stage_mood(0));
    st_number_body(scr, &s_n, make_body, arg);
    st_own_card_t c = st_own_card();
    char v[16] = "";
    if (s_n.field >= 0) {
        snprintf(v, sizeof v, "%g", *value_of(&c, s_n.field));
        st_number_pad(scr, &s_n, NAMES[s_n.field], v, s_n.field == F_WIND ? " m/s" : " m", key);
    }
}

static bool page_key(uint32_t k, int arg) {
    (void)arg;
    if (s_n.field < 0 || !st_data_own()) {
        return false;
    }
    if (st_number_types(k) || k == LV_KEY_ENTER || k == LV_KEY_ESC) {
        key(k);
        return true;
    }
    return false;
}

const st_page_t st_page_dope = {.name = "dope", .build = build, .key = page_key};
