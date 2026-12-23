/*
 * 35.30 Targets: the matches and the lists made by hand on the station's card, the newest first, the one in use ticked;
 * beside them what the one picked holds. A match says what its file lacks before it is opened; a list by hand can have
 * another name. While the card has none, this is the page that makes one (st_new_page.c).
 */
#include <stdio.h>
#include <string.h>

#include "st_api.h"
#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_lists.h"
#include "st_number.h"
#include "st_own.h"
#include "st_platform.h"
#include "st_views.h"

#define MAX 64
#define LINES 4                                 /* the detail's places under the name, above the actions */
#define LINE_H 88

static ST_LARGE st_summary_t s_files[MAX];
static int s_n;
static int s_open;                              /* the one picked: its summary is beside the list */
static uint32_t s_read_at;                      /* st_api_match_news when the card was read */
static bool s_to_matchbook;                     /* the page over this one is the picked match's: back, it is still picked */
static struct {                                 /* another name being typed */
    bool open;
    char words[48];
} s_name;

const st_page_t *st_sets_page(void) {
    const match_t *m = st_data_match();
    return !m ? NULL : m->by_hand ? &st_page_list : &st_page_match;
}

/* The card read again, `folder` picked, else what stood in its place */
static void read_card(const char *folder) {
    char pick[64];
    st_copy(pick, sizeof pick, folder);
    s_read_at = st_api_match_news();
    s_n = st_data_matches(s_files, MAX);
    for (int i = 0; i < s_n; i++) {
        s_open = strcmp(s_files[i].folder, pick) == 0 ? i : s_open;
    }
    s_open = s_open >= s_n ? s_n - 1 : s_open;
    s_open = s_open < 0 ? 0 : s_open;
}

static void row_tap(void *arg) {
    s_open = (int)(intptr_t)arg;
    s_name.open = false;
    st_nav_refresh();
}

static void open_tap(void *arg) {
    (void)arg;
    char problem[160];
    const char *folder = s_files[s_open].folder;
    if (strcmp(folder, st_data_in_use()) == 0 || st_data_use(folder, problem, sizeof problem)) {
        st_nav_go(st_sets_page(), 0);
    } else {
        st_tell("Not opened", "Check that the SD card is in.", "OK", NULL);
    }
}

static void new_tap(void *arg) {
    (void)arg;
    st_nav_go(&st_page_new, 0);
}

static void matchbook_tap(void *arg) {
    (void)arg;
    s_to_matchbook = true;
    st_matchbook_of(s_files[s_open].folder);
}

static void remove_now(void *arg) {
    (void)arg;
    if (!st_api_remove_match(s_files[s_open].folder)) {
        st_tell("Not removed", "Check that the SD card is in and has room.", "OK", NULL);
    }
    st_nav_refresh();
}

static void remove_tap(void *arg) {
    (void)arg;
    char title[128];
    snprintf(title, sizeof title, "Remove %s?", s_files[s_open].name);
    st_ask(title, "What was typed with it goes too. The card keeps both for an agent to put back.", "Remove", remove_now, NULL);
}

/* ---- another name for a list ----------------------------------------------------------------------------------------- */

static void name_key(uint32_t k) {
    if (k == LV_KEY_ENTER) {
        size_t n = strlen(s_name.words);
        while (n > 0 && s_name.words[n - 1] == ' ') {
            s_name.words[--n] = 0;
        }
        if (n > 0) {
            const bool ok = st_lists_rename(s_files[s_open].folder, s_name.words);
            read_card(s_files[s_open].folder);
            if (!ok) {
                st_tell("Not renamed", "Check that the SD card is in and has room.", "OK", NULL);
            }
        }
    }
    if (k == LV_KEY_ENTER || k == LV_KEY_ESC) {
        s_name.open = false;
        st_nav_refresh();
        return;
    }
    const size_t n = strlen(s_name.words);
    if (n == 0 && k == ' ') {
        return;
    }
    st_words_key(s_name.words, sizeof s_name.words, n == 0 && k >= 'a' && k <= 'z' ? k - 'a' + 'A' : k);     /* starts large */
    if (st_platform_keyboard()) {
        st_nav_refresh();
    } else {
        st_keyboard_typed(s_name.words);
    }
}

