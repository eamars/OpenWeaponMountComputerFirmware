/*
 * 35.5 Rifles, in 35.18's frame: any number, kept on the card, found by typing, sorted by use; the open one's values
 * beside the list, read only, as the Kestrel gave them. Remove moves a rifle to Removed rifles, kept until removed for
 * good, which asks first; Put back restores one whole. Add a rifle comes with the Kestrel's link on the station.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_frame.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_rifles.h"
#include "st_views.h"

#define HALF ((ST_DETAIL_W - ST_GAP) / 2)

static struct {
    char find[24];              /* typed to find a rifle */
    char before[24];            /* what it was as the screen's keyboard opened: Cancel puts it back */
    bool keyboard;              /* the screen's keyboard up: the find box touched (35.18) */
    char open[48];              /* the rifle open beside the list */
    char removed_open[48];      /* the removed rifle open */
} s_r;

static st_rifle_t *s_list;      /* the service's list (st_rifles_list), in the page's order */

/* Room for n of a thing, kept between builds; false when there is none */
static bool room_for(void **at, int *room, int n, size_t size) {
    if (n <= *room) {
        return true;
    }
    void *more = realloc(*at, (size_t)n * size);
    if (!more) {
        return false;
    }
    *at = more;
    *room = n;
    return true;
}

/* The list in the order it opened with: the rifle in use first, then the latest used. Using one changes both, but the
 * rows stay where they stand until the page is left, so a touch never moves the row under it. */
static char (*s_order)[48];
static int s_n_order, s_order_room;

static int keep_order(int n) {
    if (!st_nav_again()) {
        s_n_order = room_for((void **)&s_order, &s_order_room, n, sizeof *s_order) ? n : 0;
        for (int i = 0; i < s_n_order; i++) {
            st_copy(s_order[i], sizeof s_order[i], s_list[i].name);
        }
        return n;
    }
    st_rifle_t *sorted = malloc((size_t)(n > 0 ? n : 1) * sizeof *sorted);
    bool *placed = calloc((size_t)(n > 0 ? n : 1), sizeof *placed);
    if (!sorted || !placed) {
        free(sorted);
        free(placed);
        return n;                   /* out of memory: the list as the service sorts it */
    }
    int k = 0;
    for (int o = 0; o < s_n_order; o++) {           /* those it opened with, where they stood */
        for (int i = 0; i < n; i++) {
            if (!placed[i] && strcmp(s_list[i].name, s_order[o]) == 0) {
                sorted[k++] = s_list[i];
                placed[i] = true;
                break;
            }
        }
    }
    for (int i = 0; i < n; i++) {                   /* any added since, after them */
        if (!placed[i]) {
            sorted[k++] = s_list[i];
        }
    }
    memcpy(s_list, sorted, (size_t)k * sizeof *s_list);
    free(sorted);
    free(placed);
    return k;
}

/* The rows found by typing: their places in the list */
static int *s_shown, s_shown_room;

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

static void remove_tap(void *arg) {
    (void)arg;
    st_rifles_remove(s_r.open);                 /* to Removed rifles, from where Put back restores it */
    s_r.open[0] = 0;
    st_nav_refresh();
}

/* Under a rifle's name: its calibre when its file gives one, else its velocity and zero as the Kestrel gave them */
static void row_line(const st_rifle_t *r, const char *after, char *out, size_t len) {
    if (r->calibre[0]) {
        snprintf(out, len, "%s%s%s", r->calibre, after[0] ? " \xe2\x80\xa2 " : "", after);
    } else {
        snprintf(out, len, "%.0f m/s \xe2\x80\xa2 zero %.0f m%s%s", r->velocity_ms, r->zero_m,
                 after[0] ? " \xe2\x80\xa2 " : "", after);
    }
}

static void removed_tap(void *arg) {
    (void)arg;
    st_nav_go(&st_page_removed, 0);
}

/* A value read, not touched: its name over it, no fill (35.18) */
static void value_box(lv_obj_t *scr, int x, int y, int w, const char *name, const char *value) {
    lv_obj_t *col = st_stacked(st_box(scr, x, y, w, 96), 20);
    lv_obj_set_style_pad_row(col, 2, 0);
    st_line(col, name, ST_CAP, st_c->caption, w - 40);
    st_line(col, value, ST_VALUE, st_c->ink, w - 40);
}

