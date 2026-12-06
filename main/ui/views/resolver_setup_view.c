#include "resolver_view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_err.h"

#include "app_cfg.h"
#include "ballistics.h"
#include "display_shape.h"
#include "kestrel_service.h"
#include "system_config.h"
#include "value_editor.h"

// The resolver's set-up tile, below the stage card (ADR-023 board 6's list): the rifle in use and how to get one, the
// weather's summary, the rifle's numbers, Delete this rifle and Clear the stage. Rifle opens the list of the rifles
// kept on the unit (board 2), to pick the one in use. Weather opens the Weather page (board 5): Update
// (Kestrel or Hand), Read now, the values, Pressure given as, and the density altitude worked out. Rows are locked to
// the grid (96 px or more in portrait, 122 px in landscape); a row is shown only while it does something.

#define SETUP_GAP_PX 20
#define SETUP_ROW_PORTRAIT_PX 96
#define SETUP_ROW_LANDSCAPE_PX 122
#define SETUP_ROW_INSET_PX 16
#define SETUP_HEADER_PORTRAIT_PX 92     // the Weather page's Back and title, as the settings pages
#define SETUP_SIDE_LANDSCAPE_PX 122     // the Weather page's Back and title, left
#define SETUP_REFRESH_MS 300

typedef enum {
    ROW_RIFLE,
    ROW_READ,
    ROW_WEATHER,
    ROW_THIS_RIFLE,
    ROW_DELETE,
    ROW_CLEAR,
    ROW_COUNT,
} setup_row_t;

// What the question before a red button is about
typedef enum {
    CONFIRM_CLEAR_STAGE,
    CONFIRM_DELETE_RIFLE,
} confirm_t;

#define RIFLE_ROW_NONE BALLISTICS_RIFLE_MAX     // the rifle list's last row: "No rifles yet"
#define RIFLE_ROW_COUNT (BALLISTICS_RIFLE_MAX + 1)

typedef enum {
    W_UPDATE,
    W_READ_NOW,
    W_TEMPERATURE,
    W_PRESSURE_GIVEN,
    W_STATION,
    W_ALTITUDE,
    W_SEA_LEVEL,
    W_HUMIDITY,
    W_LATITUDE,
    W_DENSITY,
    W_COUNT,
} weather_row_t;

// A list of rows locked to the grid
typedef struct {
    lv_obj_t * list;
    lv_obj_t ** rows;
    int count;
} row_list_t;

// A full-screen choice of two (embedded-ui-design rule 4): the current one marked
typedef void (*choice_cb_t)(int index);

static lv_obj_t * tile = NULL;
static value_editor_t * editor = NULL;
static lv_timer_t * refresh_timer = NULL;
static bool portrait = false;

