#include "finger.h"

#include "bsp/esp-bsp.h"
#include "esp_lcd_touch_st7123.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "finger"
#define ANSWER_MS 600                       /* a touch that does not answer by then is not waited for */
#define LOOK_MS 60                          /* then its reports for this long */

bool finger_on_screen(uint32_t *ms) {
    const int64_t t0 = esp_timer_get_time();
    *ms = 0;
    /* the panel and its touch are one chip: from cold it answers only once the panel is let out of its reset too */
    if (bsp_i2c_init() != ESP_OK || bsp_feature_enable(BSP_FEATURE_LCD, true) != ESP_OK ||
        bsp_feature_enable(BSP_FEATURE_TOUCH, true) != ESP_OK) {
        return false;
    }
    while (i2c_master_probe(bsp_i2c_get_handle(), ESP_LCD_TOUCH_IO_I2C_ST7123_ADDRESS, 20) != ESP_OK) {
        if (esp_timer_get_time() - t0 > ANSWER_MS * 1000) {
            ESP_LOGW(TAG, "the touch does not answer");
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    *ms = (uint32_t)((esp_timer_get_time() - t0) / 1000);
    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_touch_handle_t tp = NULL;
    const esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_ST7123_CONFIG();
    const esp_lcd_touch_config_t cfg = {
        .x_max = BSP_LCD_H_RES, .y_max = BSP_LCD_V_RES, .rst_gpio_num = GPIO_NUM_NC, .int_gpio_num = GPIO_NUM_NC};
    bool on = false;
    if (esp_lcd_new_panel_io_i2c(bsp_i2c_get_handle(), &io_cfg, &io) == ESP_OK &&
        esp_lcd_touch_new_i2c_st7123(io, &cfg, &tp) == ESP_OK) {
        const int64_t until = esp_timer_get_time() + LOOK_MS * 1000;
        while (!on && esp_timer_get_time() < until) {
            esp_lcd_touch_point_data_t p[1];
            uint8_t n = 0;
            on = esp_lcd_touch_read_data(tp) == ESP_OK && esp_lcd_touch_get_data(tp, p, &n, 1) == ESP_OK && n > 0;
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
    if (tp) {
        esp_lcd_touch_del(tp);
    }
    if (io) {
        esp_lcd_panel_io_del(io);
    }
    return on;
}
