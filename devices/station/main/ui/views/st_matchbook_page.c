/*
 * 35.32 What the matchbook prints wrong: every mistake the agent that built the match found in it, a row each, what the
 * paper says and what the station did. A tap ticks one that is settled, and it leaves its stage; another takes the tick
 * off. From a stage it opens at that stage's; from Targets, of the match picked there. And the stage page's button to it.
 */
#include <stdio.h>
#include <string.h>

#include "st_api.h"
#include "st_data.h"
#include "st_frame.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_mistakes.h"
#include "st_views.h"

#define ROW_W (ST_CONTENT_W - ST_GAP - ST_SCROLL_W)
#define WORDS_X (16 + 28 + 12)                  /* after the tick, as in every list */
#define WORDS_W (ROW_W - WORDS_X - 16)
#define TITLE_LH 34
#define LINE_LH 30
#define GAP_ 2
#define PAD 15                                  /* over the first line and under the last: 128 px with one line each */
#define TAG_GAP 24
#define ROWS_MAX 60                             /* the keys reach these (st_nav.c, FOCUS_MAX) and the frame's own */
#define BUTTON_LH 34

static char s_folder[64];                       /* the match picked on Targets; "": the one in use */
static uint32_t s_read_at;                      /* st_api_match_news when the list was made */

/* The match looked at is the one in use, or borrowed until done(); false: it is not there any more */
static bool begin(bool *borrowed) {
    char problem[160];
    *borrowed = s_folder[0] && strcmp(s_folder, st_data_in_use()) != 0;
    return *borrowed ? st_data_borrow(s_folder, problem, sizeof problem) : st_data_match() != NULL;
}

static void done(bool borrowed) {
    if (borrowed) {
        st_data_give_back();
    }
}

static void row_tap(void *arg) {
    const int i = (int)(intptr_t)arg;
    bool borrowed, ok = true;
    if (s_read_at == st_api_match_news() && begin(&borrowed)) {     /* else the list is another by now: made again */
        static ST_LARGE st_mistake_t m[ST_MISTAKES_MAX];
        const int n = st_mistakes(m, ST_MISTAKES_MAX);
        ok = i >= n || st_mistakes_tick(i, !m[i].ticked);
        done(borrowed);
    }
    if (!ok) {
        st_tell("Not kept", "Check that the SD card is in and has room.", "OK", NULL);
    }
    st_nav_refresh();
}

/* Words from y on, wrapped, lines lh apart; where they end */
static int wrapped(lv_obj_t *row, int y, const char *words, int size, lv_color_t colour, int lh) {
    lv_point_t at;
    const lv_font_t *f = st_font(size);
    lv_text_get_size(&at, words, f, 0, 0, WORDS_W, LV_TEXT_FLAG_NONE);
    st_text(row, WORDS_X, y, WORDS_W, words, size, colour, LV_TEXT_ALIGN_LEFT, lh);
    return y + at.y / lv_font_get_line_height(f) * lh;
}

static lv_obj_t *row_of(lv_obj_t *list, int y, const st_mistake_t *m, char *words, size_t len) {
    const match_t *match = st_data_match();
    const lv_color_t ink = m->ticked ? st_c->caption : st_c->ink;
    const char *what = m->e->what ? m->e->what : "What is wrong was not said";
    lv_obj_t *r = st_card(list, 0, y, ROW_W, ST_BUTTON, st_c->card, true);
    if (m->stage < 0) {
        snprintf(words, len, "Cover \xe2\x80\xa2 %s", what);
    } else {
        snprintf(words, len, "%s %s \xe2\x80\xa2 %s", match_word(match), match->stages[m->stage].id, what);
    }
    int at = wrapped(r, PAD, words, ST_BODY, ink, TITLE_LH) + GAP_;
    if (m->e->printed) {
        snprintf(words, len, "Paper: %s", m->e->printed);
        at = wrapped(r, at, words, ST_CAP, ink, LINE_LH) + GAP_;
    }
    if (m->e->did) {
        snprintf(words, len, "Station: %s", m->e->did);
        at = wrapped(r, at, words, ST_CAP, st_c->caption, LINE_LH) + GAP_;
    }
    lv_obj_set_height(r, LV_MAX(ST_BUTTON, at - GAP_ + PAD));
    if (m->ticked) {
        lv_obj_align(st_icon(r, &st_icon_check, st_c->ink), LV_ALIGN_LEFT_MID, 16, 0);
    }
    return r;
}

