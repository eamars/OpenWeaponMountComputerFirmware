/* The loader's pages: the applications, one loading, one not loaded (ADR-035, 35.23 and 35.24). In the skin the
 * station wears, from its own parts. In the LVGL lock */
#include <stdio.h>
#include <string.h>

#include "loader.h"
#include "lvgl.h"
#include "st_kit.h"
#include "st_list.h"
#include "st_start.h"

static lv_obj_t *s_loading;                     /* the bar's page while an app loads */
static const char *s_name = "-";
static lv_obj_t *s_page, *s_content, *s_rows;   /* the list's page with its picture; what a tap makes again; its rows */
static lv_obj_t *s_title;                       /* its title, and under it how the loader stands on Wi-Fi */
static char s_net[96];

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
    s_page = s_content = s_rows = s_title = NULL;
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

/* ---- the applications (35.24): a list, the open one beside it ------------------------------------------------------- */

static loader_list_t s_l;
static int s_open;                              /* the row: the one in use first, when there is one */

static void content(void);

static void content_again(void *unused) {
    (void)unused;
    if (s_content) {
        content();
    }
}

static void row_tap(void *arg) {
    s_open = (int)(intptr_t)arg;
    lv_async_call(content_again, NULL);         /* after the tap: its row is made again */
}

static void start_tap(void *arg) {
    (void)arg;
    loader_start_app();
}

static void load_tap(void *arg) {
    loader_load(arg, -1);
}

static void list_tap(void *arg) {
    (void)arg;
    loader_list();
}

/* Value i of the open one, from the top; and words under them */
static void value(int i, const char *name, const char *words) {
    st_value_box(s_content, ST_DETAIL_X, ST_BODY_Y + i * 112, ST_DETAIL_W, name, words);
}

