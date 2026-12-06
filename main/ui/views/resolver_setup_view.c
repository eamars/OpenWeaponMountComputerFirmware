#include "resolver_view.h"

#include <stdio.h>
#include <stdlib.h>

#include "esp_err.h"

#include "ballistics.h"
#include "display_shape.h"
#include "kestrel_service.h"
#include "system_config.h"
#include "value_editor.h"

// The resolver's set-up tile, below the resolver tile (ADR-023, step 1c of board 6): the rifle in use and how to get
// one, then the weather by hand. Full-width rows, a whole number of them a screen (96 px or more in portrait, 122 px
// in landscape), snapping to row edges. The weather's own page, with the Kestrel as its source, is step 3

#define SETUP_GAP_PX 20
#define SETUP_ROW_PORTRAIT_PX 96
#define SETUP_ROW_LANDSCAPE_PX 122
#define SETUP_ROW_INSET_PX 16
#define SETUP_REFRESH_MS 300

typedef enum {
    ROW_RIFLE,
    ROW_READ,
    ROW_TEMPERATURE,
    ROW_PRESSURE,
    ROW_HUMIDITY,
    ROW_LATITUDE,
    ROW_COUNT,
} setup_row_t;

static lv_obj_t * list = NULL;
static lv_obj_t * rows[ROW_COUNT];
static lv_obj_t * values[ROW_COUNT];
static value_editor_t * editor = NULL;
static lv_timer_t * refresh_timer = NULL;
static uint32_t shown_rifle_id = UINT32_MAX;
static uint32_t shown_kestrel_sequence = UINT32_MAX;


/*
----------------------------------------------------
What the rows show
----------------------------------------------------
*/

static void format_temperature(char * buf, size_t size, int32_t value) {
    snprintf(buf, size, "%ld °C", (long) value);
}


static void format_pressure(char * buf, size_t size, int32_t value) {
    snprintf(buf, size, "%ld hPa", (long) value);
}


static void format_humidity(char * buf, size_t size, int32_t value) {
    snprintf(buf, size, "%ld %%", (long) value);
}


static void format_latitude(char * buf, size_t size, int32_t value_x10) {
    const long a = labs((long) value_x10);
    snprintf(buf, size, "%ld.%ld° %s", a / 10, a % 10, value_x10 < 0 ? "S" : "N");
}


static void show_rifle(void) {
    ballistics_status_t s = ballistics_get_status();
    shown_rifle_id = s.rifle_id;
    if (!s.have_rifle) {
        lv_label_set_text(values[ROW_RIFLE], "No rifle yet");
        return;
    }
    // Its numbers as received, so a wrong one is seen
    lv_label_set_text_fmt(values[ROW_RIFLE], "%s\n%.0f m/s • %s • zero %.0f m", s.rifle.name,
                          (double) s.rifle.muzzle_velocity_ms, s.rifle.drag_model, (double) s.rifle.zero_range_m);
}


static void show_kestrel(void) {
    kestrel_status_t s = kestrel_get_status();
    shown_kestrel_sequence = s.sequence;
    // Before any read, what the row does; after one, how the last read or pull went
    lv_label_set_text(values[ROW_READ], s.sequence == 0 ? "The gun selected on the Kestrel" : s.message);
}


static void show_weather(void) {
    const ballistics_weather_t w = ballistics_get_weather();
    char text[24];
    format_temperature(text, sizeof(text), w.temperature_c);
    lv_label_set_text(values[ROW_TEMPERATURE], text);
    format_pressure(text, sizeof(text), w.pressure_hpa);
    lv_label_set_text(values[ROW_PRESSURE], text);
    format_humidity(text, sizeof(text), w.humidity_pct);
    lv_label_set_text(values[ROW_HUMIDITY], text);
    format_latitude(text, sizeof(text), w.latitude_x10);
    lv_label_set_text(values[ROW_LATITUDE], text);
}


static void refresh_timer_cb(lv_timer_t * timer) {
    if (ballistics_get_status().rifle_id != shown_rifle_id) {
        show_rifle();
    }
    if (kestrel_get_status().sequence != shown_kestrel_sequence) {
        show_kestrel();
    }
}


/*
----------------------------------------------------
Taps
----------------------------------------------------
*/

static void format_signed_step(char * buf, size_t size, int direction, int32_t step, const char * unit) {
    snprintf(buf, size, "%c%ld%s", direction < 0 ? '-' : '+', (long) step, unit);
}


static void format_temperature_step(char * buf, size_t size, int direction, int32_t step) {
    format_signed_step(buf, size, direction, step, " °C");
}


static void format_pressure_step(char * buf, size_t size, int direction, int32_t step) {
    format_signed_step(buf, size, direction, step, " hPa");
}


static void format_humidity_step(char * buf, size_t size, int direction, int32_t step) {
    format_signed_step(buf, size, direction, step, " %");
}


static void format_latitude_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c0.%ld°", direction < 0 ? '-' : '+', (long) step);
}


// Done: used and stored at once (only when it changed)
static void weather_editor_closed(int32_t value, void * ctx) {
    ballistics_weather_t w = ballistics_get_weather();
    switch ((setup_row_t) (intptr_t) ctx) {
        case ROW_TEMPERATURE: w.temperature_c = (int16_t) value; break;
        case ROW_PRESSURE: w.pressure_hpa = (int16_t) value; break;
        case ROW_HUMIDITY: w.humidity_pct = (int16_t) value; break;
        case ROW_LATITUDE: w.latitude_x10 = (int16_t) value; break;
        default: return;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_weather(&w));
    show_weather();
}