static void build(lv_obj_t *scr, int stage) {
    static ST_LARGE st_mistake_t m[ST_MISTAKES_MAX];
    static ST_LARGE char words[2048];
    char title[48], count[24];
    bool borrowed;
    st_nav_watch(scr, st_api_match_news, 500);
    s_read_at = st_api_match_news();
    if (!begin(&borrowed)) {
        st_frame(scr, "Matchbook", ST_FRAME_BACK);
        return;
    }
    const int all = LV_MIN(st_mistakes(m, ST_MISTAKES_MAX), ST_MISTAKES_MAX), n = LV_MIN(all, ROWS_MAX);
    int left = 0;
    for (int i = 0; i < all; i++) {
        left += !m[i].ticked;
    }
    st_matchbook_words(left, all, count, sizeof count);
    snprintf(title, sizeof title, "Matchbook \xe2\x80\xa2 %s", count);
    st_frame(scr, title, ST_FRAME_BACK);
    lv_obj_t *list = st_scroller(scr, ST_CONTENT_X, ST_BODY_Y, ROW_W, ST_BODY_H, ST_CONTENT_X + ST_CONTENT_W - ST_SCROLL_W);
    int y = 0, here = -1;                       /* where the stage's first one is */
    for (int i = 0; i < n; i++) {
        lv_obj_t *r = row_of(list, y, &m[i], words, sizeof words);
        st_on_tap(r, row_tap, (void *)(intptr_t)i);
        const bool first = here < 0 && m[i].stage == stage;
        st_focus_add(r, first);
        here = first ? y : here;
        y += lv_obj_get_style_height(r, 0) + ST_GAP;
    }
    if (all > n) {
        snprintf(words, sizeof words, "and %d more, in the match file", all - n);
        st_text(list, WORDS_X, y, WORDS_W, words, ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 0);
    }
    st_nav_list(list, NULL);
    if (!st_nav_again() && here > 0) {
        lv_obj_scroll_to_y(list, here, LV_ANIM_OFF);
    }
    done(borrowed);
}

static void left(void) {
    s_folder[0] = 0;                            /* opened again without a match picked, it is the one in use */
}

const st_page_t st_page_matchbook = {.name = "matchbook", .build = build, .left = left};

void st_matchbook_words(int left, int all, char *out, size_t len) {
    if (left > 0 || all == 0) {
        snprintf(out, len, "%d to check", left);
    } else {
        snprintf(out, len, "all checked");
    }
}

void st_matchbook_of(const char *folder) {
    st_copy(s_folder, sizeof s_folder, folder);
    st_nav_go(&st_page_matchbook, -1);
}

/* ---- on a stage's page ------------------------------------------------------------------------------------------------ */

static void button_tap(void *arg) {
    st_nav_go(&st_page_matchbook, (int)(intptr_t)arg);
}

int st_matchbook_button(lv_obj_t *scr, int stage, int foot) {
    static ST_LARGE st_mistake_t m[ST_MISTAKES_MAX];
    const match_error_t *e[2] = {NULL, NULL};
    const int n = LV_MIN(st_mistakes(m, ST_MISTAKES_MAX), ST_MISTAKES_MAX);
    int here = 0;
    for (int i = 0; i < n; i++) {
        if (m[i].stage == stage && !m[i].ticked) {
            if (here < 2) {
                e[here] = m[i].e;
            }
            here++;
        }
    }
    if (here == 0) {
        return 0;
    }
    char line[256];
    lv_obj_t *b = st_card(scr, ST_CONTENT_X, foot - ST_BUTTON, ST_CONTENT_W, ST_BUTTON, st_c->card, true);
    lv_obj_t *tag = st_tag(b, "Matchbook", ST_CAP);
    lv_obj_align(tag, LV_ALIGN_LEFT_MID, 20, 0);
    const int x = 20 + st_text_width("Matchbook", ST_BODY) + 24 + TAG_GAP, w = ST_CONTENT_W - x - 20;
    const int lines = here > 1 ? 2 : 1;
    for (int k = 0; k < lines; k++) {
        if (k == 1 && here > 2) {
            snprintf(line, sizeof line, "and %d more", here - 1);
        } else if (e[k]->what && e[k]->printed) {
            snprintf(line, sizeof line, "%s: %s", e[k]->what, e[k]->printed);
        } else {
            snprintf(line, sizeof line, "%s", e[k]->what ? e[k]->what : e[k]->printed ? e[k]->printed : "something to check");
        }
        lv_obj_t *l = st_line(b, line, ST_CAP, st_c->ink, w);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, x, k * BUTTON_LH - (lines - 1) * BUTTON_LH / 2);
    }
    st_on_tap(b, button_tap, (void *)(intptr_t)stage);
    st_focus_add(b, false);
    return ST_BUTTON + ST_GAP;
}
