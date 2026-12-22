#include "st_kit.h"

#include "st_platform.h"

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

lv_obj_t *st_run(lv_obj_t *parent, int gap) {
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_scrollable(r, false);
    lv_obj_set_clickable(r, false);
    lv_obj_set_event_bubble(r, true);
    lv_obj_set_size(r, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, gap, 0);
    return r;
}

/* ---- words, and the dots after them ------------------------------------------------------------------------------- */

#define DOTS_MS 400
#define DOTS_LEFT 6
#define DOTS_GAP 2
#define DOTS_REST ((lv_opa_t)(0.25 * 255))

static void timer_gone(lv_event_t *e) {
    lv_timer_delete(lv_event_get_user_data(e));
}

lv_timer_t *st_timer(lv_obj_t *obj, lv_timer_cb_t cb, uint32_t ms, void *data) {
    lv_timer_t *t = lv_timer_create(cb, ms, data);
    lv_obj_add_event_cb(obj, timer_gone, LV_EVENT_DELETE, t);
    return t;
}

static void dots_step(lv_timer_t *t) {
    lv_obj_t *row = lv_timer_get_user_data(t);
    int lit = ((int)(intptr_t)lv_obj_get_user_data(row) + 1) % 3;
    lv_obj_set_user_data(row, (void *)(intptr_t)lit);
    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_text_opa(lv_obj_get_child(row, i), i == lit ? LV_OPA_COVER : DOTS_REST, 0);
    }
}

static void dots(lv_obj_t *parent, int size, lv_color_t colour) {
    lv_obj_t *row = st_run(parent, DOTS_GAP);
    lv_obj_set_style_pad_left(row, DOTS_LEFT, 0);
    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_text_opa(st_line(row, "\xe2\x80\xa2", size, colour, 0), i == 0 ? LV_OPA_COVER : DOTS_REST, 0);
    }
    lv_obj_set_user_data(row, (void *)(intptr_t)0);
    st_timer(row, dots_step, DOTS_MS, row);
}

/* Words that end with ST_DOTS: the words alone to out; false for any other */
static bool under_way(const char *words, char *out, size_t len) {
    const size_t n = words ? strlen(words) : 0;
    if (!n || words[n - 1] != ST_DOTS[0]) {
        return false;
    }
    snprintf(out, len, "%.*s", (int)(n - 1), words);
    return true;
}

