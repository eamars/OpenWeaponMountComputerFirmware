/*
 * 35.5 Rifles: any number, kept on the card, found by typing, sorted by use, each with a page of its values. Removing
 * one can be undone: it moves to Removed rifles, from which Put back restores it whole.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "st_platform.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_rifles.h"
#include "st_views.h"

#define LW 440
#define RX (ST_X0 + LW + ST_GAP)
#define RW (ST_CW - LW - ST_GAP)
#define MAX 64

static struct {
    char find[24];              /* typed to find a rifle */
    char open[48];              /* the rifle whose page is open */
} s_r;

static st_rifle_t s_list[MAX];

/* Any part of its name or calibre, case aside */
static bool matches(const st_rifle_t *r, const char *find) {
    if (!find[0]) {
        return true;
    }
    char hay[96];
    snprintf(hay, sizeof hay, "%s %s", r->name, r->calibre);
    size_t fl = strlen(find);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < fl && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)find[i])) {
            i++;
        }
        if (i == fl) {
            return true;
        }
    }
    return false;
}

static void open_tap(void *arg) {
    st_copy(s_r.open, sizeof s_r.open, s_list[(intptr_t)arg].name);
    st_nav_refresh();
}

static void use_tap(void *arg) {
    (void)arg;
    st_rifles_use(s_r.open);
    st_nav_refresh();
}

static void duplicate_tap(void *arg) {
    (void)arg;
    if (st_rifles_duplicate(s_r.open)) {
        strncat(s_r.open, " copy", sizeof s_r.open - strlen(s_r.open) - 1);
    }
    st_nav_refresh();
}

static void remove_tap(void *arg) {
    (void)arg;
    if (st_rifles_remove(s_r.open)) {
        s_r.open[0] = 0;
    }
    st_nav_refresh();
}

static void removed_tap(void *arg) {
    (void)arg;
    st_nav_go(&st_page_removed, 0);
}

/* A rifle in the list: the one in use ticked (chosen), the one whose page is open filled (where you are) */
static lv_obj_t *rifle_row(lv_obj_t *parent, int y, const char *name, const char *line, bool in_use, bool here) {
    lv_obj_t *r = st_card(parent, 0, y, LW, 96, here ? st_c->current : st_c->card, true);
    if (in_use) {
        lv_obj_align(st_icon(r, &st_icon_check, st_c->ink), LV_ALIGN_LEFT_MID, 16, 0);
    }
    lv_obj_t *col = st_stacked(st_box(r, 16 + 28 + 12, 0, LW - 16 - 28 - 12 - 16, 96), 0);
    lv_obj_set_event_bubble(lv_obj_get_parent(col), true);
    st_line(col, name, ST_BODY, st_c->ink, LW - 88);
    st_line(col, line, ST_CAP, st_c->caption, LW - 88);
    return r;
}

