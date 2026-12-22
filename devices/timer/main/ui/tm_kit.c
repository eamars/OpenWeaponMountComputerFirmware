/*
 * The parts the timer's screens are drawn with (tm_kit.h), at the boards' sizes and places.
 */
#include "tm_kit.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "plex_fonts.h"
#include "tm_her.h"
#include "tm_platform.h"

#define HINT_R          198             /* the button words' baseline */
#define HINT_SINK       8               /* LVGL's arc label measures its radius to the line's foot, below the baseline */
#define YELLOW_AT       (-45)           /* the buttons as the case has them: degrees clockwise from 12 o'clock */
#define BLUE_AT         45
#define C_YELLOW        0xFFC21A
#define C_BLUE          0x2F80ED

#define ROW_H           96
#define ROW_GAP         8
#define ROW_Y0          104
#define ROW_MAX         330
#define ROW_PAD         24
#define NAME_LINE       35              /* a row's name in two lines: from one to the next */
#define KEEP_TOP        (HINT_R - 8)    /* above the middle a row keeps clear of the button words */
#define KEEP_ROUND      (TM_ROUND_R - 8)
#define TITLE_Y         64
#define LIST_X          (TM_ROUND_R - ROW_MAX / 2 - 2)
#define PAGES_MAX       8

lv_obj_t *tk_round;
static tk_job_t s_yellow_job;
static tk_job_t s_blue_job;
static tk_page_t s_pages[PAGES_MAX];
static int s_depth;

/* ---- parts ---------------------------------------------------------------------------------------------------------- */

/* Words centred across the round from y, the top of a line lh tall (the boards' CSS line box) */
lv_obj_t *tk_text(int y, const char *words, const lv_font_t *font, uint32_t colour, int lh) {
    lv_obj_t *l = lv_label_create(tk_round);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(l, TM_ROUND_D);
    lv_label_set_text(l, words);
    lv_obj_set_pos(l, 0, y + (lh - lv_font_get_line_height(font)) / 2);
    return l;
}

lv_obj_t *tk_caption(int y, const char *words) {
    return tk_text(y, words, tk_caption_font(), TK_CAPTION, 30);
}

lv_obj_t *tk_body(int y, const char *words) {
    return tk_text(y, words, &plex_32, TK_WHITE, 40);
}

void tk_number(const char *figures, uint32_t colour) {
    tk_text(TM_ROUND_R - TK_NUM / 2 - 4, figures, &plex_140, colour, TK_NUM);
}

/* A word in the number's place, centred as the number is, before there is a number */
void tk_middle(const char *words) {
    tk_text(TM_ROUND_R - 96 / 2 - 4, words, &plex_96, TK_WHITE, 96);
}

/* "Working": three dots after a caption, fading (the boards' 1, 0.55 and 0.25 of the caption's colour) */
void tk_working(int y, const char *words) {
    static const uint8_t STANDARD[3] = {255, 140, 64}, HERS[3] = {255, 200, 150};       /* over her, never too dark */
    const uint8_t *share = tm_her_on() ? HERS : STANDARD;
    const lv_color_t ink = lv_color_hex(TK_CAPTION), ground = lv_color_hex(tk_colour(TK_ROLE_GROUND));
    char line[96];
    int n = snprintf(line, sizeof line, "%s", words);
    for (int i = 0; i < 3 && n < (int)sizeof line; i++) {
        lv_color_t c = lv_color_mix(ink, ground, share[i]);
        n += snprintf(line + n, sizeof line - (size_t)n, " #%02x%02x%02x \xE2\x80\xA2#", c.red, c.green, c.blue);
    }
    lv_obj_t *l = tk_caption(y, line);
    lv_label_set_recolor(l, true);
}

/* Plex, and LVGL's symbols for what it lacks: the bolt, the warning mark */
const lv_font_t *tk_caption_font(void) {
    static lv_font_t f;
    f = plex_24;
    f.fallback = &lv_font_montserrat_24;
    return &f;
}

static const lv_font_t *body_font(void) {
    static lv_font_t f;
    f = plex_32;
    f.fallback = &lv_font_montserrat_24;
    return &f;
}

#define BATTERY_LOW     10

bool tk_battery_low(void) {
    int pct = tm_platform_battery_pct();
    return pct >= 0 && pct < BATTERY_LOW;
}

