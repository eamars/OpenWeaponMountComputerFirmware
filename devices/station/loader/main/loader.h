/* The loader's parts, to each other */
#pragma once

#include "app_image.h"
#include "lvgl.h"

#define APPS_DIR "/sdcard/apps"
#define APPS_MAX 24

/* What there is to start and to load: the app in use (in the flash), and the others on the card, by name */
typedef struct {
    bool card;                      /* it answers */
    bool has_use, use_saved;        /* an app is in the flash; a file on the card holds it too */
    app_file_t use;
    int n;
    struct {
        app_file_t app;
        bool settings;              /* the card keeps some it left */
    } other[APPS_MAX];
} loader_list_t;

/* Read again */
void loader_read(loader_list_t *out);

/* Copies an app and starts it, the page saying how far it is; asked by a tap or the remote control. `stop_at`: the
 * card tried as if it stopped answering at that percent; -1: not. False when the loader is at work already, or the app
 * can't be loaded */
bool loader_load(const app_file_t *app, int stop_at);
/* How the load stands, or how the last one ended: "none", "saving 40%" (the app in use, to the card), "loading 43%",
 * "failed: <why, as the page says it>" */
void loader_load_words(char *out, size_t size);
/* The card and the flash for one job at a time: false when another has them */
bool loader_take(void);
void loader_give(void);
/* The same app again, the card started afresh; and the list, likewise */
void loader_again(void);
void loader_list(void);
/* Starts the app the flash holds */
void loader_start_app(void);

/* The skin the station wears: read from its settings while it is in the flash, and remembered for when it is not */
void loader_look(void);

#define STATION "OWMCStation"                   /* the station, as its build names it, and as a person does */
#define STATION_TITLE "Planning station"

/* The pages (loader_ui.c), each made in the LVGL task's lock; each takes its picture (st_start_read) */
void loader_ui_list(const loader_list_t *list, lv_image_dsc_t *picture);
void loader_ui_loading(const char *caption, const app_file_t *app, lv_image_dsc_t *picture);
void loader_ui_percent(int percent);
void loader_ui_not_loaded(const app_file_t *app, app_result_t why, int percent, lv_image_dsc_t *picture);
/* What went wrong, and what to do about it */
void loader_ui_why(app_result_t why, int percent, char what[96], const char **todo);
/* Which is in view, for the remote control */
const char *loader_ui_page(void);

/* A file from the PC comes over the console in pieces of this many bytes, each answered before the next */
#define LOADER_PUT_PIECE 8192

/* The remote control on the USB console (tools/remote_control/rc_run.py) */
void loader_remote_start(void);