static void detail_words(int y, const char *words) {
    st_text(s_content, ST_DETAIL_X + 20, y, ST_DETAIL_W - 40, words, ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
}

static void action(int i, int n, const char *words, const char *sub, void (*tap)(void *arg), void *arg) {
    st_on_tap(st_button(s_content, st_action_x(i, n), ST_ACT_Y, ST_ACT_W, ST_ACT_H, words, sub), tap, arg);
}

static void in_use_detail(void) {
    const app_file_t *a = &s_l.use;
    value(0, "In use", "Starts when the Tab5 is switched on");
    value(1, "Version", a->version);
    if (s_l.n) {
        value(2, "Its file", s_l.use_saved ? "On the card" : "None yet");
        action(0, 1, "Start", NULL, start_tap, NULL);
    } else {
        action(0, 2, "Look again", NULL, list_tap, NULL);
        action(1, 2, "Start", NULL, start_tap, NULL);
    }
}

static void other_detail(int i) {
    app_file_t *a = &s_l.other[i].app;
    if (a->why[0]) {
        value(0, "Can't be loaded", a->why);
        if (a->version[0]) {
            value(1, "Version", a->version);
        }
        return;
    }
    char words[256] = "", about[24];
    value(0, "Version", a->version);
    value(1, "Its settings", s_l.other[i].settings ? "Kept from last time" : "None yet");
    if (s_l.has_use) {
        snprintf(words, sizeof words, s_l.use_saved ? "It replaces %s, whose settings are kept on the card.\n"
                                                    : "It replaces %s, which is saved on the card first.\n", s_l.use.title);
    }
    const size_t n = strlen(words);
    snprintf(words + n, sizeof words - n, "To come back here: switch the Tab5 on with a finger on the screen.");
    detail_words(ST_BODY_Y + 240, words);
    /* some 3 s for each MB, to the next 5 */
    snprintf(about, sizeof about, "about %d s", ((int)(a->size * 3ull / 1048576) / 5 + 1) * 5);
    action(0, 1, "Load", about, load_tap, a);
}

/* Nothing else to pick: why, under the one in use */
static void alone_words(void) {
    const int x = ST_CONTENT_X + 16, w = ST_LIST_ROW_W - 32, y = ST_BODY_Y + 128;
    st_text(s_content, x, y, w, s_l.card ? "No others on the card" : "No card", ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 0);
    st_text(s_content, x, y + 48, w, s_l.card ? "An application is a firmware file (.bin) in the card's folder apps."
                                              : "Put the card with the applications in, then look again.",
            ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
}

/* A copy cut short, and no app to load on a card */
static void nothing(void) {
    lv_obj_set_pos(st_tag(s_content, "Nothing to start", ST_BODY), ST_CONTENT_X + 20, ST_BODY_Y + 28);
    st_text(s_content, ST_CONTENT_X + 20, ST_BODY_Y + 82, ST_CONTENT_W - 40,
            s_l.card ? "The Tab5 holds no whole application, and there is none in the card's folder apps."
                     : "The last application was not loaded to its end. Put the card back in, then look again.",
            ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
    action(0, 1, "Look again", NULL, list_tap, NULL);
}

static void content(void) {
    const int32_t scrolled = s_content && s_rows ? lv_obj_get_scroll_y(s_rows) : 0;
    s_rows = NULL;
    if (s_content) {
        lv_obj_delete(s_content);
    }
    s_content = st_box(s_page, 0, 0, ST_W, ST_H);
    const int first = s_l.has_use ? 1 : 0, rows = first + s_l.n;
    if (!rows) {
        nothing();
        return;
    }
    s_rows = st_list(s_content, ST_BODY_Y, ST_BODY_Y + ST_BODY_H);
    char sub[64];
    if (s_l.has_use) {
        snprintf(sub, sizeof sub, "%s • in use", s_l.use.version);
        st_list_on_tap(st_list_row(s_rows, 0, s_l.use.title, sub, true, s_open == 0), s_open == 0, row_tap, NULL, start_tap,
                       NULL);
    }
    for (int i = 0; i < s_l.n; i++) {
        app_file_t *a = &s_l.other[i].app;
        const int at = first + i;
        snprintf(sub, sizeof sub, "%s%s%.1f MB", a->version, a->version[0] ? " • " : "", a->size / 1048576.0);
        lv_obj_t *r = a->why[0] ? st_list_row_marked(s_rows, at, a->title, sub, "can't load", at == s_open)
                                : st_list_row(s_rows, at, a->title, sub, false, at == s_open);
        st_list_on_tap(r, at == s_open, row_tap, (void *)(intptr_t)at, a->why[0] ? NULL : load_tap, a);
    }
    lv_obj_update_layout(s_rows);
    lv_obj_scroll_to_y(s_rows, scrolled, LV_ANIM_OFF);
    if (s_open < first) {
        in_use_detail();
    } else {
        other_detail(s_open - first);
    }
    if (!s_l.n) {
        alone_words();
    }
}

static void title(void) {
    if (s_title) {
        lv_obj_delete(s_title);
    }
    const int w = ST_LIST_ROW_W - 20;               /* over the list: beyond it a girl's skin has her picture */
    s_title = st_box(s_page, ST_CONTENT_X + 20, ST_CONTENT_Y, w, ST_TITLE_H);
    st_page_title(s_title, 0, 0, w, "Applications", s_net[0] ? s_net : NULL, ST_BODY);
}

void loader_ui_net(const char *words, bool under_way) {
    snprintf(s_net, sizeof s_net, "%s%s", words, under_way ? ST_DOTS : "");
    if (s_title) {
        title();
    }
}

void loader_ui_list(const loader_list_t *list, lv_image_dsc_t *picture) {
    s_page = page("applications", picture);
    title();
    s_l = *list;
    s_open = 0;
    content();
}

/* ---- one loading, one not loaded ------------------------------------------------------------------------------------ */

void loader_ui_loading(const char *caption, const app_file_t *app, lv_image_dsc_t *picture) {
    lv_obj_clean(lv_screen_active());
    s_page = s_content = s_rows = s_title = NULL;
    s_name = "loading";
    s_loading = st_start_make(lv_screen_active(), picture, caption, app->title, app->version);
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

void loader_ui_why(app_result_t why, int percent, char what[96], const char **todo) {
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
            snprintf(what, 96, "Its file on the card does not hold a whole application");
            *todo = "Copy the file to the card again, or pick another application";
            break;
        case APP_KEEP:
            snprintf(what, 96, "The card did not take the application in use, to keep it");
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
    loader_ui_why(why, percent, words, &todo);
    const int y = ST_BODY_Y + (st_theme_skin() == ST_SKIN_STANDARD ? 0 : ST_GAP), w = ST_CONTENT_W - 32;
    st_text(s, ST_CONTENT_X + 16, y + 32, w, words, ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 0);
    st_text(s, ST_CONTENT_X + 16, y + 79, w, todo, ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
    const int last = ST_CONTENT_X + ST_CONTENT_W - ST_ACT_W;
    st_on_tap(st_button(s, last - ST_GAP - ST_ACT_W, ST_ACT_Y, ST_ACT_W, ST_ACT_H, "Applications", NULL), list_tap, NULL);
    st_on_tap(st_button(s, last, ST_ACT_Y, ST_ACT_W, ST_ACT_H, "Try again", NULL), again_tap, NULL);
}
