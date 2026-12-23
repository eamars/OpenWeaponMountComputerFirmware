/* The Tab5's loader on a PC (ADR-035, 35.24): its own pages (devices/station/loader/main/loader_ui.c), what they list
 * made up here. Its card and flash are the Tab5's (app_image.c, loader_main.c) */
#include <stdio.h>
#include <string.h>

#include "loader.h"
#include "sim_station.h"
#include "st_start.h"

bool loader_load(const app_file_t *app, int stop_at) {
    printf("load %s, %d\n", app->title, stop_at);
    return true;
}

void loader_again(void) {
    printf("again\n");
}

void loader_list(void) {
    printf("list\n");
}

void loader_start_app(void) {
    printf("start\n");
}

static app_file_t app(const char *title, const char *version, uint32_t size, const char *why) {
    app_file_t a = {.size = size};
    snprintf(a.title, sizeof a.title, "%s", title);
    snprintf(a.version, sizeof a.version, "%s", version);
    snprintf(a.why, sizeof a.why, "%s", why);
    return a;
}

void sim_loader(const char *which) {
    static loader_list_t l;
    memset(&l, 0, sizeof l);
    l.card = true;
    l.has_use = l.use_saved = true;
    l.use = app("Planning station", "v1.6.0", 0, "");
    if (strcmp(which, "not_loaded") == 0) {
        app_file_t demo = app("M5Stack demo", "V1.0", 5447552, "");
        loader_ui_not_loaded(&demo, APP_CARD, 45, st_start_read(ST_PAGE_PICTURE));
        return;
    }
    if (strcmp(which, "alone") && strcmp(which, "no_card") && strcmp(which, "nothing")) {
        l.other[0].app = app("M5Stack demo", "V1.0", 5447552, "");
        l.other[0].settings = true;
        l.other[1].app = app("Range logger", "0.3", 15833498, "It needs 15.1 MB; there is room for 14.4");
        l.n = 2;
        l.use_saved = strcmp(which, "unsaved") != 0;
        for (int i = 0; strcmp(which, "many") == 0 && i < 7; i++) {
            char name[32];
            snprintf(name, sizeof name, "Another application with a long name %d", i + 1);
            l.other[l.n++].app = app(name, "2.0.1", 3000000, i == 2 ? "There is no application in it" : "");
        }
    }
    l.card = strcmp(which, "no_card") && strcmp(which, "nothing");
    l.has_use = strcmp(which, "nothing") != 0;
    loader_ui_list(&l, st_start_read(ST_PAGE_PICTURE));
}
