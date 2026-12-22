#include "timer_view.h"
#include "sensor_config.h"
#include "countdown_timer.h"
#include "level_band.h"
#include "system_config.h"
#include "app_cfg.h"
#include "esp_log.h"
#include "common.h"
#include "esp_check.h"
#include "digital_level_view.h"
#include "display_shape.h"
#include "main_tileview.h"
#include "value_editor.h"
#include "settings_ui.h"
#include "ui_theme.h"
#include "station_stage.h"

#include <string.h>


#define TAG "CountdownTimerConfigView"
#define NVS_NAMESPACE "CT"

// Layout of the tile (ADR-006): an 8 px margin, 20 px between targets, corners concentric with the panel's
#define TIMER_TILE_GAP_PX UI_GAP_PX

#define TIMER_PRESET_MAX_S (10 * 60)

// Holding minus or plus: after a second, each repeat moves this many steps
#define TIMER_EDITOR_FAST_STEPS 3


HEAPS_CAPS_ATTR countdown_timer_config_t countdown_timer_config;

const countdown_timer_config_t countdown_timer_config_default = {
    // The two common PRS par times and the squad's walk-through (ADR-006)
    .preset_s = {90, 120, 60},
    .step_s = 5,
    .start_on_first_shot = true,
};

// The step choices, as the settings page lists them
static const uint8_t timer_step_options_s[] = {5, 10, 15};


typedef struct {
    lv_obj_t * button;
    lv_obj_t * caption; // the stage's: which; NULL on the shooter's own
    lv_obj_t * check;   // the armed one's tick, smaller than the time, as board 3.5 draws it
    lv_obj_t * label;
} timer_preset_widget_t;

// Before the shooter's three, while the card holds a station's stage that has a time: that time (ADR-035, board 35.27).
// It is only offered: Pull never arms the timer, as a shot at the zero range would start it
#define TIMER_STAGE TIMER_PRESET_COUNT
#define TIMER_STAGE_REFRESH_MS 500

static lv_obj_t * parent_container = NULL;
static timer_preset_widget_t preset_widgets[TIMER_PRESET_COUNT + 1];
static int selected_preset = -1;    // the preset (or the stage) the timer is armed with; -1: none, the timer is hidden
static station_stage_t stage;       // the one offered
static bool stage_shown = false;

static value_editor_t * editor = NULL;


static void format_time(char * buf, size_t size, uint16_t seconds) {
    snprintf(buf, size, "%u:%02u", (unsigned) (seconds / 60), (unsigned) (seconds % 60));
}


esp_err_t save_countdown_timer_config() {
    return save_config(NVS_NAMESPACE, &countdown_timer_config, sizeof(countdown_timer_config));
}


esp_err_t load_countdown_timer_config() {
    esp_err_t ret = load_config(NVS_NAMESPACE, &countdown_timer_config, &countdown_timer_config_default,
                                sizeof(countdown_timer_config));

    // A step that is not one of the choices (never saved by this firmware) falls back to the default
    bool step_known = false;
    for (size_t i = 0; i < sizeof(timer_step_options_s); i++) {
        step_known |= countdown_timer_config.step_s == timer_step_options_s[i];
    }
    if (!step_known) {
        countdown_timer_config.step_s = countdown_timer_config_default.step_s;
    }

    return ret;
}


bool countdown_timer_start_on_first_shot() {
    return countdown_timer_config.start_on_first_shot;
}


/*
----------------------------------------------------
The tile: three presets
----------------------------------------------------
*/

static uint16_t preset_time(int preset) {
    return preset == TIMER_STAGE ? (uint16_t) stage.time_s : countdown_timer_config.preset_s[preset];
}


// LVGL lock held. Each preset shows its time; the armed one is checked
static void refresh_preset_widgets() {
    for (int i = 0; i <= TIMER_STAGE; i++) {
        if (preset_widgets[i].label == NULL) {
            continue;
        }
        char text[8];
        format_time(text, sizeof(text), preset_time(i));
        lv_label_set_text(preset_widgets[i].label, text);
        // The armed one: selected, with a tick
        lv_obj_set_hidden(preset_widgets[i].check, i != selected_preset);
        if (preset_widgets[i].caption != NULL) {        // on the selected look, that look's ink
            lv_obj_set_style_text_color(preset_widgets[i].caption, i == selected_preset ? UI_COLOUR_ACTION_INK :
                                        UI_COLOUR_ACCENT, LV_PART_MAIN);
        }

        if (i == selected_preset) {
            lv_obj_add_state(preset_widgets[i].button, LV_STATE_CHECKED);
        }
        else {
            lv_obj_remove_state(preset_widgets[i].button, LV_STATE_CHECKED);
        }
    }
}