static int label_width(const char *words, int size) {
    lv_point_t p;
    lv_text_get_size(&p, words, st_font(size), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return p.x;
}

static int dots_width(int size) {
    return DOTS_LEFT + 3 * label_width("\xe2\x80\xa2", size) + 2 * DOTS_GAP;
}

int st_text_width(const char *words, int size) {
    char alone[96];
    return under_way(words, alone, sizeof alone) ? label_width(alone, size) + dots_width(size) : label_width(words, size);
}

lv_obj_t *st_line(lv_obj_t *parent, const char *words, int size, lv_color_t colour, int w) {
    char alone[96];
    if (under_way(words, alone, sizeof alone)) {
        lv_obj_t *run = st_run(parent, 0);
        const int room = w > 0 ? w - dots_width(size) : 0;
        st_line(run, alone, size, colour, room > 0 && label_width(alone, size) > room ? room : 0);
        dots(run, size, colour);
        return run;
    }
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
    /* words longer than the button are cut with "..." inside it, never past its edges: the label may reach them (the
     * boards' "Use this match"), its second line keeps 8 px from each */
    int32_t w = lv_obj_get_style_width(parent, LV_PART_MAIN);
    w = w > 16 && w < 2000 ? w : 0;
    lv_obj_t *l = st_line(c, label, size, colour, st_text_width(label, size) > w ? w : 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (sub && sub[0]) {
        int32_t sw = w ? w - 16 : 0;
        lv_obj_t *s = st_line(c, sub, sub_size, sub_colour, st_text_width(sub, sub_size) > sw ? sw : 0);
        lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_CENTER, 0);
    }
}

lv_obj_t *st_stacked(lv_obj_t *parent, int pad) {
    lv_obj_t *c = column(parent, LV_FLEX_ALIGN_START, 2);
    lv_obj_set_style_pad_hor(c, pad, 0);
    return c;
}

lv_obj_t *st_value_box(lv_obj_t *parent, int x, int y, int w, const char *name, const char *value) {
    lv_obj_t *col = st_stacked(st_box(parent, x, y, w, 96), 20);
    lv_obj_set_style_pad_row(col, 2, 0);
    st_line(col, name, ST_CAP, st_c->caption, w - 40);
    st_line(col, value, ST_VALUE, st_c->ink, w - 40);
    return col;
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

#define SWITCH_W 104
#define SWITCH_H 56
#define KNOB 44

lv_obj_t *st_switch(lv_obj_t *parent, bool on) {
    lv_obj_t *s = st_card(parent, 0, 0, SWITCH_W, SWITCH_H, on ? st_c->accent : st_c->line, false);
    lv_obj_set_style_radius(s, SWITCH_H / 2, 0);
    lv_obj_set_event_bubble(s, true);
    const int in = (SWITCH_H - KNOB) / 2;
    lv_obj_set_style_radius(st_card(s, on ? SWITCH_W - in - KNOB : in, in, KNOB, KNOB, st_c->on, false), KNOB / 2, 0);
    return s;
}

/* A row's right end: a column of lines there, the value and under it its source */
static lv_obj_t *right_column(lv_obj_t *row) {
    lv_obj_t *right = lv_obj_create(row);
    lv_obj_remove_style_all(right);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_clickable(right, false);
    lv_obj_set_event_bubble(right, true);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_row(right, 2, 0);
    return right;
}

lv_obj_t *st_switch_row(lv_obj_t *parent, int x, int y, int w, const char *words, const char *sub, bool on) {
    lv_obj_t *r = st_card(parent, x, y, w, 96, st_c->card, true);
    const int room = w - SWITCH_W - 3 * 20;
    lv_obj_t *col = st_stacked(r, 20);
    st_line(col, words, ST_BODY, st_c->ink, room);
    if (sub && sub[0]) {
        st_line(col, sub, ST_CAP, st_c->caption, room);
    }
    lv_obj_align(st_switch(r, on), LV_ALIGN_RIGHT_MID, -20, 0);
    return r;
}

void st_stepper(lv_obj_t *parent, int x, int y, int value_w, const char *value, int size, void (*step)(void *arg),
                lv_obj_t *keys[2]) {
    for (int i = 0; i < 2; i++) {
        lv_obj_t *b = st_card(parent, x + i * (ST_BUTTON + value_w), y, ST_BUTTON, ST_BUTTON, st_c->card, true);
        st_centred(b, i ? "+" : "\xe2\x88\x92", 40, st_c->ink, NULL, st_c->ink, ST_CAP);
        st_on_tap(b, step, (void *)(intptr_t)(i ? 1 : -1));
        if (keys) {
            keys[i] = b;
        }
    }
    st_centred(st_box(parent, x + ST_BUTTON, y, value_w, ST_BUTTON), value, size, st_c->ink, NULL, st_c->ink, ST_CAP);
}

lv_obj_t *st_back(lv_obj_t *parent, int x, int y) {
    lv_obj_t *b = st_card(parent, x, y, ST_BUTTON, ST_BUTTON, st_c->card, true);
    lv_obj_center(st_icon(b, &st_icon_chevron, st_c->accent));
    return b;
}

uint32_t st_words_hash(uint32_t from, const char *words) {
    uint32_t h = from ? from : 2166136261u;     /* FNV-1a */
    for (; *words; words++) {
        h = (h ^ (uint8_t)*words) * 16777619u;
    }
    return (h ^ 0xFF) * 16777619u;              /* where one ends and the next begins */
}

void st_page_title(lv_obj_t *parent, int x, int y, int w, const char *words, const char *sub, int size) {
    lv_obj_t *b = st_box(parent, x, y, w, ST_BUTTON);
    lv_obj_t *c = column(b, LV_FLEX_ALIGN_START, 0);
    st_line(c, words, size, st_c->ink, w);
    if (sub && sub[0]) {
        st_line(c, sub, ST_CAP, st_c->caption, w);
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

/* A held key: one timer, as one finger holds one key */
static lv_timer_t *s_held_timer;
static lv_obj_t *s_held;
static bool s_held_stepped;                     /* it stepped while held: its release is no tap of its own */

static void held_stop(void) {
    if (s_held_timer) {
        lv_timer_delete(s_held_timer);
        s_held_timer = NULL;
    }
}

static void held_step(lv_timer_t *timer) {
    tap_t *t = lv_timer_get_user_data(timer);
    s_held_stepped = true;
    lv_timer_set_period(timer, ST_KEY_REPEAT_MS);
    t->cb(t->arg);
}

static void held_event(lv_event_t *e) {
    tap_t *t = lv_event_get_user_data(e);
    lv_obj_t *obj = lv_event_get_current_target(e);
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:
        held_stop();
        s_held = obj;
        s_held_stepped = false;
        s_held_timer = lv_timer_create(held_step, ST_KEY_REPEAT_AFTER_MS, t);
        break;
    case LV_EVENT_RELEASED:
        held_stop();
        break;
    case LV_EVENT_PRESS_LOST:                   /* the finger slid off: no tap follows */
        held_stop();
        s_held = NULL;
        break;
    case LV_EVENT_CLICKED: {
        bool stepped = s_held == obj && s_held_stepped;
        s_held = NULL;
        s_held_stepped = false;
        if (!stepped) {
            tap_event(e);
        }
        break;
    }
    case LV_EVENT_DELETE:
        if (s_held == obj) {
            held_stop();
            s_held = NULL;
        }
        lv_free(t);
        break;
    default:
        break;
    }
}

void st_on_tap_held(lv_obj_t *obj, void (*cb)(void *arg), void *arg) {
    tap_t *t = lv_malloc(sizeof *t);
    t->cb = cb;
    t->arg = arg;
    lv_obj_set_clickable(obj, true);
    lv_obj_add_event_cb(obj, held_event, LV_EVENT_ALL, t);
}

uint32_t st_quiet_begin(lv_obj_t *parent) {
    lv_display_t *d = lv_obj_get_display(parent);
    lv_display_enable_invalidation(d, false);
    lv_obj_set_hidden(parent, true);
    lv_display_enable_invalidation(d, true);
    return lv_obj_get_child_count(parent);
}

void st_quiet_end(lv_obj_t *parent, uint32_t from) {
    lv_display_t *d = lv_obj_get_display(parent);
    lv_obj_update_layout(parent);               /* placed while hidden: a move marks where it came from */
    lv_display_enable_invalidation(d, false);
    lv_obj_set_hidden(parent, false);
    lv_display_enable_invalidation(d, true);
    for (uint32_t i = from; i < lv_obj_get_child_count(parent); i++) {
        lv_obj_invalidate(lv_obj_get_child(parent, (int32_t)i));
    }
}

void st_empty(lv_obj_t *obj) {
    lv_obj_t *c;
    while ((c = lv_obj_get_child(obj, 0)) != NULL) {
        lv_obj_delete(c);
    }
}

void st_tap_clear(lv_obj_t *obj) {
    tap_t *t = NULL;
    for (int32_t i = (int32_t)lv_obj_get_event_count(obj) - 1; i >= 0; i--) {
        lv_event_dsc_t *d = lv_obj_get_event_dsc(obj, (uint32_t)i);
        if (lv_event_dsc_get_cb(d) == tap_event) {
            t = lv_event_dsc_get_user_data(d);      /* its click and its delete share one */
            lv_obj_remove_event(obj, (uint32_t)i);
        }
    }
    lv_free(t);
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
    lv_obj_set_clickable(g, false);                 /* words: a touch on them is the button's under them */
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

/* ---- where words and numbers are typed ---------------------------------------------------------------------------- */

#define CURSOR_W 4
#define CURSOR_BLINK_MS 500
#define INPUT_BORDER 4

static void blink(lv_timer_t *t) {
    lv_obj_t *c = lv_timer_get_user_data(t);
    lv_obj_set_style_bg_opa(c, lv_obj_get_style_bg_opa(c, 0) == LV_OPA_COVER ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
}

/* It starts lit, and a key typed makes it again: it never blinks out under the typing */
static lv_obj_t *cursor(lv_obj_t *parent, int size) {
    lv_obj_t *c = st_box(parent, 0, 0, CURSOR_W, size * 6 / 5);
    lv_obj_set_style_bg_color(c, st_c->accent, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, CURSOR_W / 2, 0);
    st_timer(c, blink, CURSOR_BLINK_MS, c);
    return c;
}

lv_obj_t *st_typed(lv_obj_t *parent, const char *value, const char *after, const char *hint, int size, st_typed_t how) {
    lv_obj_t *g = st_run(parent, 3);
    if (value[0]) {
        lv_obj_t *l = st_line(g, value, size, st_c->ink, 0);
        if (how == ST_TYPED_KEPT) {
            lv_obj_set_style_bg_color(l, st_c->current, 0);
            lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
        }
    }
    if (how != ST_TYPED_CLOSED) {
        cursor(g, size);
    }
    if (!value[0] && hint) {
        st_line(g, hint, size, st_c->caption, 0);
    } else if (after && after[0]) {
        st_line(g, after, size, st_c->ink, 0);
    }
    return g;
}

void st_input_look(lv_obj_t *obj, bool open) {
    lv_obj_set_style_bg_color(obj, open ? st_c->panel : st_c->card, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, open ? INPUT_BORDER : 0, 0);
    lv_obj_set_style_border_color(obj, st_c->accent, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
}

const char *st_tail(const char *words, int size, int room, char *out, size_t len) {
    if (st_text_width(words, size) <= room) {
        return words;
    }
    const char *from = words;
    do {
        from++;
        while ((*from & 0xC0) == 0x80) {
            from++;                                 /* not from within a letter */
        }
        snprintf(out, len, "\xe2\x80\xa6%s", from);
    } while (*from && st_text_width(out, size) > room);
    return out;
}

lv_obj_t *st_input_within(lv_obj_t *parent, const char *value, const char *unit, const char *after, int size, bool kept) {
    lv_obj_t *line = st_run(parent, 0), *box = st_run(line, 0);
    st_input_look(box, true);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_pad_hor(box, 8, 0);
    st_typed(box, value, unit, NULL, size, kept ? ST_TYPED_KEPT : ST_TYPED_OPEN);
    if (after && after[0]) {
        st_line(line, after, size, st_c->ink, 0);
    }
    return line;
}

/* An input box and what it was made with: the keys reaching it open it, leaving it close it (st_nav) */
typedef struct {
    st_input_t in;
    char words[6][72];
    int w;
} input_t;

static void input_fill(lv_obj_t *box) {
    const input_t *s = lv_obj_get_user_data(box);
    const st_input_t *in = &s->in;
    const int room = s->w - 2 * 20;
    char cut[96];
    const st_typed_t how = !in->open ? ST_TYPED_CLOSED : in->kept ? ST_TYPED_KEPT : ST_TYPED_OPEN;
    st_empty(box);
    st_input_look(box, in->open);
    const lv_color_t name = in->open ? st_c->accent : in->over ? st_c->caption : st_c->ink;
    if (in->over) {
        lv_obj_t *col = st_stacked(box, 20 - (in->open ? INPUT_BORDER : 0));
        lv_obj_set_style_pad_row(col, 2, 0);
        if (in->refused) {
            st_tag_tight(col, in->refused, ST_CAP);
        } else {
            st_line(col, in->caption, ST_CAP, name, room);
        }
        st_typed(col, st_tail(in->value, ST_VALUE, room, cut, sizeof cut), in->unit, in->hint, ST_VALUE, how);
        return;
    }
    const int edge = 20 - (in->open ? INPUT_BORDER : 0);
    if (!in->caption) {                                 /* words alone, from the left */
        const char *v = st_tail(in->value, ST_BODY, room - (in->sub ? 100 : 0), cut, sizeof cut);
        lv_obj_align(st_typed(box, v, in->unit, in->hint, ST_BODY, how), LV_ALIGN_LEFT_MID, edge, 0);
        if (in->sub) {
            lv_obj_align(st_line(box, in->sub, ST_CAP, st_c->caption, 0), LV_ALIGN_RIGHT_MID, -edge, 0);
        }
        return;
    }
    lv_obj_align(st_line(box, in->caption, ST_BODY, name, 0), LV_ALIGN_LEFT_MID, edge, 0);
    lv_obj_t *right = right_column(box);
    st_typed(right, st_tail(in->value, ST_VALUE, room - st_text_width(in->caption, ST_BODY) - 40, cut, sizeof cut), in->unit,
             in->hint, ST_VALUE, how);
    if (in->sub && in->sub[0]) {
        st_line(right, in->sub, ST_CAP, st_c->caption, 0);
    }
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -edge, 0);
}

static void input_gone(lv_event_t *e) {
    lv_free(lv_event_get_user_data(e));
}

lv_obj_t *st_input(lv_obj_t *parent, int x, int y, int w, int h, const st_input_t *in) {
    lv_obj_t *box = st_card(parent, x, y, w, h, st_c->card, true);
    input_t *s = lv_malloc(sizeof *s);
    s->in = *in;
    s->w = w;
    const char **words[6] = {&s->in.caption, &s->in.value, &s->in.unit, &s->in.hint, &s->in.sub, &s->in.refused};
    for (int i = 0; i < 6; i++) {                       /* its own: the page's are gone once it is made */
        st_copy(s->words[i], sizeof s->words[i], *words[i] ? *words[i] : "");
        *words[i] = *words[i] || i == 1 ? s->words[i] : NULL;
    }
    lv_obj_set_user_data(box, s);
    lv_obj_set_user_flag(box, ST_INPUT_FLAG, true);
    lv_obj_add_event_cb(box, input_gone, LV_EVENT_DELETE, s);
    input_fill(box);
    return box;
}

bool st_input_is(lv_obj_t *obj) {
    return lv_obj_get_user_flag(obj, ST_INPUT_FLAG);
}

void st_input_keys(lv_obj_t *input, bool here) {
    input_t *s = lv_obj_get_user_data(input);
    if (s->in.open != here && !(s->in.open && s->in.held)) {
        s->in.open = here;
        input_fill(input);
    }
}

lv_obj_t *st_field_row(lv_obj_t *parent, int x, int y, int w, int h, const char *caption, const char *value,
                       const char *sub) {
    lv_obj_t *r = st_card(parent, x, y, w, h, st_c->card, true);
    lv_obj_align(st_line(r, caption, ST_BODY, st_c->ink, 0), LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_t *right = right_column(r);
    st_line(right, value, ST_VALUE, st_c->ink, 0);
    if (sub && sub[0]) {
        st_line(right, sub, ST_CAP, st_c->caption, 0);
    }
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -20, 0);
    return r;
}

lv_obj_t *st_choice(lv_obj_t *parent, int x, int y, int w, int h, const char *label, bool picked, int size) {
    lv_obj_t *b = st_card(parent, x, y, w, h, st_c->card, true);
    lv_obj_t *row = st_run(b, 12);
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
