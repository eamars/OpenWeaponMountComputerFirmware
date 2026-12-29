/*
 * The Tab5's loader (ADR-035, step 9). The bootloader starts it when the Tab5 is switched on or reset, when an app
 * asks for it, and when the flash holds no app that starts. Switched on, it starts the app at once unless a finger is
 * on the screen; else it lists the apps on the card, copies the one picked to the flash and starts it. While the list
 * is up it is on Wi-Fi too, for an agent or a browser (net.c, web.c).
 */
#include <dirent.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "bsp/esp-bsp.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "finger.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "loader.h"
#include "net.h"
#include "st_boot.h"
#include "st_sd.h"
#include "st_start.h"

#define TAG "loader"
#define SOON_MS 3000
#define REPLY_MS 300                        /* a reply's way out before a restart */

static app_file_t s_picked;
static int s_percent, s_stop_at;
static atomic_bool s_busy;                  /* a copy, a file coming in or a reading of the card: one at a time */
static enum { LOAD_NONE, LOAD_RECEIVING, LOAD_SAVING, LOAD_LOADING, LOAD_FAILED } s_load;
static app_result_t s_why;                  /* why the last one failed */
static char s_what[64];                     /* what is received, saved or loaded */
static const char *const DOING[] = {"nothing", "receiving", "saving", "loading", "nothing"};

static int by_title(const void *a, const void *b) {
    return strcasecmp(((const app_file_t *)a)->title, ((const app_file_t *)b)->title);
}

void loader_read(loader_list_t *out) {
    static app_file_t files[APPS_MAX];
    memset(out, 0, sizeof *out);
    int n = 0;
    DIR *d = opendir("/sdcard");
    out->card = d != NULL;
    if (d) {
        closedir(d);
        d = opendir(APPS_DIR);
    }
    for (struct dirent *e; d && n < APPS_MAX && (e = readdir(d));) {
        const char *dot = strrchr(e->d_name, '.');
        char path[sizeof files[0].path];
        if (!dot || strcasecmp(dot, ".bin") != 0 ||
            snprintf(path, sizeof path, APPS_DIR "/%s", e->d_name) >= (int)sizeof path) {
            continue;
        }
        n += app_file_read(path, &files[n]);
    }
    if (d) {
        closedir(d);
    }
    qsort(files, (size_t)n, sizeof files[0], by_title);
    out->has_use = app_flash_read(&out->use);
    /* called what its file is called; without one, what the first of its other versions is: the plain name, as the list
     * is in their order */
    const char *title = strcmp(out->use.name, STATION) == 0 ? STATION_TITLE : out->use.name;
    bool other = false;
    for (int i = 0; i < n && out->has_use && !out->use_saved; i++) {
        out->use_saved = memcmp(files[i].id, out->use.id, sizeof files[i].id) == 0 && !files[i].why[0];
        const bool version = strcmp(files[i].name, out->use.name) == 0;
        if (out->use_saved || (version && !other)) {
            title = files[i].title;
        }
        other |= version;
    }
    snprintf(out->use.title, sizeof out->use.title, "%s", title);
    for (int i = 0; i < n; i++) {
        if (out->has_use && memcmp(files[i].id, out->use.id, sizeof files[i].id) == 0 && !files[i].why[0]) {
            continue;                           /* the one in use, listed once */
        }
        out->other[out->n].app = files[i];
        out->other[out->n++].settings = app_settings_kept(files[i].name);
    }
}

bool loader_take(void) {
    return !atomic_exchange(&s_busy, true);
}