static void row_clicked_cb(lv_event_t * e) {
    const setup_row_t row = (setup_row_t) (intptr_t) lv_event_get_user_data(e);
    if (row == ROW_READ) {
        kestrel_request_rifle();    // the row shows how it goes; a refusal says why
        show_kestrel();
        return;
    }

    const ballistics_weather_t w = ballistics_get_weather();
    value_editor_params_t params = {
        .closed = weather_editor_closed,
        .ctx = (void *) (intptr_t) row,
    };
    switch (row) {
        case ROW_TEMPERATURE:
            params = (value_editor_params_t) {.title = "Temperature", .value = w.temperature_c, .min = -40, .max = 60,
                                              .step = 1, .fast_steps = 5, .format_value = format_temperature,
                                              .format_step = format_temperature_step};
            break;
        case ROW_PRESSURE:
            // Station pressure, the air where you stand: a Kestrel or a phone's barometer gives it
            params = (value_editor_params_t) {.title = "Station pressure", .value = w.pressure_hpa, .min = 500,
                                              .max = 1100, .step = 1, .fast_steps = 10,
                                              .format_value = format_pressure, .format_step = format_pressure_step};
            break;
        case ROW_HUMIDITY:
            // 50 % when it is not known: it matters little
            params = (value_editor_params_t) {.title = "Humidity", .value = w.humidity_pct, .min = 0, .max = 100,
                                              .step = 5, .fast_steps = 2, .format_value = format_humidity,
                                              .format_step = format_humidity_step};
            break;
        case ROW_LATITUDE:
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
The tile
----------------------------------------------------
*/

// A row: its label over its value, left aligned. A row that does something is a grey button; the rifle's is text to
// read, on black
static void create_row(setup_row_t row, const char * label, bool tappable) {
    lv_obj_t * r;
    if (tappable) {
        r = value_editor_create_button(list, LV_PALETTE_ORANGE);
        lv_obj_add_event_cb(r, row_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) row);
    }
    else {
        r = lv_obj_create(list);
        lv_obj_remove_style_all(r);
        lv_obj_set_scrollable(r, false);
    }
    lv_obj_set_size(r, lv_pct(100), SETUP_ROW_PORTRAIT_PX);     // the lock sets the height
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_hor(r, SETUP_ROW_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(r, 2, LV_PART_MAIN);

    lv_obj_t * caption = lv_label_create(r);
    lv_obj_set_style_text_font(caption, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(caption, lv_palette_lighten(LV_PALETTE_GREY, 1), LV_PART_MAIN);
    lv_label_set_text(caption, label);

    values[row] = lv_label_create(r);
    lv_obj_set_width(values[row], lv_pct(100));
    lv_label_set_long_mode(values[row], LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_font(values[row], tappable && row != ROW_READ ? &lv_font_montserrat_32 :
                                            &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(values[row], lv_color_white(), LV_PART_MAIN);
    rows[row] = r;
}


static void realign_list_async(void * p) {
    lv_obj_update_layout(list);
    lv_obj_update_snap(list, LV_ANIM_OFF);  // back onto a row edge
}


// Whole rows only (embedded-ui-design rule 12): one height for every row, as many as fit, stretched to fill
static void lock_rows_to_list(void) {
    const int32_t height = lv_obj_get_content_height(list);
    const bool portrait = height > lv_obj_get_content_width(list);
    const int32_t min_row = portrait ? SETUP_ROW_PORTRAIT_PX : SETUP_ROW_LANDSCAPE_PX;
    const int32_t row_height = display_locked_row_height(height, min_row, SETUP_GAP_PX);
    for (int i = 0; i < ROW_COUNT; i++) {
        lv_obj_set_height(rows[i], row_height);
    }
    display_locked_list_snap(list, (height + SETUP_GAP_PX) / (row_height + SETUP_GAP_PX));
    lv_async_call(realign_list_async, NULL);    // a layout update inside the size-change event is ignored
}


static void list_size_changed_cb(lv_event_t * e) {
    lock_rows_to_list();
}


void create_resolver_setup_view(lv_obj_t * parent) {
    list = lv_obj_create(parent);
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(list, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(list, SETUP_GAP_PX, LV_PART_MAIN);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(list, LV_SCROLL_SNAP_START);
    lv_obj_add_event_cb(list, list_size_changed_cb, LV_EVENT_SIZE_CHANGED, NULL);

    // What you tap and read first, then the weather (rule 14)
    create_row(ROW_RIFLE, "Rifle", false);
    create_row(ROW_READ, "Read the Kestrel's rifle", true);
    create_row(ROW_TEMPERATURE, "Temperature", true);
    create_row(ROW_PRESSURE, "Station pressure", true);
    create_row(ROW_HUMIDITY, "Humidity", true);
    create_row(ROW_LATITUDE, "Latitude", true);

    editor = value_editor_create(parent);
    ESP_ERROR_CHECK(editor == NULL ? ESP_ERR_NO_MEM : ESP_OK);
    value_editor_set_rotation(editor, system_config.rotation);

    lv_obj_update_layout(list);
    lock_rows_to_list();
    show_rifle();
    show_kestrel();
    show_weather();
}


void resolver_setup_view_rotation_event_callback(lv_event_t * e) {
    value_editor_set_rotation(editor, system_config.rotation);
}


void enable_resolver_setup_view(bool enable) {
    if (enable) {
        show_rifle();
        show_kestrel();
        show_weather();
        if (refresh_timer == NULL) {
            refresh_timer = lv_timer_create(refresh_timer_cb, SETUP_REFRESH_MS, NULL);
        }
    }
    else {
        value_editor_close(editor);     // leaving keeps an edit in progress, as Done does
        if (refresh_timer != NULL) {
            lv_timer_delete(refresh_timer);
            refresh_timer = NULL;
        }
    }
}
