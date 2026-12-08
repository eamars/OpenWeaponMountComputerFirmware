#ifndef TIMER_VIEW_H_
#define TIMER_VIEW_H_

#include <stdbool.h>
#include <stdint.h>

#include <lvgl.h>
#include "esp_err.h"
#include "settings_ui.h"

#define TIMER_PRESET_COUNT 3

// The timer's settings, saved together (NVS "CT"): the presets on the tile, and the Timer settings page (ADR-006)
typedef struct {
    uint16_t preset_s[TIMER_PRESET_COUNT];
    uint8_t step_s;             // the editor's step: 5, 10 or 15 s
    bool start_on_first_shot;   // the first shot starts an armed timer
} countdown_timer_config_t;

void create_countdown_timer_config_view(lv_obj_t * parent);
void enable_countdown_timer_config_view(bool enable);
void countdown_timer_rotation_event_callback(lv_event_t * e);

/** @brief Settings › Stage: the timer's step and its start on a shot; their part of Reset Stage (the presets too) */
void countdown_timer_settings_add_rows(settings_page_t * page);
void countdown_timer_settings_reset(void);

esp_err_t load_countdown_timer_config();
esp_err_t save_countdown_timer_config();

/**
 * @brief Stop and hide an armed timer, as a tap on its preset does: the level's foreground no longer shows it
 * (ADR-017). LVGL lock held
 */
void countdown_timer_view_disarm();

/** @brief Whether the first shot starts an armed timer */
bool countdown_timer_start_on_first_shot();

// Shared state, defined in timer_view.c
extern countdown_timer_config_t countdown_timer_config;

#endif  // TIMER_VIEW_H_
