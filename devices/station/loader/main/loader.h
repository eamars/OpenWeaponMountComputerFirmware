/* The loader's parts, to each other */
#pragma once

#include "app_image.h"
#include "lvgl.h"

#define APPS_DIR "/sdcard/apps"
#define APPS_MAX 24

/* The apps on the card, read again; how many */
int loader_apps(app_file_t *out, int max);

/* Copies an app and starts it, the page saying how far it is; asked by a tap or the remote control. `stop_at`: the
 * card tried as if it stopped answering at that percent; -1: not */
void loader_load(const app_file_t *app, int stop_at);
/* The same app again, the card started afresh; and the list, likewise */
void loader_again(void);
void loader_list(void);
/* Starts the app the flash holds */
void loader_start_app(void);

/* The skin the station wears: read from its settings while it is in the flash, and remembered for when it is not */
void loader_look(void);

/* The pages (loader_ui.c), each made in the LVGL task's lock; each takes its picture (st_start_read) */
void loader_ui_list(const app_file_t *apps, int n, lv_image_dsc_t *picture);
void loader_ui_loading(const app_file_t *app, lv_image_dsc_t *picture);
void loader_ui_percent(int percent);
void loader_ui_not_loaded(const app_file_t *app, app_result_t why, int percent, lv_image_dsc_t *picture);
/* Which is in view, for the remote control */
const char *loader_ui_page(void);

/* The remote control on the USB console (tools/remote_control/rc_run.py) */
void loader_remote_start(void);
