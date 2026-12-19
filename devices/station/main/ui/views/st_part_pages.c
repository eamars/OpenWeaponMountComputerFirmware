/*
 * Settings (35.12): a proposal, of which only the Skin row is approved (2026-12-20), so the page is the board's frame
 * with that row alone: the list on the left with Screen and keys open, the Skin row on its page. The other settings
 * are not shown until they are approved and built.
 */
#include <string.h>

#include "st_kit.h"
#include "st_nav.h"
#include "st_platform.h"
#include "st_views.h"

static const char *const SKIN_KEYS[ST_SKINS] = {"standard", "claude", "deepseek"};
static const char *const SKIN_NAMES[ST_SKINS] = {"Standard", "Claude", "DeepSeek"};

/* The next skin, kept at once and worn at once: a setting is changed where it is, and nothing asks first */
static void next_skin(void *arg) {
    (void)arg;
    const char *next = SKIN_KEYS[(st_theme_skin() + 1) % ST_SKINS];
    st_platform_set_setting("skin", next);
    st_theme_use(next);
    st_nav_refresh();
}

#define SET_LW 380                              /* the list's width (proposal_boards.py, SET_LW) */

static void build_settings(lv_obj_t *scr, int arg) {
    (void)arg;
    st_rail(scr, ST_PART_SETTINGS);
    st_page_title(scr, ST_X0, ST_EDGE, ST_CW, "Settings", "the station's own; the rifle's unit keeps its", 32);
    /* the list: the one page there is, open (the pale fill: where you are) */
    lv_obj_t *row = st_card(scr, ST_X0, 128, SET_LW, 96, st_c->current, false);
    lv_obj_t *c = st_stacked(row, 20);
    st_line(c, "Screen and keys", ST_BODY, st_c->ink, SET_LW - 40);
    st_line(c, "the skin", ST_CAP, st_c->caption, SET_LW - 40);
    /* its page: its name, then the Skin row, the page's width (the board puts it after Light and Dark, not built) */
    int rx = ST_X0 + SET_LW + ST_GAP, rw = ST_CW - SET_LW - ST_GAP;
    lv_obj_t *head = st_box(scr, rx, 128, rw, 64);
    lv_obj_align(st_line(head, "Screen and keys", ST_BODY, st_c->ink, rw), LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *skin = st_value_row(scr, rx, 208, rw, "Skin", SKIN_NAMES[st_theme_skin()], NULL);
    st_on_tap(skin, next_skin, NULL);
    st_focus_add(skin, true);
    const char *keys[] = {"Enter", "the next skin", "M W R", "the other parts", NULL};
    st_key_strip(scr, keys);
}

const st_page_t st_page_settings = {.name = "settings", .part = ST_PART_SETTINGS, .build = build_settings};
