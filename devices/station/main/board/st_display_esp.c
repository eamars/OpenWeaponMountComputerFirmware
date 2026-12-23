#include "st_display.h"

#include "driver/ppa.h"
#include "esp_cache.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "st_platform.h"

static const char *TAG = "st_display";

static ppa_client_handle_t s_srm, s_copy;
static lv_display_t *s_disp;
static void *s_fb;
static int s_panel_w, s_panel_h;

/* The start of esp_lvgl_port's own record of a display (2.9.3, its esp_lvgl_port_disp.c), which holds the panel the
 * BSP made and keeps to itself. Its disp_drv is checked against the display before the panel is used: a port whose
 * record differs leaves the port's own flush in place. */
typedef struct {
    int disp_type;
    esp_lcd_panel_io_handle_t io_handle;
    esp_lcd_panel_handle_t panel_handle;
    esp_lcd_panel_handle_t control_handle;
    lvgl_port_rotation_cfg_t rotation;
    lv_color_t *draw_buffs[3];
    uint8_t *oled_buffer;
    lv_display_t *disp_drv;
} port_display_t;

static bool turned(ppa_client_handle_t client, ppa_event_data_t *event, void *disp) {
    (void)client;
    (void)event;
    if (disp) {
        lv_display_flush_ready(disp);
    }
    return false;
}

/* The PPA cuts a part into pieces, 16 wide and 64 high on the landscape screen, and now and then stops for good at one
 * whose last piece has 96 to 127 pixels: seen with the part in the internal memory, not from the PSRAM, where LVGL's
 * buffers are (ADR-035). Its driver goes around those below 96. How much of such a part's width to send first, so that
 * neither it nor, sent the same way, the rest is one */
#define PIECE_W 16
#define PIECE_H 64
#define LAST_BAD_FROM 96
#define LAST_BAD_TO 256                         /* with room */
#define JOBS_MAX 5                              /* the most a part is sent in: 5 wide and 112 high, say */

static uint32_t safe_width(uint32_t w, uint32_t h) {
    const uint32_t last_w = (w - 1) % PIECE_W + 1, last_h = (h - 1) % PIECE_H + 1, last = last_w * last_h;
    if ((w <= PIECE_W && h <= PIECE_H) || last < LAST_BAD_FROM || last >= LAST_BAD_TO) {
        return w;
    }
    return w - last_w + (LAST_BAD_FROM - 1) / last_h;
}

/* LVGL draws the station landscape, the panel scans out portrait: the PPA turns each part drawn straight into the
 * panel's frame buffer, and LVGL draws the next part into its other buffer meanwhile */
static void flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px) {
    uint32_t w = (uint32_t)lv_area_get_width(area), h = (uint32_t)lv_area_get_height(area);
    int hres = lv_display_get_horizontal_resolution(disp), vres = lv_display_get_vertical_resolution(disp);
    bool r270 = lv_display_get_rotation(disp) == LV_DISPLAY_ROTATION_270;
    for (uint32_t x = 0, part_w; x < w; x += part_w) {
        part_w = safe_width(w - x, h);
        const bool last = x + part_w == w;
        const uint32_t left = (uint32_t)area->x1 + x;
        const ppa_srm_oper_config_t op = {
            .in = {.buffer = px,
                   .pic_w = w,
                   .pic_h = h,
                   .block_w = part_w,
                   .block_h = h,
                   .block_offset_x = x,
                   .srm_cm = PPA_SRM_COLOR_MODE_RGB565},
            .out = {.buffer = s_fb,
                    .buffer_size = (uint32_t)(s_panel_w * s_panel_h * 2),
                    .pic_w = (uint32_t)s_panel_w,
                    .pic_h = (uint32_t)s_panel_h,
                    .block_offset_x = (uint32_t)(r270 ? vres - area->y2 - 1 : area->y1),
                    .block_offset_y = r270 ? left : (uint32_t)hres - left - part_w,
                    .srm_cm = PPA_SRM_COLOR_MODE_RGB565},
            .rotation_angle = r270 ? PPA_SRM_ROTATION_ANGLE_270 : PPA_SRM_ROTATION_ANGLE_90,
            .scale_x = 1.0f,
            .scale_y = 1.0f,
            .mode = PPA_TRANS_MODE_NON_BLOCKING,
            .user_data = last ? disp : NULL,    /* LVGL has its buffer back with the last */
        };
        if (ppa_do_scale_rotate_mirror(s_srm, &op) != ESP_OK && last) {
            lv_display_flush_ready(disp);
        }
    }
}

