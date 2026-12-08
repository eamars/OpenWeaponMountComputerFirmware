#include "level_band.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_macros.h"
#include "esp_lvgl_port.h"

#include "dope_view.h"
#include "font_dope_digits.h"
#include "lvgl_display.h"
#include "system_config.h"
#include "ui_theme.h"

#define TAG "LevelBand"

// Layout (ADR-007): the band starts 20 px below the level's ticks and runs to the bottom edge; text keeps 16 px
// from the sides (clear of the panel's 30 px corners at the band's bottom row). No background: white text reads on
// every level colour on the AMOLED (owner, 2026-11-07); the band is only a layout and a touch area
#define BAND_PAD_SIDE_PX 16
#define BAND_PAD_TOP_PX 8
#define BAND_PAD_BOTTOM_PX 8
#define BAND_PORTRAIT_TOP_PX 252        // ticks at 224..232 (half of 456)
#define BAND_LANDSCAPE_TOP_PX 164       // ticks at 136..144 (half of 280)
#define BAND_TOUCH_EXTRA_PX 16          // the time and the bar take touches a little beyond their edges
#define BAND_LAST_SECONDS_MS 10000      // the bar turns red, matching the beeps
#define BAND_BAR_PORTRAIT_PX 210        // portrait: the bar's length, as board 3.5 draws it; landscape: the band's width

static lv_obj_t * band = NULL;
static lv_obj_t * timer_bar = NULL;
static lv_obj_t * header_row = NULL;
static lv_obj_t * name_label = NULL;
static lv_obj_t * info_label = NULL;
static lv_obj_t * time_label = NULL;
static level_band_holds_t holds;

static countdown_timer_t * band_timer = NULL;
static bool timer_shown = false;


static void update_visibility() {
    if (band == NULL) {
        return;
    }
    if (timer_shown || dope_current_target() >= 0) {
        lv_obj_set_hidden(band, false);
    }
    else {
        lv_obj_set_hidden(band, true);
    }

    // The bar keeps its place while hidden, so the dope does not move when the timer comes and goes
    lv_obj_set_style_opa(timer_bar, timer_shown ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_MAIN);
    if (timer_shown) {
        lv_obj_set_clickable(timer_bar, true);
        lv_obj_set_clickable(time_label, true);
    }
    else {
        lv_obj_set_clickable(timer_bar, false);
        lv_obj_set_clickable(time_label, false);
        lv_label_set_text(time_label, "");
    }
}


// The card's listener (dope_set_card_listener) while the band exists: the card, the names or the current target
// changed
static void show_target() {
    if (band == NULL) {
        return;
    }

    const int current_target = dope_current_target();
    if (current_target < 0) {
        lv_label_set_text(name_label, "");
        lv_label_set_text(info_label, "");
        lv_obj_set_hidden(holds.row, true);
        update_visibility();
        return;
    }

    const dope_target_t * target = &dope_card.target[current_target];
    char text[32];
    char name[DOPE_TARGET_NAME_SIZE];

    dope_target_name(name, sizeof(name), current_target);
    lv_label_set_text(name_label, name);

    // Range and the next target, as far as known
    char range[12] = "";
    char next[DOPE_TARGET_NAME_SIZE + 8] = "";
    if (target->range_m > 0) {
        snprintf(range, sizeof(range), "%u m", (unsigned) target->range_m);
    }
    int next_index = dope_find_set_target(current_target + 1, 1);
    if (next_index >= 0) {
        dope_target_name(name, sizeof(name), next_index);
        snprintf(next, sizeof(next), "next %s", name);
    }
    snprintf(text, sizeof(text), "%s%s%s", range, range[0] && next[0] ? "   " : "", next);
    lv_label_set_text(info_label, text);

    level_band_holds_show(&holds, target, UI_COLOUR_TEXT);
    lv_obj_set_hidden(holds.row, false);
    update_visibility();
}


// The band's tap and long press: round the card (owner, 2026-11-07)
static void band_event_cb(lv_event_t * e) {
    dope_step_target(lv_event_get_code(e) == LV_EVENT_SHORT_CLICKED ? 1 : -1, true);
}