void tk_battery_words(char *out, size_t size) {
    int pct = tm_platform_battery_pct();
    out[0] = '\0';
    if (pct >= 0) {
        snprintf(out, size, tm_platform_charging() ? "%d%% " LV_SYMBOL_CHARGE : "%d%%", pct);
    }
}

uint32_t tk_battery_key(void) {
    return (uint32_t)(tm_platform_battery_pct() + 1) << 1 | tm_platform_charging();
}

void tk_battery(void) {
    char words[16];
    tk_battery_words(words, sizeof words);
    if (!words[0]) {
        return;
    }
    if (tk_battery_low()) {
        tk_tag_words(16, words);
    } else {
        tk_caption(26, words);
    }
}

static void pill_cb(lv_event_t *e) {
    (void)e;
    tk_open(TK_PAGE_MENU, 0);
}

/* The way into the menu: the timer's name, on a target w wide */
static lv_obj_t *way_in(const char *name, int y, int w, int h) {
    lv_obj_t *p = tk_target(TM_ROUND_R - w / 2, y, w, h, h / 2, pill_cb, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(p, 10, 0);
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_style_text_font(l, &plex_32, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(TK_WHITE), 0);
    lv_label_set_text(l, name);
    static const lv_point_precise_t CHEVRON[] = {{2, 2}, {11, 11}, {20, 2}};
    lv_obj_t *down = lv_line_create(p);
    lv_line_set_points(down, CHEVRON, 3);
    lv_obj_set_style_line_width(down, 3, 0);
    lv_obj_set_style_line_color(down, lv_color_hex(TK_WHITE), 0);
    lv_obj_set_style_line_rounded(down, true, 0);
    lv_obj_set_style_translate_y(down, 2, 0);
    return p;
}

void tk_pill(const char *name) {
    way_in(name, TK_PILL_Y, 220, 96);
}

/* 48 px tall over her hair, taking a finger as tall as a row */
void tk_name_tag(const char *name) {
    lv_point_t size;
    lv_text_get_size(&size, name, &plex_32, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_obj_set_ext_click_area(way_in(name, 62, (int)size.x + 70, 48), 24);
}

/* The board's degrees (clockwise from 12) as LVGL's (clockwise from 3 o'clock) */
static int32_t lv_deg(int at) {
    return (at + 270 + 360) % 360;
}

lv_obj_t *tk_arc(int r, int width, int from, int to, uint32_t colour, bool rounded) {
    lv_obj_t *a = lv_arc_create(tk_round);
    lv_obj_remove_style_all(a);
    lv_obj_set_size(a, 2 * r + width, 2 * r + width);
    lv_obj_center(a);
    bool whole = to - from >= 360;          /* a whole ring: LVGL's 270 to 270 would draw nothing */
    lv_arc_set_bg_angles(a, whole ? 0 : lv_deg(from), whole ? 360 : lv_deg(to));
    lv_arc_set_angles(a, whole ? 0 : lv_deg(from), whole ? 360 : lv_deg(to));
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, lv_color_hex(colour), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(a, rounded, LV_PART_MAIN);
    lv_obj_set_clickable(a, false);
    return a;
}

/* The word along the rim beside a button, in `parent`, whose corner is at x, y of the round */
static lv_obj_t *rim_word(lv_obj_t *parent, int x, int y, int at, const char *words) {
    lv_obj_t *l = lv_arclabel_create(parent);
    lv_obj_set_size(l, TM_ROUND_D, TM_ROUND_D);
    lv_obj_set_pos(l, -x, -y);
    lv_obj_set_style_text_font(l, &plex_32, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(TK_WHITE), 0);
    lv_arclabel_set_text(l, words);
    lv_arclabel_set_radius(l, HINT_R - HINT_SINK);
    lv_arclabel_set_angle_start(l, lv_deg(at - 42));
    lv_arclabel_set_angle_size(l, 84);
    lv_arclabel_set_dir(l, LV_ARCLABEL_DIR_CLOCKWISE);
    lv_arclabel_set_text_horizontal_align(l, LV_ARCLABEL_TEXT_ALIGN_CENTER);
    lv_obj_set_clickable(l, false);
    return l;
}

/* A word along the rim is slow to draw, each letter turned (5 ms of every frame a list moves in): it is drawn once, as a
 * picture of where it is and is not, and again only when the word changes. One beside each button */
#define WORD_SIDE       212             /* a quarter of the round holds it */

typedef struct {
    char words[24];
    uint8_t *mask;
    lv_image_dsc_t picture;
} rim_t;

static bool picture_take(rim_t *r, int x, int y, int at, const char *words) {
    if (r->mask && strcmp(r->words, words) == 0) {
        return true;
    }
    if (!r->mask) {
        r->mask = lv_malloc(WORD_SIDE * WORD_SIDE);
    }
    lv_obj_t *box = lv_obj_create(tk_round);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, WORD_SIDE, WORD_SIDE);
    lv_obj_set_scrollable(box, false);
    rim_word(box, x, y, at, words);
    lv_draw_buf_t *drawn = r->mask ? lv_snapshot_take(box, LV_COLOR_FORMAT_ARGB8888) : NULL;
    lv_obj_delete(box);
    if (!drawn) {
        r->words[0] = '\0';
        return false;
    }
    for (int row = 0; row < WORD_SIDE; row++) {
        const lv_color32_t *from = (const lv_color32_t *)(drawn->data + (uint32_t)row * drawn->header.stride);
        for (int k = 0; k < WORD_SIDE; k++) {
            r->mask[row * WORD_SIDE + k] = from[k].alpha;
        }
    }
    lv_draw_buf_destroy(drawn);
    snprintf(r->words, sizeof r->words, "%s", words);
    r->picture = (lv_image_dsc_t){
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = WORD_SIDE, .h = WORD_SIDE,
                   .stride = WORD_SIDE},
        .data_size = WORD_SIDE * WORD_SIDE,
        .data = r->mask,
    };
    return true;
}