/* A rifle's values, two to a line under its label */
static void values(lv_obj_t *scr, const st_rifle_t *r, bool all) {
    char v[6][40];
    snprintf(v[0], sizeof v[0], "%.0f m/s", r->velocity_ms);
    snprintf(v[1], sizeof v[1], "%.0f m", r->zero_m);
    snprintf(v[2], sizeof v[2], "%.0f mm", r->sight_mm);
    snprintf(v[3], sizeof v[3], "1:%g in, %s", r->twist_in, r->twist_right ? "right" : "left");
    if (r->bc > 0) {
        snprintf(v[4], sizeof v[4], "%s %.3g", r->drag, r->bc);
    } else {
        snprintf(v[4], sizeof v[4], "Custom curve");   /* the bullet's own drag curve, which has no BC */
    }
    snprintf(v[5], sizeof v[5], "%.0f gr \xe2\x80\xa2 %.3f in", r->bullet_gr, r->diameter_in);
    static const char *const NAMES[6] = {"Velocity", "Zero", "Sight height", "Twist", "Drag", "Bullet"};
    static const int SHORT[4] = {0, 1, 3, 5};       /* a removed rifle's: enough to know it again */
    int n = all ? 6 : 4;
    for (int i = 0; i < n; i++) {
        int k = all ? i : SHORT[i];
        value_box(scr, ST_DETAIL_X + (i % 2) * (HALF + ST_GAP), ST_BODY_Y + 88 + (i / 2) * 112, HALF, NAMES[k], v[k]);
    }
}

static void find_tap(void *arg) {
    (void)arg;
    if (st_tap_by_touch()) {                    /* reached by the keys, it is typed into as it stands */
        st_copy(s_r.before, sizeof s_r.before, s_r.find);
        s_r.keyboard = true;
        st_nav_refresh();
    }
}

static bool key(uint32_t k, int arg);

/* The screen's keys: as the keyboard's, but OK and Cancel close it, Cancel putting the words back */
static void keyboard_key(uint32_t k) {
    if (k == LV_KEY_ENTER || k == LV_KEY_ESC) {
        if (k == LV_KEY_ESC) {
            st_copy(s_r.find, sizeof s_r.find, s_r.before);
            s_r.open[0] = 0;
        }
        s_r.keyboard = false;
        st_nav_refresh();
        return;
    }
    key(k, -1);
}

static void show_all_tap(void *arg) {
    (void)arg;
    s_r.find[0] = 0;
    s_r.open[0] = 0;
    st_nav_refresh();
}

static void build_list(lv_obj_t *scr, int arg);

static void build(lv_obj_t *scr, int arg) {
    build_list(scr, arg);
    if (s_r.keyboard) {
        st_keyboard(scr, "Find a rifle", s_r.find, keyboard_key);
    }
}