void level_band_show_timer(bool show) {
    // The band is the timer's only display: without it (another foreground, ADR-017) no timer is shown, so none
    // is started by a tap on the level or by recoil
    timer_shown = show && band != NULL;
    if (band != NULL) {
        update_visibility();
        if (show) {
            level_band_update_timer(band_timer->countdown_time_ms);
        }
    }
}


bool level_band_timer_shown(void) {
    return timer_shown;
}


void level_band_update_timer(int time_left_ms) {
    if (band == NULL || !timer_shown) {
        return;
    }

    const int total_ms = band_timer->countdown_time_ms > 0 ? band_timer->countdown_time_ms : 1;
    if (time_left_ms > total_ms) {
        time_left_ms = total_ms;
    }
    const int seconds = (int) ceilf(time_left_ms / 1000.0f);
    lv_label_set_text_fmt(time_label, "%d:%02d", seconds / 60, seconds % 60);
    lv_bar_set_value(timer_bar, (int32_t) ((int64_t) time_left_ms * 1000 / total_ms), LV_ANIM_OFF);

    // Orange while armed or running, red in the last seconds and at the end, grey while paused part-way
    countdown_timer_state_t state = get_countdown_timer_state(band_timer);
    lv_color_t colour;
    if (time_left_ms <= 0 || state == COUNTDOWN_TIMER_EXPIRED) {
        colour = UI_COLOUR_ALERT;
    }
    else if (state == COUNTDOWN_TIMER_RUN) {
        colour = time_left_ms <= BAND_LAST_SECONDS_MS ? UI_COLOUR_ALERT : UI_COLOUR_ACCENT;
    }
    else if (time_left_ms >= total_ms) {
        colour = UI_COLOUR_ACCENT;    // armed
    }
    else {
        colour = UI_COLOUR_DIM;      // paused
    }
    lv_obj_set_style_bg_color(timer_bar, colour, LV_PART_INDICATOR);
}


static lv_obj_t * create_row(lv_obj_t * parent) {
    lv_obj_t * row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_scrollable(row, false);
    lv_obj_set_clickable(row, false);
    return row;
}


static lv_obj_t * create_text(lv_obj_t * parent, lv_color_t colour) {
    lv_obj_t * label = lv_label_create(parent);
    lv_obj_set_style_text_color(label, colour, LV_PART_MAIN);
    lv_label_set_text(label, "");
    return label;
}