/* A rifle's value: the whole row is the button that edits it */
static void value_row(lv_obj_t *scr, int x, int y, int w, const char *caption, const char *value) {
    lv_obj_t *r = st_card(scr, x, y, w, 96, st_c->card, true);
    lv_obj_t *col = st_stacked(r, 20);
    lv_obj_set_style_pad_row(col, 0, 0);
    st_line(col, caption, ST_CAP, st_c->caption, 0);
    st_line(col, value, ST_BODY, st_c->ink, w - 40);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_rail(scr, ST_PART_RIFLES);
    int n = st_rifles_list(s_list, MAX, false);
    static st_rifle_t removed[MAX];
    int n_removed = st_rifles_list(removed, MAX, true);
    st_rifle_t in_use;
    bool any_in_use = st_rifles_in_use(&in_use);

    char sub[96];
    if (any_in_use) {
        snprintf(sub, sizeof sub, "%d kept \xe2\x80\xa2 %s in use", n, in_use.name);
    } else {
        snprintf(sub, sizeof sub, "%d kept \xe2\x80\xa2 none in use", n);
    }
    st_page_title(scr, ST_X0, ST_EDGE, LW, "Rifles", sub, 32);
    st_button(scr, ST_X0 + ST_CW - 220, ST_EDGE, 220, 96, "Add a rifle", NULL);

    /* the list, found by typing */
    lv_obj_t *find = st_card(scr, ST_X0, 128, LW, 96, st_c->card, true);
    int shown[MAX], n_shown = 0;
    for (int i = 0; i < n; i++) {
        if (matches(&s_list[i], s_r.find)) {
            shown[n_shown++] = i;
        }
    }
    if (s_r.find[0]) {
        lv_obj_align(st_typed(find, s_r.find, NULL, ST_BODY, true), LV_ALIGN_LEFT_MID, 20, 0);
        char count[24];
        snprintf(count, sizeof count, "%d of %d", n_shown, n);
        lv_obj_align(st_line(find, count, ST_CAP, st_c->caption, 0), LV_ALIGN_RIGHT_MID, -20, 0);
    } else {
        lv_obj_align(st_line(find, "Type to find a rifle", ST_BODY, st_c->caption, 0), LV_ALIGN_LEFT_MID, 20, 0);
    }
    /* the page open: the one picked, else the first found */
    int open = -1;
    for (int k = 0; k < n_shown; k++) {
        open = strcmp(s_list[shown[k]].name, s_r.open) == 0 ? shown[k] : open;
    }
    if (open < 0 && n_shown > 0) {
        open = shown[0];
        st_copy(s_r.open, sizeof s_r.open, s_list[open].name);
    }
    lv_obj_t *list = st_box(scr, ST_X0, 240, LW, 640 - 240);
    lv_obj_set_scrollable(list, true);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    int y = 0;
    for (int k = 0; k < n_shown; k++, y += 104) {
        const st_rifle_t *r = &s_list[shown[k]];
        char line[64], day[16];
        bool used_today = false;
        st_rifles_day(r->used, day, sizeof day);
        used_today = strcmp(day, "today") == 0;
        snprintf(line, sizeof line, "%s%s%s%s", r->calibre, day[0] ? " \xe2\x80\xa2 " : "", used_today ? "used " : "",
                 day);
        lv_obj_t *row = rifle_row(list, y, r->name, line, any_in_use && strcmp(r->name, in_use.name) == 0,
                                  shown[k] == open);
        st_on_tap(row, open_tap, (void *)(intptr_t)shown[k]);
        st_focus_add(row, shown[k] == open);
    }
    if (n_removed > 0 && !s_r.find[0]) {           /* the list's last row while any is there */
        char line[32];
        snprintf(line, sizeof line, "%d kept until removed for good", n_removed);
        lv_obj_t *row = rifle_row(list, y, "Removed rifles", line, false, false);
        st_on_tap(row, removed_tap, NULL);
    }
    if (open >= 0) {
        lv_obj_t *head = lv_obj_get_child(list, 0);
        for (int k = 0; k < n_shown; k++) {
            if (shown[k] == open && k >= 4) {
                lv_obj_scroll_to_y(list, (k - 3) * 104, LV_ANIM_OFF);
            }
        }
        (void)head;
    }

    if (open < 0) {
        const char *keys[] = {"a \xe2\x80\xa6 z", "find", "\xe2\x86\x91 \xe2\x86\x93", "rifles", NULL};
        st_key_strip(scr, keys);
        return;
    }
    /* the rifle's page: where it came from, its values, what is done to it */
    const st_rifle_t *r = &s_list[open];
    bool this_in_use = any_in_use && strcmp(r->name, in_use.name) == 0;
    if (!this_in_use) {                             /* for the rifle in use it is not drawn: the tick says it */
        lv_obj_t *use = st_card(scr, ST_X0 + ST_CW - 220 - ST_GAP - 280, ST_EDGE, 280, 96, st_c->main, true);
        st_centred(use, "Use this rifle", ST_BODY, st_c->on, NULL, st_c->on, ST_CAP);
        st_on_tap(use, use_tap, NULL);
    }
    lv_obj_t *head = st_stacked(st_box(scr, RX, 128, RW, 64), 0);
    lv_obj_set_style_pad_row(head, 0, 0);
    st_line(head, r->name, 32, st_c->ink, RW);
    char from[64], day[16];
    st_rifles_day(r->added, day, sizeof day);
    snprintf(from, sizeof from, "from %s%s%s", r->source[0] ? r->source : "the card", day[0] ? " \xe2\x80\xa2 " : "",
             day);
    st_line(head, from, ST_CAP, st_c->caption, RW);
    char v[6][40];
    snprintf(v[0], sizeof v[0], "%.0f m/s", r->velocity_ms);
    snprintf(v[1], sizeof v[1], "%.0f m", r->zero_m);
    snprintf(v[2], sizeof v[2], "%.0f mm", r->sight_mm);
    snprintf(v[3], sizeof v[3], "1:%g in, %s", r->twist_in, r->twist_right ? "right" : "left");
    snprintf(v[4], sizeof v[4], "%s %.3g", r->drag, r->bc);
    snprintf(v[5], sizeof v[5], "%.0f gr \xe2\x80\xa2 %.3f in", r->bullet_gr, r->diameter_in);
    static const char *const CAPS[6] = {"Velocity", "Zero", "Sight height", "Twist", "Drag", "Bullet"};
    int vw = (RW - ST_GAP) / 2;
    for (int i = 0; i < 6; i++) {
        value_row(scr, RX + (i % 2) * (vw + ST_GAP), 208 + (i / 2) * 104, vw, CAPS[i], v[i]);
    }
    int bw = (RW - 2 * ST_GAP) / 3;
    lv_obj_t *dup = st_card(scr, RX, 544, bw, 96, st_c->card, true);
    st_centred(dup, "Duplicate", ST_BODY, st_c->ink, "for a new load", st_c->caption, ST_CAP);
    st_on_tap(dup, duplicate_tap, NULL);
    st_button(scr, RX + bw + ST_GAP, 544, bw, 96, "Rename", NULL);
    if (!this_in_use) {                             /* the rifle in use can't be removed */
        lv_obj_t *rm = st_button(scr, RX + 2 * (bw + ST_GAP), 544, bw, 96, "Remove", NULL);
        st_on_tap(rm, remove_tap, NULL);
    }
    const char *keys[] = {"a \xe2\x80\xa6 z", "find", "\xe2\x86\x91 \xe2\x86\x93", "rifles", "Enter", "use this rifle",
                          "Tab", "its values", NULL};
    st_key_strip(scr, keys);
}

