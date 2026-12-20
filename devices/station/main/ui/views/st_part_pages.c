/*
 * Settings (35.12), in 35.18's frame: a proposal, of which only the Skin row is approved (2026-12-20), so the page is
 * the board's frame with that row alone: the list with Screen and keys open, the Skin row beside it. The other
 * settings are not shown until they are approved and built.
 */
#include <string.h>

#include "st_frame.h"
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

static void build_settings(lv_obj_t *scr, int arg) {
    (void)arg;
    st_frame(scr, "Settings", ST_FRAME_BACK);
    /* the list: the one group there is, open; its second line what it holds now */
    lv_obj_t *row = st_card(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_ROW_W, ST_LIST_ROW_H, st_c->current, false);
    lv_obj_t *c = st_stacked(row, 16);
    lv_obj_set_style_pad_row(c, 0, 0);
    st_line(c, "Screen and keys", ST_BODY, st_c->ink, ST_LIST_ROW_W - 32);
    st_line(c, SKIN_NAMES[st_theme_skin()], ST_CAP, st_c->caption, ST_LIST_ROW_W - 32);
    /* beside it, the Skin row: a tap wears the next */
    lv_obj_t *skin = st_field_row(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, 96, "Skin", SKIN_NAMES[st_theme_skin()], NULL,
                                  false, false);
    st_on_tap(skin, next_skin, NULL);
    st_focus_add(skin, true);
}

const st_page_t st_page_settings = {.name = "settings", .build = build_settings};
