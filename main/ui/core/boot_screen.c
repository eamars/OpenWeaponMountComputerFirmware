#include "boot_screen.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_lvgl_port.h"

#include "app_cfg.h"
#include "bsp.h"
#include "lvgl_display.h"
#include "skin_pictures.h"
#include "ui_theme.h"
#if USE_BNO085
#include "digital_level_view.h"
#endif  // USE_BNO085

#define TAG "BootScreen"

// Board 32.1 (docs/developments_plans/ADR-032-boot_sequence/boards/boot_boards.py): the ring's centre, radius and
// width, then the caption's and the part's tops, in portrait and landscape, without and with her picture
#define BOOT_RING_RADIUS_PX     24
#define BOOT_RING_WIDTH_PX      7
#define BOOT_RING_TURN_MS       1000
#define BOOT_RING_ARC_DEG       90
#define BOOT_FAIL_HOLD_MS       4000    // how long a part that did not start stays said, before the restart

typedef struct {
    int32_t ring_x, ring_y;     // the ring's centre
    int32_t text_x, text_w;     // the caption and the part
    int32_t caption_y, value_y;
    lv_text_align_t align;
    const lv_font_t * value_font;
    int32_t version_x, version_y, version_w;
    lv_text_align_t version_align;
} boot_layout_t;

static const boot_layout_t layouts[2][2] = {
    // Portrait: in the middle; with her picture, below it
    {{140, 196, 8, 264, 238, 264, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_28, 8, 418, 264, LV_TEXT_ALIGN_CENTER},
     {140, 288, 8, 264, 330, 356, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_28, 8, 418, 264, LV_TEXT_ALIGN_CENTER}},
    // Landscape: in the middle; with her picture, on the bottom half beside the ring
    {{228, 92, 8, 440, 134, 160, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_24, 8, 236, 440, LV_TEXT_ALIGN_CENTER},
     {72, 204, 120, 312, 176, 200, LV_TEXT_ALIGN_LEFT, &lv_font_montserrat_24, 120, 236, 296, LV_TEXT_ALIGN_RIGHT}},
};

static lv_obj_t * boot_screen;
static lv_obj_t * ring;
static lv_obj_t * caption_label;
static lv_obj_t * value_label;
static bool lit;
static int64_t fade_out_started_us;    // 0 until the boot screen starts to fade out


static lv_obj_t * boot_label(const lv_font_t * font, lv_color_t colour, int32_t x, int32_t y, int32_t w,
                             lv_text_align_t align) {
    lv_obj_t * label = lv_label_create(boot_screen);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, colour, LV_PART_MAIN);
    lv_obj_set_style_text_align(label, align, LV_PART_MAIN);
    lv_obj_set_width(label, w);
    lv_obj_set_pos(label, x, y);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(label, "");
    return label;
}


static void light_once_drawn(lv_event_t * e);


static void stop_lighting_async(void * p) {
    lv_display_t * display = p;
    lv_display_remove_event_cb_with_user_data(display, light_once_drawn, NULL);
}


// LVGL task, after each refresh until it has lit the panel once: the panel stays dark until there is a whole frame
// to show, so its empty memory never shows (it is white after power-on)
static void light_once_drawn(lv_event_t * e) {
    if (lit) {
        return;
    }
    lit = true;
    ESP_ERROR_CHECK_WITHOUT_ABORT(set_display_dark(io_handle, false));
    lv_async_call(stop_lighting_async, lv_event_get_target(e));
}


static void light_after_next_frame(void) {
    lit = false;
    lv_display_add_event_cb(lv_display_get_default(), light_once_drawn, LV_EVENT_REFR_READY, NULL);
}


