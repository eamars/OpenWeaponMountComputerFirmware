/*
 * 35.30 New targets: a match from a match book, which an agent builds, told where the station is and let in here; or a
 * list made by hand. Targets shows the same while the card has none.
 */
#include <stdio.h>

#include "st_frame.h"
#include "st_kit.h"
#include "st_lists.h"
#include "st_platform.h"
#include "st_views.h"

#define HALF ((ST_CONTENT_W - ST_GAP) / 2)
#define RIGHT (ST_CONTENT_X + HALF + ST_GAP)
#define WORDS_Y (ST_BODY_Y + 80)

static void start_tap(void *arg) {
    (void)arg;
    if (!st_lists_new()) {
        st_tell("The card did not take it", "Check that the SD card is in and has room.", "OK", NULL);
    } else if (st_nav_current(NULL) == &st_page_new) {
        st_nav_instead(&st_page_list, 0);       /* back from the list is Targets */
    } else {
        st_nav_go(&st_page_list, 0);
    }
}

static void agents_tap(void *arg) {
    (void)arg;
    st_platform_set_agents(!st_platform_agents());
    st_nav_refresh();
}

void st_new_make(lv_obj_t *scr) {
    char words[200];
    st_frame(scr, "New targets", ST_FRAME_BACK | ST_FRAME_WIFI);
    st_label(scr, ST_CONTENT_X + 20, ST_BODY_Y, HALF - 40, "From a match book", ST_VALUE, NULL, false);
    snprintf(words, sizeof words, "Your AI agent builds the stages. Give it the book and say: put this match on my planning "
             "station,\n%s.local", st_platform_wifi().host);
    st_text(scr, ST_CONTENT_X + 20, WORDS_Y, HALF - 40, words, ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 42);
    lv_obj_t *agents = st_switch_row(scr, ST_CONTENT_X, ST_ACT_Y - ST_GAP - 96, HALF, "Agents on the network",
                                     "may read and change matches at that name", st_platform_agents());
    st_on_tap(agents, agents_tap, NULL);
    st_focus_add(agents, false);
    lv_obj_t *edge = st_box(scr, RIGHT - ST_GAP / 2 - 1, ST_BODY_Y, 2, ST_BODY_ACT_H);
    lv_obj_set_style_bg_color(edge, st_c->card, 0);
    lv_obj_set_style_bg_opa(edge, LV_OPA_COVER, 0);
    st_label(scr, RIGHT + 20, ST_BODY_Y, HALF - 40, "By hand", ST_VALUE, NULL, false);
    st_text(scr, RIGHT + 20, WORDS_Y, HALF - 40, "A list of targets: each one's range, and its plate's width if you know it.",
            ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 42);
    st_on_tap(st_action(scr, 0, 1, "Start a list", NULL, true), start_tap, NULL);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_new_make(scr);
}

const st_page_t st_page_new = {.name = "new", .build = build};