static void build_list(lv_obj_t *scr, int arg) {
    (void)arg;
    st_frame(scr, "Rifles", ST_FRAME_BACK);
    int n, n_removed;
    s_list = st_rifles_list(false, &n);
    n = keep_order(n);
    st_rifles_list(true, &n_removed);
    st_rifle_t in_use;
    bool any_in_use = st_rifles_in_use(&in_use);
    int *shown = room_for((void **)&s_shown, &s_shown_room, n, sizeof *s_shown) ? s_shown : NULL, n_shown = 0;
    for (int i = 0; i < n && shown; i++) {
        if (matches(&s_list[i], s_r.find)) {
            shown[n_shown++] = i;
        }
    }
    /* the one open: the one picked, else the first found */
    int open = -1;
    for (int k = 0; k < n_shown; k++) {
        open = strcmp(s_list[shown[k]].name, s_r.open) == 0 ? shown[k] : open;
    }
    if (open < 0 && n_shown > 0) {
        open = shown[0];
        st_copy(s_r.open, sizeof s_r.open, s_list[open].name);
    }
    bool this_in_use = open >= 0 && any_in_use && strcmp(s_list[open].name, in_use.name) == 0;

    bool none = s_r.find[0] && n_shown == 0;   /* what is typed matches no rifle (35.5) */

    /* the rail: Use this rifle and Remove, unless it is the one in use (its tick says so); Show all, while nothing is
     * found; Removed, while any is there */
    int a = 0;
    if (open >= 0 && !this_in_use) {
        st_on_tap(st_rail_action(scr, a++, "Use this rifle", NULL, true), use_tap, NULL);
        st_on_tap(st_rail_action(scr, a++, "Remove", "this rifle", false), remove_tap, NULL);
    }
    char all[24];
    snprintf(all, sizeof all, "%d rifle%s", n, n == 1 ? "" : "s");
    if (none) {
        st_on_tap(st_rail_action(scr, a++, "Show all", all, true), show_all_tap, NULL);
    }
    if (n_removed > 0) {
        char sub[24];
        snprintf(sub, sizeof sub, "%d rifle%s", n_removed, n_removed == 1 ? "" : "s");
        st_on_tap(st_rail_action(scr, a++, "Removed", sub, false), removed_tap, NULL);
    }

    /* found by typing, then the list */
    lv_obj_t *find = st_card(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_ROW_W, 96, st_c->card, true);
    st_on_tap(find, find_tap, NULL);
    if (s_r.find[0]) {
        lv_obj_align(st_typed(find, s_r.find, NULL, ST_BODY, true), LV_ALIGN_LEFT_MID, 20, 0);
        if (none) {
            lv_obj_align(st_line(find, "none", ST_CAP, st_c->caption, 0), LV_ALIGN_RIGHT_MID, -20, 0);
        }
    } else {
        lv_obj_align(st_line(find, "Type to find a rifle", ST_BODY, st_c->caption, 0), LV_ALIGN_LEFT_MID, 20, 0);
    }
    lv_obj_t *list = st_list(scr, ST_BODY_Y + 96 + ST_GAP);
    lv_obj_t *open_row = NULL;
    for (int k = 0; k < n_shown; k++) {
        const st_rifle_t *r = &s_list[shown[k]];
        char line[80], day[16], used[24];
        st_rifles_day(r->used, day, sizeof day);
        snprintf(used, sizeof used, "%s%s", strcmp(day, "today") == 0 ? "used " : "", day);
        row_line(r, used, line, sizeof line);
        lv_obj_t *row = st_list_row(list, k, r->name, line, any_in_use && strcmp(r->name, in_use.name) == 0,
                                    shown[k] == open);
        st_on_tap(row, open_tap, (void *)(intptr_t)shown[k]);
        st_focus_add(row, a == 0 && shown[k] == open);
        open_row = shown[k] == open ? row : open_row;
    }
    st_nav_list(list, open_row);
    if (none) {
        char words[64];
        snprintf(words, sizeof words, "No rifle matches \xe2\x80\x9c%s\xe2\x80\x9d", s_r.find);
        snprintf(all + strlen(all), sizeof all - strlen(all), " in all");
        st_label(scr, ST_CONTENT_X + 20, ST_BODY_Y + 96 + ST_GAP, ST_LIST_ROW_W - 20, words, ST_BODY, all, false);
    }
    if (open < 0) {
        return;
    }
    /* the open one: where it came from, its values */
    const st_rifle_t *r = &s_list[open];
    char from[64], day[16];
    st_rifles_day(r->added, day, sizeof day);
    snprintf(from, sizeof from, "from %s%s%s", r->source[0] ? r->source : "the card", day[0] ? " \xe2\x80\xa2 " : "", day);
    st_label(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, r->name, ST_BODY, from, false);
    values(scr, r, true);
}

static bool key(uint32_t k, int arg) {
    bool closed = s_r.keyboard && arg >= 0;     /* a key on the keyboard closes the screen's: typing goes on in place */
    if (closed) {
        s_r.keyboard = false;
        if (k == LV_KEY_ESC) {
            st_nav_refresh();
            return true;
        }
    }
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
        int list, at = -1, n_shown = 0;
        s_list = st_rifles_list(false, &list);
        int *shown = room_for((void **)&s_shown, &s_shown_room, list, sizeof *s_shown) ? s_shown : NULL;
        for (int i = 0; i < list && shown; i++) {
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
    } else {
        if (closed) {
            st_nav_refresh();
        }
        return closed;
    }
    st_nav_refresh();
    return true;
}

