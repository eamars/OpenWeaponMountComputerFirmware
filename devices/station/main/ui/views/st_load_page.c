/*
 * 35.6 Loading a match, in 35.18's frame: the match files on the station's card, or sent to it over Wi-Fi, a list;
 * beside it, what the open one holds and what it lacks, before it is used.
 */
#include <stdio.h>
#include <string.h>

#include "st_api.h"
#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_own.h"
#include "st_views.h"

#define MAX 32
#define CHECKS 4                                /* the detail's places for checks, under the match's label, above the action */

static ST_LARGE st_summary_t s_files[MAX];
static int s_n;
static int s_open = -1;                 /* the file whose summary is beside the list */

static void open_tap(void *arg) {
    s_open = (int)(intptr_t)arg;
    st_nav_refresh();
}

static void use_tap(void *arg) {
    (void)arg;
    if (s_open < 0 || s_open >= s_n) {
        return;
    }
    char problem[160];
    if (st_data_load(s_files[s_open].folder, problem, sizeof problem)) {
        st_platform_set_setting("match", s_files[s_open].folder);
        st_api_event("match_in_use", "screen", s_files[s_open].folder, NULL);
        s_open = -1;
        st_nav_place(&st_page_match);
    }
}

/* What the open file holds and lacks: a check that failed is a tag; past the places, how many more */
static void summary(lv_obj_t *scr, const st_summary_t *f) {
    char sub[64];
    snprintf(sub, sizeof sub, "%d stage%s \xe2\x80\xa2 %d target%s", f->stages, f->stages == 1 ? "" : "s", f->targets,
             f->targets == 1 ? "" : "s");
    st_label(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, f->name, ST_BODY, sub, false);
    int shown = f->n_checks > CHECKS ? CHECKS - 1 : f->n_checks;
    for (int i = 0; i < shown; i++) {
        const st_check_t *c = &f->checks[i];
        st_label(scr, ST_DETAIL_X, ST_BODY_Y + 88 + i * 88, ST_DETAIL_W, c->words, c->ok ? ST_BODY : ST_CAP,
                 c->detail, !c->ok);
    }
    if (f->n_checks > shown) {
        char more[32];
        snprintf(more, sizeof more, "%d more to check", f->n_checks - shown);
        st_label(scr, ST_DETAIL_X, ST_BODY_Y + 88 + shown * 88, ST_DETAIL_W, more, ST_BODY, NULL, false);
    }
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_own_leave();                             /* from the first page, after Practice or the dope card */
    s_n = st_data_matches(s_files, MAX);
    const char *in_use = st_data_in_use();
    if (s_open < 0 || s_open >= s_n) {
        s_open = 0;
        for (int i = 0; i < s_n; i++) {
            s_open = strcmp(s_files[i].folder, in_use) == 0 ? i : s_open;
        }
    }
    st_frame(scr, "Load a match", ST_FRAME_BACK | ST_FRAME_WIFI);
    bool usable = s_open >= 0 && s_open < s_n && !s_files[s_open].refused;
    if (usable) {
        st_on_tap(st_action(scr, 0, 1, "Use this match", NULL, true), use_tap, NULL);
    }

    /* the files, the newest first; the one in use ticked, the one open filled */
    lv_obj_t *list = st_list(scr, ST_BODY_Y, st_list_foot(usable ? 1 : 0));
    lv_obj_t *open_row = NULL;
    for (int i = 0; i < s_n; i++) {
        const st_summary_t *f = &s_files[i];
        char line[48];
        if (f->refused) {
            st_copy(line, sizeof line, "can't be used");
        } else {
            snprintf(line, sizeof line, "%d stage%s", f->stages, f->stages == 1 ? "" : "s");
        }
        lv_obj_t *r = st_list_row(list, i, f->name, line, strcmp(f->folder, in_use) == 0, i == s_open);
        st_on_tap(r, open_tap, (void *)(intptr_t)i);
        st_focus_add(r, !usable && i == s_open);
        open_row = i == s_open ? r : open_row;
    }
    st_nav_list(list, open_row);

    if (s_open >= 0 && s_open < s_n && s_files[s_open].refused) {
        /* a file that is not a match file: why, and nothing changed (35.9) */
        st_label(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, "Can not use this file", ST_CAP, NULL, true);
        st_text(scr, ST_DETAIL_X, ST_BODY_Y + ST_LABEL_H + ST_GAP, ST_DETAIL_W, s_files[s_open].refusal, ST_BODY,
                st_c->ink, LV_TEXT_ALIGN_LEFT, 40);
    } else if (s_open >= 0 && s_open < s_n) {
        summary(scr, &s_files[s_open]);
    }
}

static bool key(uint32_t k, int arg) {
    (void)arg;
    if ((k == LV_KEY_UP || k == LV_KEY_DOWN) && s_n > 0) {
        s_open = (s_open + (k == LV_KEY_UP ? s_n - 1 : 1)) % s_n;
        st_nav_refresh();
        return true;
    }
    if (k == LV_KEY_ESC) {
        s_open = -1;
    }
    return false;
}

const st_page_t st_page_load = {.name = "load", .build = build, .key = key};
