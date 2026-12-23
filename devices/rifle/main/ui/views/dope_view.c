#include "dope_view.h"
#include "sensor_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_check.h"
#include "system_config.h"
#include "common.h"
#include "app_cfg.h"
#include "display_shape.h"
#include "value_editor.h"
#include "settings_ui.h"
#include "kestrel_service.h"
#include "link_service.h"
#include "main_tileview.h"
#include "station_stage.h"
#include "ui_theme.h"

#include <math.h>
#include <stddef.h>

#define TAG "DopeConfigView"
#define NVS_NAMESPACE "DOPE"
#define NVS_NAMESPACE_SETTINGS "DOPECFG"

// The tile (ADR-007): an 8 px margin, 20 px between targets, cells at least 122 px (9.5 mm) on the short side
#define DOPE_TILE_GAP_PX UI_GAP_PX
#define DOPE_CELL_PX UI_ACTION_PX
#define DOPE_HEADER_LANDSCAPE_PX 84     // landscape: the column with the letter and the range
#define DOPE_LANDSCAPE_GAP_PX 12        // landscape: between the letter's column and the cells, as board 00 draws it
#define DOPE_HEADER_INSET_PX 12         // portrait: the letter clears the panel's top corner
#define DOPE_HEADER_PORTRAIT_PX 40      // portrait: the letter and range line over the cells
#define DOPE_ROW_INNER_GAP_PX 8         // between a row's header (or status) and its cells

// The editor's ranges, mil x 10
#define DOPE_ELEVATION_MIN_X10 (-50)
#define DOPE_ELEVATION_MAX_X10 999      // 99.9 mil: a .22LR at 700 m already needs 62 (owner's Kestrel)
#define DOPE_WIND_MAX_X10 100
#define DOPE_EDITOR_FAST_STEPS 5        // holding: 0.5 mil per repeat after a second


HEAPS_CAPS_ATTR dope_card_t dope_card;
static const dope_card_t dope_card_default = {0};   // every target empty

HEAPS_CAPS_ATTR dope_settings_t dope_settings;
static const dope_settings_t dope_settings_default = {
    .target_names = DOPE_TARGET_NAMES_LETTERS,
    .next_target_on_recoil = false,
    .pull_count = 5,
    .target_count = 12,
};
static const uint8_t target_count_values[] = {1, 10, 12, 15};     // 1: a single target, as a Kestrel's front screen

// The target the level shows (ADR-018), and who shows it there (the level's foreground)
static int current_target = -1;
static void (*card_listener)(void) = NULL;


typedef enum {
    DOPE_FIELD_ELEVATION,
    DOPE_FIELD_WIND,
} dope_field_t;

typedef struct {
    lv_obj_t * row;
    lv_obj_t * header;
    lv_obj_t * letter_label;
    lv_obj_t * range_label;
    lv_obj_t * cell[2];             // by dope_field_t
    lv_obj_t * cell_caption[2];
    lv_obj_t * cell_value[2];

} dope_target_widgets_t;

HEAPS_CAPS_ATTR static dope_target_widgets_t target_widgets[DOPE_TARGET_MAX];
static lv_obj_t * target_list = NULL;
static lv_obj_t * clear_all_slot = NULL;     // a whole row, so the list still stops on row edges
static lv_obj_t * clear_all_button = NULL;   // at the slot's top: a row's height, as every reset
static value_editor_t * editor = NULL;
static char editor_title[32];

// The confirmation for clearing a target (index) or the card (-1)
static lv_obj_t * confirm_screen = NULL;
static lv_obj_t * confirm_label = NULL;
static lv_obj_t * confirm_clear_button = NULL;
static lv_obj_t * confirm_cancel_button = NULL;
static int confirm_target = -1;

// The Kestrel row at the top of the tile (ADR-007 step 4)
#define DOPE_KESTREL_REFRESH_MS 300
#define DOPE_PULL_BUTTON_LANDSCAPE_PX 150
static lv_obj_t * kestrel_row = NULL;
static lv_obj_t * pull_words = NULL;
static lv_obj_t * kestrel_label = NULL;
static lv_obj_t * pull_button = NULL;
static lv_obj_t * pull_label = NULL;
static lv_obj_t * more_label = NULL;        // a second line under the first, softer: a station's stage
static bool pull_from_station = false;      // what Pull would take: the station's stage, else the Kestrel's targets
static bool holds_waiting = false;          // the station's stage is one nobody has pulled
static bool pull_editor_open = false;       // the editor asks how many targets to pull
static uint32_t applied_result_id = 0;      // the last pull result put on the card



/*
----------------------------------------------------
The data
----------------------------------------------------
*/

esp_err_t load_dope_config() {
    // A card saved with 10 targets loads into the first 10
    return load_config_grown(NVS_NAMESPACE, &dope_card, &dope_card_default, sizeof(dope_card),
                             DOPE_TARGET_COUNT_OLD * sizeof(dope_target_t));
}


esp_err_t save_dope_config() {
    return save_config(NVS_NAMESPACE, &dope_card, sizeof(dope_card));
}


void dope_format_elevation(char * buf, size_t size, int32_t elevation_x10) {
    const char * letter = elevation_x10 > 0 ? "U" : elevation_x10 < 0 ? "D" : "";
    snprintf(buf, size, "%s%ld.%ld", letter, labs(elevation_x10) / 10, labs(elevation_x10) % 10);
}


// A hold, "R0.4", with its side letter when side is non-zero (-1 left, +1 right) and shown
static void format_hold(char * buf, size_t size, int32_t x10, int side, bool show_side) {
    const char * letter = !show_side ? "" : side > 0 ? "R" : side < 0 ? "L" : "";
    snprintf(buf, size, "%s%ld.%ld", letter, labs(x10) / 10, labs(x10) % 10);
}


// The side of a hold: its sign, or for a hold that rounded to 0.0, the side the Kestrel gave it
static int hold_side(int32_t x10, uint8_t flags, uint8_t left_flag, uint8_t right_flag) {
    if (x10 != 0) {
        return x10 > 0 ? 1 : -1;
    }
    return (flags & left_flag) ? -1 : (flags & right_flag) ? 1 : 0;
}


