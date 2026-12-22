/*
 * The planning station (ADR-035) on the M5Stack Tab5: the console, the settings, the card, the screen and the
 * pages, the remote control, then the radio. Start-up order and wiring only; each part lives in its own role's folder
 * (ADR-012). Nothing here waits on a part that may be missing: without a card, a screen or an answering C6 the station
 * starts all the same, and says what it lacks in its log and to the remote control's `state`.
 */
#include <stdlib.h>

#include "bsp/esp-bsp.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "firmware_check.h"
#include "nvs_flash.h"
#include "st_board.h"
#include "st_c6.h"
#include "st_display.h"
#include "st_touch.h"
#include "st_keyboard.h"
#include "st_kestrel.h"
#include "st_platform.h"
#include "st_record.h"
#include "st_remote.h"
#include "st_ui.h"

static const char *TAG = "station";

/* The LVGL task's stack: a page is built whole in it (layouts, the match's pictures), and a copy of the screen
 * (snap) is drawn in it */
#define LVGL_TASK_STACK (24 * 1024)

/* The station's data and pages in the PSRAM (sdkconfig.defaults.esp32p4): LVGL's objects and cJSON's nodes are small,
 * and would otherwise each take internal RAM, which a match's pages and its reading would fill */
#define IN_PSRAM (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)

void lv_mem_init(void) {
}

void lv_mem_deinit(void) {
}

void *lv_malloc_core(size_t size) {
    return heap_caps_malloc(size, IN_PSRAM);
}

void *lv_realloc_core(void *p, size_t new_size) {
    return heap_caps_realloc(p, new_size, IN_PSRAM);
}

void lv_free_core(void *p) {
    heap_caps_free(p);
}

static void *json_malloc(size_t size) {
    return heap_caps_malloc(size, IN_PSRAM);
}

/* The pages start in the LVGL task, on its stack, as all LVGL work does (AGENTS.md), never on app_main's 3.5 KB */
static void ui_start(void *unused) {
    (void)unused;
    st_ui_start();
    ESP_LOGI(TAG, "pages up");
}

void app_main(void) {
    /* the console on the USB-C port, buffered, so a pause of the PC's never drops the log or a reply (as the unit's) */
    usb_serial_jtag_driver_config_t console = {.tx_buffer_size = 4096, .rx_buffer_size = 1024};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&console));
    usb_serial_jtag_vfs_use_driver();

    cJSON_Hooks json = {.malloc_fn = json_malloc, .free_fn = heap_caps_free};
    cJSON_InitHooks(&json);

    esp_chip_info_t chip;
    esp_chip_info(&chip);
    ESP_LOGI(TAG, "version %s, ESP32-P4 v%d.%d, PSRAM %u KB, started by %d", esp_app_get_description()->version,
             chip.revision / 100, chip.revision % 100, (unsigned)(esp_psram_get_size() / 1024), esp_reset_reason());

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    firmware_check_init();          /* how this firmware was booted: one installed over the air proves itself (ADR-029) */
    err = esp_event_loop_create_default();
    ESP_ERROR_CHECK(err == ESP_ERR_INVALID_STATE ? ESP_OK : err);

    /* the card holds the user's files; the station starts without one and says so on its pages */
    err = bsp_sdcard_mount();
    ESP_LOGI(TAG, "card: %s", err == ESP_OK ? "mounted" : esp_err_to_name(err));

    /* the panel is 720 x 1280 upright; the station is held landscape, turned 90 degrees, or 270 once the remote
     * control's `rot 3` has said so (its setting, kept across restarts) */
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = BSP_LCD_H_RES * 100,
        .double_buffer = true,
        .flags = {.buff_dma = false, .buff_spiram = true, .sw_rotate = true},
    };
    cfg.lvgl_port_cfg.task_stack = LVGL_TASK_STACK;
    lv_display_t *disp = bsp_display_start_with_config(&cfg);
    if (disp) {
        char rot[4];
        bool r270 = st_platform_setting("rot", rot, sizeof rot) && atoi(rot) == 3;
        bsp_display_backlight_on();
        bsp_display_brightness_set(st_board_brightness());
        bsp_display_lock(0);            /* LVGL's task runs already: the rotation too is set under its lock */
        bsp_display_rotate(disp, r270 ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_90);
        st_display_flush_start(disp, BSP_LCD_H_RES, BSP_LCD_V_RES);
        st_touch_start();
        lv_async_call(ui_start, NULL);
        bsp_display_unlock();
        ESP_LOGI(TAG, "screen up, turned %d degrees", r270 ? 270 : 90);
    } else {
        ESP_LOGE(TAG, "no screen: the panel or its touch did not start");
    }

    st_board_start();               /* the supply, the clock, the motion sensor, the sound */
    st_keyboard_start();            /* after the supply: its 5 V is the USB-A port's */
    st_remote_start();
    st_c6_start();
    st_record_start();              /* after the card and the clock */
    st_kestrel_start();             /* its radio waits for the C6: a job before then says so */
    ESP_LOGI(TAG, "started");
}