static void rename_tap(void *arg) {
    (void)arg;
    s_name.open = true;
    st_copy(s_name.words, sizeof s_name.words, s_files[s_open].name);
    st_nav_refresh();
}

static void name_done_tap(void *arg) {
    name_key((uint32_t)(uintptr_t)arg);
}

/* ---- the one picked, beside the list ----------------------------------------------------------------------------------- */

/* What a match holds and lacks: a check that failed is a tag; past the places, how many more */
static void match_detail(lv_obj_t *scr, const st_summary_t *f) {
    char words[64];
    snprintf(words, sizeof words, "%d stage%s \xe2\x80\xa2 %d target%s", f->stages, f->stages == 1 ? "" : "s", f->targets,
             f->targets == 1 ? "" : "s");
    st_label(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, f->name, ST_BODY, words, false);
    const int shown = f->n_checks > LINES ? LINES - 1 : f->n_checks;
    for (int i = 0; i < shown; i++) {
        const st_check_t *c = &f->checks[i];
        st_label(scr, ST_DETAIL_X, ST_BODY_Y + (i + 1) * LINE_H, ST_DETAIL_W, c->words, c->ok ? ST_BODY : ST_CAP, c->detail, !c->ok);
    }
    if (f->n_checks > shown) {
        snprintf(words, sizeof words, "%d more to check", f->n_checks - shown);
        st_label(scr, ST_DETAIL_X, ST_BODY_Y + (shown + 1) * LINE_H, ST_DETAIL_W, words, ST_BODY, NULL, false);
    }
}