void dope_format_wind(char * buf, size_t size, int32_t wind_x10) {
    format_hold(buf, size, wind_x10, wind_x10 > 0 ? 1 : wind_x10 < 0 ? -1 : 0, true);
}


void dope_format_target_wind(char * buf, size_t size, const dope_target_t * target) {
    format_hold(buf, size, target->wind_x10,
                hold_side(target->wind_x10, target->flags, DOPE_TARGET_WIND_LEFT, DOPE_TARGET_WIND_RIGHT), true);
}


void dope_format_target_gust(char * buf, size_t size, const dope_target_t * target) {
    int wind_side = hold_side(target->wind_x10, target->flags, DOPE_TARGET_WIND_LEFT, DOPE_TARGET_WIND_RIGHT);
    int gust_side = hold_side(target->gust_x10, target->flags, DOPE_TARGET_GUST_LEFT, DOPE_TARGET_GUST_RIGHT);
    // The gust's letter only when it differs from the wind's (a wind with no side shows the gust's own)
    format_hold(buf, size, target->gust_x10, gust_side, gust_side != wind_side);
}


// A linked station fits its stages to the card
static void tell_card(void) {
    station_stage_card_is(dope_target_count(), dope_settings.target_names == DOPE_TARGET_NAMES_LETTERS);
}


esp_err_t load_dope_settings() {
    // Settings saved before the Card Size setting load with the default size
    esp_err_t ret = load_config_grown(NVS_NAMESPACE_SETTINGS, &dope_settings, &dope_settings_default,
                                      sizeof(dope_settings), offsetof(dope_settings_t, target_count));
    if (dope_settings.target_names > DOPE_TARGET_NAMES_NUMBERS) {
        dope_settings.target_names = dope_settings_default.target_names;
    }
    if (dope_settings.pull_count < 1 || dope_settings.pull_count > KL_TARGET_COUNT) {
        dope_settings.pull_count = dope_settings_default.pull_count;
    }
    if (memchr(target_count_values, dope_settings.target_count, sizeof(target_count_values)) == NULL) {
        dope_settings.target_count = dope_settings_default.target_count;
    }
    tell_card();
    return ret;
}


esp_err_t save_dope_settings() {
    tell_card();
    return save_config(NVS_NAMESPACE_SETTINGS, &dope_settings, sizeof(dope_settings));
}


int dope_find_set_target(int from, int direction) {
    for (int i = from; i >= 0 && i < dope_target_count(); i += direction) {
        if (dope_target_is_set(&dope_card.target[i])) {
            return i;
        }
    }
    return -1;
}


int dope_current_target(void) {
    // A target gone, or past a smaller card size: the first set target
    if (current_target < 0 || current_target >= dope_target_count() ||
        !dope_target_is_set(&dope_card.target[current_target])) {
        current_target = dope_find_set_target(0, 1);
    }
    return current_target;
}


void dope_step_target(int direction, bool wrap) {
    int found = dope_find_set_target(dope_current_target() + direction, direction);
    if (found < 0 && wrap) {
        found = dope_find_set_target(direction > 0 ? 0 : dope_target_count() - 1, direction);
    }
    if (found >= 0 && found != current_target) {
        current_target = found;
        if (card_listener != NULL) {
            card_listener();
        }
    }
}


void dope_set_card_listener(void (*listener)(void)) {
    card_listener = listener;
}


void dope_target_name(char * buf, size_t size, int index) {
    if (dope_settings.target_names == DOPE_TARGET_NAMES_NUMBERS) {
        snprintf(buf, size, "%d", index + 1);
    }
    else {
        snprintf(buf, size, "%c", 'A' + index);
    }
}


/*
----------------------------------------------------
Showing the card
----------------------------------------------------
*/

// LVGL lock held. The tile's row for one target
static void refresh_target(int index) {
    const dope_target_t * target = &dope_card.target[index];
    dope_target_widgets_t * w = &target_widgets[index];
    bool set = dope_target_is_set(target);
    char text[24];
    char name[DOPE_TARGET_NAME_SIZE];
    dope_target_name(name, sizeof(name), index);

    if (w->row != NULL) {
        if (index < dope_target_count()) {
            lv_obj_set_hidden(w->row, false);
        }
        else {
            lv_obj_set_hidden(w->row, true);
        }
        lv_label_set_text(w->letter_label, name);
        if (set && target->range_m > 0) {
            lv_label_set_text_fmt(w->range_label, "%u m", (unsigned) target->range_m);
        }
        else {
            lv_label_set_text(w->range_label, "");
        }

        if (set) {
            dope_format_elevation(text, sizeof(text), target->elevation_x10);
            lv_label_set_text(w->cell_value[DOPE_FIELD_ELEVATION], text);
            dope_format_target_wind(text, sizeof(text), target);
            lv_label_set_text(w->cell_value[DOPE_FIELD_WIND], text);
        }
        else {
            lv_label_set_text(w->cell_value[DOPE_FIELD_ELEVATION], "-");
            lv_label_set_text(w->cell_value[DOPE_FIELD_WIND], "-");
        }

        if (set && target->gust_x10 != DOPE_HOLD_NONE) {
            dope_format_target_gust(text, sizeof(text), target);
            lv_label_set_text_fmt(w->cell_caption[DOPE_FIELD_WIND], "Wind / %s", text);
        }
        else {
            lv_label_set_text(w->cell_caption[DOPE_FIELD_WIND], "Wind");
        }
    }
}


// The tile and the level's band, after the card, the names or the size changed
static int32_t locked_rows_per_screen = 2;     // set by lock_rows_to_list()

static void refresh_card() {
    for (int i = 0; i < DOPE_TARGET_MAX; i++) {
        refresh_target(i);
    }
    // The card size shows or hides rows: the last screen's rows move
    if (target_list != NULL) {
        display_locked_list_snap(target_list, locked_rows_per_screen);
    }
    if (card_listener != NULL) {
        card_listener();
    }
}


// Changed by anything but a station's Pull: the card no longer holds the stage that was pulled
static void save_card() {
    station_stage_off_card();
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_dope_config());
}


/*
----------------------------------------------------
Editing a target (value_editor)
----------------------------------------------------
*/