void boot_screen_show(void) {
    const int32_t w = lv_display_get_horizontal_resolution(NULL);
    const int32_t h = lv_display_get_vertical_resolution(NULL);
    const bool portrait = h > w;

    boot_screen = lv_obj_create(NULL);
    lv_obj_set_scrollable(boot_screen, false);
    lv_obj_set_style_bg_color(boot_screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(boot_screen, LV_OPA_COVER, LV_PART_MAIN);

    // Her level's picture, on the level's colours, as her level shows it: the same picture, so no copy of its own
    const lv_image_dsc_t * picture = NULL;
#if USE_BNO085
    picture = skin_levelled_screen(ui_theme_skin(), portrait,
                                   digital_level_colour(digital_level_view_config.colour_horizontal_level_indicator),
                                   digital_level_colour(digital_level_view_config.colour_foreground));
#endif  // USE_BNO085
    if (picture != NULL && picture->header.w == w && picture->header.h == h) {
        lv_obj_t * image = lv_image_create(boot_screen);
        lv_image_set_src(image, picture);
        lv_obj_set_pos(image, 0, 0);
    }
    else {
        picture = NULL;
    }
    const boot_layout_t * l = &layouts[portrait ? 0 : 1][picture != NULL ? 1 : 0];

    ring = lv_spinner_create(boot_screen);
    lv_spinner_set_anim_params(ring, BOOT_RING_TURN_MS, BOOT_RING_ARC_DEG);
    const int32_t side = 2 * (BOOT_RING_RADIUS_PX + BOOT_RING_WIDTH_PX);
    lv_obj_set_size(ring, side, side);
    lv_obj_set_pos(ring, l->ring_x - side / 2, l->ring_y - side / 2);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_pad_all(ring, 0, LV_PART_MAIN);
    lv_obj_set_style_arc_width(ring, BOOT_RING_WIDTH_PX, LV_PART_MAIN);
    lv_obj_set_style_arc_width(ring, BOOT_RING_WIDTH_PX, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(ring, UI_COLOUR_TRACK, LV_PART_MAIN);
    lv_obj_set_style_arc_color(ring, UI_COLOUR_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);

    caption_label = boot_label(&lv_font_montserrat_20, UI_COLOUR_CAPTION, l->text_x, l->caption_y, l->text_w,
                               l->align);
    value_label = boot_label(l->value_font, UI_COLOUR_TEXT, l->text_x, l->value_y, l->text_w, l->align);
    lv_obj_t * version = boot_label(&lv_font_montserrat_18, UI_COLOUR_CAPTION, l->version_x, l->version_y,
                                    l->version_w, l->version_align);
    lv_obj_set_height(version, lv_font_get_line_height(&lv_font_montserrat_18));   // one line: a build's long version is
    lv_label_set_text(version, esp_app_get_description()->version);                // cut, not wrapped

    lv_screen_load(boot_screen);
    light_after_next_frame();
}


void boot_screen_set_step(const char * caption, const char * value) {
    ESP_LOGI(TAG, "%s: %s", caption, value);
    lvgl_port_lock(0);
    if (boot_screen != NULL) {
        lv_label_set_text(caption_label, caption);
        lv_label_set_text(value_label, value);
    }
    lvgl_port_unlock();
}


void boot_screen_fail(const char * part) {
    ESP_LOGE(TAG, "%s did not start", part);
    lvgl_port_lock(0);
    if (boot_screen != NULL) {
        lv_obj_set_hidden(ring, true);     // not working any more (board 32.2)
        lv_obj_set_style_text_color(caption_label, UI_COLOUR_ALERT, LV_PART_MAIN);
        lv_obj_set_style_text_color(value_label, UI_COLOUR_ALERT, LV_PART_MAIN);
        lv_label_set_text(caption_label, "Did not start");
        lv_label_set_text(value_label, part);
    }
    lvgl_port_unlock();
    vTaskDelay(pdMS_TO_TICKS(BOOT_FAIL_HOLD_MS));
}


void boot_screen_fade_out(void) {
    lvgl_port_lock(0);
    if (fade_out_started_us == 0) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(set_display_dark(io_handle, true));
        fade_out_started_us = esp_timer_get_time();
    }
    lvgl_port_unlock();
}


void boot_screen_finish(lv_obj_t * screen) {
    // To dark (the panel's own fade, ADR-031), then the UI in the boot screen's place, lit once it is drawn
    boot_screen_fade_out();
    const int64_t faded_ms = (esp_timer_get_time() - fade_out_started_us) / 1000;
    if (faded_ms < DISPLAY_FADE_MS) {
        vTaskDelay(pdMS_TO_TICKS(DISPLAY_FADE_MS - faded_ms));
    }

    lvgl_port_lock(0);
    lv_screen_load(screen);
    // Everything on it goes with it: the ring and its animation, the lines; her picture is the level's, never copied
    lv_obj_delete(boot_screen);
    boot_screen = NULL;
    ring = NULL;
    caption_label = NULL;
    value_label = NULL;
    light_after_next_frame();
    lvgl_port_unlock();
    ESP_LOGI(TAG, "Boot screen deleted");
}
