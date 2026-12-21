/*
 * The timer's face in the Standard skin (ADR-036): one layout for every timer, as the boards draw it
 * (boards/timer_boards.py). The battery at the top where a run can start; a caption at 124; the one number in the middle,
 * its figures centred on the round's centre (or a word in its place before there is one); one line under it at 298;
 * the timer's name at the foot, which opens its menu; each button's job on the rim beside it, in an arc of its colour.
 * The face is built again whenever the run changes: a screen holds a dozen parts at most.
 */
#include "tm_ui.h"

#include <stdio.h>

#include "lvgl.h"
#include "plex_fonts.h"
#include "tm_platform.h"
#include "tm_run.h"

/* The boards' type: captions 24, words acted on 32, the number 140 */
#define CAP_Y           124
#define LINE_Y          298
#define PILL_Y          348
#define NUM             140
#define HINT_R          198             /* the button words' baseline */
#define HINT_SINK       8               /* LVGL's arc label measures its radius to the line's foot, below the baseline */
#define RING_R          172             /* the PRS time ring, its stroke 14 */

/* The buttons as the case has them: degrees clockwise from 12 o'clock */
#define YELLOW_AT       (-45)
#define BLUE_AT         45

#define C_WHITE         0xFFFFFF
#define C_CAPTION       0xBDBDBD
#define C_GREY          0x424242        /* a target's ground */
#define C_TAG           0x6B5000        /* look here */
#define C_RING_BACK     0x2C2C30
#define C_YELLOW        0xFFC21A
#define C_BLUE          0x2F80ED

static lv_obj_t *s_round;

/* ---- the parts ------------------------------------------------------------------------------------------------------ */

/* Words centred across the round from y, the top of a line lh tall (the boards' CSS line box) */
static lv_obj_t *text(int y, const char *words, const lv_font_t *font, uint32_t colour, int lh) {
    lv_obj_t *l = lv_label_create(s_round);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(l, TM_ROUND_D);
    lv_label_set_text(l, words);
    lv_obj_set_pos(l, 0, y + (lh - lv_font_get_line_height(font)) / 2);
    return l;
}

static lv_obj_t *caption(int y, const char *words) {
    return text(y, words, &plex_24, C_CAPTION, 30);
}

static lv_obj_t *body(int y, const char *words) {
    return text(y, words, &plex_32, C_WHITE, 40);
}

static void number(const char *figures, uint32_t colour) {
    text(TM_ROUND_R - NUM / 2 - 4, figures, &plex_140, colour, NUM);
}

/* A word in the number's place, centred as the number is, before there is a number */
static void middle(const char *words) {
    text(TM_ROUND_R - 96 / 2 - 4, words, &plex_96, C_WHITE, 96);
}

/* "Working": three dots after a caption, fading (the boards' 1, 0.55 and 0.25 of the caption's colour) */
static void working(int y, const char *words) {
    char line[96];
    snprintf(line, sizeof line, "%s #bdbdbd \xE2\x80\xA2# #686868 \xE2\x80\xA2# #2f2f2f \xE2\x80\xA2#", words);
    lv_obj_t *l = caption(y, line);
    lv_label_set_recolor(l, true);
}

static void battery(void) {
    int pct = tm_platform_battery_pct();
    if (pct >= 0) {
        char words[16];
        snprintf(words, sizeof words, "%d%%", pct);
        caption(26, words);
    }
}