static void format_editor_elevation_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld.%ld", direction < 0 ? '-' : '+', (long) (step / 10), (long) (step % 10));
}


static void format_editor_wind_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c %ld.%ld", direction < 0 ? 'L' : 'R', (long) (step / 10), (long) (step % 10));
}


// The nearest set target before this one, whose holds a new target starts from (targets mostly go further out)
static const dope_target_t * previous_set_target(int index) {
    for (int i = index - 1; i >= 0; i--) {
        if (dope_target_is_set(&dope_card.target[i])) {
            return &dope_card.target[i];
        }
    }
    return NULL;
}


// Done, and leaving the tile, keep the edit. An empty target becomes set on Done; otherwise saves only a change
static void elevation_editor_closed(int32_t value, void * ctx) {
    int index = (int) (intptr_t) ctx;
    dope_target_t * target = &dope_card.target[index];

    if (dope_target_is_set(target) && target->elevation_x10 == value) {
        return;
    }

    if (!dope_target_is_set(target)) {
        const dope_target_t * previous = previous_set_target(index);
        memset(target, 0, sizeof(*target));
        target->wind_x10 = previous != NULL ? previous->wind_x10 : 0;
        target->gust_x10 = DOPE_HOLD_NONE;
        target->flags = DOPE_TARGET_SET;
    }
    target->elevation_x10 = (int16_t) value;
    target->flags &= ~(DOPE_TARGET_FROM_KESTREL | DOPE_TARGET_FROM_RESOLVER);

    save_card();
    refresh_card();
}


static void wind_editor_closed(int32_t value, void * ctx) {
    dope_target_t * target = &dope_card.target[(int) (intptr_t) ctx];

    if (target->wind_x10 == value) {
        return;
    }

    // The gust was the Kestrel's bracket; a hand edit replaces the hold, so the bracket no longer applies
    target->wind_x10 = (int16_t) value;
    target->gust_x10 = DOPE_HOLD_NONE;
    target->flags &= ~(DOPE_TARGET_FROM_KESTREL | DOPE_TARGET_FROM_RESOLVER | DOPE_TARGET_WIND_LEFT |
                       DOPE_TARGET_WIND_RIGHT | DOPE_TARGET_GUST_LEFT | DOPE_TARGET_GUST_RIGHT);

    save_card();
    refresh_card();
}


static void open_editor(int index, dope_field_t field) {
    const dope_target_t * target = &dope_card.target[index];
    const dope_target_t * previous = previous_set_target(index);
    value_editor_params_t params = {
        .step = 1,
        .fast_steps = DOPE_EDITOR_FAST_STEPS,
        .ctx = (void *) (intptr_t) index,
    };
    char name[DOPE_TARGET_NAME_SIZE];
    dope_target_name(name, sizeof(name), index);

    if (field == DOPE_FIELD_ELEVATION) {
        // The target's name in the accent colour, as on its card
        snprintf(editor_title, sizeof(editor_title), "#%06lx %s#  Elevation", (unsigned long) ui_palette->accent, name);
        params.value = dope_target_is_set(target) ? target->elevation_x10
                     : previous != NULL ? previous->elevation_x10 : 0;
        params.min = DOPE_ELEVATION_MIN_X10;
        params.max = DOPE_ELEVATION_MAX_X10;
        params.format_value = dope_format_elevation;
        params.format_step = format_editor_elevation_step;
        params.closed = elevation_editor_closed;
    }
    else {
        snprintf(editor_title, sizeof(editor_title), "#%06lx %s#  Wind", (unsigned long) ui_palette->accent, name);
        params.value = target->wind_x10;
        params.min = -DOPE_WIND_MAX_X10;
        params.max = DOPE_WIND_MAX_X10;
        params.format_value = dope_format_wind;
        params.format_step = format_editor_wind_step;
        params.closed = wind_editor_closed;
    }
    params.title = editor_title;

    value_editor_open(editor, &params);
}


static void cell_clicked_cb(lv_event_t * e) {
    lv_obj_t * cell = lv_event_get_current_target_obj(e);
    int index = (int) (intptr_t) lv_obj_get_user_data(cell);
    dope_field_t field = (dope_field_t) (intptr_t) lv_event_get_user_data(e);
    if (field == DOPE_FIELD_WIND && !dope_target_is_set(&dope_card.target[index])) {
        field = DOPE_FIELD_ELEVATION;   // the elevation makes a target: an empty one's wind starts there
    }
    open_editor(index, field);
}


/*
----------------------------------------------------
Clearing a target or the card, after a confirmation
----------------------------------------------------
*/

static void open_confirm(int target) {
    confirm_target = target;
    if (target >= 0) {
        char name[DOPE_TARGET_NAME_SIZE];
        dope_target_name(name, sizeof(name), target);
        lv_label_set_text_fmt(confirm_label, "Clear target %s?", name);
    }
    else {
        lv_label_set_text(confirm_label, "Clear all targets?");
    }
    lv_obj_set_hidden(confirm_screen, false);
    lv_obj_move_foreground(confirm_screen);
}


static void close_confirm() {
    lv_obj_set_hidden(confirm_screen, true);
}


static void confirm_clear_cb(lv_event_t * e) {
    close_confirm();

    // Clear all clears every stored target, shown or not, so a larger card size later shows none of them
    bool changed = false;
    for (int i = 0; i < DOPE_TARGET_MAX; i++) {
        if ((confirm_target < 0 || confirm_target == i) && dope_target_is_set(&dope_card.target[i])) {
            memset(&dope_card.target[i], 0, sizeof(dope_target_t));
            changed = true;
        }
    }

    if (changed) {
        save_card();
        refresh_card();
    }
}


static void confirm_cancel_cb(lv_event_t * e) {
    close_confirm();
}


static void target_long_pressed_cb(lv_event_t * e) {
    lv_obj_t * obj = lv_event_get_current_target_obj(e);
    int index = (int) (intptr_t) lv_obj_get_user_data(obj);
    if (dope_target_is_set(&dope_card.target[index])) {
        open_confirm(index);
    }
}


static void clear_all_clicked_cb(lv_event_t * e) {
    open_confirm(-1);
}


