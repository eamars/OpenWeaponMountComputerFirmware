/*
 * The StopWatch's screen: its CO5300 on QSPI through the SH8601 driver (the unit's panel is a CO5300 too, with the same
 * start-up commands), the LVGL port, and the touch read by this file (ADR-036). M5Stack's board support names two
 * touch chips for the StopWatch: a CST816S at 0x15 reporting on a 233 x 233 grid, or a CST9217 at 0x5A; whichever
 * answers is used.
 */
#include "tm_display.h"

#include <stdio.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_sh8601.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tm_board.h"

static const char *TAG = "tm_display";

#define LCD_PCLK_HZ             (80 * 1000 * 1000)
#define LCD_MAX_TRANSFER        4091            /* one DMA descriptor a transfer, as the unit (AGENTS.md) */
#define LCD_BUFFER_LINES        40

#define CST816S_ADDR            0x15
#define CST9217_ADDR            0x5A

static esp_lcd_panel_io_handle_t s_io;
static esp_lcd_panel_handle_t s_panel;
static i2c_master_dev_handle_t s_touch;
static tm_display_state_t s_state = {.touch = "none"};
static int64_t s_trace_until_us;

static const sh8601_lcd_init_cmd_t LCD_INIT_CMDS[] = {
    {0x11, (uint8_t[]){0x00}, 0, 80},               /* out of sleep */
    {0xC4, (uint8_t[]){0x80}, 1, 0},                /* QSPI writes */
    {0x35, (uint8_t[]){0x00}, 1, 0},                /* the tear signal on */
    {0x44, (uint8_t[]){0x01, 0xD2}, 2, 0},          /* at row 466 (M5Stack's) */
    {0x53, (uint8_t[]){0x20}, 1, 1},                /* brightness by 0x51 */
    {0x51, (uint8_t[]){0x00}, 1, 1},                /* dark until the first frame is drawn */
    {0x29, (uint8_t[]){0x00}, 0, 10},               /* on */
};

/* ---- the panel ------------------------------------------------------------------------------------------------------ */

static void panel_brightness(uint8_t level) {
    uint32_t cmd = (0x02u << 24) | (0x51u << 8);    /* the SH8601 driver's QSPI form of a command */
    esp_lcd_panel_io_tx_param(s_io, (int)cmd, &level, 1);
}

void tm_display_brightness(uint8_t level) {
    if (!s_io) {
        return;
    }
    panel_brightness(level);
    s_state.brightness = level;
}

void tm_display_dark(bool dark) {
    if (!s_panel) {
        return;
    }
    if (dark) {
        panel_brightness(0);
    }
    esp_lcd_panel_disp_on_off(s_panel, !dark);
    if (!dark) {
        panel_brightness(s_state.brightness);
    }
}

static esp_err_t panel_start(void) {
    spi_bus_config_t bus = SH8601_PANEL_BUS_QSPI_CONFIG(TM_LCD_SCLK, TM_LCD_D0, TM_LCD_D1, TM_LCD_D2, TM_LCD_D3,
                                                        LCD_MAX_TRANSFER);
    esp_err_t err = spi_bus_initialize(TM_LCD_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        return err;
    }
    esp_lcd_panel_io_spi_config_t io_cfg = SH8601_PANEL_IO_QSPI_CONFIG(TM_LCD_CS, NULL, NULL);
    io_cfg.pclk_hz = LCD_PCLK_HZ;
    err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)TM_LCD_HOST, &io_cfg, &s_io);
    if (err != ESP_OK) {
        return err;
    }
    sh8601_vendor_config_t vendor = {
        .init_cmds = LCD_INIT_CMDS,
        .init_cmds_size = sizeof LCD_INIT_CMDS / sizeof LCD_INIT_CMDS[0],
        .flags = {.use_qspi_interface = 1},
    };
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = -1,                       /* reset by the expander, at the board's start */
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor,
    };
    err = esp_lcd_new_panel_sh8601(s_io, &panel_cfg, &s_panel);
    if (err == ESP_OK) {
        err = esp_lcd_panel_init(s_panel);
    }
    if (err == ESP_OK) {
        err = esp_lcd_panel_set_gap(s_panel, TM_LCD_X_GAP, TM_LCD_Y_GAP);
    }
    return err;
}

