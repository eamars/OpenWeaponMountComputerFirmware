#include "st_list.h"

#include "st_icons.h"
#include "st_kit.h"
#include "st_theme.h"

int st_action_x(int i, int n) {
    return ST_CONTENT_X + ST_CONTENT_W - (n - i) * ST_ACT_W - (n - 1 - i) * ST_GAP;
}

/* ---- a list that scrolls ------------------------------------------------------------------------------------------- */

static void bar_draw(lv_event_t *e) {
    lv_obj_t *bar = lv_event_get_target_obj(e);
    lv_obj_t *list = lv_event_get_user_data(e);
    int32_t above = lv_obj_get_scroll_top(list), below = lv_obj_get_scroll_bottom(list);
    int32_t shown = lv_obj_get_height(list), all = above + shown + below;
    if (all <= shown) {
        return;                                 /* the rows fit: no bar */
    }
    lv_area_t a;
    lv_obj_get_coords(bar, &a);
    int32_t h = lv_area_get_height(&a);
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.radius = 4;
    r.bg_color = st_c->card;
    lv_draw_rect(lv_event_get_layer(e), &r, &a);
    lv_area_t t = a;
    t.y1 = a.y1 + (int32_t)((int64_t)h * above / all);
    t.y2 = t.y1 + (int32_t)((int64_t)h * shown / all) - 1;
    r.bg_color = st_c->line;
    lv_draw_rect(lv_event_get_layer(e), &r, &t);
}

static void list_scrolled(lv_event_t *e) {
    lv_obj_invalidate(lv_event_get_user_data(e));
}

lv_obj_t *st_scroller(lv_obj_t *parent, int x, int y, int w, int h, int bar_x) {
    /* it takes a touch anywhere, as far as its bar: between its rows, under them, and where its rows take none */
    lv_obj_t *list = st_box(parent, x, y, LV_MAX(w, bar_x + ST_SCROLL_W - x), h);
    lv_obj_set_clickable(list, true);
    lv_obj_set_scrollable(list, true);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_t *bar = st_box(parent, bar_x, y, ST_SCROLL_W, h);
    lv_obj_add_event_cb(bar, bar_draw, LV_EVENT_DRAW_MAIN, list);
    lv_obj_add_event_cb(list, list_scrolled, LV_EVENT_SCROLL, bar);
    return list;
}

/* ---- a list beside its open row's detail -------------------------------------------------------------------------- */

lv_obj_t *st_list(lv_obj_t *scr, int top, int bottom) {
    return st_scroller(scr, ST_CONTENT_X, top, ST_LIST_ROW_W, bottom - top, ST_CONTENT_X + ST_LIST_W - ST_SCROLL_W);
}

/* Lines top to bottom, centred in the height, each cut with "..." to w */
static lv_obj_t *lines(lv_obj_t *parent, int w, const char *words, int size, lv_color_t colour, const char *sub,
                       bool tag) {
    lv_obj_t *col = st_stacked(parent, 0);
    lv_obj_set_style_pad_row(col, 0, 0);
    lv_obj_t *l = tag ? st_tag(col, words, size) : st_line(col, words, size, colour, w);
    lv_obj_set_style_text_line_space(l, 0, 0);
    if (sub && sub[0]) {
        st_line(col, sub, ST_CAP, st_c->caption, w);
    }
    return col;
}

static lv_obj_t *row_make(lv_obj_t *list, int i, const char *words, const char *sub, bool ticked, const char *mark,
                          bool open) {
    lv_obj_t *r = st_card(list, 0, i * (ST_LIST_ROW_H + ST_GAP), ST_LIST_ROW_W, ST_LIST_ROW_H,
                          open ? st_c->current : st_c->card, true);
    if (ticked) {
        lv_obj_align(st_icon(r, &st_icon_check, st_c->ink), LV_ALIGN_LEFT_MID, 16, 0);
    }
    lv_obj_t *b = st_box(r, 16 + 28 + 12, 0, ST_LIST_ROW_W - 16 - 28 - 12 - 16, ST_LIST_ROW_H);
    lv_obj_set_event_bubble(b, true);
    int w = ST_LIST_ROW_W - 88;
    if (mark) {
        lv_obj_t *t = st_tag_tight(r, mark, ST_BODY);
        lv_obj_align(t, LV_ALIGN_RIGHT_MID, -16, 0);
        w -= st_text_width(mark, ST_BODY) + 12 + ST_GAP;
    }
    lines(b, w, words, ST_BODY, st_c->ink, sub, false);
    return r;
}

lv_obj_t *st_list_row(lv_obj_t *list, int i, const char *words, const char *sub, bool ticked, bool open) {
    return row_make(list, i, words, sub, ticked, NULL, open);
}

lv_obj_t *st_list_row_marked(lv_obj_t *list, int i, const char *words, const char *sub, const char *mark, bool open) {
    return row_make(list, i, words, sub, false, mark, open);
}

void st_list_on_tap(lv_obj_t *row, bool open, void (*pick)(void *arg), void *arg, void (*step)(void *arg), void *step_arg) {
    const bool steps = open && step;
    st_on_tap(row, steps ? step : pick, steps ? step_arg : arg);
}

lv_obj_t *st_label(lv_obj_t *parent, int x, int y, int w, const char *words, int size, const char *sub, bool tag) {
    lv_obj_t *b = st_box(parent, x, y, w, ST_LABEL_H);
    lines(b, w, words, size, st_c->ink, sub, tag);
    return b;
}