// Arm the timer with a preset: the time is loaded and held until a tap on the timer or the first shot starts it
static void arm_preset(int preset) {
    selected_preset = preset;
    countdown_timer_update_time(&countdown_timer, preset_time(preset) * 1000);
    enable_countdown_timer_widget(true);
    refresh_preset_widgets();
}


static void disarm_timer() {
    selected_preset = -1;
    countdown_timer_pause(&countdown_timer);
    enable_countdown_timer_widget(false);
    refresh_preset_widgets();
}


void countdown_timer_view_disarm() {
    if (selected_preset >= 0) {
        disarm_timer();
    }
}


static void preset_clicked_cb(lv_event_t * e) {
    int preset = (int) (intptr_t) lv_event_get_user_data(e);

    if (preset == selected_preset) {
        // Tapping the armed preset again stops and hides the timer
        disarm_timer();
        return;
    }

    arm_preset(preset);

    // Back to the level, where the timer shows; at the beep a tap on it, or the first shot, starts it
    lv_tileview_set_tile(main_tileview, default_tile, LV_ANIM_ON);
}


static void open_editor(int preset);

static void preset_long_pressed_cb(lv_event_t * e) {
    open_editor((int) (intptr_t) lv_event_get_user_data(e));
}


/*
----------------------------------------------------
The editor (value_editor): minus and plus one step, and Done
----------------------------------------------------
*/

static void format_editor_time(char * buf, size_t size, int32_t value) {
    format_time(buf, size, (uint16_t) value);
}


static void format_editor_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%u s", direction < 0 ? '-' : '+', (unsigned) step);
}


// Done, and leaving the tile, keep the edit. Saves only when the time changed
static void editor_closed(int32_t value, void * ctx) {
    int preset = (int) (intptr_t) ctx;

    if (value == countdown_timer_config.preset_s[preset]) {
        return;
    }

    countdown_timer_config.preset_s[preset] = (uint16_t) value;
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_countdown_timer_config());

    // An armed timer takes the new time, unless it is running
    if (preset == selected_preset && get_countdown_timer_state(&countdown_timer) != COUNTDOWN_TIMER_RUN) {
        countdown_timer_update_time(&countdown_timer, value * 1000);
    }
    refresh_preset_widgets();
}


static void open_editor(int preset) {
    const value_editor_params_t params = {
        .title = NULL,
        .value = countdown_timer_config.preset_s[preset],
        .min = countdown_timer_config.step_s,
        .max = TIMER_PRESET_MAX_S,
        .step = countdown_timer_config.step_s,
        .fast_steps = TIMER_EDITOR_FAST_STEPS,
        .format_value = format_editor_time,
        .format_step = format_editor_step,
        .closed = editor_closed,
        .ctx = (void *) (intptr_t) preset,
    };
    value_editor_open(editor, &params);
}


/*
----------------------------------------------------
Layout for the rotation
----------------------------------------------------
*/

