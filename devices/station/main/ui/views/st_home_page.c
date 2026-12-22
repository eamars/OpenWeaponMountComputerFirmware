/*
 * 35.0 The first page: the station's places, and no Back. The station starts here. Match opens the match in use, or
 * with none the matches on the card.
 */
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_own.h"
#include "st_views.h"

#define TILE_W ((ST_CONTENT_W - 3 * ST_GAP) / 4)
#define TILE_H ((ST_BODY_H - ST_GAP) / 2)

static void open_place(void *arg) {
    st_nav_go((const st_page_t *)arg, 0);
}

static uint32_t update_state(void) {
    return strcmp(st_platform_update().state, "offered") == 0;
}

/* tag: NULL, or what to look at there */
static void place(lv_obj_t *scr, int i, const lv_image_dsc_t *icon, const char *name, const char *tag,
                  const st_page_t *page) {
    lv_obj_t *c = st_card(scr, ST_CONTENT_X + (i % 4) * (TILE_W + ST_GAP), ST_BODY_Y + (i / 4) * (TILE_H + ST_GAP),
                          TILE_W, TILE_H, st_c->card, true);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 20, 0);
    st_icon(c, icon, st_c->accent);
    st_line(c, name, ST_BODY, st_c->ink, 0);
    if (tag) {
        st_tag(c, tag, ST_CAP);
    }
    st_on_tap(c, open_place, (void *)page);
    st_focus_add(c, i == 0);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_nav_watch(scr, update_state, 1000);
    st_frame(scr, NULL, 0);                     /* the first page: no Back, no title */
    place(scr, 0, &st_icon_place_match, "Match", NULL, st_own_match() ? &st_page_match : &st_page_load);
    place(scr, 1, &st_icon_place_practice, "Practice", NULL, &st_page_practice);
    place(scr, 2, &st_icon_place_dope, "Dope card", NULL, &st_page_dope);
    place(scr, 3, &st_icon_place_weather, "Weather", NULL, &st_page_weather);
    place(scr, 4, &st_icon_place_rifles, "Rifles", NULL, &st_page_rifles);
    place(scr, 5, &st_icon_place_settings, "Settings", update_state() ? "Update" : NULL, &st_page_settings);
}

const st_page_t st_page_home = {.name = "home", .build = build};