// The set-up list
static lv_obj_t * list = NULL;
HEAPS_CAPS_ATTR static lv_obj_t * rows[ROW_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * captions[ROW_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * values[ROW_COUNT];
HEAPS_CAPS_ATTR static row_list_t setup_list;

// The Weather page
static lv_obj_t * weather_page = NULL;
static lv_obj_t * weather_back = NULL;
static lv_obj_t * weather_title = NULL;
static lv_obj_t * weather_list = NULL;
HEAPS_CAPS_ATTR static lv_obj_t * weather_rows[W_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * weather_captions[W_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * weather_values[W_COUNT];
HEAPS_CAPS_ATTR static row_list_t weather_row_list;

// The rifle list
static lv_obj_t * rifle_page = NULL;
static lv_obj_t * rifle_back = NULL;
static lv_obj_t * rifle_title = NULL;
static lv_obj_t * rifle_list = NULL;
HEAPS_CAPS_ATTR static lv_obj_t * rifle_rows[RIFLE_ROW_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * rifle_captions[RIFLE_ROW_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * rifle_values[RIFLE_ROW_COUNT];
HEAPS_CAPS_ATTR static row_list_t rifle_row_list;

// The choice screen
static lv_obj_t * choice_screen = NULL;
static lv_obj_t * choice_back = NULL;
static lv_obj_t * choice_title = NULL;
HEAPS_CAPS_ATTR static lv_obj_t * choice_buttons[2];
HEAPS_CAPS_ATTR static lv_obj_t * choice_labels[2];
HEAPS_CAPS_ATTR static lv_obj_t * choice_subs[2];
static choice_cb_t choice_cb = NULL;

// The question before Clear the stage or Delete this rifle
static lv_obj_t * confirm_screen = NULL;
static lv_obj_t * confirm_label = NULL;
static lv_obj_t * confirm_clear = NULL;
static lv_obj_t * confirm_clear_label = NULL;
static lv_obj_t * confirm_cancel = NULL;
static confirm_t confirm_action = CONFIRM_CLEAR_STAGE;

static uint32_t shown_rifle_id = UINT32_MAX;
static uint32_t shown_kestrel_sequence = UINT32_MAX;
static uint32_t shown_change_count = UINT32_MAX;
static int32_t shown_age_min = INT32_MIN;
static uint32_t shown_visible = UINT32_MAX;     // which rows of both lists are shown, so they are locked again


/*
----------------------------------------------------
Text
----------------------------------------------------
*/

// A value in tenths, whole when it is: "18 °C", "18.4 °C"
static void format_x10(char * buf, size_t size, int32_t x10, const char * unit) {
    if (x10 % 10 == 0) {
        snprintf(buf, size, "%ld%s", (long) (x10 / 10), unit);
    }
    else {
        snprintf(buf, size, "%s%ld.%ld%s", x10 < 0 ? "-" : "", labs(x10) / 10, labs(x10) % 10, unit);
    }
}


static void format_temperature(char * buf, size_t size, int32_t x10) {
    format_x10(buf, size, x10, " °C");
}


static void format_pressure(char * buf, size_t size, int32_t x10) {
    format_x10(buf, size, x10, " hPa");
}


static void format_altitude(char * buf, size_t size, int32_t m) {
    snprintf(buf, size, "%ld m", (long) m);
}


static void format_humidity(char * buf, size_t size, int32_t pct) {
    snprintf(buf, size, "%ld %%", (long) pct);
}


static void format_latitude(char * buf, size_t size, int32_t x10) {
    const long a = labs((long) x10);
    snprintf(buf, size, "%ld.%ld° %s", a / 10, a % 10, x10 < 0 ? "S" : "N");
}


// How old the Kestrel's values are, to follow "Kestrel": ", 2 min"; nothing when not read since the unit started
// (the unit has no clock, so a read before a restart has no age)
static void format_age(char * buf, size_t size) {
    const int32_t age_s = ballistics_kestrel_weather_age_s();
    if (age_s < 0) {
        buf[0] = '\0';
    }
    else if (age_s < 60) {
        snprintf(buf, size, ", now");
    }
    else if (age_s < 3600) {
        snprintf(buf, size, ", %ld min", (long) (age_s / 60));
    }
    else {
        snprintf(buf, size, ", %ld h", (long) (age_s / 3600));
    }
}


/*
----------------------------------------------------
Rows locked to the grid
----------------------------------------------------
*/

static void realign_async(void * p) {
    row_list_t * l = p;
    lv_obj_update_layout(l->list);
    lv_obj_update_snap(l->list, LV_ANIM_OFF);   // back onto a row edge
}


// One height for every shown row, as many as fit, stretched to fill (embedded-ui-design rule 12). The height comes
// from the screen, so the rows are sized before LVGL lays them out
static void lock_rows(row_list_t * l, int32_t height) {
    const int32_t min_row = portrait ? SETUP_ROW_PORTRAIT_PX : SETUP_ROW_LANDSCAPE_PX;
    const int32_t row_height = display_locked_row_height(height, min_row, SETUP_GAP_PX);
    for (int i = 0; i < l->count; i++) {
        lv_obj_set_height(l->rows[i], row_height);
    }
    display_locked_list_snap(l->list, (height + SETUP_GAP_PX) / (row_height + SETUP_GAP_PX));
    lv_async_call(realign_async, l);
}


static int32_t screen_height(void) {
    const int32_t hor = lv_display_get_horizontal_resolution(NULL);
    const int32_t ver = lv_display_get_vertical_resolution(NULL);
    return portrait ? LV_MAX(hor, ver) : LV_MIN(hor, ver);
}


static void lock_all_rows(void) {
    const int32_t page_height = screen_height() - 2 * DISPLAY_MARGIN_PX -
                                (portrait ? SETUP_HEADER_PORTRAIT_PX + SETUP_GAP_PX : 0);
    lock_rows(&setup_list, screen_height() - 2 * DISPLAY_MARGIN_PX);
    lock_rows(&weather_row_list, page_height);
    lock_rows(&rifle_row_list, page_height);
}


/*
----------------------------------------------------
What the rows show
----------------------------------------------------
*/

static void show_setup(void) {
    const ballistics_status_t s = ballistics_get_status();
    shown_rifle_id = s.rifle_id;
    if (!s.have_rifle) {
        bool any_kept = false;
        char name[RESOLVER_NAME_SIZE];
        for (int i = 0; i < BALLISTICS_RIFLE_MAX; i++) {
            any_kept |= ballistics_rifle_name(i, name, sizeof(name));
        }
        lv_label_set_text(values[ROW_RIFLE], any_kept ? "None in use: pick one" : "No rifle yet");
    }
    else {
        lv_label_set_text(values[ROW_RIFLE], s.rifle.name);
        // Its numbers as received, so a wrong one is seen
        if (s.rifle.bc > 0.0f) {
            lv_label_set_text_fmt(values[ROW_THIS_RIFLE], "%.0f m/s • %s %.3f • zero %.0f m",
                                  (double) s.rifle.muzzle_velocity_ms, s.rifle.drag_model, (double) s.rifle.bc,
                                  (double) s.rifle.zero_range_m);
        }
        else {
            lv_label_set_text_fmt(values[ROW_THIS_RIFLE], "%.0f m/s • %s • zero %.0f m",
                                  (double) s.rifle.muzzle_velocity_ms, s.rifle.drag_model,
                                  (double) s.rifle.zero_range_m);
        }
    }

    const kestrel_status_t k = kestrel_get_status();
    shown_kestrel_sequence = k.sequence;
    // Before any read, what the row does; after one, how the last read went
    lv_label_set_text(values[ROW_READ], k.sequence == 0 ? "The gun selected on the Kestrel" : k.message);

    const ballistics_weather_t w = ballistics_get_weather();
    char age[16];
    format_age(age, sizeof(age));
    const long pressure = lroundf(ballistics_station_pressure_hpa(&w));
    if (w.source == BALLISTICS_WEATHER_KESTREL) {
        lv_label_set_text_fmt(values[ROW_WEATHER], "%ld °C • %ld hPa • Kestrel%s", lroundf(w.temperature_x10 / 10.0f),
                              pressure, age);
    }
    else {
        lv_label_set_text_fmt(values[ROW_WEATHER], "%ld °C • %ld hPa • Hand", lroundf(w.temperature_x10 / 10.0f),
                              pressure);
    }
}


// A row of the Weather page as the source allows: a value to change (white), or the Kestrel's, greyed with its age
static void show_weather_value(weather_row_t row, const char * text, bool from_kestrel, const char * age) {
    if (from_kestrel) {
        lv_label_set_text_fmt(weather_values[row], "%s • Kestrel%s", text, age);
    }
    else {
        lv_label_set_text(weather_values[row], text);
    }
    const lv_color_t dim = lv_palette_darken(LV_PALETTE_GREY, 1);
    lv_obj_set_style_text_color(weather_values[row], from_kestrel ? dim : lv_palette_main(LV_PALETTE_ORANGE),
                                LV_PART_MAIN);
    lv_obj_set_style_text_color(weather_captions[row], from_kestrel ? dim : lv_color_white(), LV_PART_MAIN);
}


static void show_weather(void) {
    const ballistics_weather_t w = ballistics_get_weather();
    const bool kestrel = w.source == BALLISTICS_WEATHER_KESTREL;
    const bool altitude = !kestrel && w.pressure_given == BALLISTICS_PRESSURE_ALTITUDE;
    char text[48];
    char age[16];
    format_age(age, sizeof(age));

    lv_label_set_text(weather_values[W_UPDATE], kestrel ? "Kestrel" : "Hand");

    const kestrel_status_t k = kestrel_get_status();
    if (k.state == KESTREL_PULL_RUNNING || k.state == KESTREL_PULL_FAILED) {
        lv_label_set_text(weather_values[W_READ_NOW], k.message);
    }
    else if (ballistics_kestrel_weather_age_s() < 0) {
        lv_label_set_text(weather_values[W_READ_NOW], "not read since the unit started");
    }
    else {
        lv_label_set_text_fmt(weather_values[W_READ_NOW], "read %s%s", &age[2], strcmp(age, ", now") == 0 ? "" : " ago");
    }

    format_temperature(text, sizeof(text), w.temperature_x10);
    show_weather_value(W_TEMPERATURE, text, kestrel, age);
    lv_label_set_text(weather_values[W_PRESSURE_GIVEN], altitude ? "Altitude, sea level" : "Station pressure");
    format_pressure(text, sizeof(text), w.station_x10);
    show_weather_value(W_STATION, text, kestrel, age);
    format_altitude(text, sizeof(text), w.altitude_m);
    show_weather_value(W_ALTITUDE, text, false, age);
    format_pressure(text, sizeof(text), w.sea_level_x10);
    show_weather_value(W_SEA_LEVEL, text, false, age);
    format_humidity(text, sizeof(text), w.humidity_pct);
    show_weather_value(W_HUMIDITY, text, kestrel, age);
    format_latitude(text, sizeof(text), w.latitude_x10);
    show_weather_value(W_LATITUDE, text, kestrel, age);

    // Information last: the density altitude the holds are worked out with, and the station pressure worked out
    const long da = lroundf(ballistics_density_altitude_m(&w));
    if (altitude) {
        lv_label_set_text_fmt(weather_values[W_DENSITY], "%ld m\nStation pressure %ld hPa, worked out", da,
                              lroundf(ballistics_station_pressure_hpa(&w)));
    }
    else {
        lv_label_set_text_fmt(weather_values[W_DENSITY], "%ld m", da);
    }
}


// The kept rifles, the one in use marked; "No rifles yet" alone when there are none. Returns which rows are shown
static uint32_t show_rifles(void) {
    const int in_use = ballistics_rifle_in_use();
    uint32_t shown = 0;
    for (int i = 0; i < BALLISTICS_RIFLE_MAX; i++) {
        char name[RESOLVER_NAME_SIZE];
        const bool kept = ballistics_rifle_name(i, name, sizeof(name));
        lv_obj_set_hidden(rifle_rows[i], !kept);
        if (kept) {
            lv_label_set_text(rifle_captions[i], name);
            lv_label_set_text(rifle_values[i], i == in_use ? LV_SYMBOL_OK " In use" : "");
            lv_obj_set_style_border_width(rifle_rows[i], i == in_use ? 3 : 0, LV_PART_MAIN);
            shown |= 1U << i;
        }
    }
    lv_obj_set_hidden(rifle_rows[RIFLE_ROW_NONE], shown != 0);
    return shown == 0 ? 1U << RIFLE_ROW_NONE : shown;
}


// Rows shown only while they do something (rule 13); the lists are locked again when that changes
static void show_rows(void) {
    const ballistics_weather_t w = ballistics_get_weather();
    const bool kestrel = w.source == BALLISTICS_WEATHER_KESTREL;
    const bool altitude = !kestrel && w.pressure_given == BALLISTICS_PRESSURE_ALTITUDE;
    ballistics_stage_t stage;
    ballistics_get_stage(&stage);
    bool any_target = false;
    for (int i = 0; i < BALLISTICS_STAGE_MAX; i++) {
        any_target |= stage.target[i].range_m != 0;
    }

    const bool shown[] = {
        [W_READ_NOW] = kestrel,
        [W_PRESSURE_GIVEN] = !kestrel,
        [W_STATION] = !altitude,
        [W_ALTITUDE] = altitude,
        [W_SEA_LEVEL] = altitude,
    };
    uint32_t visible = 0;
    for (int i = 0; i < W_COUNT; i++) {
        const bool row_shown = (i == W_READ_NOW || i == W_PRESSURE_GIVEN || i == W_STATION || i == W_ALTITUDE ||
                                i == W_SEA_LEVEL) ? shown[i] : true;
        lv_obj_set_hidden(weather_rows[i], !row_shown);
        visible |= (uint32_t) row_shown << i;
    }
    const bool this_rifle = ballistics_get_status().have_rifle;
    lv_obj_set_hidden(rows[ROW_THIS_RIFLE], !this_rifle);
    lv_obj_set_hidden(rows[ROW_DELETE], ballistics_rifle_in_use() < 0);
    lv_obj_set_hidden(rows[ROW_CLEAR], !any_target);
    visible |= (uint32_t) this_rifle << 16 | (uint32_t) any_target << 17 | (uint32_t) (ballistics_rifle_in_use() >= 0)
               << 18 | show_rifles() << 20;
    if (visible != shown_visible) {
        shown_visible = visible;
        lock_all_rows();
    }
}


static void refresh(void) {
    shown_change_count = ballistics_change_count();
    const int32_t age_s = ballistics_kestrel_weather_age_s();
    shown_age_min = age_s < 0 ? -1 : age_s / 60;
    show_rows();
    show_setup();
    show_weather();
}


static void refresh_timer_cb(lv_timer_t * timer) {
    const int32_t age_s = ballistics_kestrel_weather_age_s();
    if (ballistics_get_status().rifle_id != shown_rifle_id || kestrel_get_status().sequence != shown_kestrel_sequence ||
        ballistics_change_count() != shown_change_count || (age_s < 0 ? -1 : age_s / 60) != shown_age_min) {
        refresh();
    }
}


/*
----------------------------------------------------
Editing the weather
----------------------------------------------------
*/

static void format_step(char * buf, size_t size, int direction, int32_t step, const char * unit) {
    snprintf(buf, size, "%c%ld%s", direction < 0 ? '-' : '+', (long) step, unit);
}


static void format_temperature_step(char * buf, size_t size, int direction, int32_t step) {
    format_step(buf, size, direction, step / 10, " °C");
}


static void format_pressure_step(char * buf, size_t size, int direction, int32_t step) {
    format_step(buf, size, direction, step / 10, " hPa");
}


static void format_altitude_step(char * buf, size_t size, int direction, int32_t step) {
    format_step(buf, size, direction, step, " m");
}


static void format_humidity_step(char * buf, size_t size, int direction, int32_t step) {
    format_step(buf, size, direction, step, " %");
}


static void format_latitude_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c0.%ld°", direction < 0 ? '-' : '+', (long) step);
}


// Done: used and stored at once (only when it changed)
static void weather_editor_closed(int32_t value, void * ctx) {
    ballistics_weather_t w = ballistics_get_weather();
    switch ((weather_row_t) (intptr_t) ctx) {
        case W_TEMPERATURE: w.temperature_x10 = (int16_t) value; break;
        case W_STATION: w.station_x10 = (int16_t) value; break;
        case W_ALTITUDE: w.altitude_m = (int16_t) value; break;
        case W_SEA_LEVEL: w.sea_level_x10 = (int16_t) value; break;
        case W_HUMIDITY: w.humidity_pct = (int16_t) value; break;
        case W_LATITUDE: w.latitude_x10 = (int16_t) value; break;
        default: return;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_weather(&w));
    refresh();
}


static void open_weather_editor(weather_row_t row) {
    const ballistics_weather_t w = ballistics_get_weather();
    value_editor_params_t params;
    switch (row) {
        case W_TEMPERATURE:
            params = (value_editor_params_t) {.title = "Temperature", .value = w.temperature_x10, .min = -400,
                                              .max = 600, .step = 10, .fast_steps = 5,
                                              .format_value = format_temperature,
                                              .format_step = format_temperature_step};
            break;
        case W_STATION:
            // The air where you stand: a Kestrel or a phone's barometer gives it
            params = (value_editor_params_t) {.title = "Station pressure", .value = w.station_x10, .min = 5000,
                                              .max = 11000, .step = 10, .fast_steps = 10,
                                              .format_value = format_pressure, .format_step = format_pressure_step};
            break;
        case W_ALTITUDE:
            params = (value_editor_params_t) {.title = "Altitude", .value = w.altitude_m, .min = -400, .max = 5000,
                                              .step = 10, .fast_steps = 10, .format_value = format_altitude,
                                              .format_step = format_altitude_step};
            break;
        case W_SEA_LEVEL:
            params = (value_editor_params_t) {.title = "Sea-level pressure", .value = w.sea_level_x10, .min = 9000,
                                              .max = 11000, .step = 10, .fast_steps = 10,
                                              .format_value = format_pressure, .format_step = format_pressure_step};
            break;
        case W_HUMIDITY:
            // 50 % when it is not known: it matters little
            params = (value_editor_params_t) {.title = "Humidity", .value = w.humidity_pct, .min = 0, .max = 100,
                                              .step = 5, .fast_steps = 2, .format_value = format_humidity,
                                              .format_step = format_humidity_step};
            break;
        case W_LATITUDE:
            params = (value_editor_params_t) {.title = "Latitude", .value = w.latitude_x10, .min = -900, .max = 900,
                                              .step = 1, .fast_steps = 10, .format_value = format_latitude,
                                              .format_step = format_latitude_step};
            break;
        default:
            return;
    }
    params.closed = weather_editor_closed;
    params.ctx = (void *) (intptr_t) row;
    value_editor_open(editor, &params);
}


/*
----------------------------------------------------
The choice screen
----------------------------------------------------
*/

static void open_choice(const char * title, const char * const labels[2], const char * const subs[2], int current,
                        choice_cb_t cb) {
    lv_label_set_text(choice_title, title);
    for (int i = 0; i < 2; i++) {
        lv_label_set_text(choice_labels[i], labels[i]);
        lv_label_set_text(choice_subs[i], subs[i]);
        lv_obj_set_style_border_width(choice_buttons[i], i == current ? 3 : 0, LV_PART_MAIN);
    }
    choice_cb = cb;
    lv_obj_set_hidden(choice_screen, false);
}


static void choice_clicked_cb(lv_event_t * e) {
    lv_obj_set_hidden(choice_screen, true);
    if (choice_cb != NULL) {
        choice_cb((int) (intptr_t) lv_event_get_user_data(e));
    }
}


static void choice_back_cb(lv_event_t * e) {
    lv_obj_set_hidden(choice_screen, true);
}


// Switching keeps the values shown: to Hand they become editable, as the Kestrel's Lock; back to Kestrel the old ones
// stay, greyed with their age, until the next read
static void update_chosen(int index) {
    ballistics_weather_t w = ballistics_get_weather();
    w.source = index == 0 ? BALLISTICS_WEATHER_KESTREL : BALLISTICS_WEATHER_HAND;
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_weather(&w));
    refresh();
}


static void pressure_given_chosen(int index) {
    ballistics_weather_t w = ballistics_get_weather();
    w.pressure_given = index == 0 ? BALLISTICS_PRESSURE_STATION : BALLISTICS_PRESSURE_ALTITUDE;
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_weather(&w));
    refresh();
}


/*
----------------------------------------------------
Taps
----------------------------------------------------
*/

static void open_confirm(confirm_t action) {
    confirm_action = action;
    if (action == CONFIRM_DELETE_RIFLE) {
        char name[RESOLVER_NAME_SIZE];
        if (!ballistics_rifle_name(ballistics_rifle_in_use(), name, sizeof(name))) {
            return;
        }
        lv_label_set_text_fmt(confirm_label, "Delete %s?\nThe stage keeps its targets; their holds need a rifle", name);
        lv_label_set_text(confirm_clear_label, "Delete");
    }
    else {
        ballistics_stage_t stage;
        ballistics_get_stage(&stage);
        int count = 0;
        for (int i = 0; i < BALLISTICS_STAGE_MAX; i++) {
            count += stage.target[i].range_m != 0;
        }
        lv_label_set_text_fmt(confirm_label, "Clear the stage?\n%d target%s, their aims and the stage wind", count,
                              count == 1 ? "" : "s");
        lv_label_set_text(confirm_clear_label, "Clear");
    }
    lv_obj_set_hidden(confirm_screen, false);
}


static void confirm_clicked_cb(lv_event_t * e) {
    lv_obj_set_hidden(confirm_screen, true);
    if (lv_event_get_target(e) != confirm_clear) {
        return;
    }
    if (confirm_action == CONFIRM_DELETE_RIFLE) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_delete_rifle(ballistics_rifle_in_use()));
    }
    else {
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_clear_stage());    // the dope card keeps what was sent
    }
    refresh();
}