/* A button's job beside it: a short arc of its colour on the rim, its word along the rim inside */
static void hint(int at, uint32_t colour, const char *words) {
    static rim_t rims[2];               /* yellow's, on the left, and blue's */
    tk_arc(TM_ROUND_R - 5, 7, at - 13, at + 13, colour, true);
    const int x = at < 0 ? TM_ROUND_R - WORD_SIDE : TM_ROUND_R, y = TM_ROUND_R - WORD_SIDE;
    rim_t *r = &rims[at > 0];
    if (!picture_take(r, x, y, at, words)) {
        rim_word(tk_round, 0, 0, at, words);
        return;
    }
    lv_obj_t *l = lv_image_create(tk_round);
    lv_image_set_src(l, &r->picture);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_style_image_recolor(l, lv_color_hex(TK_WHITE), 0);
    lv_obj_set_clickable(l, false);
}

void tk_hints(const char *yellow, tk_job_t yellow_job, const char *blue, tk_job_t blue_job) {
    s_yellow_job = yellow ? yellow_job : TK_JOB_NONE;
    s_blue_job = blue ? blue_job : TK_JOB_NONE;
    if (yellow) {
        hint(YELLOW_AT, C_YELLOW, yellow);
    }
    if (blue) {
        hint(BLUE_AT, C_BLUE, blue);
    }
}

tk_job_t tk_job(tm_button_t button) {
    return button == TM_BUTTON_BLUE ? s_blue_job : s_yellow_job;
}

