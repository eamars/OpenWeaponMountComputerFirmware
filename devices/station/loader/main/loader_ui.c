/* The loader's pages: the applications, one loading, one not loaded (ADR-035, 35.23; the list is not drawn on a board
 * yet). In the skin the station wears, from its own parts. In the LVGL lock */
#include <stdio.h>
#include <string.h>

#include "loader.h"
#include "lvgl.h"
#include "st_kit.h"
#include "st_start.h"

static app_file_t s_apps[APPS_MAX];
static lv_obj_t *s_loading;                     /* the bar's page while an app loads */
static const char *s_name = "-";

const char *loader_ui_page(void) {
    return s_name;
}

static void picture_gone(lv_event_t *e) {
    st_start_give_back(lv_event_get_user_data(e));
}

/* An empty page, its picture under it */
static lv_obj_t *page(const char *name, lv_image_dsc_t *picture) {
    lv_obj_clean(lv_screen_active());
    s_loading = NULL;
    s_name = name;
    lv_obj_t *s = st_box(lv_screen_active(), 0, 0, ST_W, ST_H);
    lv_obj_set_style_bg_color(s, st_c->screen, 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    if (picture) {
        lv_obj_t *image = lv_image_create(s);
        lv_image_set_src(image, picture);
        lv_obj_add_event_cb(s, picture_gone, LV_EVENT_DELETE, picture);
    }
    return s;
}

/* ---- the applications ---------------------------------------------------------------------------------------------- */

static lv_obj_t *row(lv_obj_t *list, const char *name, const char *sub, lv_color_t fill, bool tap) {
    lv_obj_t *r = st_card(list, 0, 0, ST_CONTENT_W, ST_LIST_ROW_H, fill, tap);
    lv_obj_set_pos(st_line(r, name, ST_BODY, st_c->ink, ST_CONTENT_W - 40), 20, 10);
    lv_obj_set_pos(st_line(r, sub, ST_CAP, st_c->caption, ST_CONTENT_W - 40), 20, 54);
    return r;
}

static void app_tap(void *arg) {
    loader_load(&s_apps[(intptr_t)arg], -1);
}

static void flash_tap(void *arg) {
    (void)arg;
    loader_start_app();
}

void loader_ui_list(const app_file_t *apps, int n, lv_image_dsc_t *picture) {
    lv_obj_t *s = page("applications", picture);
    if (st_theme_skin() != ST_SKIN_STANDARD) {          /* her paper behind the words on her band, as the station's */
        lv_obj_t *veil = st_card(s, ST_CONTENT_X, ST_CONTENT_Y, st_text_width("Applications", ST_BODY) + 40, ST_TITLE_H,
                                 st_c->screen, false);
        lv_obj_set_style_bg_opa(veil, LV_OPA_80, 0);
    }
    st_page_title(s, ST_CONTENT_X + 20, ST_CONTENT_Y, ST_CONTENT_W, "Applications", NULL, ST_BODY);
    lv_obj_t *list = st_box(s, ST_CONTENT_X, ST_BODY_Y, ST_CONTENT_W, ST_BODY_H);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, ST_GAP, 0);
    lv_obj_set_scrollable(list, true);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    memcpy(s_apps, apps, sizeof apps[0] * (size_t)n);
    char name[32], version[32], sub[128];
    if (app_flash_read(name, version)) {
        const char *title = name;                       /* as its file on the card is called, when that is there */
        for (int i = 0; i < n; i++) {
            title = !strcmp(apps[i].name, name) && !strcmp(apps[i].version, version) ? s_apps[i].title : title;
        }
        snprintf(sub, sizeof sub, "%s • in the flash, starts at once", version);
        st_on_tap(row(list, title, sub, st_c->current, true), flash_tap, NULL);
    }
    for (int i = 0; i < n; i++) {
        const bool can = !apps[i].why[0];
        snprintf(sub, sizeof sub, "%.31s • %.1f MB%s%s", apps[i].version, apps[i].size / 1048576.0, can ? "" : " • ",
                 apps[i].why);
        lv_obj_t *r = row(list, apps[i].title, sub, st_c->card, can);
        if (can) {
            st_on_tap(r, app_tap, (void *)(intptr_t)i);
        }
    }
    if (n == 0) {
        row(list, "No applications on the card", "A firmware file (.bin) goes in its folder apps", st_c->screen, false);
    }
}

/* ---- one loading, one not loaded ------------------------------------------------------------------------------------ */

void loader_ui_loading(const app_file_t *app, lv_image_dsc_t *picture) {
    lv_obj_clean(lv_screen_active());
    s_name = "loading";
    s_loading = st_start_make(lv_screen_active(), picture, "Loading", app->title, app->version);
}

void loader_ui_percent(int percent) {
    if (s_loading) {
        st_start_percent(s_loading, percent);
    }
}

static void again_tap(void *arg) {
    (void)arg;
    loader_again();
}

static void list_tap(void *arg) {
    (void)arg;
    loader_list();
}

/* What went wrong, and what to do about it */
static void words_for(app_result_t why, int percent, char what[96], const char **todo) {
    char at[16] = "";
    if (percent > 0) {
        snprintf(at, sizeof at, " at %d%%", percent);
    }
    switch (why) {
        case APP_CARD:
            snprintf(what, 96, percent > 0 ? "The card stopped answering%s" : "The card does not answer%s", at);
            *todo = "Put the card back in, then try again, or pick another application";
            break;
        case APP_FILE:
            snprintf(what, 96, "Its file on the card does not hold an application");
            *todo = "Copy the file to the card again, or pick another application";
            break;
        case APP_SETTINGS:
            snprintf(what, 96, "The card did not take the settings of the application in use");
            *todo = "Check that the card is in and has room, then try again";
            break;
        case APP_MEMORY:
            snprintf(what, 96, "There was not enough memory to load it");
            *todo = "Switch the Tab5 off and on, then try again";
            break;
        default:
            snprintf(what, 96, "The Tab5's flash did not take it%s", at);
            *todo = "Try again, or pick another application";
            break;
    }
}

void loader_ui_not_loaded(const app_file_t *app, app_result_t why, int percent, lv_image_dsc_t *picture) {
    lv_obj_t *s = page("not_loaded", picture);
    char words[96];
    const char *todo;
    snprintf(words, sizeof words, "%s was not loaded", app->title);
    lv_obj_t *tag = st_tag(s, words, ST_BODY);
    lv_obj_set_pos(tag, ST_CONTENT_X + 16, ST_CONTENT_Y + (ST_TITLE_H - lv_font_get_line_height(st_font(ST_BODY))) / 2);
    words_for(why, percent, words, &todo);
    const int y = ST_BODY_Y + (st_theme_skin() == ST_SKIN_STANDARD ? 0 : ST_GAP), w = ST_CONTENT_W - 32;
    st_text(s, ST_CONTENT_X + 16, y + 32, w, words, ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 0);
    st_text(s, ST_CONTENT_X + 16, y + 79, w, todo, ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
    const int last = ST_CONTENT_X + ST_CONTENT_W - ST_ACT_W;
    st_on_tap(st_button(s, last - ST_GAP - ST_ACT_W, ST_ACT_Y, ST_ACT_W, ST_ACT_H, "Applications", NULL), list_tap, NULL);
    st_on_tap(st_button(s, last, ST_ACT_Y, ST_ACT_W, ST_ACT_H, "Try again", NULL), again_tap, NULL);
}