/* The CO5300 takes a window only from an even column and row to an odd one: every area LVGL redraws is widened */
static void round_area_cb(lv_event_t *e) {
    lv_area_t *a = lv_event_get_param(e);
    a->x1 &= ~1;
    a->y1 &= ~1;
    a->x2 |= 1;
    a->y2 |= 1;
}

/* ---- the touch ------------------------------------------------------------------------------------------------------ */

static bool touch_start(void) {
    i2c_master_bus_handle_t bus = tm_board_i2c();
    if (!bus) {
        return false;
    }
    uint8_t addr = 0;
    for (int i = 0; i < 20 && !addr; i++) {         /* it answers some 50 ms after its reset */
        addr = i2c_master_probe(bus, CST816S_ADDR, 20) == ESP_OK ? CST816S_ADDR
             : i2c_master_probe(bus, CST9217_ADDR, 20) == ESP_OK ? CST9217_ADDR : 0;
        if (!addr) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
    if (addr == CST9217_ADDR) {
        s_state.touch = "cst9217 (not read yet)";
        ESP_LOGW(TAG, "touch: a CST9217 answers; this firmware reads only the CST816S");
        return false;
    }
    if (!addr) {
        ESP_LOGE(TAG, "touch: nothing answers at 0x15 or 0x5A");
        return false;
    }
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = CST816S_ADDR,
        .scl_speed_hz = 400000,
    };
    if (i2c_master_bus_add_device(bus, &cfg, &s_touch) != ESP_OK) {
        return false;
    }
    uint8_t no_sleep[2] = {0xFE, 0x01};             /* it would sleep, and stop answering, between touches */
    i2c_master_transmit(s_touch, no_sleep, sizeof no_sleep, 50);
    uint8_t id_reg = 0xA7, id[3] = {0};
    i2c_master_transmit_receive(s_touch, &id_reg, 1, id, sizeof id, 50);
    ESP_LOGI(TAG, "touch: CST816S, chip 0x%02X, project 0x%02X, firmware 0x%02X", id[0], id[1], id[2]);
    s_state.touch = "cst816s";
    return true;
}

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    static bool pressed;
    uint8_t reg = 0x02, d[5] = {0};
    if (i2c_master_transmit_receive(s_touch, &reg, 1, d, sizeof d, 20) != ESP_OK || (d[0] & 0x0F) == 0) {
        data->state = LV_INDEV_STATE_RELEASED;
        pressed = false;
        return;
    }
    int raw_x = ((d[1] & 0x0F) << 8) | d[2];
    int raw_y = ((d[3] & 0x0F) << 8) | d[4];
    /* the round's own pixels, 0 to 465 (a touch at the foot reads 455), from the round's place on the frame */
    int x = TM_ROUND_X + raw_x;
    int y = TM_ROUND_Y + raw_y;
    x = x < 0 ? 0 : x >= TM_SCREEN_W ? TM_SCREEN_W - 1 : x;
    y = y < 0 ? 0 : y >= TM_SCREEN_H ? TM_SCREEN_H - 1 : y;
    if (!pressed) {
        s_state.touches++;
    }
    pressed = true;
    s_state.last_x = (int16_t)x;
    s_state.last_y = (int16_t)y;
    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
    if (esp_timer_get_time() < s_trace_until_us) {
        ESP_LOGI(TAG, "touch raw=%d,%d at=%d,%d", raw_x, raw_y, x, y);
    }
}

