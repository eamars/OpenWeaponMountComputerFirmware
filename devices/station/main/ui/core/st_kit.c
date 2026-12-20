#include "st_kit.h"

#include "st_skin_art.h"

#include <stdio.h>
#include <string.h>

#include "st_icons.h"

lv_obj_t *st_box(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_clickable(o, false);
    return o;
}

lv_obj_t *st_card(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, bool tap) {
    lv_obj_t *o = st_box(parent, x, y, w, h);
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, ST_RADIUS, 0);
    if (tap) {
        lv_obj_set_clickable(o, true);
    }
    return o;
}

lv_obj_t *st_line(lv_obj_t *parent, const char *words, int size, lv_color_t colour, int w) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_label_set_text(l, words ? words : "");
    lv_obj_set_style_text_font(l, st_font(size), 0);
    lv_obj_set_style_text_color(l, colour, 0);
    if (w > 0) {                                /* one line, cut: its height the font's line */
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(l, w);
        lv_obj_set_height(l, lv_font_get_line_height(st_font(size)));
    }
    return l;
}

lv_obj_t *st_text(lv_obj_t *parent, int x, int y, int w, const char *words, int size, lv_color_t colour,
                  lv_text_align_t align, int lh) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_label_set_text(l, words ? words : "");
    const lv_font_t *f = st_font(size);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, colour, 0);
    lv_obj_set_style_text_align(l, align, 0);
    if (lh > 0) {
        lv_obj_set_style_text_line_space(l, lh - lv_font_get_line_height(f), 0);
    }
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_width(l, w);
    return l;
}

static lv_obj_t *column(lv_obj_t *parent, lv_flex_align_t cross, int gap) {
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, LV_PCT(100), LV_PCT(100));
    lv_obj_set_scrollable(c, false);
    lv_obj_set_clickable(c, false);
    lv_obj_set_event_bubble(c, true);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, cross, cross);
    lv_obj_set_style_pad_row(c, gap, 0);
    return c;
}

void st_centred(lv_obj_t *parent, const char *label, int size, lv_color_t colour, const char *sub,
                lv_color_t sub_colour, int sub_size) {
    lv_obj_t *c = column(parent, LV_FLEX_ALIGN_CENTER, 0);
    /* words longer than the button are cut with "..." inside it, never past its edges */
    int32_t w = lv_obj_get_style_width(parent, LV_PART_MAIN) - 16;
    w = w > 0 && w < 2000 ? w : 0;
    lv_obj_t *l = st_line(c, label, size, colour, st_text_width(label, size) > w ? w : 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (sub && sub[0]) {
        lv_obj_t *s = st_line(c, sub, sub_size, sub_colour, st_text_width(sub, sub_size) > w ? w : 0);
        lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_CENTER, 0);
    }
}

lv_obj_t *st_stacked(lv_obj_t *parent, int pad) {
    lv_obj_t *c = column(parent, LV_FLEX_ALIGN_START, 2);
    lv_obj_set_style_pad_hor(c, pad, 0);
    return c;
}

lv_obj_t *st_button(lv_obj_t *parent, int x, int y, int w, int h, const char *label, const char *sub) {
    lv_obj_t *b = st_card(parent, x, y, w, h, st_c->card, true);
    st_centred(b, label, ST_BODY, st_c->ink, sub, st_c->caption, ST_CAP);
    return b;
}

lv_obj_t *st_main(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *b = st_card(parent, x, y, w, h, st_c->main, true);
    const st_art_t *t = &st_art[st_theme_skin()];
    int tw = (int)t->trim.header.w, th = (int)t->trim.header.h;
    if (t->trim.data && w >= tw + t->right + ST_RADIUS && h >= th + t->top) {
        /* over the fill and under the words: the first child, placed in the corner */
        lv_obj_t *img = lv_image_create(b);
        lv_image_set_src(img, &t->trim);
        lv_obj_set_pos(img, w - t->right - tw, t->top);
        lv_obj_set_clickable(img, false);
        lv_obj_set_event_bubble(img, true);
    }
    return b;
}

lv_obj_t *st_action(lv_obj_t *parent, int x, int y, int w, int h, const char *label, const char *sub) {
    lv_obj_t *b = st_main(parent, x, y, w, h);
    st_centred(b, label, ST_BODY, st_c->on, sub, st_c->on_soft, ST_CAP);
    return b;
}