static void rifle_row_clicked_cb(lv_event_t * e) {
    const int index = (int) (intptr_t) lv_event_get_user_data(e);
    if (index < BALLISTICS_RIFLE_MAX) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_use_rifle(index));
        lv_obj_set_hidden(rifle_page, true);
        refresh();
    }
}


static void rifle_back_cb(lv_event_t * e) {
    lv_obj_set_hidden(rifle_page, true);
}


static void row_clicked_cb(lv_event_t * e) {
    switch ((setup_row_t) (intptr_t) lv_event_get_user_data(e)) {
        case ROW_RIFLE:
            lv_obj_set_hidden(rifle_page, false);
            lv_obj_scroll_to_y(rifle_list, 0, LV_ANIM_OFF);
            refresh();
            break;
        case ROW_DELETE:
            open_confirm(CONFIRM_DELETE_RIFLE);
            break;
        case ROW_READ:
            kestrel_request_rifle();    // the row shows how it goes; a refusal says why
            show_setup();
            break;
        case ROW_WEATHER:
            lv_obj_set_hidden(weather_page, false);
            lv_obj_scroll_to_y(weather_list, 0, LV_ANIM_OFF);
            refresh();
            break;
        case ROW_CLEAR:
            open_confirm(CONFIRM_CLEAR_STAGE);
            break;
        default:
            break;
    }
}