static lv_obj_t * create_screen(lv_obj_t * parent) {
    lv_obj_t * screen = lv_obj_create(parent);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(screen, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(screen, DOPE_TILE_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(screen, DOPE_TILE_GAP_PX, LV_PART_MAIN);
    return screen;
}


static void create_confirm(lv_obj_t * parent) {
    confirm_screen = create_screen(parent);
    lv_obj_set_scrollable(confirm_screen, false);
    lv_obj_set_scroll_chain_hor(confirm_screen, false);
    lv_obj_set_scroll_chain_ver(confirm_screen, false);
    lv_obj_set_clickable(confirm_screen, true);
    lv_obj_set_hidden(confirm_screen, true);

    confirm_label = ui_label_create(confirm_screen, &lv_font_montserrat_24);
    lv_label_set_long_mode(confirm_label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(confirm_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    confirm_clear_button = ui_button_create(confirm_screen, UI_LOOK_DANGER);
    lv_label_set_text(ui_label_create(confirm_clear_button, &lv_font_montserrat_32), "Clear");
    lv_obj_add_event_cb(confirm_clear_button, confirm_clear_cb, LV_EVENT_SHORT_CLICKED, NULL);

    confirm_cancel_button = ui_button_create(confirm_screen, UI_LOOK_NEUTRAL);
    lv_label_set_text(ui_label_create(confirm_cancel_button, &lv_font_montserrat_32), "Cancel");
    lv_obj_add_event_cb(confirm_cancel_button, confirm_cancel_cb, LV_EVENT_SHORT_CLICKED, NULL);
}


/*
----------------------------------------------------
The Kestrel row: Pull asks how many targets, then the Kestrel's targets replace the card
----------------------------------------------------
*/

static int16_t hold_x10(float mil) {
    if (!isfinite(mil)) {
        return 0;
    }
    long x10 = lroundf(mil * 10.0f);
    return (int16_t) (x10 > INT16_MAX ? INT16_MAX : x10 < -INT16_MAX ? -INT16_MAX : x10);
}


// A wind hold the 0.1 mil card rounds to 0.0 keeps the Kestrel's side (0.02 L shows "L0.0"), so the shooter still
// sees which way the wind blows (owner, 2026-11-07). mil is in the card's signs, negative left
static uint8_t zero_side_flag(int16_t x10, float mil, uint8_t left_flag, uint8_t right_flag) {
    if (x10 != 0 || !isfinite(mil) || mil == 0.0f) {
        return 0;
    }
    return mil < 0 ? left_flag : right_flag;
}


void dope_target_from_kestrel(dope_target_t * target, float elevation_mil, float wind1_mil, float wind2_mil) {
    memset(target, 0, sizeof(*target));
    target->elevation_x10 = hold_x10(-elevation_mil);
    target->wind_x10 = hold_x10(-wind1_mil);
    target->gust_x10 = hold_x10(-wind2_mil);
    target->flags = DOPE_TARGET_SET | DOPE_TARGET_FROM_KESTREL |
                    zero_side_flag(target->wind_x10, -wind1_mil, DOPE_TARGET_WIND_LEFT, DOPE_TARGET_WIND_RIGHT) |
                    zero_side_flag(target->gust_x10, -wind2_mil, DOPE_TARGET_GUST_LEFT, DOPE_TARGET_GUST_RIGHT);
}


// The card's first `count` targets, replaced and saved. New holds for the targets already there (the same ones set, at
// the same ranges) stay at the one the shooter is on; other targets start at their first
static void replace_targets(const dope_target_t * targets, int count) {
    for (int i = 0; i < count; i++) {
        const dope_target_t * held = &dope_card.target[i];
        const bool set = dope_target_is_set(&targets[i]);
        if (set != dope_target_is_set(held) || (set && targets[i].range_m != held->range_m)) {
            current_target = -1;
            break;
        }
    }
    memcpy(dope_card.target, targets, (size_t) count * sizeof(dope_card.target[0]));
    save_card();
}


// A complete pull replaces the card's first 10 targets, the Kestrel's Target Card: the pulled ones from the Kestrel
// (the Kestrel's signs are negative up and negative right, the card's positive), the rest of the 10 empty. Targets
// past 10 are entered by hand and stay (owner, 2026-11-07). The names follow the Kestrel's, which can differ
// between Target Cards (owner, 2026-11-07). Saved once each
static void apply_pull(const kestrel_status_t * s) {
    // Only the card's shown targets: on a card of one, the targets kept hidden past it stay
    const int replaced = dope_target_count() < KL_TARGET_COUNT ? dope_target_count() : KL_TARGET_COUNT;
    dope_target_t pulled[KL_TARGET_COUNT];
    for (int i = 0; i < replaced; i++) {
        dope_target_t * target = &pulled[i];
        memset(target, 0, sizeof(*target));
        if (i < s->target_count) {
            const kl_target_t * k = &s->targets[i];
            dope_target_from_kestrel(target, k->elevation_mil, k->wind1_mil, k->wind2_mil);
            uint32_t range_m = (k->range_cm + 50) / 100;
            target->range_m = (uint16_t) (range_m > UINT16_MAX ? UINT16_MAX : range_m);
        }
        else {
            target->gust_x10 = DOPE_HOLD_NONE;
        }
    }
    replace_targets(pulled, replaced);

    uint8_t names = s->numbered ? DOPE_TARGET_NAMES_NUMBERS : DOPE_TARGET_NAMES_LETTERS;
    if (names != dope_settings.target_names) {
        dope_settings.target_names = names;
        ESP_ERROR_CHECK_WITHOUT_ABORT(save_dope_settings());
        ESP_LOGI(TAG, "target names now %s, as the Kestrel's", s->numbered ? "1, 2, 3" : "A, B, C");
    }
    refresh_card();
    ESP_LOGI(TAG, "first %d targets replaced by %d from the Kestrel", replaced, s->target_count);
}


void dope_card_replace(const dope_target_t * targets) {
    const int count = dope_target_count() < DOPE_TARGET_MAX ? dope_target_count() : DOPE_TARGET_MAX;
    replace_targets(targets, count);
    refresh_card();
    ESP_LOGI(TAG, "first %d targets replaced by the target card's holds", count);
}


// A station's stage (ADR-035, link.md) replaces the card as a Kestrel's pull does: its rows, then empty ones. The names
// are this card's own
static void pull_stage(void) {
    static EXT_RAM_BSS_ATTR ol_stage_t stage;
    station_stage_t held;
    const station_sent_t is = station_stage_sent(&stage);
    if (is == STATION_SENT_NONE || stage.n_rows > dope_target_count()) {
        return;
    }
    // The stage on the card, sent again, stays at the target the shooter is on; another starts at its first
    if (is != STATION_SENT_AGAIN || !station_stage_on_card(&held)) {
        current_target = -1;
    }
    for (int i = 0; i < dope_target_count(); i++) {
        dope_target_t * target = &dope_card.target[i];
        memset(target, 0, sizeof(*target));
        target->gust_x10 = DOPE_HOLD_NONE;
        if (i < stage.n_rows) {
            const ol_row_t * r = &stage.rows[i];
            target->elevation_x10 = hold_x10(r->up_mil);
            target->wind_x10 = hold_x10(r->right_mil);
            target->range_m = (uint16_t) (r->range_m < 0 ? 0 : r->range_m > UINT16_MAX ? UINT16_MAX : lroundf(r->range_m));
            target->flags = DOPE_TARGET_SET |
                            zero_side_flag(target->wind_x10, r->right_mil, DOPE_TARGET_WIND_LEFT, DOPE_TARGET_WIND_RIGHT);
            if (r->has_gust) {
                target->gust_x10 = hold_x10(r->gust_right_mil);
                target->flags |= zero_side_flag(target->gust_x10, r->gust_right_mil, DOPE_TARGET_GUST_LEFT,
                                                DOPE_TARGET_GUST_RIGHT);
            }
        }
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_dope_config());
    station_stage_pulled(&stage);
    refresh_card();
    ESP_LOGI(TAG, "stage %d put on the card: %d targets", stage.number, stage.n_rows);
}


typedef enum {
    PULL_READY,             // Pull
    PULL_WORKING,           // Pulling...
    PULL_DONE,              // on the card
    PULL_NOTHING,           // nothing to take now
} pull_look_t;


static void show_pull(pull_look_t look, const char * words, const char * more) {
    static int shown = -1;
    if (strcmp(lv_label_get_text(kestrel_label), words) != 0) {
        lv_label_set_text(kestrel_label, words);
    }
    lv_obj_set_hidden(more_label, more[0] == '\0');
    lv_obj_set_style_text_color(kestrel_label, more[0] == '\0' ? UI_COLOUR_CAPTION : UI_COLOUR_TEXT, LV_PART_MAIN);
    if (strcmp(lv_label_get_text(more_label), more) != 0) {
        lv_label_set_text(more_label, more);
    }
    if ((int) look == shown) {
        return;
    }
    shown = look;
    ui_button_set_working(pull_button, look == PULL_WORKING, look == PULL_READY ? UI_LOOK_ACTION : UI_LOOK_NEUTRAL);
    lv_label_set_text(pull_label, look == PULL_WORKING ? "Pulling..." : look == PULL_DONE ? LV_SYMBOL_OK " On the card" :
                      "Pull");
    lv_obj_set_style_text_font(pull_label, look == PULL_DONE ? &lv_font_montserrat_24 : &lv_font_montserrat_32, LV_PART_MAIN);
    lv_obj_set_width(pull_label, look == PULL_DONE ? lv_pct(94) : LV_SIZE_CONTENT);     // two lines on its side
    if (look == PULL_NOTHING) {
        lv_obj_set_style_text_color(pull_label, UI_COLOUR_DIM, LV_PART_MAIN);
    }
    else {
        lv_obj_remove_local_style_prop(pull_label, LV_STYLE_TEXT_COLOR, LV_PART_MAIN);
    }
}


// What Pull would take from the station, said over it
static void show_station(station_sent_t is, const ol_stage_t * stage, const link_peer_t * station) {
    char title[64], more[48], time[16] = "";
    station_stage_t held;
    if ((is == STATION_SENT_NONE || is == STATION_SENT_ON_CARD) && station_stage_on_card(&held)) {
        station_stage_title(title, sizeof(title), held.number, held.name);      // known before the station is met again
        show_pull(PULL_DONE, title, "from the station");
        return;
    }
    if (is == STATION_SENT_NONE) {
        show_pull(PULL_NOTHING, "Nothing sent yet", station->connected ? "Station connected" : "Station not in reach");
        return;
    }
    station_stage_title(title, sizeof(title), stage->number, is == STATION_SENT_AGAIN ? "sent again" : stage->name);
    if (stage->n_rows > dope_target_count()) {
        snprintf(more, sizeof(more), "%d targets, the card has %d", stage->n_rows, dope_target_count());
        show_pull(PULL_NOTHING, title, more);
        return;
    }
    if (stage->time_s >= 0) {
        snprintf(time, sizeof(time), ", %d:%02d", stage->time_s / 60, stage->time_s % 60);
    }
    snprintf(more, sizeof(more), "%d target%s%s", stage->n_rows, stage->n_rows == 1 ? "" : "s", time);
    show_pull(PULL_READY, title, more);
}


static void scroll_to_pull(void) {
    if (lv_obj_get_scroll_y(target_list) != 0) {
        lv_obj_scroll_to_y(target_list, 0, LV_ANIM_OFF);
    }
}


bool dope_holds_waiting(void) {
    return holds_waiting;
}


void dope_show_pull(void) {
    scroll_to_pull();
    lv_tileview_set_tile(main_tileview, lv_obj_get_parent(target_list), LV_ANIM_ON);     // as the swipe up shows it
}


// The row over the targets, while a Kestrel is on or a station is linked. One Pull for both, and the words over it say
// what it would take: a stage sent and never pulled comes first, else the Kestrel's targets when it is on (board 35.27).
// Puts each new complete pull of a Kestrel's on the card, whichever tile is showing
static void kestrel_timer_cb(lv_timer_t * timer) {
    if (kestrel_row == NULL) {
        return;
    }
    static EXT_RAM_BSS_ATTR ol_stage_t stage;
    station_stage_t held;
    const link_peer_t station = link_service_peer(OL_STATION);
    const bool kestrel = kestrel_settings.mode != KESTREL_MODE_OFF;
    const station_sent_t is = station.linked ? station_stage_sent(&stage) : STATION_SENT_NONE;
    lv_obj_set_hidden(kestrel_row, !kestrel && !station.linked);

    kestrel_status_t s = kestrel_get_status();
    if (s.state == KESTREL_PULL_DONE && s.have_result && s.result_id != applied_result_id) {
        applied_result_id = s.result_id;
        apply_pull(&s);
    }
    const bool working = s.state == KESTREL_PULL_RUNNING;
    const bool unpulled = is == STATION_SENT_NEW || is == STATION_SENT_AGAIN;
    pull_from_station = station.linked && !working && (!kestrel || unpulled);
    const bool waiting = pull_from_station && unpulled && stage.n_rows <= dope_target_count();
    if (waiting && !holds_waiting && lv_tileview_get_tile_active(main_tileview) != lv_obj_get_parent(target_list)) {
        scroll_to_pull();       // the way there, a swipe up, then ends at Pull
    }
    holds_waiting = waiting;
    if (pull_from_station) {
        show_station(is, &stage, &station);
    }
    else if (kestrel && station_stage_on_card(&held) && s.state != KESTREL_PULL_FAILED && !working) {
        char title[64];
        station_stage_title(title, sizeof(title), held.number, held.number < 0 ? held.name : NULL);
        strlcat(title, " is on the card", sizeof(title));
        show_pull(PULL_READY, title, "Pull takes the Kestrel's");
    }
    else if (kestrel) {
        // While a pull runs, Pull says so (and a tap does nothing)
        show_pull(working ? PULL_WORKING : PULL_READY, s.message, "");
    }
}


static void format_pull_count(char * buf, size_t size, int32_t value) {
    char last[DOPE_TARGET_NAME_SIZE];
    dope_target_name(last, sizeof(last), (int) value - 1);
    if (value == 1) {
        snprintf(buf, size, "1 target");
    }
    else {
        char first[DOPE_TARGET_NAME_SIZE];
        dope_target_name(first, sizeof(first), 0);
        snprintf(buf, size, "%s to %s", first, last);
    }
}


static void format_pull_count_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld", direction < 0 ? '-' : '+', step);
}


// Done: remember the count (the next Pull starts from it) and pull
static void pull_editor_closed(int32_t value, void * ctx) {
    pull_editor_open = false;
    if (value != dope_settings.pull_count) {
        dope_settings.pull_count = (uint8_t) value;
        ESP_ERROR_CHECK_WITHOUT_ABORT(save_dope_settings());
    }
    kestrel_request_pull((int) value);  // the row shows the outcome
}


static void pull_clicked_cb(lv_event_t * e) {
    if (pull_from_station) {
        static EXT_RAM_BSS_ATTR ol_stage_t stage;
        const station_sent_t is = station_stage_sent(&stage);
        if (is != STATION_SENT_NONE && is != STATION_SENT_ON_CARD) {
            pull_stage();
            kestrel_timer_cb(NULL);
        }
        return;
    }
    if (kestrel_get_status().state == KESTREL_PULL_RUNNING) {
        return;
    }
    // The Kestrel fills unused targets with defaults, so the card cannot tell which are set up: the shooter says
    // how many, from the first (owner, 2026-11-07). At most its 10, or fewer on a smaller card
    int max = dope_target_count() < KL_TARGET_COUNT ? dope_target_count() : KL_TARGET_COUNT;
    if (max == 1) {
        kestrel_request_pull(1);    // a card of one target: nothing to ask
        return;
    }
    const value_editor_params_t params = {
        .title = "Targets to pull",
        .value = dope_settings.pull_count > max ? max : dope_settings.pull_count,
        .min = 1,
        .max = max,
        .step = 1,
        .fast_steps = 1,
        .format_value = format_pull_count,
        .format_step = format_pull_count_step,
        .closed = pull_editor_closed,
    };
    pull_editor_open = true;
    value_editor_open(editor, &params);
}


static void create_kestrel_row(lv_obj_t * parent) {
    kestrel_row = lv_obj_create(parent);
    lv_obj_remove_style_all(kestrel_row);
    lv_obj_set_size(kestrel_row, lv_pct(100), DOPE_CELL_PX);  // the rotation sets the locked height
    lv_obj_set_style_pad_row(kestrel_row, DOPE_ROW_INNER_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(kestrel_row, DOPE_TILE_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(kestrel_row, false);
    lv_obj_set_hidden(kestrel_row, true);

    pull_words = lv_obj_create(kestrel_row);
    lv_obj_remove_style_all(pull_words);
    lv_obj_set_height(pull_words, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(pull_words, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollable(pull_words, false);
    lv_obj_set_clickable(pull_words, false);
    kestrel_label = ui_label_create(pull_words, &lv_font_montserrat_20);
    lv_label_set_text(kestrel_label, "Kestrel");
    more_label = ui_label_create(pull_words, &lv_font_montserrat_20);
    lv_label_set_text(more_label, "");
    for (int i = 0; i < 2; i++) {
        lv_obj_t * label = i ? more_label : kestrel_label;
        lv_obj_set_width(label, lv_pct(100));
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_color(label, UI_COLOUR_CAPTION, LV_PART_MAIN);
    }

    pull_button = ui_button_create(kestrel_row, UI_LOOK_ACTION);
    pull_label = ui_label_create(pull_button, &lv_font_montserrat_32);
    lv_obj_set_style_text_align(pull_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_text(pull_label, "Pull");
    lv_obj_add_event_cb(pull_button, pull_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);

    lv_timer_create(kestrel_timer_cb, DOPE_KESTREL_REFRESH_MS, NULL);
}


static void set_rotation_kestrel_row(bool portrait) {
    // Portrait: the status over a full-width Pull, an action's height (board 00); landscape: the status on the left,
    // Pull on the right
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), DOPE_PULL_BUTTON_LANDSCAPE_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};

    if (portrait) {
        lv_obj_set_grid_dsc_array(kestrel_row, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(pull_words, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(pull_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(kestrel_row, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(pull_words, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(pull_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
    }
    lv_obj_set_style_pad_left(pull_words, DOPE_HEADER_INSET_PX, LV_PART_MAIN);
}


/*
----------------------------------------------------
The tile: one row per target
----------------------------------------------------
*/

static lv_obj_t * create_cell(lv_obj_t * parent, int index, dope_field_t field, const char * caption,
                              lv_obj_t ** caption_label, lv_obj_t ** value_label) {
    lv_obj_t * cell = ui_button_create(parent, UI_LOOK_NEUTRAL);
    lv_obj_set_flex_flow(cell, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cell, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(cell, 4, LV_PART_MAIN);
    lv_obj_set_user_data(cell, (void *) (intptr_t) index);
    lv_obj_add_event_cb(cell, cell_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) field);
    lv_obj_add_event_cb(cell, target_long_pressed_cb, LV_EVENT_LONG_PRESSED, NULL);

    *caption_label = ui_label_create(cell, &lv_font_montserrat_18);   // the boards' 18 px caption
    lv_obj_set_style_text_color(*caption_label, UI_COLOUR_CAPTION, LV_PART_MAIN);
    lv_label_set_text(*caption_label, caption);

    *value_label = ui_label_create(cell, &lv_font_montserrat_40);
    return cell;
}


static void create_target_row(lv_obj_t * parent, int index) {
    dope_target_widgets_t * w = &target_widgets[index];

    w->row = lv_obj_create(parent);
    lv_obj_remove_style_all(w->row);
    lv_obj_set_size(w->row, lv_pct(100), DOPE_CELL_PX);   // the rotation sets the locked height
    lv_obj_set_style_pad_row(w->row, DOPE_ROW_INNER_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(w->row, DOPE_TILE_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(w->row, false);

    // The letter and the range; a long press here clears the target, as on the cells
    w->header = lv_obj_create(w->row);
    lv_obj_remove_style_all(w->header);
    lv_obj_set_style_pad_column(w->header, 12, LV_PART_MAIN);
    lv_obj_set_scrollable(w->header, false);
    lv_obj_set_clickable(w->header, true);
    lv_obj_set_user_data(w->header, (void *) (intptr_t) index);
    lv_obj_add_event_cb(w->header, target_long_pressed_cb, LV_EVENT_LONG_PRESSED, NULL);

    w->letter_label = ui_label_create(w->header, &lv_font_montserrat_32);
    lv_obj_set_style_text_color(w->letter_label, UI_COLOUR_ACCENT, LV_PART_MAIN);

    w->range_label = ui_label_create(w->header, &lv_font_montserrat_20);  // in the text colour, as the boards draw it

    w->cell[DOPE_FIELD_ELEVATION] = create_cell(w->row, index, DOPE_FIELD_ELEVATION, "Elevation",
                                                &w->cell_caption[DOPE_FIELD_ELEVATION],
                                                &w->cell_value[DOPE_FIELD_ELEVATION]);
    w->cell[DOPE_FIELD_WIND] = create_cell(w->row, index, DOPE_FIELD_WIND, "Wind",
                                           &w->cell_caption[DOPE_FIELD_WIND], &w->cell_value[DOPE_FIELD_WIND]);
}


void set_rotation_dope_card_config_view(lv_display_rotation_t rotation) {
    bool portrait = rotation == LV_DISPLAY_ROTATION_0 || rotation == LV_DISPLAY_ROTATION_180;

    // Portrait: the letter and range over the two cells; landscape: the letter and range in a column on the left
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {DOPE_HEADER_PORTRAIT_PX, LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_cols[] = {DOPE_HEADER_LANDSCAPE_PX, LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};

    for (int i = 0; i < DOPE_TARGET_MAX; i++) {
        dope_target_widgets_t * w = &target_widgets[i];
        if (portrait) {
            lv_obj_set_grid_dsc_array(w->row, portrait_cols, portrait_rows);
            lv_obj_set_grid_cell(w->header, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_CENTER, 0, 1);
            lv_obj_set_grid_cell(w->cell[DOPE_FIELD_ELEVATION], LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
            lv_obj_set_grid_cell(w->cell[DOPE_FIELD_WIND], LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
            lv_obj_set_flex_flow(w->header, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(w->header, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
            lv_obj_set_height(w->header, LV_SIZE_CONTENT);
            lv_obj_set_style_pad_left(w->header, DOPE_HEADER_INSET_PX, LV_PART_MAIN);
            lv_obj_set_style_pad_column(w->row, DOPE_TILE_GAP_PX, LV_PART_MAIN);
        }
        else {
            lv_obj_set_grid_dsc_array(w->row, landscape_cols, landscape_rows);
            lv_obj_set_grid_cell(w->header, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
            lv_obj_set_grid_cell(w->cell[DOPE_FIELD_ELEVATION], LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
            lv_obj_set_grid_cell(w->cell[DOPE_FIELD_WIND], LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
            lv_obj_set_flex_flow(w->header, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(w->header, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_left(w->header, 0, LV_PART_MAIN);
            lv_obj_set_style_pad_column(w->row, DOPE_LANDSCAPE_GAP_PX, LV_PART_MAIN);
        }
    }

    // The confirmation: portrait, the question over Clear over Cancel; landscape, the question over Cancel and
    // Clear side by side
    static const int32_t confirm_portrait_cols[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t confirm_portrait_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t confirm_landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t confirm_landscape_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};

    if (portrait) {
        lv_obj_set_grid_dsc_array(confirm_screen, confirm_portrait_cols, confirm_portrait_rows);
        lv_obj_set_grid_cell(confirm_label, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(confirm_clear_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(confirm_cancel_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(confirm_screen, confirm_landscape_cols, confirm_landscape_rows);
        lv_obj_set_grid_cell(confirm_label, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(confirm_cancel_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(confirm_clear_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }

    set_rotation_kestrel_row(portrait);
    value_editor_set_rotation(editor, rotation);
}


// Whole rows only (owner, 2026-11-07): every row of the list is one height, as many as fit the list, stretched to
// fill it; the list snaps to row edges, so a scroll never stops on half a row. Portrait: 2 rows (cells 164 px);
// landscape: 2 rows of 122 px. Run when the list itself changes size, from the size it has then: the rotation
// handler runs before the list has its new size
static void realign_list_async(void * p) {
    lv_obj_update_layout(target_list);
    lv_obj_update_snap(target_list, LV_ANIM_OFF);    // back onto a row edge
}


static void lock_rows_to_list(void) {
    int32_t height = lv_obj_get_content_height(target_list);
    bool portrait = height > lv_obj_get_content_width(target_list);
    int32_t min_row = portrait ? DOPE_HEADER_PORTRAIT_PX + DOPE_ROW_INNER_GAP_PX + DOPE_CELL_PX : DOPE_CELL_PX;
    int32_t row_height = display_locked_row_height(height, min_row, DOPE_TILE_GAP_PX);

    lv_obj_set_height(kestrel_row, row_height);
    lv_obj_set_height(clear_all_slot, row_height);
    lv_obj_set_height(clear_all_button, portrait ? UI_ROW_PX : row_height);
    for (int i = 0; i < DOPE_TARGET_MAX; i++) {
        lv_obj_set_height(target_widgets[i].row, row_height);
    }
    locked_rows_per_screen = (height + DOPE_TILE_GAP_PX) / (row_height + DOPE_TILE_GAP_PX);
    display_locked_list_snap(target_list, locked_rows_per_screen);
    // Inside a layout pass (the size-change event) a layout update is ignored: realign once it has finished
    lv_async_call(realign_list_async, NULL);
}


static void target_list_size_changed_cb(lv_event_t * e) {
    lock_rows_to_list();
}


// The card is read at start-up (app_main), so the level's band and the tile show the same targets
void create_dope_config_view(lv_obj_t * parent) {
    target_list = create_screen(parent);
    lv_obj_set_flex_flow(target_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(target_list, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(target_list, LV_SCROLL_SNAP_START);    // stops on row edges: no half rows
    lv_obj_add_event_cb(target_list, target_list_size_changed_cb, LV_EVENT_SIZE_CHANGED, NULL);

    create_kestrel_row(target_list);
    for (int i = 0; i < DOPE_TARGET_MAX; i++) {
        create_target_row(target_list, i);
    }

    clear_all_slot = lv_obj_create(target_list);
    lv_obj_remove_style_all(clear_all_slot);
    lv_obj_set_size(clear_all_slot, lv_pct(100), DOPE_CELL_PX);
    lv_obj_set_scrollable(clear_all_slot, false);
    lv_obj_set_clickable(clear_all_slot, false);
    clear_all_button = ui_button_create(clear_all_slot, UI_LOOK_DANGER);
    lv_obj_set_size(clear_all_button, lv_pct(100), UI_ROW_PX);
    lv_label_set_text(ui_label_create(clear_all_button, &lv_font_montserrat_32), "Clear all");
    lv_obj_add_event_cb(clear_all_button, clear_all_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);

    editor = value_editor_create(parent);
    ESP_ERROR_CHECK(editor == NULL ? ESP_ERR_NO_MEM : ESP_OK);
    create_confirm(parent);

    // The rows take their height from the list's when it is first laid out (target_list_size_changed_cb): laid out
    // here, the build laid out every tile built before it (ADR-032)
    set_rotation_dope_card_config_view(system_config.rotation);
    refresh_card();
}


void dope_config_view_rotation_event_callback(lv_event_t * e) {
    set_rotation_dope_card_config_view(system_config.rotation);
}


void enable_dope_config_view(bool enable) {
    if (!enable) {
        // Leaving the tile keeps an edit in progress, as Done does, and drops an unanswered confirmation. Nothing
        // else is saved here: every change saves when it is made (ADR-007). The pull count is a question, not an
        // edit: leaving drops it and pulls nothing
        if (pull_editor_open) {
            pull_editor_open = false;
            value_editor_cancel(editor);
        }
        else {
            value_editor_close(editor);
        }
        close_confirm();
        if (holds_waiting) {
            scroll_to_pull();
        }
    }
}


/*
----------------------------------------------------
Settings page: Dope (ADR-008: each change stored when made)
----------------------------------------------------
*/

static const char * const target_names_option_names[] = {"A, B, C", "1, 2, 3"};
static const char * const target_count_option_names[] = {"1 target", "10 targets", "12 targets", "15 targets"};


static int get_target_names(void * ctx) {
    return dope_settings.target_names;
}


// The names show at once on the tile and the level
static void set_target_names(int index, void * ctx) {
    dope_settings.target_names = (uint8_t) index;
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_dope_settings());
    refresh_card();
}


static int get_target_count(void * ctx) {
    for (int i = 0; i < (int) sizeof(target_count_values); i++) {
        if (target_count_values[i] == dope_settings.target_count) {
            return i;
        }
    }
    return 0;
}


// The size shows at once on the tile and the level. Targets past a smaller size are kept, hidden
static void set_target_count(int index, void * ctx) {
    dope_settings.target_count = target_count_values[index];
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_dope_settings());
    refresh_card();
}


// A card of one target has no next one: the setting is not shown
static bool card_has_more_targets(void) {
    return dope_target_count() > 1;
}


static bool get_next_on_recoil(void * ctx) {
    return dope_settings.next_target_on_recoil;
}


static void set_next_on_recoil(bool on, void * ctx) {
    dope_settings.next_target_on_recoil = on;
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_dope_settings());
    if (on) {
        sensor_settings_need_shots();
    }
}


// The settings, not the card: Clear all on the tile clears the targets
void dope_settings_reset(void) {
    memcpy(&dope_settings, &dope_settings_default, sizeof(dope_settings));
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_dope_settings());
    refresh_card();
}


void dope_settings_add_rows(settings_page_t * page) {
    settings_row_choice(page, "Target names", target_names_option_names, 2, get_target_names, set_target_names, NULL);
    settings_row_choice(page, "Card size", target_count_option_names, 4, get_target_count, set_target_count, NULL);
    settings_row_toggle(page, "Next target on a shot", get_next_on_recoil, set_next_on_recoil, NULL);
    settings_row_shown_when(page, card_has_more_targets);
}
