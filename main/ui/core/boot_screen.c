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
#include "system_config.h"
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

// Board 34.1 (docs/developments_plans/ADR-034-low_battery_start/boards/charging_boards.py): the battery in the ring's
// place, its outline, terminal, fill and the marks where the unit starts by itself
#define BATTERY_W_PX            76
#define BATTERY_H_PX            36
#define BATTERY_STROKE_PX       4
#define BATTERY_RADIUS_PX       7
#define BATTERY_PAD_PX          5
#define BATTERY_NUB_W_PX        6
#define BATTERY_NUB_H_PX        16
#define BATTERY_MARK_W_PX       3
#define BATTERY_MARK_H_PX       6
#define BATTERY_MARK_GAP_PX     1       // between a mark and the outline
#define BATTERY_MARK_PCT        30      // where the unit starts by itself (ADR-034)
#define BOOT_CHARGE_BRIGHTNESS_PCT  SCREEN_BRIGHTNESS_50_PCT    // the menu's lowest, while it waits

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
static lv_obj_t * battery;          // waiting for charge only (ADR-034): the battery, its fill and its bolt
static lv_obj_t * battery_fill;
static lv_obj_t * battery_bolt;
static bool charging;               // built waiting for charge: Standard's layout, no picture, the battery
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


static lv_obj_t * battery_part(lv_obj_t * parent, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
                                lv_color_t colour) {
    lv_obj_t * part = lv_obj_create(parent);
    lv_obj_remove_style_all(part);
    lv_obj_set_pos(part, x, y);
    lv_obj_set_size(part, w, h);
    lv_obj_set_style_radius(part, radius, LV_PART_MAIN);
    lv_obj_set_style_bg_color(part, colour, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(part, LV_OPA_COVER, LV_PART_MAIN);
    return part;
}


// The battery centred where the ring turns (board 34.1): its outline centred on the ring's centre, the terminal to
// its right, a mark above and below it at BATTERY_MARK_PCT
static void battery_create(int32_t cx, int32_t cy) {
    const int32_t top = BATTERY_MARK_H_PX + BATTERY_MARK_GAP_PX;
    battery = lv_obj_create(boot_screen);
    lv_obj_remove_style_all(battery);
    lv_obj_set_size(battery, BATTERY_W_PX + BATTERY_NUB_W_PX, BATTERY_H_PX + 2 * top);
    lv_obj_set_pos(battery, cx - BATTERY_W_PX / 2, cy - BATTERY_H_PX / 2 - top);

    // The theme's mid grey (its scrollbar's), as the board draws the outline
    lv_obj_t * outline = lv_obj_create(battery);
    lv_obj_remove_style_all(outline);
    lv_obj_set_pos(outline, 0, top);
    lv_obj_set_size(outline, BATTERY_W_PX, BATTERY_H_PX);
    lv_obj_set_style_radius(outline, BATTERY_RADIUS_PX, LV_PART_MAIN);
    lv_obj_set_style_border_width(outline, BATTERY_STROKE_PX, LV_PART_MAIN);
    lv_obj_set_style_border_color(outline, UI_COLOUR_SCROLLBAR, LV_PART_MAIN);
    lv_obj_set_style_border_opa(outline, LV_OPA_COVER, LV_PART_MAIN);
    battery_part(battery, BATTERY_W_PX, top + (BATTERY_H_PX - BATTERY_NUB_H_PX) / 2, BATTERY_NUB_W_PX,
                 BATTERY_NUB_H_PX, 2, UI_COLOUR_SCROLLBAR);

    battery_fill = battery_part(battery, BATTERY_PAD_PX, top + BATTERY_PAD_PX, BATTERY_PAD_PX,
                                BATTERY_H_PX - 2 * BATTERY_PAD_PX, 3, UI_COLOUR_ACCENT);

    const int32_t mark_x = BATTERY_PAD_PX + (BATTERY_W_PX - 2 * BATTERY_PAD_PX) * BATTERY_MARK_PCT / 100 -
                           BATTERY_MARK_W_PX / 2;
    battery_part(battery, mark_x, 0, BATTERY_MARK_W_PX, BATTERY_MARK_H_PX, 0, UI_COLOUR_CAPTION);
    battery_part(battery, mark_x, top + BATTERY_H_PX + BATTERY_MARK_GAP_PX, BATTERY_MARK_W_PX, BATTERY_MARK_H_PX, 0,
                 UI_COLOUR_CAPTION);

    battery_bolt = lv_label_create(battery);
    lv_obj_set_style_text_font(battery_bolt, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(battery_bolt, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_label_set_text(battery_bolt, LV_SYMBOL_CHARGE);
    lv_obj_align(battery_bolt, LV_ALIGN_TOP_MID, -BATTERY_NUB_W_PX / 2, top + (BATTERY_H_PX - 20) / 2 - 1);
}


// Her level's picture for the display's rotation, as her level shows it (the same picture, so no copy of its own);
// NULL in Standard, or where none fits the screen
static const lv_image_dsc_t * her_picture(void) {
    const lv_image_dsc_t * picture = NULL;
#if USE_BNO085
    const int32_t w = lv_display_get_horizontal_resolution(NULL);
    const int32_t h = lv_display_get_vertical_resolution(NULL);
    picture = skin_levelled_screen(ui_theme_skin(), h > w,
                                   digital_level_colour(digital_level_view_config.colour_horizontal_level_indicator),
                                   digital_level_colour(digital_level_view_config.colour_foreground));
    if (picture != NULL && (picture->header.w != w || picture->header.h != h)) {
        picture = NULL;
    }
#endif  // USE_BNO085
    return picture;
}


// The boot screen, built and not yet loaded. Waiting for charge (ADR-034) it is Standard's layout in every skin, no
// picture, the battery in the ring's place
static lv_obj_t * build(bool waiting) {
    const int32_t w = lv_display_get_horizontal_resolution(NULL);
    const int32_t h = lv_display_get_vertical_resolution(NULL);
    const bool portrait = h > w;

    boot_screen = lv_obj_create(NULL);
    lv_obj_set_scrollable(boot_screen, false);
    lv_obj_set_style_bg_color(boot_screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(boot_screen, LV_OPA_COVER, LV_PART_MAIN);

    // Her level's picture, on the level's colours
    const lv_image_dsc_t * picture = waiting ? NULL : her_picture();
    if (picture != NULL) {
        lv_obj_t * image = lv_image_create(boot_screen);
        lv_image_set_src(image, picture);
        lv_obj_set_pos(image, 0, 0);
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

    battery = NULL;
    battery_fill = NULL;
    battery_bolt = NULL;
    if (waiting) {
        battery_create(l->ring_x, l->ring_y);
        lv_obj_set_hidden(ring, true);
    }
    return boot_screen;
}


void boot_screen_show(void) {
    lv_screen_load(build(charging));
    light_after_next_frame();
}


void boot_screen_charge_prepare(void) {
    charging = true;
}


uint8_t boot_screen_brightness_pct(void) {
    return charging ? BOOT_CHARGE_BRIGHTNESS_PCT : system_config.screen_brightness_normal_pct;
}


void boot_screen_charge_show(int pct, const char * line, bool alert, bool charger) {
    lvgl_port_lock(0);
    if (boot_screen != NULL && battery != NULL) {
        const int32_t inner = BATTERY_W_PX - 2 * BATTERY_PAD_PX;
        const int32_t clamped = pct < 0 ? 0 : pct > 100 ? 100 : pct;
        const int32_t fill = inner * clamped / 100;
        lv_obj_set_width(battery_fill, fill < 4 ? 4 : fill);
        lv_obj_set_style_bg_color(battery_fill, alert ? UI_COLOUR_ALERT : UI_COLOUR_ACCENT, LV_PART_MAIN);
        lv_obj_set_hidden(battery_bolt, !charger);
        lv_obj_set_style_text_color(caption_label, alert ? UI_COLOUR_ALERT : UI_COLOUR_CAPTION, LV_PART_MAIN);
        lv_obj_set_style_text_color(value_label, alert ? UI_COLOUR_ALERT : UI_COLOUR_TEXT, LV_PART_MAIN);
        lv_label_set_text(caption_label, line);
        lv_label_set_text_fmt(value_label, "%d%%", (int) clamped);
    }
    lvgl_port_unlock();
}


void boot_screen_set_dark(bool dark) {
    lvgl_port_lock(0);
    ESP_ERROR_CHECK_WITHOUT_ABORT(set_display_dark(io_handle, dark));
    lvgl_port_unlock();
}


void boot_screen_charge_done(void) {
    lvgl_port_lock(0);
    charging = false;
    if (her_picture() != NULL) {
        // Her own boot screen in the waiting one's place: her picture comes in, the lines move to her layout
        lv_obj_t * waiting = boot_screen;
        lv_screen_load(build(false));
        lv_obj_delete(waiting);
    }
    else {
        // Standard: the same screen, the ring in the battery's place; nothing else moves
        lv_obj_set_hidden(battery, true);
        lv_obj_set_hidden(ring, false);
        lv_obj_set_style_text_color(caption_label, UI_COLOUR_CAPTION, LV_PART_MAIN);
        lv_obj_set_style_text_color(value_label, UI_COLOUR_TEXT, LV_PART_MAIN);
    }
    // Up from the menu's lowest to the setting, through the panel's own fade (ADR-031)
    ESP_ERROR_CHECK_WITHOUT_ABORT(set_display_brightness(&io_handle, system_config.screen_brightness_normal_pct));
    lvgl_port_unlock();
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