void set_rotation_countdown_timer_config_view(lv_display_rotation_t display_rotation) {
    bool portrait = display_rotation == LV_DISPLAY_ROTATION_0 || display_rotation == LV_DISPLAY_ROTATION_180;

    // The presets fill the tile in one line: stacked in portrait, side by side in landscape. With the stage's there are
    // four, two by two in landscape
    static const int32_t one[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t two[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t three[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t four[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    const int32_t * line = stage_shown ? four : three;
    const bool square = stage_shown && !portrait;
    lv_obj_set_grid_dsc_array(parent_container, square ? two : portrait ? one : line, square ? two : portrait ? line : one);
    for (int i = 0; i <= TIMER_STAGE; i++) {
        const int place = i == TIMER_STAGE ? 0 : i + stage_shown;       // the stage's is first
        const int column = square ? place % 2 : portrait ? 0 : place;
        const int row = square ? place / 2 : portrait ? place : 0;
        lv_obj_set_grid_cell(preset_widgets[i].button, LV_GRID_ALIGN_STRETCH, column, 1, LV_GRID_ALIGN_STRETCH, row, 1);
    }

    value_editor_set_rotation(editor, display_rotation);
}


void countdown_timer_rotation_event_callback(lv_event_t * e) {
    set_rotation_countdown_timer_config_view(system_config.rotation);
}


// LVGL timer: the stage's time comes with Pull, and goes when its stage leaves the card, but not while the timer has it
static void stage_timer_cb(lv_timer_t * timer) {
    static uint32_t seen = UINT32_MAX;
    const uint32_t now = station_stage_changes();
    if (now == seen) {
        return;
    }
    station_stage_t held;
    const bool there = station_stage_on_card(&held) && held.time_s > 0;
    if (selected_preset == TIMER_STAGE && !(there && held.time_s == stage.time_s)) {
        return;                         // armed or running with it: looked at again until it is let go
    }
    seen = now;
    if (there) {
        char title[16];
        stage = held;
        station_stage_title(title, sizeof(title), stage.number, NULL);
        lv_label_set_text(preset_widgets[TIMER_STAGE].caption, title);
    }
    if (there != stage_shown) {
        stage_shown = there;
        lv_obj_set_hidden(preset_widgets[TIMER_STAGE].button, !there);
        set_rotation_countdown_timer_config_view(system_config.rotation);
    }
    refresh_preset_widgets();
}


// The settings are read at start-up (app_main), so the tile and the settings page show the same presets
void create_countdown_timer_config_view(lv_obj_t * parent) {
    memset(preset_widgets, 0, sizeof(preset_widgets));

    parent_container = lv_obj_create(parent);
    lv_obj_remove_style_all(parent_container);
    lv_obj_set_size(parent_container, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(parent_container, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(parent_container, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(parent_container, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(parent_container, TIMER_TILE_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(parent_container, TIMER_TILE_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(parent_container, false);

    for (int i = 0; i <= TIMER_STAGE; i++) {
        lv_obj_t * button = ui_button_create(parent_container, UI_LOOK_NEUTRAL);
        lv_obj_add_event_cb(button, preset_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) i);
        preset_widgets[i].button = button;
        lv_obj_t * line = button;
        if (i == TIMER_STAGE) {         // its name over its time; nothing to edit, so a hold does nothing
            lv_obj_set_flex_flow(button, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_row(button, 0, LV_PART_MAIN);
            preset_widgets[i].caption = ui_label_create(button, &lv_font_montserrat_20);
            line = lv_obj_create(button);
            lv_obj_remove_style_all(line);
            lv_obj_set_size(line, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_clickable(line, false);
            lv_obj_set_scrollable(line, false);
            lv_obj_set_hidden(button, true);
        }
        else {
            lv_obj_add_event_cb(button, preset_long_pressed_cb, LV_EVENT_LONG_PRESSED, (void *) (intptr_t) i);
        }

        // The tick and the time side by side, centred together
        lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(line, 12, LV_PART_MAIN);
        preset_widgets[i].check = ui_label_create(line, &lv_font_montserrat_24);
        lv_label_set_text(preset_widgets[i].check, LV_SYMBOL_OK);
        preset_widgets[i].label = ui_label_create(line, &lv_font_montserrat_40);
    }
    lv_timer_create(stage_timer_cb, TIMER_STAGE_REFRESH_MS, NULL);

    editor = value_editor_create(parent);
    ESP_ERROR_CHECK(editor == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    refresh_preset_widgets();
    set_rotation_countdown_timer_config_view(system_config.rotation);
}


void enable_countdown_timer_config_view(bool enable) {
    if (!enable) {
        // Leaving the tile keeps an edit in progress, as Done does; nothing else is saved here (ADR-006)
        value_editor_close(editor);
    }
}


/*
----------------------------------------------------
Settings: the timer's rows of Stage (ADR-008: each change stored when made)
----------------------------------------------------
*/

static const char * const step_option_names[] = {"5 s", "10 s", "15 s"};


static int step_option_index() {
    for (int i = 0; i < (int) sizeof(timer_step_options_s); i++) {
        if (timer_step_options_s[i] == countdown_timer_config.step_s) {
            return i;
        }
    }
    return 0;
}


static int get_step(void * ctx) {
    return step_option_index();
}


static void set_step(int index, void * ctx) {
    countdown_timer_config.step_s = timer_step_options_s[index];
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_countdown_timer_config());
}


static bool get_first_shot(void * ctx) {
    return countdown_timer_config.start_on_first_shot;
}


static void set_first_shot(bool on, void * ctx) {
    countdown_timer_config.start_on_first_shot = on;
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_countdown_timer_config());
    if (on) {
        sensor_settings_need_shots();
    }
}


// The step, the first-shot start and the three presets
void countdown_timer_settings_reset(void) {
    memcpy(&countdown_timer_config, &countdown_timer_config_default, sizeof(countdown_timer_config));
    refresh_preset_widgets();
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_countdown_timer_config());
}


void countdown_timer_settings_add_rows(settings_page_t * page) {
    settings_row_choice(page, "Timer step", step_option_names, sizeof(step_option_names) / sizeof(step_option_names[0]),
                        get_step, set_step, NULL);
    settings_row_toggle(page, "Start timer on a shot", get_first_shot, set_first_shot, NULL);
}