lv_obj_t * level_band_frame_create(lv_obj_t * overlay) {
    lv_obj_t * frame = lv_obj_create(overlay);
    lv_obj_remove_style_all(frame);  // transparent
    lv_obj_set_style_pad_left(frame, BAND_PAD_SIDE_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_right(frame, BAND_PAD_SIDE_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_top(frame, BAND_PAD_TOP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(frame, BAND_PAD_BOTTOM_PX, LV_PART_MAIN);
    lv_obj_set_flex_flow(frame, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollable(frame, false);
    lv_obj_set_clickable(frame, false);
    return frame;
}


bool level_band_frame_place(lv_obj_t * frame, lv_display_rotation_t rotation) {
    const bool portrait = rotation == LV_DISPLAY_ROTATION_0 || rotation == LV_DISPLAY_ROTATION_180;
    const int32_t width = portrait ? 280 : 456;
    const int32_t height = portrait ? 456 : 280;
    const int32_t top = portrait ? BAND_PORTRAIT_TOP_PX : BAND_LANDSCAPE_TOP_PX;

    lv_obj_set_pos(frame, 0, top);
    lv_obj_set_size(frame, width, height - top);
    return portrait;
}


void level_band_holds_create(lv_obj_t * frame, level_band_holds_t * h) {
    const lv_color_t light_grey = UI_COLOUR_TEXT_SOFT;

    h->row = create_row(frame);
    lv_obj_set_width(h->row, lv_pct(100));
    lv_obj_set_flex_flow(h->row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(h->row, 28, LV_PART_MAIN);

    lv_obj_t * elevation_group = create_row(h->row);
    lv_obj_set_style_pad_column(elevation_group, 6, LV_PART_MAIN);
    h->elevation = create_text(elevation_group, UI_COLOUR_TEXT);
    h->unit = create_text(elevation_group, light_grey);
    lv_obj_set_style_text_font(h->unit, &lv_font_montserrat_24, LV_PART_MAIN);

    h->wind_group = create_row(h->row);
    lv_obj_set_style_pad_column(h->wind_group, 8, LV_PART_MAIN);
    h->wind = create_text(h->wind_group, UI_COLOUR_TEXT);
    h->gust = create_text(h->wind_group, light_grey);
    lv_obj_set_style_text_font(h->gust, &lv_font_montserrat_28, LV_PART_MAIN);
}


void level_band_holds_set_rotation(level_band_holds_t * h, bool portrait) {
    if (portrait) {
        // Elevation, then wind under it
        lv_obj_set_style_text_font(h->elevation, &font_dope_digits_84, LV_PART_MAIN);
        lv_obj_set_style_text_font(h->wind, &lv_font_montserrat_48, LV_PART_MAIN);
        lv_obj_set_style_pad_row(h->row, 6, LV_PART_MAIN);
        lv_obj_set_flex_in_new_track(h->wind_group, true);
    }
    else {
        // Side by side
        lv_obj_set_style_text_font(h->elevation, &font_dope_digits_64, LV_PART_MAIN);
        lv_obj_set_style_text_font(h->wind, &lv_font_montserrat_40, LV_PART_MAIN);
        lv_obj_set_flex_in_new_track(h->wind_group, false);
    }
}


void level_band_holds_show(level_band_holds_t * h, const dope_target_t * target, lv_color_t colour) {
    char text[16];

    // Elevation: the number large, the direction small after it
    const int32_t elevation = target->elevation_x10;
    dope_format_elevation(text, sizeof(text), elevation < 0 ? -elevation : elevation);
    lv_label_set_text(h->elevation, text);
    lv_label_set_text(h->unit, elevation > 0 ? "U" : elevation < 0 ? "D" : "");

    // Wind, and the gust after it when known (its side only when it differs from the wind's)
    dope_format_target_wind(text, sizeof(text), target);
    lv_label_set_text(h->wind, text);
    if (target->gust_x10 != DOPE_HOLD_NONE) {
        dope_format_target_gust(text, sizeof(text), target);
        lv_label_set_text_fmt(h->gust, "/ %s", text);
    }
    else {
        lv_label_set_text(h->gust, "");
    }

    lv_obj_set_style_text_color(h->elevation, colour, LV_PART_MAIN);
    lv_obj_set_style_text_color(h->wind, colour, LV_PART_MAIN);
}


// The timer's listener (countdown_timer_setup): runs in the timer's task, or in the caller's for pause and continue
void level_band_timer_update_cb(void * arg, int time_left_ms) {
    ESP_UNUSED(arg);
    if (lvgl_port_lock(0)) {
        level_band_update_timer(time_left_ms);
        lvgl_port_unlock();
    }
}


void enable_countdown_timer_widget(bool enable) {
    ESP_LOGI(TAG, "Setting countdown timer visibility to %d", enable);
    if (lvgl_port_lock(0)) {
        level_band_show_timer(enable);
        lvgl_port_unlock();
    }
}


bool get_countdown_timer_widget_enabled(void) {
    bool enabled = false;
    if (lvgl_port_lock(0)) {
        enabled = level_band_timer_shown();
        lvgl_port_unlock();
    }

    return enabled;
}


// The timer's controls: a tap starts, pauses or continues; a long press re-arms with the full time
static void countdown_timer_button_press_event_cb(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    countdown_timer_t * countdown_timer = (countdown_timer_t *) lv_event_get_user_data(e);

    // Skip if the button is not visible
    if (!get_countdown_timer_widget_enabled()) {
        return;
    }

    if (code == LV_EVENT_SHORT_CLICKED) {
        countdown_timer_state_t current_state = get_countdown_timer_state(countdown_timer);
        ESP_LOGI(TAG, "Current state %d", current_state);
        switch (current_state)
        {
        case COUNTDOWN_TIMER_EXPIRED:
            countdown_timer_start(countdown_timer);

            break;
        case COUNTDOWN_TIMER_PAUSE:
            countdown_timer_continue(countdown_timer);

            break;

        case COUNTDOWN_TIMER_RUN:
            countdown_timer_pause(countdown_timer);

            break;
        default:
            break;
        }
    }
    else if (code == LV_EVENT_LONG_PRESSED) {
        countdown_timer_start(countdown_timer);
    }
}


void level_band_create(lv_obj_t * overlay, countdown_timer_t * timer) {
    band_timer = timer;

    band = level_band_frame_create(overlay);
    lv_obj_set_clickable(band, true);
    lv_obj_add_event_cb(band, band_event_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(band, band_event_cb, LV_EVENT_LONG_PRESSED, NULL);

    // The timer bar: its length is the time left
    timer_bar = lv_bar_create(band);
    lv_obj_set_size(timer_bar, lv_pct(100), LEVEL_BAND_BAR_HEIGHT_PX);
    lv_bar_set_range(timer_bar, 0, 1000);
    lv_obj_set_style_radius(timer_bar, LEVEL_BAND_BAR_HEIGHT_PX / 2, LV_PART_MAIN);
    lv_obj_set_style_radius(timer_bar, LEVEL_BAND_BAR_HEIGHT_PX / 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(timer_bar, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(timer_bar, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_bg_color(timer_bar, UI_COLOUR_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_ext_click_area(timer_bar, BAND_TOUCH_EXTRA_PX);
    lv_obj_add_event_cb(timer_bar, countdown_timer_button_press_event_cb, LV_EVENT_SHORT_CLICKED, timer);
    lv_obj_add_event_cb(timer_bar, countdown_timer_button_press_event_cb, LV_EVENT_LONG_PRESSED, timer);

    // The target's name, its range and the next target; the time at the right
    header_row = create_row(band);
    lv_obj_set_width(header_row, lv_pct(100));
    lv_obj_set_style_pad_column(header_row, 10, LV_PART_MAIN);
    lv_obj_set_flex_align(header_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    name_label = create_text(header_row, UI_COLOUR_ACCENT);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_28, LV_PART_MAIN);
    info_label = create_text(header_row, UI_COLOUR_TEXT_SOFT);
    lv_obj_set_style_text_font(info_label, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_flex_grow(info_label, 1);
    time_label = create_text(header_row, UI_COLOUR_TEXT);
    lv_obj_set_style_text_font(time_label, &lv_font_montserrat_24, LV_PART_MAIN);     // board 3.5's 22 px
    lv_obj_set_ext_click_area(time_label, BAND_TOUCH_EXTRA_PX);
    lv_obj_add_event_cb(time_label, countdown_timer_button_press_event_cb, LV_EVENT_SHORT_CLICKED, timer);
    lv_obj_add_event_cb(time_label, countdown_timer_button_press_event_cb, LV_EVENT_LONG_PRESSED, timer);
    lv_group_add_obj(button_input_group, time_label);  // the hardware button works the timer, as before

    level_band_holds_create(band, &holds);

    level_band_set_rotation(system_config.rotation);
    dope_set_card_listener(show_target);
    show_target();
    update_visibility();
}


void level_band_delete(void) {
    if (band == NULL) {
        return;
    }
    dope_set_card_listener(NULL);
    lv_obj_delete(band);  // everything in it too; the time label leaves the hardware button's group with it
    band = NULL;
    timer_bar = NULL;
    header_row = NULL;
    name_label = NULL;
    info_label = NULL;
    time_label = NULL;
    memset(&holds, 0, sizeof(holds));
    timer_shown = false;
}


void level_band_set_rotation(lv_display_rotation_t rotation) {
    if (band == NULL) {
        return;
    }
    const bool portrait = level_band_frame_place(band, rotation);

    if (portrait) {
        // Bar, name and time, elevation, wind: four rows
        lv_obj_set_style_pad_row(band, 10, LV_PART_MAIN);
        lv_obj_set_width(timer_bar, BAND_BAR_PORTRAIT_PX);
    }
    else {
        // Bar, name and time, then elevation and wind side by side: three rows
        lv_obj_set_style_pad_row(band, 6, LV_PART_MAIN);
        lv_obj_set_width(timer_bar, lv_pct(100));
    }
    level_band_holds_set_rotation(&holds, portrait);
}
