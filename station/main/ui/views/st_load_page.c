/*
 * 35.6 Loading a match: the match files on the station's card, or sent to it over Wi-Fi. Before one is used, the
 * station says what it holds and what it lacks.
 */
#include <stdio.h>
#include <string.h>

#include "st_data.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_views.h"

#define LW 480
#define RX (ST_X0 + LW + ST_GAP)
#define RW (ST_CW - LW - ST_GAP)
#define MAX 32

static st_summary_t s_files[MAX];
static int s_n;
static int s_open = -1;                 /* the file whose summary is beside the list */

static void back_tap(void *arg) {
    (void)arg;
    st_nav_back();
}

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
        s_open = -1;
        st_nav_part(ST_PART_MATCH);
    }
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_rail(scr, ST_PART_MATCH);
    s_n = st_data_matches(s_files, MAX);
    const char *in_use = st_data_in_use();
    if (s_open < 0 || s_open >= s_n) {
        s_open = 0;
        for (int i = 0; i < s_n; i++) {
            s_open = strcmp(s_files[i].folder, in_use) == 0 ? i : s_open;
        }
    }
    st_on_tap(st_back(scr, ST_X0, ST_EDGE), back_tap, NULL);
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, LW - 96 - ST_GAP, "Load a match", "on the card, or sent over Wi-Fi",
                  32);

    /* the files, the newest first; the one in use ticked, the one open filled */
    lv_obj_t *list = st_box(scr, ST_X0, 128, LW, 3 * 120 - ST_GAP);
    lv_obj_set_scrollable(list, s_n > 3);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < s_n; i++) {
        const st_summary_t *f = &s_files[i];
        lv_obj_t *r = st_card(list, 0, i * 120, LW, 104, i == s_open ? st_c->current : st_c->card, true);
        int x = 20;
        if (strcmp(f->folder, in_use) == 0) {
            lv_obj_align(st_icon(r, &st_icon_check, st_c->ink), LV_ALIGN_LEFT_MID, 20, 0);
            x += 28 + 16;
        }
        lv_obj_t *col = st_stacked(st_box(r, x, 0, LW - x - 20, 104), 0);
        lv_obj_set_event_bubble(lv_obj_get_parent(col), true);
        char line[48];
        if (f->refused) {
            st_copy(line, sizeof line, "can't be used");
        } else {
            snprintf(line, sizeof line, "%d stages%s", f->stages,
                     f->with_range == 0 ? " \xe2\x80\xa2 no ranges yet" : "");
        }
        lv_obj_t *nl = st_line(col, f->name, ST_BODY, st_c->ink, LW - x - 20);
        lv_label_set_long_mode(nl, LV_LABEL_LONG_MODE_DOTS);         /* one line: the whole name is beside */
        lv_obj_set_height(nl, lv_font_get_line_height(st_font(ST_BODY)));
        st_line(col, line, ST_CAP, st_c->caption, 0);
        st_on_tap(r, open_tap, (void *)(intptr_t)i);
        st_focus_add(r, i == s_open);
    }
    if (s_open >= 3) {
        lv_obj_scroll_to_y(list, (s_open - 2) * 120, LV_ANIM_OFF);
    }
    char host[64];
    st_platform_host(host);
    lv_obj_t *wait = st_stacked(st_box(scr, ST_X0, 488, LW, 152), 20);
    lv_obj_set_style_pad_row(wait, 6, 0);
    if (host[0]) {
        st_line(wait, "Waiting over Wi-Fi at", ST_CAP, st_c->caption, 0);
        st_line(wait, host, ST_BODY, st_c->ink, LW - 40);
    } else {
        st_line(wait, "Not on Wi-Fi: a match comes on the card", ST_CAP, st_c->caption, LW - 40);
    }

    /* a file that is not a match file: why, and that nothing changed (35.9) */
    if (s_open >= 0 && s_open < s_n && s_files[s_open].refused) {
        lv_obj_t *col = st_stacked(st_box(scr, RX, ST_EDGE, RW, 624), 0);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_hor(col, 24, 0);
        lv_obj_set_style_pad_top(col, 22, 0);
        lv_obj_set_style_margin_bottom(st_tag(col, "Can not use this file", ST_BODY), 16, 0);
        lv_obj_t *why = st_text(col, 0, 0, RW - 48, s_files[s_open].refusal, ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT,
                                38);
        lv_obj_set_pos(why, 0, 0);
        const char *keys[] = {"\xe2\x86\x91 \xe2\x86\x93", "matches", "Esc", "back", NULL};
        st_key_strip(scr, keys);
        return;
    }
    /* what the open file holds, what it lacks: a file with problems, the first four and how many more */
    if (s_open >= 0 && s_open < s_n) {
        const st_summary_t *f = &s_files[s_open];
        lv_obj_t *sum = st_box(scr, RX, ST_EDGE, RW, 512);
        lv_obj_t *col = lv_obj_create(sum);
        lv_obj_remove_style_all(col);
        lv_obj_set_size(col, RW, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_hor(col, 24, 0);
        lv_obj_set_style_pad_top(col, 22, 0);
        lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
        st_line(col, f->name, 32, st_c->ink, RW - 48);
        char sub[64];
        if (f->problems == 0) {
            snprintf(sub, sizeof sub, "%d stages \xe2\x80\xa2 %d rounds \xe2\x80\xa2 %d targets", f->stages,
                     f->rounds, f->targets);
            lv_obj_set_style_margin_bottom(st_line(col, sub, ST_CAP, st_c->caption, 0), 22, 0);
        } else {
            lv_obj_set_style_margin_bottom(lv_obj_get_child(col, 0), 16, 0);
        }
        int shown = f->n_checks > 4 ? 4 : f->n_checks;
        for (int i = 0; i < shown; i++) {
            const st_check_t *c = &f->checks[i];
            lv_obj_t *h = c->ok ? st_line(col, c->words, ST_BODY, st_c->ink, RW - 48) : st_tag(col, c->words, ST_CAP);
            lv_obj_t *d = st_line(col, c->detail, ST_CAP, st_c->caption, RW - 48);
            lv_obj_set_style_margin_bottom(c->detail[0] ? d : h, 18, 0);
            lv_obj_set_hidden(d, !c->detail[0]);
        }
        if (f->n_checks > shown) {
            char more[32];
            snprintf(more, sizeof more, "%d more to check", f->n_checks - shown);
            st_line(col, more, ST_BODY, st_c->ink, 0);
        }
        lv_obj_t *use = st_card(scr, RX, 544, RW, 96, st_c->main, true);
        st_centred(use, "Use this match", 30, st_c->on, NULL, st_c->on, ST_CAP);
        st_on_tap(use, use_tap, NULL);
    }
    const char *keys[] = {"\xe2\x86\x91 \xe2\x86\x93", "matches", "Enter", "use this match", "Esc", "back", NULL};
    st_key_strip(scr, keys);
}

static bool key(uint32_t k, int arg) {
    (void)arg;
    if ((k == LV_KEY_UP || k == LV_KEY_DOWN) && s_n > 0) {
        s_open = (s_open + (k == LV_KEY_UP ? s_n - 1 : 1)) % s_n;
        st_nav_refresh();
        return true;
    }
    if (k == LV_KEY_ENTER && s_open >= 0 && s_open < s_n && !s_files[s_open].refused) {
        use_tap(NULL);
        return true;
    }
    if (k == LV_KEY_ESC) {
        s_open = -1;
    }
    return false;
}

const st_page_t st_page_load = {.name = "load", .part = ST_PART_MATCH, .build = build, .key = key};
