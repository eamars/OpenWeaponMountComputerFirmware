/*
 * The planning station (ADR-035) on the M5Stack Tab5: the board, the card, LVGL, then the screens. Start-up order and
 * wiring only; each part lives in its own role's folder (ADR-012).
 */
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "st_ui.h"

static const char *TAG = "station";

void app_main(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    /* the card holds the user's files; the station starts without one and says so on its pages */
    err = bsp_sdcard_mount();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "no card: %s", esp_err_to_name(err));
    }

    /* the panel is 720 x 1280 upright; the station is held landscape (its orientation checked on a Tab5, step 5) */
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = BSP_LCD_H_RES * 100,
        .double_buffer = true,
        .flags = {.buff_dma = false, .buff_spiram = true, .sw_rotate = true},
    };
    lv_display_t *disp = bsp_display_start_with_config(&cfg);
    bsp_display_rotate(disp, LV_DISPLAY_ROTATION_90);
    bsp_display_backlight_on();

    bsp_display_lock(0);
    st_ui_start();
    bsp_display_unlock();
    ESP_LOGI(TAG, "started");
}
