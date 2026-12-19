/*
 * Settings (35.12): a proposal not yet decided, so its page shows its rail and its name, and nothing it does not
 * have.
 */
#include "st_kit.h"
#include "st_views.h"

static void build_part(lv_obj_t *scr, st_part_t part, const char *title) {
    st_rail(scr, part);
    st_page_title(scr, ST_X0, ST_EDGE, ST_CW, title, NULL, 32);
}

static void build_settings(lv_obj_t *scr, int arg) {
    (void)arg;
    build_part(scr, ST_PART_SETTINGS, "Settings");
}

const st_page_t st_page_settings = {.name = "settings", .part = ST_PART_SETTINGS, .build = build_settings};
