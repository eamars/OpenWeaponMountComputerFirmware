#ifndef DIGITAL_LEVEL_VIEW_H
#define DIGITAL_LEVEL_VIEW_H


#include <lvgl.h>
#include "esp_err.h"
#include "settings_ui.h"
#include "digital_level_view_controller.h"
#include "countdown_timer.h"

#define MAX_NUM_COLOURS 28                  // the 19 colours of lv_palette_t, black, then the skins' eight
#define LV_PALETTE_BLACK LV_PALETTE_LAST

typedef struct {
    uint32_t crc32;
    
    // Record the gain between the physical tilt angle and the displayed angle
    float roll_display_gain;
    float pitch_display_gain;

    // Threshold that determines the device is leveled
    float delta_level_threshold;

    // User defined roll offset to compensate for installation errors
    float user_roll_rad_offset;

    // Display colours for tilt conditions
    lv_palette_t colour_left_tilt_indicator;
    lv_palette_t colour_right_tilt_indicator;
    lv_palette_t colour_horizontal_level_indicator;
    lv_palette_t colour_foreground;

    // Unused: was "move the dope card on recoil", now the Dope page's (ADR-007). Kept so the saved block keeps its
    // size and the level's zero survives the update
    bool reserved_was_auto_move_dope_card;

    // The background (ADR-017; "level style" before it)
    digital_level_view_type_t level_style;

    // Appended (ADR-017): settings saved before it load as they were, the zero included, with the default here
    uint8_t foreground;         // level_foreground_type_t

} digital_level_view_config_t;


void create_digital_level_view(lv_obj_t *parent);
/** @brief The level's rows in Settings › Screen: the foreground, the background, its gains and its threshold */
void digital_level_settings_add_rows(settings_page_t * page);

/** @brief The link to the level's four colours, a page of their own; shown with a background */
void digital_level_settings_add_colours_row(settings_page_t * page);

/** @brief The level's settings back to their defaults (it stores them); the zero stays */
void digital_level_settings_reset(void);

/** @brief A level colour as stored (a pick of the level's colour list) */
lv_color_t digital_level_colour(int index);

/** @brief The level's four colours set to a skin's (ui_skin_t), and saved */
void digital_level_wear_skin(int skin);

/** @brief The chosen foreground's name */
const char * digital_level_foreground_name(void);

/** @brief The level's zero, and how it is set (Settings › Calibrate) */
void digital_level_zero_text(char * buf, size_t size, void * ctx);
/** @brief One line for the hub */

esp_err_t load_digital_level_view_config();
esp_err_t save_digital_level_view_config();

/**
 * @brief Clear and save the rifle zero (the angle pill's hold): a new factory calibration changes what it was taken
 * against (ADR-011)
 */
void digital_level_view_clear_zero();

void update_digital_level_view(float roll_rad, float pitch_rad);
// The angle in the top pill; redraws only when the whole-degree value changes. LVGL lock held
void update_roll_deg_indicator(float roll_rad);

void digital_level_view_rotation_event_callback(lv_event_t * e);

/**
 * @brief Show another background or foreground without saving it (the remote control's `layer`, ADR-017). False
 * when there is no such one. LVGL lock held
 */
bool digital_level_view_show_background(int background);
bool digital_level_view_show_foreground(int foreground);

// Shared state, defined in digital_level_view.c
extern digital_level_view_config_t digital_level_view_config;
extern countdown_timer_t countdown_timer;

#endif // DIGITAL_LEVEL_VIEW_H