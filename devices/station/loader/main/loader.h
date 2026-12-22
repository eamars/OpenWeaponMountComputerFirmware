/* The loader's parts, to each other */
#pragma once

#include "app_image.h"

#define APPS_DIR "/sdcard/apps"
#define APPS_MAX 24

/* The apps on the card, read again; how many */
int loader_apps(app_file_t *out, int max);

/* Copies an app and starts it, the page saying how far it is; asked by a tap or the remote control */
void loader_load(const app_file_t *app);
/* Starts the app the flash holds */
void loader_start_app(void);

/* The page, made in the LVGL task's lock */
void loader_ui_list(const app_file_t *apps, int n);
void loader_ui_copy(const app_file_t *app, const app_copy_t *at);
void loader_ui_failed(const app_file_t *app, const char *why);

/* The remote control on the USB console (tools/remote_control/rc_run.py) */
void loader_remote_start(void);
