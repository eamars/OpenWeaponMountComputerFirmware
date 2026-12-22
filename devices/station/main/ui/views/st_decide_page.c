/*
 * 35.22 A stage changed at the match, and its match file corrected since: both shot orders, one kept. It stands in the
 * stage page's place until it is answered; until then the change is what the station uses.
 */
#include <stdio.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_views.h"

#define CHIP_W ((ST_CONTENT_W - 4 * ST_GAP) / 5)
#define CHIP_H 96
#define ORDER_H (ST_LABEL_H + 8 + CHIP_H + 24)

/* One version of the order: whose it is, what it changed, then its shots, each that differs saying what it was */
static void order(lv_obj_t *scr, int y, const char *whose, const char *what, const st_shot_t *shots, int n) {
    lv_obj_t *label = st_stacked(st_box(scr, ST_CONTENT_X, y, ST_CONTENT_W, ST_LABEL_H), 0);
    st_line(label, whose, ST_BODY, st_c->ink, ST_CONTENT_W);
    st_line(label, what, ST_CAP, st_c->caption, ST_CONTENT_W);
    lv_obj_t *row = st_box(scr, ST_CONTENT_X, y + ST_LABEL_H + 8, ST_CONTENT_W, CHIP_H);
    if (n > 5) {
        lv_obj_set_scrollable(row, true);
        lv_obj_set_clickable(row, true);
        lv_obj_set_scroll_dir(row, LV_DIR_HOR);
        lv_obj_set_scrollbar_mode(row, LV_SCROLLBAR_MODE_OFF);
    }
    for (int k = 0; k < n; k++) {
        st_shot_chip(row, k * (CHIP_W + ST_GAP), CHIP_W, &shots[k], false, false);
    }
    st_nav_list(row, NULL);
}

static void answer(int stage, bool keep) {
    st_data_decide(stage, keep);
    st_nav_refresh();                           /* the stage's own page, now */
}

static void keep_tap(void *arg) {
    answer((int)(intptr_t)arg, true);
}

static void drop_tap(void *arg) {
    answer((int)(intptr_t)arg, false);
}

void st_decide(lv_obj_t *scr, int stage) {
    char title[96], mine[176], new_file[176];
    st_shot_t shots[ST_SHOTS_MAX];
    st_stage_title(stage, title, sizeof title);
    st_frame(scr, title, ST_FRAME_BACK | ST_FRAME_WORRIED);
    st_data_decide_words(stage, mine, sizeof mine, new_file, sizeof new_file);
    int n = st_data_shots(stage, shots, ST_SHOTS_MAX);
    order(scr, ST_BODY_Y, "Your change", mine, shots, n);
    n = st_data_new_shots(stage, shots, ST_SHOTS_MAX);
    order(scr, ST_BODY_Y + ORDER_H, "The new match file", new_file, shots, n);
    st_on_tap(st_action(scr, 0, 2, "Use the new file", "drop my change", false), drop_tap, (void *)(intptr_t)stage);
    st_on_tap(st_action(scr, 1, 2, "Keep my change", NULL, true), keep_tap, (void *)(intptr_t)stage);
}