void tm_display_touch_trace(uint32_t seconds) {
    s_trace_until_us = esp_timer_get_time() + (int64_t)seconds * 1000000;
}

tm_display_state_t tm_display_state(void) {
    return s_state;
}

/* ---- the drawing's timing ------------------------------------------------------------------------------------------- */

static int64_t s_refr_start_us;
static int64_t s_window_start_us;
static uint32_t s_frames;
static uint64_t s_refr_sum_us;
static uint32_t s_refr_max_us;
static bool s_full;

static void refr_cb(lv_event_t *e) {
    int64_t now = esp_timer_get_time();
    if (lv_event_get_code(e) == LV_EVENT_REFR_START) {
        s_refr_start_us = now;
        return;
    }
    if (s_refr_start_us) {
        uint32_t us = (uint32_t)(now - s_refr_start_us);
        s_frames++;
        s_refr_sum_us += us;
        s_refr_max_us = us > s_refr_max_us ? us : s_refr_max_us;
        s_refr_start_us = 0;
    }
    if (s_full) {
        lv_obj_invalidate(lv_screen_active());
    }
}

tm_display_timing_t tm_display_take_timing(bool full) {
    int64_t now = esp_timer_get_time();
    tm_display_timing_t t = {
        .frames = s_frames,
        .avg_us = s_frames ? (uint32_t)(s_refr_sum_us / s_frames) : 0,
        .max_us = s_refr_max_us,
        .window_ms = s_window_start_us ? (uint32_t)((now - s_window_start_us) / 1000) : 0,
    };
    s_frames = 0;
    s_refr_sum_us = 0;
    s_refr_max_us = 0;
    s_window_start_us = now;
    s_full = full;
    if (full) {
        lv_obj_invalidate(lv_screen_active());
    }
    return t;
}

/* ---- start ---------------------------------------------------------------------------------------------------------- */

/* At every restart asked for: the LVGL task, which reads the touch and the red button over the internal bus, is stopped
 * between two reads. A chip left in the middle of an answer crashed the next start */
static void before_restart(void) {
    lvgl_port_lock(500);
}

esp_err_t tm_display_start(uint32_t lvgl_task_stack) {
    esp_err_t err = panel_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "panel: %s", esp_err_to_name(err));
        return err;
    }
    s_state.panel = true;

    lvgl_port_cfg_t port = ESP_LVGL_PORT_INIT_CONFIG();
    esp_register_shutdown_handler(before_restart);
    port.task_stack = lvgl_task_stack;
    port.task_affinity = 1;                 /* Wi-Fi has the other core; the sound's task goes before this one */
    err = lvgl_port_init(&port);
    if (err != ESP_OK) {
        return err;
    }
    lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = s_io,
        .panel_handle = s_panel,
        .buffer_size = TM_SCREEN_W * LCD_BUFFER_LINES,
        .double_buffer = true,
        .hres = TM_SCREEN_W,
        .vres = TM_SCREEN_H,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags = {.buff_dma = true, .swap_bytes = true},
    };
    lv_display_t *disp = lvgl_port_add_disp(&disp_cfg);
    if (!disp) {
        return ESP_FAIL;
    }
    bool touch = touch_start();
    lvgl_port_lock(0);
    lv_display_add_event_cb(disp, round_area_cb, LV_EVENT_INVALIDATE_AREA, NULL);
    lv_display_add_event_cb(disp, refr_cb, LV_EVENT_REFR_START, NULL);
    lv_display_add_event_cb(disp, refr_cb, LV_EVENT_REFR_READY, NULL);
    if (touch) {
        lv_indev_t *indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(indev, touch_read_cb);
        lv_indev_set_display(indev, disp);
    }
    lvgl_port_unlock();
    ESP_LOGI(TAG, "panel up, %dx%d from column %d; touch %s", TM_SCREEN_W, TM_SCREEN_H, TM_LCD_X_GAP, s_state.touch);
    return ESP_OK;
}