const st_page_t st_page_rifles = {.name = "rifles", .build = build, .key = key};

/* ---- removed rifles ------------------------------------------------------------------------------------------- */

static st_rifle_t *s_removed;   /* the service's list of the removed */

static int removed_list(void) {
    int n;
    s_removed = st_rifles_list(true, &n);
    return n;
}

static int removed_open(int n) {
    for (int i = 0; i < n; i++) {
        if (strcmp(s_removed[i].name, s_r.removed_open) == 0) {
            return i;
        }
    }
    return n > 0 ? 0 : -1;
}

static void removed_open_tap(void *arg) {
    st_copy(s_r.removed_open, sizeof s_r.removed_open, s_removed[(intptr_t)arg].name);
    st_nav_refresh();
}

static void put_back_tap(void *arg) {
    (void)arg;
    int n = removed_list(), at = removed_open(n);
    if (at >= 0) {
        st_rifles_put_back(s_removed[at].name);
    }
    s_r.removed_open[0] = 0;
    if (removed_list() > 0) {
        st_nav_refresh();
    } else {
        st_nav_back();                              /* the last one gone: nothing left to show */
    }
}

static void forget(void *arg) {
    (void)arg;
    st_rifles_forget(s_r.removed_open);
    s_r.removed_open[0] = 0;
    if (removed_list() > 0) {
        st_nav_refresh();
    } else {
        st_nav_back();                              /* the last one gone: nothing left to show */
    }
}

static void forget_tap(void *arg) {
    (void)arg;
    int n = removed_list(), at = removed_open(n);
    if (at < 0) {
        return;
    }
    st_copy(s_r.removed_open, sizeof s_r.removed_open, s_removed[at].name);
    char title[96];
    snprintf(title, sizeof title, "Remove %s for good?", s_removed[at].name);
    st_ask(title, "Its values and its record are deleted from the card.", "Remove", forget, NULL);
}

static void build_removed(lv_obj_t *scr, int arg) {
    (void)arg;
    st_frame(scr, "Removed rifles", ST_FRAME_BACK);
    int n = removed_list(), at = removed_open(n);
    if (at < 0) {
        return;
    }
    st_on_tap(st_rail_action(scr, 0, "Put back", NULL, true), put_back_tap, NULL);
    st_on_tap(st_rail_action(scr, 1, "Remove", "for good\xe2\x80\xa6", false), forget_tap, NULL);
    lv_obj_t *list = st_list(scr, ST_BODY_Y);
    lv_obj_t *open_row = NULL;
    for (int i = 0; i < n; i++) {
        char line[80], when[16], removed[24];
        st_rifles_day(s_removed[i].removed, when, sizeof when);
        snprintf(removed, sizeof removed, "removed %s", when);
        row_line(&s_removed[i], removed, line, sizeof line);
        lv_obj_t *r = st_list_row(list, i, s_removed[i].name, line, false, i == at);
        st_on_tap(r, removed_open_tap, (void *)(intptr_t)i);
        open_row = i == at ? r : open_row;
    }
    st_nav_list(list, open_row);
    char day[16], sub[32];
    st_rifles_day(s_removed[at].removed, day, sizeof day);
    snprintf(sub, sizeof sub, "removed %s", day);
    st_label(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, s_removed[at].name, ST_BODY, sub, false);
    values(scr, &s_removed[at], false);
}

static bool key_removed(uint32_t k, int arg) {
    (void)arg;
    if (k != LV_KEY_UP && k != LV_KEY_DOWN) {
        return false;
    }
    int n = removed_list(), at = removed_open(n);
    if (n > 0) {
        st_copy(s_r.removed_open, sizeof s_r.removed_open, s_removed[(at + (k == LV_KEY_UP ? n - 1 : 1)) % n].name);
        st_nav_refresh();
    }
    return true;
}

const st_page_t st_page_removed = {.name = "removed", .build = build_removed, .key = key_removed};