/* From the panel's own memory, turned back as the user holds it (st_platform.h): what is seen, however it was drawn */
bool st_platform_shown(uint16_t *px) {
    if (!s_copy) {
        return false;
    }
    const bool r270 = lv_display_get_rotation(s_disp) == LV_DISPLAY_ROTATION_270;
    const ppa_srm_oper_config_t op = {
        .in = {.buffer = s_fb,
               .pic_w = (uint32_t)s_panel_w,
               .pic_h = (uint32_t)s_panel_h,
               .block_w = (uint32_t)s_panel_w,
               .block_h = (uint32_t)s_panel_h,
               .srm_cm = PPA_SRM_COLOR_MODE_RGB565},
        .out = {.buffer = px,
                .buffer_size = (uint32_t)(s_panel_w * s_panel_h * 2),
                .pic_w = (uint32_t)s_panel_h,
                .pic_h = (uint32_t)s_panel_w,
                .srm_cm = PPA_SRM_COLOR_MODE_RGB565},
        .rotation_angle = r270 ? PPA_SRM_ROTATION_ANGLE_90 : PPA_SRM_ROTATION_ANGLE_270,   /* flush's, turned back */
        .scale_x = 1.0f,
        .scale_y = 1.0f,
        .mode = PPA_TRANS_MODE_BLOCKING,
    };
    const esp_err_t err = ppa_do_scale_rotate_mirror(s_copy, &op);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "the panel's picture not copied: %s", esp_err_to_name(err));
    }
    return err == ESP_OK;
}

const uint16_t *st_platform_screen(int *right, int *down) {
    if (!s_fb) {
        return NULL;
    }
    /* the PPA wrote it: what the CPU still holds of an earlier look is dropped */
    esp_cache_msync(s_fb, (size_t)(s_panel_w * s_panel_h * 2), ESP_CACHE_MSYNC_FLAG_DIR_M2C);
    const bool r270 = lv_display_get_rotation(s_disp) == LV_DISPLAY_ROTATION_270;
    *right = r270 ? s_panel_w : -s_panel_w;     /* as flush places them */
    *down = r270 ? -1 : 1;
    return (const uint16_t *)s_fb + (r270 ? s_panel_w - 1 : (s_panel_h - 1) * s_panel_w);
}

void st_display_flush_start(lv_display_t *disp, int panel_w, int panel_h) {
    const port_display_t *port = lv_display_get_driver_data(disp);
    if (!port || port->disp_drv != disp || !port->panel_handle) {
        ESP_LOGW(TAG, "the port's record is not as expected: its own flush kept");
        return;
    }
    void *fb = NULL;
    ppa_client_config_t client = {.oper_type = PPA_OPERATION_SRM, .max_pending_trans_num = JOBS_MAX};
    ppa_event_callbacks_t cbs = {.on_trans_done = turned};
    if (esp_lcd_dpi_panel_get_frame_buffer(port->panel_handle, 1, &fb) != ESP_OK ||
        ppa_register_client(&client, &s_srm) != ESP_OK || ppa_client_register_event_callbacks(s_srm, &cbs) != ESP_OK) {
        ESP_LOGW(TAG, "no frame buffer or no PPA: the port's own flush kept");
        return;
    }
    const ppa_client_config_t copy = {.oper_type = PPA_OPERATION_SRM, .max_pending_trans_num = 1};
    if (ppa_register_client(&copy, &s_copy) != ESP_OK) {
        s_copy = NULL;
    }
    s_disp = disp;
    s_fb = fb;
    s_panel_w = panel_w;
    s_panel_h = panel_h;
    lv_display_set_flush_cb(disp, flush);
    ESP_LOGI(TAG, "each part drawn turned into the panel by the PPA");
}