lv_obj_t *st_tag(lv_obj_t *parent, const char *words, int size) {
    size = size < ST_BODY ? ST_BODY : size;
    lv_obj_t *t = st_line(parent, words, size, st_c->ink, 0);
    lv_obj_set_style_bg_color(t, st_c->tag, 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(t, 10, 0);
    lv_obj_set_style_pad_hor(t, 12, 0);
    lv_obj_set_width(t, st_text_width(words, size) + 24);   /* its own width, even past a narrow cell */
    return t;
}

lv_obj_t *st_icon(lv_obj_t *parent, const lv_image_dsc_t *icon, lv_color_t colour) {
    lv_obj_t *i = lv_image_create(parent);
    lv_image_set_src(i, icon);
    lv_obj_set_style_image_recolor(i, colour, 0);
    lv_obj_set_style_image_recolor_opa(i, LV_OPA_COVER, 0);
    return i;
}

lv_obj_t *st_back(lv_obj_t *parent, int x, int y) {
    lv_obj_t *b = st_card(parent, x, y, ST_BUTTON, ST_BUTTON, st_c->card, true);
    lv_obj_center(st_icon(b, &st_icon_chevron, st_c->accent));
    return b;
}

void st_page_title(lv_obj_t *parent, int x, int y, int w, const char *words, const char *sub, int size) {
    lv_obj_t *b = st_box(parent, x, y, w, ST_BUTTON);
    lv_obj_t *c = column(b, LV_FLEX_ALIGN_START, 0);
    st_line(c, words, size, st_c->ink, w);
    if (sub && sub[0]) {
        st_line(c, sub, ST_CAP, st_c->caption, w);
    }
}

lv_obj_t *st_value_row(lv_obj_t *parent, int x, int y, int w, const char *caption, const char *value,
                       const char *mark) {
    lv_obj_t *r = st_card(parent, x, y, w, 96, st_c->card, true);
    lv_obj_align(st_line(r, caption, ST_CAP, st_c->caption, 0), LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_t *right = lv_obj_create(r);
    lv_obj_remove_style_all(right);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_clickable(right, false);
    lv_obj_set_event_bubble(right, true);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    st_line(right, value, 32, st_c->ink, 0);
    if (mark) {
        st_line(right, mark, ST_CAP, st_c->caption, 0);
    }
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -20, 0);
    return r;
}

lv_obj_t *st_say_line(lv_obj_t *parent, int x, int y, int w, const char *words) {
    lv_obj_t *b = st_box(parent, x, y, w, 48);
    const lv_image_dsc_t *face = &st_art[st_theme_skin()].face;
    int fx = 0;
    if (face->data) {
        /* in her skin she says it: her face beside the words, ringed in her accent; the words keep size and colour */
        lv_obj_t *img = lv_image_create(b);
        lv_image_set_src(img, face);
        lv_obj_align(img, LV_ALIGN_LEFT_MID, 2, 0);
        lv_obj_set_style_radius(img, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_outline_width(img, 2, 0);
        lv_obj_set_style_outline_color(img, st_c->accent, 0);
        lv_obj_set_style_outline_pad(img, 0, 0);
        fx = 2 + (int)face->header.w + 12;
    }
    lv_obj_t *l = st_line(b, words, ST_CAP, st_c->caption, w - fx);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, fx, 0);
    return b;
}

void st_key_strip(lv_obj_t *parent, const char *const *keys) {
    lv_obj_t *row = st_box(parent, ST_X0, ST_KEYS_Y, ST_CW, 48);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    for (int i = 0; keys[i] && keys[i + 1]; i += 2) {
        lv_obj_t *cap = st_line(row, keys[i], ST_CAP, st_c->ink, 0);
        lv_obj_set_style_border_color(cap, st_c->caption, 0);
        lv_obj_set_style_border_width(cap, 2, 0);
        lv_obj_set_style_radius(cap, 8, 0);
        lv_obj_set_style_pad_hor(cap, 8, 0);
        lv_obj_set_style_pad_ver(cap, 0, 0);
        lv_obj_t *words = st_line(row, keys[i + 1], ST_CAP, st_c->soft, 0);
        lv_obj_set_style_margin_left(words, 8, 0);
        lv_obj_set_style_margin_right(words, 24, 0);
    }
}

typedef struct {
    void (*cb)(void *arg);
    void *arg;
} tap_t;

static void tap_event(lv_event_t *e) {
    tap_t *t = lv_event_get_user_data(e);
    if (lv_event_get_code(e) == LV_EVENT_DELETE) {
        lv_free(t);
        return;
    }
    t->cb(t->arg);
}

void st_on_tap(lv_obj_t *obj, void (*cb)(void *arg), void *arg) {
    tap_t *t = lv_malloc(sizeof *t);
    t->cb = cb;
    t->arg = arg;
    lv_obj_set_clickable(obj, true);
    lv_obj_add_event_cb(obj, tap_event, LV_EVENT_CLICKED, t);
    lv_obj_add_event_cb(obj, tap_event, LV_EVENT_DELETE, t);
}

lv_obj_t *st_spans(lv_obj_t *parent, int w, int size, int max_lines) {
    lv_obj_t *g = lv_spangroup_create(parent);
    lv_obj_remove_style_all(g);
    lv_obj_set_style_text_font(g, st_font(size), 0);
    lv_obj_set_style_text_color(g, st_c->ink, 0);
    lv_obj_set_width(g, w);
    lv_obj_set_height(g, LV_SIZE_CONTENT);
    lv_spangroup_set_overflow(g, LV_SPAN_OVERFLOW_ELLIPSIS);
    lv_spangroup_set_max_lines(g, max_lines);
    return g;
}

void st_span(lv_obj_t *group, const char *words, lv_color_t colour, int size) {
    lv_span_t *s = lv_spangroup_add_span(group);
    lv_style_t *st = lv_span_get_style(s);
    lv_style_set_text_color(st, colour);
    lv_style_set_text_font(st, st_font(size));
    lv_spangroup_set_span_text(group, s, words);    /* sets the words and lays the group out again */
}

int st_text_width(const char *words, int size) {
    lv_point_t p;
    lv_text_get_size(&p, words, st_font(size), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return p.x;
}

typedef struct {
    void (*key)(uint32_t key);
    uint32_t code;
} keypad_key_t;

static void keypad_tap(lv_event_t *e) {
    keypad_key_t *k = lv_event_get_user_data(e);
    k->key(k->code);
}

static void keypad_free(lv_event_t *e) {
    lv_free(lv_event_get_user_data(e));
}

void st_keypad(lv_obj_t *parent, int x, int y, int w, int kh, bool main, void (*key)(uint32_t key)) {
    static const char *const KEYS[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "Clear", "0", "Next"};
    int kw = (w - 2 * ST_GAP) / 3;
    for (int i = 0; i < 12; i++) {
        int kx = x + (i % 3) * (kw + ST_GAP), ky = y + (i / 3) * (kh + ST_GAP);
        bool digit = KEYS[i][1] == 0;
        lv_obj_t *b;
        if (i == 11 && main) {
            b = st_main(parent, kx, ky, kw, kh);
            st_centred(b, "Next", 30, st_c->on, NULL, st_c->on, ST_CAP);
        } else {
            b = st_card(parent, kx, ky, kw, kh, st_c->card, true);
            st_centred(b, KEYS[i], digit ? 40 : ST_BODY, st_c->ink, NULL, st_c->ink, ST_CAP);
        }
        keypad_key_t *k = lv_malloc(sizeof *k);
        k->key = key;
        k->code = digit ? (uint32_t)KEYS[i][0] : i == 9 ? LV_KEY_BACKSPACE : LV_KEY_ENTER;
        lv_obj_add_event_cb(b, keypad_tap, LV_EVENT_CLICKED, k);
        lv_obj_add_event_cb(b, keypad_free, LV_EVENT_DELETE, k);
    }
}

lv_obj_t *st_typed(lv_obj_t *parent, const char *value, const char *after, int size, bool cursor) {
    lv_obj_t *g = lv_spangroup_create(parent);
    lv_obj_remove_style_all(g);
    lv_obj_set_size(g, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(g, st_font(size), 0);
    st_span(g, value, st_c->ink, size);
    if (cursor) {
        st_span(g, "|", st_c->accent, size);
    }
    if (after && after[0]) {
        st_span(g, after, st_c->ink, size);
    }
    return g;
}

lv_obj_t *st_field_row(lv_obj_t *parent, int x, int y, int w, int h, const char *caption, const char *value,
                       const char *sub, bool current, bool typing) {
    lv_obj_t *r = st_card(parent, x, y, w, h, current ? st_c->current : st_c->card, true);
    lv_obj_t *c = st_line(r, caption, ST_BODY, st_c->ink, 0);
    lv_obj_align(c, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_t *right = lv_obj_create(r);
    lv_obj_remove_style_all(right);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_clickable(right, false);
    lv_obj_set_event_bubble(right, true);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_row(right, 2, 0);
    /* the value's unit after the cursor: "290|°" */
    const char *unit = value;
    while (*unit && ((*unit >= '0' && *unit <= '9') || *unit == '.' || *unit == '-')) {
        unit++;
    }
    char num[24];
    snprintf(num, sizeof num, "%.*s", (int)(unit - value), value);
    if (typing) {
        st_typed(right, num, unit, ST_VALUE, true);
    } else {
        st_line(right, value, ST_VALUE, st_c->ink, 0);
    }
    if (sub && sub[0]) {
        st_line(right, sub, ST_CAP, st_c->caption, 0);
    }
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -20, 0);
    return r;
}

lv_obj_t *st_choice(lv_obj_t *parent, int x, int y, int w, int h, const char *label, bool picked, int size) {
    lv_obj_t *b = st_card(parent, x, y, w, h, st_c->card, true);
    lv_obj_t *row = lv_obj_create(b);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_clickable(row, false);
    lv_obj_set_event_bubble(row, true);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    if (picked) {
        st_icon(row, &st_icon_check, st_c->ink);
    }
    st_line(row, label, size, st_c->ink, 0);
    lv_obj_center(row);
    return b;
}

lv_obj_t *st_tag_tight(lv_obj_t *parent, const char *words, int size) {
    lv_obj_t *t = st_tag(parent, words, size);
    lv_obj_set_style_pad_hor(t, 6, 0);
    lv_obj_set_width(t, st_text_width(words, size < ST_BODY ? ST_BODY : size) + 12);
    return t;
}

/* ---- motion (35.11) ------------------------------------------------------------------------------------------------ */

static void dots_step(lv_timer_t *t) {
    lv_obj_t *row = lv_timer_get_user_data(t);
    int lit = (int)(intptr_t)lv_obj_get_user_data(row);
    lit = (lit + 1) % 3;
    lv_obj_set_user_data(row, (void *)(intptr_t)lit);
    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_text_opa(lv_obj_get_child(row, i), i == lit ? LV_OPA_COVER : (lv_opa_t)(0.25 * 255), 0);
    }
}

static void dots_gone(lv_event_t *e) {
    lv_timer_delete(lv_event_get_user_data(e));
}

lv_obj_t *st_dots(lv_obj_t *parent, int size, lv_color_t colour) {
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_left(row, 6, 0);
    lv_obj_set_style_pad_column(row, 2, 0);
    lv_obj_set_event_bubble(row, true);
    for (int i = 0; i < 3; i++) {
        lv_obj_t *d = st_line(row, "\xe2\x80\xa2", size, colour, 0);
        lv_obj_set_style_text_opa(d, i == 0 ? LV_OPA_COVER : (lv_opa_t)(0.25 * 255), 0);
    }
    lv_obj_set_user_data(row, (void *)(intptr_t)0);
    lv_timer_t *t = lv_timer_create(dots_step, 400, row);
    lv_obj_add_event_cb(row, dots_gone, LV_EVENT_DELETE, t);
    return row;
}

static void fade_step(void *obj, int32_t v) {
    lv_obj_set_style_opa(obj, (lv_opa_t)v, 0);
}

void st_fade_in(lv_obj_t *obj, int ms) {
    lv_obj_set_style_opa(obj, LV_OPA_TRANSP, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
    lv_anim_set_duration(&a, (uint32_t)ms);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, fade_step);
    lv_anim_start(&a);
}