bool loader_take_soon(void) {
    for (int ms = 0; !loader_take(); ms += 20) {
        if (ms >= SOON_MS) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return true;
}

void loader_give(void) {
    atomic_store(&s_busy, false);
}

void loader_load_words(char *out, size_t size) {
    char what[96];
    const char *todo;
    if (s_load == LOAD_FAILED) {
        loader_ui_why(s_why, s_percent, what, &todo);
        snprintf(out, size, "failed: %s", what);
    } else if (s_load == LOAD_NONE) {
        snprintf(out, size, "none");
    } else {
        snprintf(out, size, "%s %d%%", DOING[s_load], s_percent);
    }
}

const char *loader_doing(char what[64], int *percent, char last[160]) {
    char words[96];
    const char *todo;
    what[0] = last[0] = 0;
    *percent = s_percent;
    if (s_load == LOAD_FAILED) {
        loader_ui_why(s_why, s_percent, words, &todo);
        snprintf(last, 160, "%.40s was not loaded: %s", s_picked.title, words);
    } else if (s_load != LOAD_NONE) {
        snprintf(what, 64, "%s", s_what);
    }
    return DOING[s_load];
}

void loader_start_app(void) {
    ESP_LOGI(TAG, "to the app");
    net_leave();
    st_boot_ask_app();
    vTaskDelay(pdMS_TO_TICKS(20));
    esp_restart();                          /* by itself: the bootloader starts the app */
}

static void restart_task(void *app) {
    vTaskDelay(pdMS_TO_TICKS(REPLY_MS));
    if (app) {
        loader_start_app();
    }
    st_boot_ask_loader();
    esp_restart();
}

void loader_restart(bool app) {
    void *const arg = app ? (void *)1 : NULL;
    if (xTaskCreate(restart_task, "restart", 4096, arg, 4, NULL) != pdPASS) {
        restart_task(arg);
    }
}

static void percent_is(int percent) {
    if (percent != s_percent && bsp_display_lock(100)) {
        s_percent = percent;
        loader_ui_percent(percent);
        bsp_display_unlock();
    }
}

static void step(const app_copy_t *at) {
    percent_is((int)((uint64_t)at->done * 100 / at->total));
}

/* A card taken out and put back answers only once it is started again */
static void card_again(void) {
    bsp_sdcard_unmount();
    st_sd_start();
}

static void show_list(void) {
    static loader_list_t list;
    loader_read(&list);
    lv_image_dsc_t *picture = st_start_read(ST_PAGE_PICTURE);
    bsp_display_lock(0);
    loader_ui_list(&list, picture);
    bsp_display_unlock();
    ESP_LOGI(TAG, "in use: %s%s, %d others", list.has_use ? list.use.title : "none", list.use_saved ? "" : " (not on the card)",
             list.n);
}

static void show_loading(const char *caption, const app_file_t *app) {
    lv_image_dsc_t *picture = st_start_read(ST_START_PICTURE);
    bsp_display_lock(0);
    s_percent = 0;
    snprintf(s_what, sizeof s_what, "%s", app->title);
    loader_ui_loading(caption, app, picture);
    bsp_display_unlock();
}

void loader_receiving(const char *file) {
    static app_file_t in;                   /* its name is all that is known of it yet */
    snprintf(in.title, sizeof in.title, "%.*s", (int)strlen(file) - 4, file);
    s_load = LOAD_RECEIVING;
    show_loading("Receiving", &in);
}

void loader_received(uint32_t at, uint32_t total) {
    if (total) {
        percent_is((int)((uint64_t)at * 100 / total));
    } else {
        s_load = LOAD_NONE;
    }
}

void loader_kept_as(const loader_list_t *list, char path[160]) {
    const app_file_t *use = &list->use;
    struct stat st;
    path[0] = 0;
    /* its name; taken, with its version; that taken too, by another build of the version, with a mark of this one */
    for (int more = 0; more < 3 && list->has_use; more++) {
        char mark[8] = "";
        if (more == 2) {
            snprintf(mark, sizeof mark, " %02x%02x", use->id[0], use->id[1]);
        }
        snprintf(path, 160, APPS_DIR "/%s%s%s%s.bin", use->title, more ? " " : "", more ? use->version : "", mark);
        for (char *c = path + sizeof APPS_DIR; *c; c++) {
            *c = strchr("\\/:*?\"<>|", *c) ? '-' : *c;
        }
        if (list->use_saved || stat(path, &st) != 0) {
            return;
        }
    }
}

/* The app in use into a file of its own before another takes its place, when the card has none of it */
static app_result_t keep_in_use(void) {
    static loader_list_t list;
    char path[160];
    loader_read(&list);
    if (!list.has_use || list.use_saved) {
        return APP_DONE;
    }
    loader_kept_as(&list, path);
    s_load = LOAD_SAVING;
    show_loading("Saving to the card", &list.use);
    mkdir(APPS_DIR, 0775);
    const app_result_t why = app_save(path, step);
    return why == APP_FLASH ? APP_DONE : why;   /* not whole: it would not start from a file either */
}

static void list_task(void *again) {
    if (again) {
        card_again();
    }
    show_list();
    loader_give();
    vTaskDelete(NULL);
}

static void copy_task(void *arg) {
    if (arg) {
        show_loading("Loading", &s_picked);
        card_again();
    }
    app_result_t why = keep_in_use();
    if (why == APP_DONE) {
        s_load = LOAD_LOADING;
        show_loading("Loading", &s_picked);
        why = app_copy(&s_picked, step, s_stop_at);
    }
    if (why == APP_DONE) {
        loader_start_app();
    }
    s_why = why;
    s_load = LOAD_FAILED;
    lv_image_dsc_t *picture = st_start_read(ST_PAGE_PICTURE);
    bsp_display_lock(0);
    loader_ui_not_loaded(&s_picked, why, s_percent, picture);
    bsp_display_unlock();
    loader_give();
    vTaskDelete(NULL);
}

/* The card and the flash taken already: given back by the task */
static bool begin(TaskFunction_t task, void *arg) {
    if (xTaskCreate(task, "copy", 8192, arg, 4, NULL) != pdPASS) {
        loader_give();
        return false;
    }
    return true;
}

bool loader_load(const app_file_t *app, int stop_at) {
    if (app->why[0] || !loader_take()) {
        return false;
    }
    s_picked = *app;
    snprintf(s_what, sizeof s_what, "%s", app->title);
    s_stop_at = stop_at;
    s_percent = 0;
    s_load = LOAD_LOADING;
    return begin(copy_task, NULL);
}

void loader_again(void) {
    if (loader_take()) {
        s_stop_at = -1;
        s_percent = 0;
        s_load = LOAD_LOADING;
        begin(copy_task, (void *)1);
    }
}

void loader_list(void) {
    if (loader_take()) {
        begin(list_task, (void *)1);
    }
}

void loader_show(void) {
    if (loader_take()) {
        begin(list_task, NULL);
    }
}

void app_main(void) {
    const esp_reset_reason_t why = esp_reset_reason();
    bool on = why == ESP_RST_POWERON || why == ESP_RST_BROWNOUT;
    if (REG_READ(ST_BOOT_TEST_REG) == ST_BOOT_TEST_AS_ON) {     /* the remote control's as_on */
        REG_WRITE(ST_BOOT_TEST_REG, 0);
        on = true;
    }
    uint32_t touch_ms;
    if (on && !finger_on_screen(&touch_ms)) {
        ESP_LOGI(TAG, "no finger: the touch answered in %lu ms, %lld ms in the loader", (unsigned long)touch_ms,
                 esp_timer_get_time() / 1000);
        REG_WRITE(ST_BOOT_TOOK_REG, (uint32_t)(esp_timer_get_time() / 1000) | touch_ms << 16);
        esp_restart();
    }

    /* the console, buffered, as the station's */
    usb_serial_jtag_driver_config_t console = {.tx_buffer_size = 4096, .rx_buffer_size = 2 * LOADER_PUT_PIECE};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&console));
    usb_serial_jtag_vfs_use_driver();

    app_work();
    const esp_err_t card = st_sd_start();
    loader_look();
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = BSP_LCD_H_RES * 100,
        .double_buffer = true,
        .flags = {.buff_dma = false, .buff_spiram = true, .sw_rotate = true},
    };
    lv_display_t *disp = bsp_display_start_with_config(&cfg);
    if (disp) {
        bsp_display_lock(0);                /* LVGL's task runs already */
        bsp_display_rotate(disp, LV_DISPLAY_ROTATION_90);
        bsp_display_unlock();
    }
    ESP_LOGI(TAG, "started by %d, card: %s", why, esp_err_to_name(card));
    if (disp) {
        show_list();
        bsp_display_backlight_on();
    }
    loader_remote_start();
    net_start();
    st_boot_ask_loader();                   /* a reset, as a PC may cause by opening the port, comes back to the list */
    ESP_LOGI(TAG, "up in %lld ms", esp_timer_get_time() / 1000);
}