/* A "look here" tag behind the number's figures (PRS's last 10 s) */
void tk_figures_tag(void) {
    lv_obj_t *t = lv_obj_create(tk_round);
    lv_obj_remove_style_all(t);
    lv_obj_set_size(t, 300, 128);
    lv_obj_set_pos(t, TM_ROUND_R - 150, 232 - 64);
    lv_obj_set_style_radius(t, 26, 0);
    lv_obj_set_style_bg_color(t, lv_color_hex(TK_TAG), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
}

/* Words in a tag, centred at y */
lv_obj_t *tk_tag_words(int y, const char *words) {
    lv_obj_t *t = lv_label_create(tk_round);
    lv_obj_set_style_text_font(t, body_font(), 0);
    lv_obj_set_style_text_color(t, lv_color_hex(TK_WHITE), 0);
    lv_obj_set_style_bg_color(t, lv_color_hex(TK_TAG), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(t, 10, 0);
    lv_obj_set_style_pad_hor(t, 12, 0);
    lv_obj_set_style_pad_ver(t, 2, 0);
    lv_label_set_text(t, words);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, y);
    return t;
}

void tk_caption_tag(int y, const char *words, const char *tag) {
    lv_obj_t *line = lv_obj_create(tk_round);
    lv_obj_remove_style_all(line);
    lv_obj_set_size(line, TM_ROUND_D, LV_SIZE_CONTENT);
    lv_obj_set_pos(line, 0, y);
    lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(line, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(line, 14, 0);
    lv_obj_set_clickable(line, false);
    lv_obj_t *t = lv_label_create(line);
    lv_obj_set_style_text_font(t, tk_caption_font(), 0);
    lv_obj_set_style_text_color(t, lv_color_hex(TK_CAPTION), 0);
    lv_label_set_text(t, words);
    lv_obj_set_parent(tk_tag_words(0, tag), line);
}

void tk_mmss(char *out, size_t size, uint32_t ms, bool tenths) {
    uint32_t s = ms / 1000;
    if (tenths) {
        snprintf(out, size, "%u:%02u.%u", (unsigned)(s / 60), (unsigned)(s % 60), (unsigned)(ms % 1000 / 100));
    } else {
        snprintf(out, size, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
    }
}

void tk_seconds(char *out, size_t size, uint32_t ms) {
    snprintf(out, size, "%u.%02u", (unsigned)(ms / 1000), (unsigned)(ms % 1000 / 10));
}

/* ---- a page's parts ------------------------------------------------------------------------------------------------- */

void tk_title(const char *words) {
    tk_text(TITLE_Y, words, &plex_24, TK_CAPTION, 30);
}

void tk_fit(int y, int h, int *x, int *w) {
    float half = ROW_MAX / 2.0f;
    const int edges[2] = {y, y + h};
    for (int i = 0; i < 2; i++) {
        int dy = edges[i] - TM_ROUND_R;
        int limit = dy < 0 ? KEEP_TOP : KEEP_ROUND;
        if (dy * dy < limit * limit) {
            float room = sqrtf((float)(limit * limit - dy * dy)) + 5.0f;
            half = room < half ? room : half;
        }
    }
    *w = 2 * (int)half;
    *x = TM_ROUND_R - *w / 2;
}

lv_obj_t *tk_target(int x, int y, int w, int h, int radius, lv_event_cb_t cb, intptr_t user) {
    lv_obj_t *t = lv_obj_create(tk_round);
    lv_obj_remove_style_all(t);
    lv_obj_set_size(t, w, h);
    lv_obj_set_pos(t, x, y);
    lv_obj_set_style_radius(t, radius, 0);
    lv_obj_set_style_bg_color(t, lv_color_hex(TK_GREY), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(t, lv_color_hex(tk_colour(TK_ROLE_PRESSED)), LV_STATE_PRESSED);
    lv_obj_set_scrollable(t, false);
    if (cb) {
        lv_obj_add_event_cb(t, cb, LV_EVENT_CLICKED, (void *)user);
    }
    return t;
}

/* ---- a list -------------------------------------------------------------------------------------------------------- */

#define ROW_PITCH       (ROW_H + ROW_GAP)

static lv_obj_t *s_list;                /* the list being made */
static lv_obj_t *s_shown;               /* the list on the screen */
static tk_page_t *s_list_page;
static int s_list_total;
static lv_obj_t *s_mark;                /* the scroll mark's bright part */

/* The rows move past their three places at rest, a little beyond the first and the last. Between two places a row's width goes from the one's to
 * the other's; past the first or the last it narrows a little and fades, so it is gone where the list ends, and
 * nothing cuts it. The list is no larger than what can be seen of it: a scroll draws all of it again, every frame */
#define LEAVE_NARROW    0.12f           /* of its width, a whole place away */
#define FADE            44              /* px of the way out in which it fades: no row is seen past it */

static void place(int y, int *w, lv_opa_t *opa) {
    static int rest[TK_ROWS];           /* each place's width */
    if (!rest[0]) {
        for (int k = 0; k < TK_ROWS; k++) {
            int x;
            tk_fit(ROW_Y0 + k * ROW_PITCH, ROW_H, &x, &rest[k]);
        }
    }
    const float at = (float)(y - ROW_Y0) / ROW_PITCH, last = TK_ROWS - 1;
    const float out = at < 0 ? -at : at > last ? at - last : 0;
    float width;
    if (out > 0) {
        width = (float)rest[at < 0 ? 0 : TK_ROWS - 1] * (1.0f - LEAVE_NARROW * (out < 1.0f ? out : 1.0f));
    } else {
        const int k = at < last ? (int)at : TK_ROWS - 2;
        width = (float)rest[k] + (float)(rest[k + 1] - rest[k]) * (at - (float)k);
    }
    const float faded = out * ROW_PITCH / FADE;
    *w = 2 * (int)(width / 2.0f);
    *opa = faded >= 1.0f ? LV_OPA_TRANSP : (lv_opa_t)(LV_OPA_COVER * (1.0f - faded));
}

static void list_fit(lv_obj_t *list, int scroll_y) {
    uint32_t n = lv_obj_get_child_count(list);
    for (uint32_t k = 0; k < n; k++) {
        int w;
        lv_opa_t opa;
        place(ROW_Y0 + (int)k * ROW_PITCH - scroll_y, &w, &opa);
        lv_obj_t *row = lv_obj_get_child(list, (int32_t)k);
        if (lv_obj_get_width(row) != w || lv_obj_get_x(row) != TM_ROUND_R - w / 2 - LIST_X) {
            lv_obj_set_x(row, TM_ROUND_R - w / 2 - LIST_X);
            lv_obj_set_width(row, w);
        }
        if (lv_obj_get_style_opa(row, LV_PART_MAIN) != opa) {
            lv_obj_set_style_opa(row, opa, 0);
            lv_obj_set_clickable(row, opa != LV_OPA_TRANSP);    /* what is not seen takes no finger */
        }
    }
}

static void mark_set(int scroll_y) {
    if (!s_mark) {
        return;
    }
    const int span = 40, a0 = 90 - span / 2;
    int top = s_list_total * ROW_PITCH;
    int from = a0 + span * scroll_y / top, to = a0 + span * (scroll_y + TK_ROWS * ROW_PITCH) / top;
    from = from < a0 ? a0 : from;
    to = to > a0 + span ? a0 + span : to;
    lv_arc_set_bg_angles(s_mark, (uint32_t)lv_deg(from), (uint32_t)lv_deg(to));      /* what tk_arc draws */
}

static void list_scrolling_cb(lv_event_t *e) {
    lv_obj_t *list = lv_event_get_target_obj(e);
    if (list != s_shown) {
        return;
    }
    int y = lv_obj_get_scroll_y(list);
    list_fit(list, y);
    mark_set(y);
}

static void list_scrolled_cb(lv_event_t *e) {
    lv_obj_t *list = lv_event_get_target_obj(e);
    if (list != s_shown || !s_list_page) {
        return;
    }
    int first = (lv_obj_get_scroll_y(list) + ROW_PITCH / 2) / ROW_PITCH;
    int last_first = s_list_total > TK_ROWS ? s_list_total - TK_ROWS : 0;
    first = first < 0 ? 0 : first > last_first ? last_first : first;
    s_list_page->first = first;
}

void tk_list_begin(tk_page_t *page, int total) {
    s_list_total = total;
    s_list_page = page;
    int last_first = total > TK_ROWS ? total - TK_ROWS : 0;
    page->first = page->first < 0 ? 0 : page->first > last_first ? last_first : page->first;
    s_list = lv_obj_create(tk_round);
    lv_obj_remove_style_all(s_list);
    lv_obj_set_pos(s_list, LIST_X, ROW_Y0 - FADE);
    lv_obj_set_size(s_list, 2 * (TM_ROUND_R - LIST_X), TK_ROWS * ROW_PITCH - ROW_GAP + 2 * FADE);
    lv_obj_set_ext_click_area(s_list, LIST_X);              /* a finger beside the rows scrolls them too */
    lv_obj_set_style_pad_ver(s_list, FADE, 0);              /* a row comes to rest in the first place */
    lv_obj_move_background(s_list);                         /* the title stays over a row that leaves */
    lv_obj_set_event_bubble(s_list, true);                  /* a tap beside the rows is hers */
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(s_list, LV_SCROLL_SNAP_START);
    lv_obj_set_scrollbar_mode(s_list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_event_cb(s_list, list_scrolling_cb, LV_EVENT_SCROLL, NULL);
    lv_obj_add_event_cb(s_list, list_scrolled_cb, LV_EVENT_SCROLL_END, NULL);
}

void tk_list_end(void) {
    s_mark = NULL;
    if (s_list_total > TK_ROWS) {           /* where the list is: an arc at 3 o'clock, the part shown brighter */
        const int span = 40, a0 = 90 - span / 2;
        tk_arc(TM_ROUND_R - 12, 6, a0, a0 + span, tk_colour(TK_ROLE_MARK_BACK), true);
        s_mark = tk_arc(TM_ROUND_R - 12, 6, a0, a0 + span, TK_CAPTION, true);
    }
    int last_first = s_list_total > TK_ROWS ? s_list_total - TK_ROWS : 0;
    uint32_t n = lv_obj_get_child_count(s_list);
    for (uint32_t k = (uint32_t)last_first + 1; k < n; k++) {     /* the last screen is the last three rows */
        lv_obj_set_snappable(lv_obj_get_child(s_list, (int32_t)k), false);
    }
    lv_obj_update_layout(s_list);
    s_shown = s_list;
    s_list = NULL;
    lv_obj_scroll_to_y(s_shown, s_list_page->first * ROW_PITCH, LV_ANIM_OFF);
    list_fit(s_shown, s_list_page->first * ROW_PITCH);
    mark_set(s_list_page->first * ROW_PITCH);
}

lv_obj_t *tk_row(int i, lv_event_cb_t cb, intptr_t user) {
    if (s_list) {                           /* a list's row: placed at its own pitch, fitted when shown */
        lv_obj_t *row = tk_target(0, i * ROW_PITCH, ROW_MAX, ROW_H, 22, cb, user);
        lv_obj_set_parent(row, s_list);
        return row;
    }
    int y = ROW_Y0 + i * ROW_PITCH;
    int x, w;
    tk_fit(y, ROW_H, &x, &w);
    return tk_target(x, y, w, ROW_H, 22, cb, user);
}

/* Lines stacked in a row, left, from its padding (the boards' sb.stacked) */
static lv_obj_t *stacked(lv_obj_t *row) {
    lv_obj_t *c = lv_obj_create(row);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_pad_hor(c, ROW_PAD, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_clickable(c, false);
    return c;
}

static lv_obj_t *line(lv_obj_t *parent, const char *words, const lv_font_t *font, uint32_t colour) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_label_set_text(l, words);
    return l;
}

/* A row's look: its ground, the label's colour over a value, and its words' */
static lv_obj_t *look(lv_obj_t *row, const char *label, const char *value, uint32_t ground, uint32_t caption,
                      uint32_t ink) {
    lv_obj_set_style_bg_color(row, lv_color_hex(ground), 0);
    lv_obj_t *c = stacked(row);
    if (value) {
        line(c, label, &plex_24, caption);
        lv_obj_t *v = line(c, value, &plex_32, ink);
        lv_obj_set_width(v, lv_pct(100));               /* longer than the row (a build's version): dots */
        lv_obj_set_height(v, lv_font_get_line_height(&plex_32));
        lv_label_set_long_mode(v, LV_LABEL_LONG_MODE_DOTS);
    } else {
        lv_obj_t *l = line(c, label, body_font(), ink);
        lv_obj_set_style_text_line_space(l, NAME_LINE - lv_font_get_line_height(&plex_32), 0);
    }
    return row;
}

lv_obj_t *tk_list_row(int i, const char *label, const char *value, lv_event_cb_t cb, intptr_t user) {
    return look(tk_row(i, cb, user), label, value, TK_GREY, TK_CAPTION, TK_WHITE);
}

lv_obj_t *tk_action_row(int i, const char *label, const char *value, lv_event_cb_t cb, intptr_t user) {
    const uint32_t ink = tk_colour(TK_ROLE_ACTION_INK);
    return look(tk_row(i, cb, user), label, value, tk_colour(TK_ROLE_ACTION), ink, ink);
}

lv_obj_t *tk_danger_row(int i, const char *label, lv_event_cb_t cb, intptr_t user) {
    return look(tk_row(i, cb, user), label, NULL, TK_DANGER, TK_WHITE, TK_WHITE);
}

lv_obj_t *tk_danger_target(int y, const char *label, lv_event_cb_t cb, intptr_t user) {
    int x, w;
    tk_fit(y, ROW_H, &x, &w);
    return look(tk_target(x, y, w, ROW_H, 22, cb, user), label, NULL, TK_DANGER, TK_WHITE, TK_WHITE);
}

#define SWITCH_W        58
#define SWITCH_H        34
#define KNOB            26

lv_obj_t *tk_switch_row(int i, const char *label, const char *value, bool on, bool careful, lv_event_cb_t cb) {
    char words[48];
    snprintf(words, sizeof words, careful ? "%s " LV_SYMBOL_WARNING : "%s", label);
    lv_obj_t *row = look(tk_row(i, cb, 0), words, value, TK_GREY, TK_CAPTION, TK_WHITE);
    lv_obj_t *track = lv_obj_create(row);
    lv_obj_remove_style_all(track);
    lv_obj_set_size(track, SWITCH_W, SWITCH_H);
    lv_obj_align(track, LV_ALIGN_RIGHT_MID, -ROW_PAD, 0);
    lv_obj_set_style_radius(track, SWITCH_H / 2, 0);
    lv_obj_set_style_bg_color(track, lv_color_hex(tk_colour(on ? TK_ROLE_ACTION : TK_ROLE_SWITCH_OFF)), 0);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
    lv_obj_set_clickable(track, false);
    lv_obj_t *knob = lv_obj_create(track);
    lv_obj_remove_style_all(knob);
    lv_obj_set_size(knob, KNOB, KNOB);
    lv_obj_align(knob, on ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, on ? -4 : 4, 0);
    lv_obj_set_style_radius(knob, KNOB / 2, 0);
    lv_obj_set_style_bg_color(knob, lv_color_hex(on ? tk_colour(TK_ROLE_ACTION_INK) : TK_WHITE), 0);
    lv_obj_set_style_bg_opa(knob, LV_OPA_COVER, 0);
    lv_obj_set_clickable(knob, false);
    return row;
}

lv_obj_t *tk_choice_row(int i, const char *words, const char *sub, bool tick, lv_event_cb_t cb, intptr_t user) {
    lv_obj_t *row = tk_row(i, cb, user);
    lv_obj_t *c = stacked(row);
    lv_obj_t *top = lv_obj_create(c);
    lv_obj_remove_style_all(top);
    lv_obj_set_size(top, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(top, 10, 0);
    lv_obj_set_clickable(top, false);
    line(top, words, &plex_32, TK_WHITE);
    if (tick) {
        static const lv_point_precise_t TICK[] = {{2, 11}, {8, 17}, {20, 4}};
        lv_obj_t *t = lv_line_create(top);
        lv_line_set_points(t, TICK, 3);
        lv_obj_set_style_line_width(t, 3, 0);
        lv_obj_set_style_line_color(t, lv_color_hex(TK_WHITE), 0);
        lv_obj_set_style_line_rounded(t, true, 0);
    }
    if (sub) {
        line(c, sub, &plex_24, TK_CAPTION);
    }
    return row;
}


/* ---- the pages ------------------------------------------------------------------------------------------------------ */

static bool s_rebuild_due;

/* Pages change from a target's own click: the screen is built again on LVGL's next pass, not under the click */
static void rebuild_async(void *arg) {
    (void)arg;
    s_rebuild_due = false;
    tk_rebuild();
}

void tk_rebuild_soon(void) {
    if (!s_rebuild_due) {
        s_rebuild_due = true;
        lv_async_call(rebuild_async, NULL);
    }
}

tk_page_t *tk_page(void) {
    return s_depth ? &s_pages[s_depth - 1] : NULL;
}

void tk_open(tk_page_id_t id, int arg) {
    if (s_depth >= PAGES_MAX) {
        return;
    }
    s_pages[s_depth++] = (tk_page_t){.id = id, .arg = arg};
    tk_rebuild_soon();
}

void tk_back(void) {
    if (s_depth) {
        s_depth--;
    }
    tk_rebuild_soon();
}

void tk_close_all(void) {
    s_depth = 0;
    tk_rebuild_soon();
}