/* A list's targets, each range as it was typed, read from its record */
static void list_detail(lv_obj_t *scr, const st_summary_t *f) {
    char words[64], range[24], sub[32], problem[160];
    snprintf(words, sizeof words, "%d target%s \xe2\x80\xa2 by hand", f->targets, f->targets == 1 ? "" : "s");
    if (s_name.open) {
        st_input(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, 96, &(st_input_t){
            .caption = "Name", .over = true, .value = s_name.words, .open = true, .held = true});
        return;
    }
    st_label(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, f->name, ST_BODY, words, false);
    const bool other = strcmp(f->folder, st_data_in_use()) != 0;
    if (other && !st_data_borrow(f->folder, problem, sizeof problem)) {
        return;
    }
    static ST_LARGE st_stage_t st;
    st_data_stage(0, &st);
    const int shown = st.n > LINES ? LINES - 1 : st.n;
    for (int i = 0; i < shown; i++) {
        const st_target_t *t = &st.t[i];
        st_data_range_words(t->range, false, range, sizeof range);
        snprintf(words, sizeof words, "%s\xc2\xa0\xc2\xa0%s", t->t->id, t->range.set ? range : "no range yet");
        snprintf(sub, sizeof sub, "plate %g mm", t->t->w_mm);
        st_label(scr, ST_DETAIL_X, ST_BODY_Y + (i + 1) * LINE_H, ST_DETAIL_W, words, ST_BODY, t->t->w_mm > 0 ? sub : NULL, false);
    }
    if (st.n > shown) {
        snprintf(words, sizeof words, "%d more", st.n - shown);
        st_label(scr, ST_DETAIL_X, ST_BODY_Y + (shown + 1) * LINE_H, ST_DETAIL_W, words, ST_BODY, NULL, false);
    }
    if (other) {
        st_data_give_back();
    }
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_own_leave();                             /* from the first page, after the dope card */
    st_nav_watch(scr, st_api_match_news, 500);
    if (!st_nav_again()) {
        const bool back = st_nav_returned() && s_to_matchbook && s_n > 0;
        s_to_matchbook = false;
        s_name.open = false;
        s_open = back ? s_open : 0;
        read_card(back ? s_files[s_open].folder : st_data_in_use());
    } else if (s_read_at != st_api_match_news()) {
        read_card(s_n > 0 ? s_files[s_open].folder : "");
    }
    if (s_n == 0) {
        st_new_make(scr);
        return;
    }
    const st_summary_t *f = &s_files[s_open];
    const bool list = f->by_hand;
    s_name.open &= list;
    st_frame(scr, "Targets", ST_FRAME_BACK | ST_FRAME_WIFI);
    int n = f->refused ? 2 : list || f->mistakes > 0 ? 4 : 3, at = 0;
    if (s_name.open) {
        n = 2;
        st_on_tap(st_action(scr, 0, n, "Cancel", NULL, false), name_done_tap, (void *)(uintptr_t)LV_KEY_ESC);
        st_on_tap(st_action(scr, 1, n, "Rename", NULL, true), name_done_tap, (void *)(uintptr_t)LV_KEY_ENTER);
    } else {
        if (list) {
            st_on_tap(st_action(scr, at++, n, "Rename", NULL, false), rename_tap, NULL);
        }
        st_on_tap(st_action(scr, at++, n, "Remove", list ? "this list" : f->refused ? "this file" : "this match", false), remove_tap, NULL);
        st_on_tap(st_action(scr, at++, n, "New", "targets", f->refused), new_tap, NULL);
        if (f->mistakes > 0) {
            char left[24];
            st_matchbook_words(f->unsettled, f->mistakes, left, sizeof left);
            st_on_tap(st_action(scr, at++, n, "Matchbook", left, false), matchbook_tap, NULL);
        }
        if (!f->refused) {
            st_on_tap(st_action(scr, at, n, "Open", NULL, true), open_tap, NULL);
        }
    }

    lv_obj_t *rows = st_list(scr, ST_BODY_Y, st_list_foot(n)), *picked = NULL;
    for (int i = 0; i < s_n; i++) {
        const st_summary_t *o = &s_files[i];
        char line[48];
        if (o->refused) {
            st_copy(line, sizeof line, "can't be used");
        } else if (o->by_hand) {
            snprintf(line, sizeof line, "by hand \xe2\x80\xa2 %d target%s", o->targets, o->targets == 1 ? "" : "s");
        } else {
            snprintf(line, sizeof line, "match \xe2\x80\xa2 %d stage%s", o->stages, o->stages == 1 ? "" : "s");
        }
        lv_obj_t *r = st_list_row(rows, i, o->name, line, strcmp(o->folder, st_data_in_use()) == 0, i == s_open);
        st_on_tap(r, row_tap, (void *)(intptr_t)i);
        st_focus_add(r, false);
        picked = i == s_open ? r : picked;
    }
    st_nav_list(rows, picked);

    if (f->refused) {                           /* not a match file: why, and nothing changed (35.9) */
        st_label(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, "Can not use this file", ST_CAP, NULL, true);
        st_text(scr, ST_DETAIL_X, ST_BODY_Y + ST_LABEL_H + ST_GAP, ST_DETAIL_W, f->refusal, ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 40);
    } else if (list) {
        list_detail(scr, f);
    } else {
        match_detail(scr, f);
    }
    if (s_name.open && !st_platform_keyboard()) {
        st_keyboard(scr, "Name", s_name.words, "Rename", name_key);
    }
}

static bool key(uint32_t k, int arg) {
    (void)arg;
    if (s_n == 0) {
        return false;
    }
    if (s_name.open) {
        name_key(k);
        return true;
    }
    if (k == LV_KEY_UP || k == LV_KEY_DOWN) {
        s_open = (s_open + (k == LV_KEY_UP ? s_n - 1 : 1)) % s_n;
        st_nav_refresh();
        return true;
    }
    return false;
}

const st_page_t st_page_targets = {.name = "targets", .build = build, .key = key};
