/* The loader's page, plain: what the flash holds, then the apps on the card. In the LVGL lock */
#include <stdio.h>
#include <string.h>

#include "loader.h"
#include "lvgl.h"

LV_FONT_DECLARE(plex_24)
LV_FONT_DECLARE(plex_32)

#define SCREEN lv_color_hex(0xf4f4f1)
#define CARD lv_color_hex(0xe2e2df)
#define CURRENT lv_color_hex(0xfbd9bb)
#define ACCENT lv_color_hex(0xb34d00)
#define INK lv_color_hex(0x161616)
#define CAPTION lv_color_hex(0x5c5c5c)

static app_file_t s_apps[APPS_MAX];

static lv_obj_t *words(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t colour, int x, int y) {
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, colour, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

static lv_obj_t *page(const char *title) {
    lv_obj_t *s = lv_screen_active();
    lv_obj_clean(s);
    lv_obj_set_style_bg_color(s, SCREEN, 0);
    words(s, title, &plex_32, INK, 36, 44);
    return s;
}

static lv_obj_t *row(lv_obj_t *list, const char *name, const char *sub, lv_color_t fill) {
    lv_obj_t *r = lv_obj_create(list);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, 1200, 96);
    lv_obj_set_style_bg_color(r, fill, 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(r, 16, 0);
    words(r, name, &plex_32, INK, 20, 10);
    words(r, sub, &plex_24, CAPTION, 20, 54);
    return r;
}

static void app_tap(lv_event_t *e) {
    loader_load(&s_apps[(intptr_t)lv_event_get_user_data(e)]);
}

static void flash_tap(lv_event_t *e) {
    (void)e;
    loader_start_app();
}

void loader_ui_list(const app_file_t *apps, int n) {
    lv_obj_t *s = page("Applications");
    lv_obj_t *list = lv_obj_create(s);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list, 16, 128);
    lv_obj_set_size(list, 1248, 576);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 16, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    char name[32], version[32], sub[96];
    if (app_flash_read(name, version)) {
        snprintf(sub, sizeof sub, "%s \xe2\x80\xa2 in the flash, starts at once", version);
        lv_obj_add_event_cb(row(list, name, sub, CURRENT), flash_tap, LV_EVENT_CLICKED, NULL);
    }
    memcpy(s_apps, apps, sizeof apps[0] * (size_t)n);
    for (int i = 0; i < n; i++) {
        snprintf(sub, sizeof sub, "%.31s \xe2\x80\xa2 %.1f MB%s%s", apps[i].version, apps[i].size / 1048576.0,
                 apps[i].why[0] ? " \xe2\x80\xa2 " : "", apps[i].why);
        lv_obj_add_event_cb(row(list, apps[i].name, sub, CARD), app_tap, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
    if (n == 0) {
        row(list, "No apps on the card", "a firmware file (.bin) in its folder apps", SCREEN);
    }
}

void loader_ui_copy(const app_file_t *app, const app_copy_t *at) {
    static lv_obj_t *bar, *percent;
    static char of[sizeof app->path];
    if (at->done <= 64 * 1024 || strcmp(of, app->path) != 0) {
        char title[64];
        snprintf(title, sizeof title, "Loading %s", app->name);
        lv_obj_t *s = page(title);
        snprintf(of, sizeof of, "%s", app->path);
        bar = lv_bar_create(s);
        lv_obj_set_pos(bar, 36, 160);
        lv_obj_set_size(bar, 1208, 24);
        lv_obj_set_style_bg_color(bar, CARD, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(bar, ACCENT, LV_PART_INDICATOR);
        percent = words(s, "", &plex_32, INK, 36, 208);
    }
    const int p = (int)((uint64_t)at->done * 100 / at->total);
    lv_bar_set_value(bar, p, LV_ANIM_OFF);
    lv_label_set_text_fmt(percent, "%d%%", p);
}

void loader_ui_failed(const app_file_t *app, const char *why) {
    char title[64];
    snprintf(title, sizeof title, "%s was not loaded", app->name);
    lv_obj_t *s = page(title);
    words(s, why, &plex_32, CAPTION, 36, 160);
    words(s, "Switch the Tab5 off and on to try again", &plex_24, CAPTION, 36, 216);
}
