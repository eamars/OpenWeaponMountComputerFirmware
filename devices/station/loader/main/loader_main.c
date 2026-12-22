/*
 * The Tab5's loader (ADR-035, step 9). The bootloader starts it when the Tab5 is switched on or reset, when an app
 * asks for it, and when the flash holds no app that starts. Switched on, it starts the app at once unless a finger is
 * on the screen; else it lists the apps on the card, copies the one picked to the flash and starts it.
 */
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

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
#include "st_boot.h"
#include "st_start.h"

#define TAG "loader"

static app_file_t s_picked;
static int s_percent, s_stop_at;
static volatile bool s_busy;                /* a copy or a reading of the card under way: one at a time */

int loader_apps(app_file_t *out, int max) {
    int n = 0;
    DIR *d = opendir(APPS_DIR);
    for (struct dirent *e; d && n < max && (e = readdir(d));) {
        const char *dot = strrchr(e->d_name, '.');
        char path[sizeof out->path];
        if (!dot || strcasecmp(dot, ".bin") != 0 ||
            snprintf(path, sizeof path, APPS_DIR "/%s", e->d_name) >= (int)sizeof path) {
            continue;
        }
        n += app_file_read(path, &out[n]);
    }
    if (d) {
        closedir(d);
    }
    return n;
}

/* A reset in the middle of a read leaves the card sending: it refuses the next start or two, and then takes one */
static esp_err_t mount(void) {
    esp_err_t err = ESP_FAIL;
    for (int i = 0; i < 4 && err != ESP_OK; i++) {
        if (i) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        err = bsp_sdcard_mount();
        ESP_LOGI(TAG, "card, try %d: %s", i + 1, esp_err_to_name(err));
    }
    return err;
}

void loader_start_app(void) {
    ESP_LOGI(TAG, "to the app");
    vTaskDelay(pdMS_TO_TICKS(20));
    esp_restart();                          /* by itself: the bootloader starts the app */
}

static void step(const app_copy_t *at) {
    const int percent = (int)((uint64_t)at->done * 100 / at->total);
    if (percent != s_percent && bsp_display_lock(100)) {
        s_percent = percent;
        loader_ui_percent(percent);
        bsp_display_unlock();
    }
}

/* A card taken out and put back answers only once it is started again */
static void card_again(void) {
    bsp_sdcard_unmount();
    mount();
}

static void show_list(void) {
    static app_file_t apps[APPS_MAX];
    const int n = loader_apps(apps, APPS_MAX);
    lv_image_dsc_t *picture = st_start_read(ST_PAGE_PICTURE);
    bsp_display_lock(0);
    loader_ui_list(apps, n, picture);
    bsp_display_unlock();
    ESP_LOGI(TAG, "%d apps", n);
}

static void list_task(void *arg) {
    (void)arg;
    card_again();
    show_list();
    s_busy = false;
    vTaskDelete(NULL);
}

static void copy_task(void *arg) {
    s_percent = 0;
    lv_image_dsc_t *picture = st_start_read(ST_START_PICTURE);
    bsp_display_lock(0);
    loader_ui_loading(&s_picked, picture);
    bsp_display_unlock();
    if (arg) {
        card_again();
    }
    const app_result_t why = app_copy(&s_picked, step, s_stop_at);
    if (why == APP_DONE) {
        loader_start_app();
    }
    picture = st_start_read(ST_PAGE_PICTURE);
    bsp_display_lock(0);
    loader_ui_not_loaded(&s_picked, why, s_percent, picture);
    bsp_display_unlock();
    s_busy = false;
    vTaskDelete(NULL);
}

static void begin(TaskFunction_t task, void *arg) {
    s_busy = true;
    if (xTaskCreate(task, "copy", 8192, arg, 4, NULL) != pdPASS) {
        s_busy = false;
    }
}

void loader_load(const app_file_t *app, int stop_at) {
    if (!s_busy && !app->why[0]) {
        s_picked = *app;
        s_stop_at = stop_at;
        begin(copy_task, NULL);
    }
}

void loader_again(void) {
    if (!s_busy) {
        s_stop_at = -1;
        begin(copy_task, (void *)1);
    }
}

void loader_list(void) {
    if (!s_busy) {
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
    usb_serial_jtag_driver_config_t console = {.tx_buffer_size = 4096, .rx_buffer_size = 1024};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&console));
    usb_serial_jtag_vfs_use_driver();

    const esp_err_t card = mount();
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
    ESP_LOGI(TAG, "up in %lld ms", esp_timer_get_time() / 1000);
}