static void weather_row_clicked_cb(lv_event_t * e) {
    static const char * const update_labels[] = {"Kestrel", "Hand"};
    static const char * const update_subs[] = {"Its values, whenever the unit reads it", "Typed here; a read of the "
                                               "Kestrel changes nothing"};
    static const char * const pressure_labels[] = {"Station pressure", "Altitude, sea level"};
    static const char * const pressure_subs[] = {"a Kestrel, a phone's barometer", "a weather report"};

    const ballistics_weather_t w = ballistics_get_weather();
    const bool kestrel = w.source == BALLISTICS_WEATHER_KESTREL;
    const weather_row_t row = (weather_row_t) (intptr_t) lv_event_get_user_data(e);
    switch (row) {
        case W_UPDATE:
            open_choice("Update", update_labels, update_subs, kestrel ? 0 : 1, update_chosen);
            break;
        case W_READ_NOW:
            if (ballistics_read_kestrel(false) != ESP_OK) {
                lv_label_set_text(weather_values[W_READ_NOW], "Kestrel is off or busy");
            }
            break;
        case W_PRESSURE_GIVEN:
            open_choice("Pressure given as", pressure_labels, pressure_subs,
                        w.pressure_given == BALLISTICS_PRESSURE_ALTITUDE ? 1 : 0, pressure_given_chosen);
            break;
        case W_DENSITY:
            break;
        default:
            // The Kestrel's values are read, not set: a tap does nothing, as the Kestrel refuses edits in Live
            if (!kestrel || row == W_ALTITUDE || row == W_SEA_LEVEL) {
                open_weather_editor(row);
            }
            break;
    }
}