/* The way into the menu: the timer's name at the foot, a target 220 x 96 */
static void pill(const char *name) {
    lv_obj_t *p = lv_obj_create(s_round);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, 220, 96);
    lv_obj_set_pos(p, TM_ROUND_R - 110, PILL_Y);
    lv_obj_set_style_radius(p, 48, 0);
    lv_obj_set_style_bg_color(p, lv_color_hex(C_GREY), 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(p, 10, 0);
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_style_text_font(l, &plex_32, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_label_set_text(l, name);
    static const lv_point_precise_t CHEVRON[] = {{2, 2}, {11, 11}, {20, 2}};
    lv_obj_t *down = lv_line_create(p);
    lv_line_set_points(down, CHEVRON, 3);
    lv_obj_set_style_line_width(down, 3, 0);
    lv_obj_set_style_line_color(down, lv_color_white(), 0);
    lv_obj_set_style_line_rounded(down, true, 0);
    lv_obj_set_style_translate_y(down, 2, 0);
}

/* The board's degrees (clockwise from 12) as LVGL's (clockwise from 3 o'clock) */
static int32_t lv_deg(int at) {
    return (at + 270) % 360;
}

static lv_obj_t *arc(int r, int width, int from, int to, uint32_t colour, bool rounded) {
    lv_obj_t *a = lv_arc_create(s_round);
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

/* A button's job beside it: a short arc of its colour on the rim, its word along the rim inside */
static void hint(int at, uint32_t colour, const char *words) {
    arc(TM_ROUND_R - 5, 7, at - 13, at + 13, colour, true);
    lv_obj_t *l = lv_arclabel_create(s_round);
    lv_obj_set_size(l, TM_ROUND_D, TM_ROUND_D);
    lv_obj_set_pos(l, 0, 0);
    lv_obj_set_style_text_font(l, &plex_32, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_arclabel_set_text(l, words);
    lv_arclabel_set_radius(l, HINT_R - HINT_SINK);
    lv_arclabel_set_angle_start(l, lv_deg(at - 42));
    lv_arclabel_set_angle_size(l, 84);
    lv_arclabel_set_dir(l, LV_ARCLABEL_DIR_CLOCKWISE);
    lv_arclabel_set_text_horizontal_align(l, LV_ARCLABEL_TEXT_ALIGN_CENTER);
    lv_obj_set_clickable(l, false);
}

static void hints(const char *yellow, const char *blue) {
    if (yellow) {
        hint(YELLOW_AT, C_YELLOW, yellow);
    }
    if (blue) {
        hint(BLUE_AT, C_BLUE, blue);
    }
}

/* A "look here" tag behind the number's figures (PRS's last 10 s) */
static void figures_tag(void) {
    lv_obj_t *t = lv_obj_create(s_round);
    lv_obj_remove_style_all(t);
    lv_obj_set_size(t, 300, 128);
    lv_obj_set_pos(t, TM_ROUND_R - 150, 232 - 64);
    lv_obj_set_style_radius(t, 26, 0);
    lv_obj_set_style_bg_color(t, lv_color_hex(C_TAG), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
}

/* Words in a tag, centred at y */
static lv_obj_t *tag_words(int y, const char *words) {
    lv_obj_t *t = lv_label_create(s_round);
    lv_obj_set_style_text_font(t, &plex_32, 0);
    lv_obj_set_style_text_color(t, lv_color_white(), 0);
    lv_obj_set_style_bg_color(t, lv_color_hex(C_TAG), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(t, 10, 0);
    lv_obj_set_style_pad_hor(t, 12, 0);
    lv_obj_set_style_pad_ver(t, 2, 0);
    lv_label_set_text(t, words);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, y);
    return t;
}

static void mmss(char *out, size_t size, uint32_t ms, bool tenths) {
    uint32_t s = ms / 1000;
    if (tenths) {
        snprintf(out, size, "%u:%02u.%u", (unsigned)(s / 60), (unsigned)(s % 60), (unsigned)(ms % 1000 / 100));
    } else {
        snprintf(out, size, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
    }
}

static void seconds(char *out, size_t size, uint32_t ms) {
    snprintf(out, size, "%u.%02u", (unsigned)(ms / 1000), (unsigned)(ms % 1000 / 10));
}

/* ---- IPSC (board 36.2) ---------------------------------------------------------------------------------------------- */

static void ipsc(const tm_run_t *r) {
    char a[64], b[16];
    if (r->state == TM_STATE_STANDBY) {
        text(TM_ROUND_R - 40, "Standby", &plex_64, C_WHITE, 80);
        working(LINE_Y, "the beep in 1 to 4 s");
        hints(NULL, "Cancel");
        return;
    }
    if (r->state == TM_STATE_RUNNING) {
        working(CAP_Y, "Listening");
        if (r->shots) {
            uint32_t last = r->shot[r->shots - 1].at_ms;
            uint32_t split = r->shots > 1 ? last - r->shot[r->shots - 2].at_ms : last;
            seconds(a, sizeof a, last);
            number(a, C_WHITE);
            seconds(b, sizeof b, split);
            snprintf(a, sizeof a, "%u shot%s \xC2\xB7 split %s", (unsigned)r->shots, r->shots == 1 ? "" : "s", b);
            body(LINE_Y, a);
        } else {
            number("0.00", C_CAPTION);
        }
        hints(NULL, "Stop");
        return;
    }
    battery();
    pill("IPSC");
    if (!r->has_result) {
        caption(CAP_Y, "IPSC");
        middle("Ready");
        caption(LINE_Y, "the beep 1 to 4 s after Start");
        hints(NULL, "Start");
        return;
    }
    snprintf(a, sizeof a, "String %u%s", (unsigned)r->string_no, r->kept ? ", kept" : "");
    caption(CAP_Y, a);
    if (r->shots == 0) {
        tag_words(TM_ROUND_R - 22, "No shots heard");
        hints("Microphone", "Start");
        return;
    }
    seconds(a, sizeof a, r->elapsed_ms);
    number(a, C_WHITE);
    seconds(b, sizeof b, r->shot[0].at_ms);
    if (r->cut_short) {
        snprintf(a, sizeof a, "%u shot%s, then a restart", (unsigned)r->shots, r->shots == 1 ? "" : "s");
    } else {
        snprintf(a, sizeof a, "%u shot%s \xC2\xB7 first %s", (unsigned)r->shots, r->shots == 1 ? "" : "s", b);
    }
    body(LINE_Y, a);
    hints("Review", "Start");
}

/* ---- PRS (board 36.3) ----------------------------------------------------------------------------------------------- */

static void prs(const tm_run_t *r) {
    char a[64], b[16];
    if (r->state == TM_STATE_STANDBY) {
        text(TM_ROUND_R - 40, "Standby", &plex_64, C_WHITE, 80);
        working(LINE_Y, "the beep in 1 to 3 s");
        hints(NULL, "Cancel");
        return;
    }
    uint32_t hits = 0, late = 0;
    for (uint32_t i = 0; i < r->shots; i++) {
        hits += r->shot[i].hit && !r->shot[i].late;
        late += r->shot[i].late;
    }
    if (r->state == TM_STATE_RUNNING) {
        uint32_t left = r->elapsed_ms < r->stage_ms ? r->stage_ms - r->elapsed_ms : 0;
        arc(RING_R, 14, 0, 360, C_RING_BACK, false);
        if (left) {
            arc(RING_R, 14, 0, (int)((uint64_t)360 * left / r->stage_ms), C_WHITE, true);
        }
        caption(CAP_Y, "time left");
        if (left <= 10000) {
            figures_tag();
        }
        mmss(a, sizeof a, left + 999, false);          /* 0:00 only at Time */
        number(a, C_WHITE);
        snprintf(a, sizeof a, "%u shot%s \xC2\xB7 %u hit%s", (unsigned)r->shots, r->shots == 1 ? "" : "s",
                 (unsigned)hits, hits == 1 ? "" : "s");
        body(LINE_Y, a);
        hints("Hit", "Hold to stop");
        return;
    }
    battery();
    pill("PRS");
    if (!r->has_result) {
        caption(CAP_Y, "Stage time");
        mmss(a, sizeof a, r->stage_ms, false);
        number(a, C_WHITE);
        caption(LINE_Y, "warns at 30 s and 10 s left");
        hints(NULL, "Start");
        return;
    }
    if (late) {                                 /* "Time" and the late shots' tag on one line */
        lv_obj_t *line = lv_obj_create(s_round);
        lv_obj_remove_style_all(line);
        lv_obj_set_size(line, TM_ROUND_D, LV_SIZE_CONTENT);
        lv_obj_set_pos(line, 0, CAP_Y - 10);
        lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(line, 14, 0);
        lv_obj_t *t = lv_label_create(line);
        lv_obj_set_style_text_font(t, &plex_24, 0);
        lv_obj_set_style_text_color(t, lv_color_hex(C_CAPTION), 0);
        lv_label_set_text(t, "Time");
        snprintf(b, sizeof b, "%u late", (unsigned)late);
        lv_obj_set_parent(tag_words(0, b), line);
    } else {
        caption(CAP_Y, r->cut_short ? "Kept" : r->kept ? "Time, kept" : "Time");
    }
    snprintf(a, sizeof a, "%u", (unsigned)hits);
    number(a, C_WHITE);
    uint32_t in_time = r->shots - late;
    uint32_t last = in_time ? r->shot[in_time - 1].at_ms : 0;
    mmss(b, sizeof b, last, true);
    if (r->cut_short) {
        snprintf(a, sizeof a, "hits of %u, then a restart", (unsigned)in_time);
    } else {
        snprintf(a, sizeof a, "hits of %u \xC2\xB7 last %s", (unsigned)in_time, b);
    }
    body(LINE_Y, a);
    hints("Review", "Start");
}

/* ---- the face ------------------------------------------------------------------------------------------------------- */

static void build(void) {
    lv_obj_clean(s_round);
    const tm_run_t *r = tm_run_get();
    if (r->timer == TM_TIMER_PRS) {
        prs(r);
    } else {
        ipsc(r);
    }
}

static void run_changed_cb(void *ctx) {
    (void)ctx;
    build();
}

void tm_ui_start(void) {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(scr, false);
    s_round = lv_obj_create(scr);
    lv_obj_remove_style_all(s_round);
    lv_obj_set_size(s_round, TM_ROUND_D, TM_ROUND_D);
    lv_obj_set_pos(s_round, TM_ROUND_X, TM_ROUND_Y);
    lv_obj_set_style_radius(s_round, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(s_round, true, 0);
    lv_obj_set_scrollable(s_round, false);
    tm_run_set_listener(run_changed_cb, NULL);
    build();
}