static bool key(uint32_t k, int arg) {
    (void)arg;
    size_t n = strlen(s_r.find);
    if (k >= 0x20 && k < 0x7f && (isalnum((int)k) || k == '.' || k == '-' || k == ' ')) {
        if (n + 1 < sizeof s_r.find) {
            s_r.find[n] = (char)k;
            s_r.find[n + 1] = 0;
            s_r.open[0] = 0;                        /* the first found opens */
        }
    } else if (k == LV_KEY_BACKSPACE && n > 0) {
        s_r.find[n - 1] = 0;
        s_r.open[0] = 0;
    } else if (k == LV_KEY_UP || k == LV_KEY_DOWN) {
        int list = st_rifles_list(s_list, MAX, false), at = -1, shown[MAX], n_shown = 0;
        for (int i = 0; i < list; i++) {
            if (matches(&s_list[i], s_r.find)) {
                at = strcmp(s_list[i].name, s_r.open) == 0 ? n_shown : at;
                shown[n_shown++] = i;
            }
        }
        if (n_shown == 0) {
            return true;
        }
        at = at < 0 ? 0 : (at + (k == LV_KEY_UP ? n_shown - 1 : 1)) % n_shown;
        st_copy(s_r.open, sizeof s_r.open, s_list[shown[at]].name);
    } else if (k == LV_KEY_ENTER) {
        if (s_r.open[0]) {
            st_rifles_use(s_r.open);
        }
    } else {
        return false;
    }
    st_nav_refresh();
    return true;
}

const st_page_t st_page_rifles = {.name = "rifles", .part = ST_PART_RIFLES, .build = build, .key = key};

/* ---- removed rifles ------------------------------------------------------------------------------------------- */

static st_rifle_t s_removed[MAX];

static void back_tap(void *arg) {
    (void)arg;
    st_nav_back();
}

static void put_back_tap(void *arg) {
    st_rifles_put_back(s_removed[(intptr_t)arg].name);
    st_nav_refresh();
}

static void build_removed(lv_obj_t *scr, int arg) {
    (void)arg;
    st_rail(scr, ST_PART_RIFLES);
    st_on_tap(st_back(scr, ST_X0, ST_EDGE), back_tap, NULL);
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, ST_CW - 96 - ST_GAP, "Removed rifles",
                  "kept on the card until removed for good", 32);
    int n = st_rifles_list(s_removed, MAX, true);
    lv_obj_t *list = st_box(scr, ST_X0, 128, ST_CW, 528 - 128);
    lv_obj_set_scrollable(list, n > 4);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < n; i++) {
        char line[64], day[16];
        st_rifles_day(s_removed[i].removed, day, sizeof day);
        snprintf(line, sizeof line, "%s \xe2\x80\xa2 removed %s", s_removed[i].calibre, day);
        lv_obj_t *r = st_card(list, 0, i * 104, ST_CW - 220 - ST_GAP, 96, st_c->card, true);
        lv_obj_t *col = st_stacked(r, 20);
        st_line(col, s_removed[i].name, ST_BODY, st_c->ink, ST_CW - 280);
        st_line(col, line, ST_CAP, st_c->caption, 0);
        st_focus_add(r, i == 0);
        lv_obj_t *put = st_button(list, ST_CW - 220, i * 104, 220, 96, "Put back", NULL);
        st_on_tap(put, put_back_tap, (void *)(intptr_t)i);
    }
    if (n > 0) {
        lv_obj_t *forget = st_card(scr, ST_X0, 544, 360, 96, st_c->danger, true);
        st_centred(forget, "Remove for good\xe2\x80\xa6", ST_BODY, st_c->on, "asks first", st_c->on_soft, ST_CAP);
    }
    const char *keys[] = {"\xe2\x86\x91 \xe2\x86\x93", "rifles", "Enter", "put the first one back", "Esc", "back", NULL};
    st_key_strip(scr, n > 0 ? keys : keys + 4);
}

static bool key_removed(uint32_t k, int arg) {
    (void)arg;
    if (k == LV_KEY_ENTER) {
        if (st_rifles_list(s_removed, MAX, true) > 0) {
            st_rifles_put_back(s_removed[0].name);
            st_nav_refresh();
        }
        return true;
    }
    return false;
}

const st_page_t st_page_removed = {.name = "removed", .part = ST_PART_RIFLES, .build = build_removed,
                                   .key = key_removed};