static void weather_back_cb(lv_event_t * e) {
    value_editor_close(editor);
    lv_obj_set_hidden(weather_page, true);
    refresh();
}


/*
----------------------------------------------------
Building
----------------------------------------------------
*/

static lv_obj_t * create_list(lv_obj_t * parent) {
    lv_obj_t * l = lv_obj_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_style_pad_row(l, SETUP_GAP_PX, LV_PART_MAIN);
    lv_obj_set_flex_flow(l, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(l, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(l, LV_SCROLL_SNAP_START);
    return l;
}


// A row: its caption over its value, left aligned. A row that does something is a grey button; one to read is text,
// on black
static lv_obj_t * create_row(lv_obj_t * parent, const char * caption, bool tappable, lv_event_cb_t cb, int id,
                             lv_obj_t ** caption_out, lv_obj_t ** value_out, const lv_font_t * value_font) {
    lv_obj_t * r;
    if (tappable) {
        r = value_editor_create_button(parent, LV_PALETTE_ORANGE);
        lv_obj_add_event_cb(r, cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) id);
    }
    else {
        r = lv_obj_create(parent);
        lv_obj_remove_style_all(r);
        lv_obj_set_scrollable(r, false);
    }
    lv_obj_set_size(r, lv_pct(100), SETUP_ROW_PORTRAIT_PX);     // the lock sets the height
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_hor(r, SETUP_ROW_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(r, 2, LV_PART_MAIN);

    lv_obj_t * c = lv_label_create(r);
    lv_obj_set_width(c, lv_pct(100));
    lv_label_set_long_mode(c, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_font(c, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_color(c, lv_color_white(), LV_PART_MAIN);
    lv_label_set_text(c, caption);

    lv_obj_t * v = lv_label_create(r);
    lv_obj_set_width(v, lv_pct(100));
    lv_label_set_long_mode(v, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_font(v, value_font, LV_PART_MAIN);
    lv_obj_set_style_text_color(v, tappable ? lv_palette_main(LV_PALETTE_ORANGE) : lv_palette_lighten(LV_PALETTE_GREY, 1),
                                LV_PART_MAIN);
    lv_label_set_text(v, "");
    *caption_out = c;
    *value_out = v;
    return r;
}


static lv_obj_t * create_overlay(void) {
    lv_obj_t * o = lv_obj_create(tile);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(o, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(o, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(o, SETUP_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(o, SETUP_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_scroll_chain_hor(o, false);
    lv_obj_set_scroll_chain_ver(o, false);
    lv_obj_set_clickable(o, true);      // a tap between its buttons stays on it
    lv_obj_set_hidden(o, true);
    return o;
}


static void create_setup_list(void) {
    list = create_list(tile);
    lv_obj_set_size(list, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(list, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, DISPLAY_MARGIN_PX, LV_PART_MAIN);

    // What you tap, what you read, what you cannot undo (rule 14)
    static const struct {
        const char * caption;
        bool tappable;
        const lv_font_t * font;
    } spec[ROW_COUNT] = {
        [ROW_RIFLE] = {"Rifle", true, &lv_font_montserrat_32},
        [ROW_READ] = {"Read the Kestrel's rifle", true, &lv_font_montserrat_20},
        [ROW_WEATHER] = {"Weather", true, &lv_font_montserrat_20},
        [ROW_THIS_RIFLE] = {"This rifle", false, &lv_font_montserrat_20},
        [ROW_DELETE] = {"Delete this rifle", true, &lv_font_montserrat_20},
        [ROW_CLEAR] = {"Clear the stage", true, &lv_font_montserrat_20},
    };
    for (int i = 0; i < ROW_COUNT; i++) {
        rows[i] = create_row(list, spec[i].caption, spec[i].tappable, row_clicked_cb, i, &captions[i], &values[i],
                             spec[i].font);
    }
    for (int i = ROW_DELETE; i <= ROW_CLEAR; i++) {
        lv_obj_set_style_bg_color(rows[i], lv_palette_darken(LV_PALETTE_RED, 2), LV_PART_MAIN);
        lv_obj_set_hidden(values[i], true);
    }
    setup_list = (row_list_t) {.list = list, .rows = rows, .count = ROW_COUNT};
}


static void create_weather_page(void) {
    weather_page = create_overlay();

    weather_back = value_editor_create_button(weather_page, LV_PALETTE_ORANGE);
    lv_obj_t * back_label = value_editor_create_label(weather_back, &lv_font_montserrat_48);
    lv_obj_set_style_text_color(back_label, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    lv_label_set_text(back_label, LV_SYMBOL_LEFT);
    lv_obj_add_event_cb(weather_back, weather_back_cb, LV_EVENT_SHORT_CLICKED, NULL);
    weather_title = value_editor_create_label(weather_page, &lv_font_montserrat_32);
    lv_obj_set_style_text_color(weather_title, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    lv_label_set_text(weather_title, "Weather");

    weather_list = create_list(weather_page);
    static const struct {
        const char * caption;
        bool tappable;
    } spec[W_COUNT] = {
        [W_UPDATE] = {"Update", true},
        [W_READ_NOW] = {LV_SYMBOL_REFRESH " Read now", true},
        [W_TEMPERATURE] = {"Temperature", true},
        [W_PRESSURE_GIVEN] = {"Pressure given as", true},
        [W_STATION] = {"Station pressure", true},
        [W_ALTITUDE] = {"Altitude", true},
        [W_SEA_LEVEL] = {"Sea-level pressure", true},
        [W_HUMIDITY] = {"Humidity", true},
        [W_LATITUDE] = {"Latitude", true},
        [W_DENSITY] = {"Density altitude", false},
    };
    for (int i = 0; i < W_COUNT; i++) {
        weather_rows[i] = create_row(weather_list, spec[i].caption, spec[i].tappable, weather_row_clicked_cb, i,
                                     &weather_captions[i], &weather_values[i], &lv_font_montserrat_24);
    }
    lv_obj_set_style_text_color(weather_values[W_DENSITY], lv_color_white(), LV_PART_MAIN);
    weather_row_list = (row_list_t) {.list = weather_list, .rows = weather_rows, .count = W_COUNT};
}


static void create_rifle_page(void) {
    rifle_page = create_overlay();

    rifle_back = value_editor_create_button(rifle_page, LV_PALETTE_ORANGE);
    lv_obj_t * back_label = value_editor_create_label(rifle_back, &lv_font_montserrat_48);
    lv_obj_set_style_text_color(back_label, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    lv_label_set_text(back_label, LV_SYMBOL_LEFT);
    lv_obj_add_event_cb(rifle_back, rifle_back_cb, LV_EVENT_SHORT_CLICKED, NULL);
    rifle_title = value_editor_create_label(rifle_page, &lv_font_montserrat_32);
    lv_obj_set_style_text_color(rifle_title, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    lv_label_set_text(rifle_title, "Rifles");

    rifle_list = create_list(rifle_page);
    for (int i = 0; i < BALLISTICS_RIFLE_MAX; i++) {
        rifle_rows[i] = create_row(rifle_list, "", true, rifle_row_clicked_cb, i, &rifle_captions[i],
                                   &rifle_values[i], &lv_font_montserrat_20);
        lv_obj_set_style_border_color(rifle_rows[i], lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    }
    rifle_rows[RIFLE_ROW_NONE] = create_row(rifle_list, "No rifles yet", false, NULL, RIFLE_ROW_NONE,
                                            &rifle_captions[RIFLE_ROW_NONE], &rifle_values[RIFLE_ROW_NONE],
                                            &lv_font_montserrat_20);
    lv_label_set_text(rifle_values[RIFLE_ROW_NONE], "Read one from the Kestrel");
    rifle_row_list = (row_list_t) {.list = rifle_list, .rows = rifle_rows, .count = RIFLE_ROW_COUNT};
}


static void create_choice_screen(void) {
    choice_screen = create_overlay();
    choice_back = value_editor_create_button(choice_screen, LV_PALETTE_ORANGE);
    lv_obj_t * back_label = value_editor_create_label(choice_back, &lv_font_montserrat_48);
    lv_obj_set_style_text_color(back_label, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    lv_label_set_text(back_label, LV_SYMBOL_LEFT);
    lv_obj_add_event_cb(choice_back, choice_back_cb, LV_EVENT_SHORT_CLICKED, NULL);
    choice_title = value_editor_create_label(choice_screen, &lv_font_montserrat_28);
    lv_obj_set_style_text_color(choice_title, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    lv_label_set_long_mode(choice_title, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(choice_title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    for (int i = 0; i < 2; i++) {
        lv_obj_t * b = value_editor_create_button(choice_screen, LV_PALETTE_ORANGE);
        lv_obj_set_style_border_color(b, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_hor(b, SETUP_ROW_INSET_PX, LV_PART_MAIN);
        lv_obj_add_event_cb(b, choice_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) i);
        choice_labels[i] = lv_label_create(b);
        lv_obj_set_style_text_font(choice_labels[i], &lv_font_montserrat_28, LV_PART_MAIN);
        lv_obj_set_style_text_color(choice_labels[i], lv_color_white(), LV_PART_MAIN);
        choice_subs[i] = lv_label_create(b);
        lv_obj_set_width(choice_subs[i], lv_pct(100));
        lv_label_set_long_mode(choice_subs[i], LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_font(choice_subs[i], &lv_font_montserrat_20, LV_PART_MAIN);
        lv_obj_set_style_text_color(choice_subs[i], lv_palette_lighten(LV_PALETTE_GREY, 1), LV_PART_MAIN);
        choice_buttons[i] = b;
    }
}


static void create_confirm_screen(void) {
    confirm_screen = create_overlay();
    confirm_label = value_editor_create_label(confirm_screen, &lv_font_montserrat_28);
    lv_label_set_long_mode(confirm_label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(confirm_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    confirm_cancel = value_editor_create_button(confirm_screen, LV_PALETTE_GREY);
    lv_label_set_text(value_editor_create_label(confirm_cancel, &lv_font_montserrat_32), "Cancel");
    lv_obj_add_event_cb(confirm_cancel, confirm_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);
    confirm_clear = value_editor_create_button(confirm_screen, LV_PALETTE_RED);
    lv_obj_set_style_bg_color(confirm_clear, lv_palette_darken(LV_PALETTE_RED, 2), LV_PART_MAIN);
    lv_obj_set_press_lock(confirm_clear, false);  // a finger slid off Clear or Delete does nothing
    confirm_clear_label = value_editor_create_label(confirm_clear, &lv_font_montserrat_32);
    lv_label_set_text(confirm_clear_label, "Clear");
    lv_obj_add_event_cb(confirm_clear, confirm_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);
}


/*
----------------------------------------------------
Rotation
----------------------------------------------------
*/

static void set_rotation_setup(lv_display_rotation_t rotation) {
    portrait = rotation == LV_DISPLAY_ROTATION_0 || rotation == LV_DISPLAY_ROTATION_180;

    // The Weather page: landscape, Back and the title in a column left of the list; portrait, a square Back and the
    // title right of it across the top, as the settings pages
    static const int32_t landscape_cols[] = {SETUP_SIDE_LANDSCAPE_PX, LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {96, LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_cols[] = {SETUP_HEADER_PORTRAIT_PX, LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {SETUP_HEADER_PORTRAIT_PX, LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    // The rifle list is laid out the same
    lv_obj_t * const pages[][4] = {
        {weather_page, weather_back, weather_title, weather_list},
        {rifle_page, rifle_back, rifle_title, rifle_list},
    };
    for (size_t i = 0; i < sizeof(pages) / sizeof(pages[0]); i++) {
        if (portrait) {
            lv_obj_set_grid_dsc_array(pages[i][0], portrait_cols, portrait_rows);
            lv_obj_set_grid_cell(pages[i][1], LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
            lv_obj_set_grid_cell(pages[i][2], LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_CENTER, 0, 1);
            lv_obj_set_style_text_align(pages[i][2], LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
            lv_obj_set_grid_cell(pages[i][3], LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 1, 1);
        }
        else {
            lv_obj_set_grid_dsc_array(pages[i][0], landscape_cols, landscape_rows);
            lv_obj_set_grid_cell(pages[i][1], LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
            lv_obj_set_grid_cell(pages[i][2], LV_GRID_ALIGN_CENTER, 0, 1, LV_GRID_ALIGN_START, 1, 1);
            lv_obj_set_style_text_align(pages[i][2], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
            lv_obj_set_grid_cell(pages[i][3], LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 2);
        }
    }

    // The choice: Back and its title, then the two options; landscape, Back and the title left of them
    static const int32_t choice_landscape_cols[] = {SETUP_SIDE_LANDSCAPE_PX, LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t choice_landscape_rows[] = {96, LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t choice_portrait_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t choice_portrait_rows[] = {SETUP_HEADER_PORTRAIT_PX, LV_GRID_FR(1), LV_GRID_FR(1),
                                                   LV_GRID_TEMPLATE_LAST};
    if (portrait) {
        lv_obj_set_grid_dsc_array(choice_screen, choice_portrait_cols, choice_portrait_rows);
        lv_obj_set_grid_cell(choice_back, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(choice_title, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(choice_buttons[0], LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(choice_buttons[1], LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 2, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(choice_screen, choice_landscape_cols, choice_landscape_rows);
        lv_obj_set_grid_cell(choice_back, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(choice_title, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_START, 1, 2);
        lv_obj_set_grid_cell(choice_buttons[0], LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 2);
        lv_obj_set_grid_cell(choice_buttons[1], LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
    }

    // The question: its text over Cancel and Clear; portrait, Clear then Cancel stacked, as the dope card's
    static const int32_t confirm_landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t confirm_landscape_rows[] = {LV_GRID_FR(1), 122, LV_GRID_TEMPLATE_LAST};
    static const int32_t confirm_portrait_cols[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t confirm_portrait_rows[] = {LV_GRID_FR(1), 122, 122, LV_GRID_TEMPLATE_LAST};
    if (portrait) {
        lv_obj_set_grid_dsc_array(confirm_screen, confirm_portrait_cols, confirm_portrait_rows);
        lv_obj_set_grid_cell(confirm_label, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(confirm_clear, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(confirm_cancel, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(confirm_screen, confirm_landscape_cols, confirm_landscape_rows);
        lv_obj_set_grid_cell(confirm_label, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(confirm_cancel, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(confirm_clear, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }

    value_editor_set_rotation(editor, rotation);
    lock_all_rows();
}


void create_resolver_setup_view(lv_obj_t * parent) {
    tile = parent;
    create_setup_list();
    create_weather_page();
    create_rifle_page();
    create_choice_screen();
    create_confirm_screen();
    editor = value_editor_create(parent);     // last: over the pages
    ESP_ERROR_CHECK(editor == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    set_rotation_setup(system_config.rotation);
    refresh();
}


void resolver_setup_view_rotation_event_callback(lv_event_t * e) {
    set_rotation_setup(system_config.rotation);
}


void enable_resolver_setup_view(bool enable) {
    if (enable) {
        refresh();
        if (refresh_timer == NULL) {
            refresh_timer = lv_timer_create(refresh_timer_cb, SETUP_REFRESH_MS, NULL);
        }
    }
    else {
        // Leaving keeps an edit in progress, as Done does, and comes back to the list
        value_editor_close(editor);
        lv_obj_set_hidden(weather_page, true);
        lv_obj_set_hidden(rifle_page, true);
        lv_obj_set_hidden(choice_screen, true);
        lv_obj_set_hidden(confirm_screen, true);
        if (refresh_timer != NULL) {
            lv_timer_delete(refresh_timer);
            refresh_timer = NULL;
        }
    }
}
