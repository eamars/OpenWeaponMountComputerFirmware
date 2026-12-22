/*
 * 35.0 The first page: the station's places, and no Back. The station starts here with no match loaded; with one, it
 * starts on the match, and Back leads here. Only the places that open a page are shown.
 */
#include "st_data.h"
#include "st_frame.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_own.h"
#include "st_views.h"

#define TILE_W ((ST_CONTENT_W - 3 * ST_GAP) / 4)
#define TILE_H ((ST_BODY_ACT_H - ST_GAP) / 2)        /* two rows above its action */

static void open_load(void *arg) {
    (void)arg;
    st_own_leave();
    st_nav_go(&st_page_load, 0);
}

static void open_place(void *arg) {
    st_nav_go((const st_page_t *)arg, 0);
}

static void place(lv_obj_t *scr, int i, const lv_image_dsc_t *icon, const char *name, const st_page_t *page,
                  bool first) {
    lv_obj_t *c = st_card(scr, ST_CONTENT_X + (i % 4) * (TILE_W + ST_GAP), ST_BODY_Y + (i / 4) * (TILE_H + ST_GAP),
                          TILE_W, TILE_H, st_c->card, true);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 20, 0);
    st_icon(c, icon, st_c->accent);
    st_line(c, name, ST_BODY, st_c->ink, 0);
    st_on_tap(c, open_place, (void *)page);
    st_focus_add(c, first);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    bool match = st_own_match();
    st_frame(scr, NULL, 0);                     /* the first page: no Back, no title */
    st_on_tap(st_action(scr, 0, 1, "Load a match", NULL, !match), open_load, NULL);
    int i = 0;
    if (match) {
        place(scr, i++, &st_icon_place_match, "Match", &st_page_match, true);
    }
    place(scr, i++, &st_icon_place_practice, "Practice", &st_page_practice, false);
    place(scr, i++, &st_icon_place_dope, "Dope card", &st_page_dope, false);
    place(scr, i++, &st_icon_place_weather, "Weather", &st_page_weather, false);
    place(scr, i++, &st_icon_place_rifles, "Rifles", &st_page_rifles, false);
    place(scr, i++, &st_icon_place_settings, "Settings", &st_page_settings, false);
}

const st_page_t st_page_home = {.name = "home", .build = build};
