#include "resolver_view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "esp_err.h"

#include "app.h"
#include "ballistics.h"
#include "bno085.h"
#include "display_shape.h"
#include "dope_view.h"
#include "font_dope_digits.h"
#include "sensor_frame.h"
#include "system_config.h"
#include "value_editor.h"

// The resolver tile (ADR-023 board 1): one target's holds on top, read only; its range, wind and the wind's clock
// direction below, as cells that open the value editor. Landscape: the two holds side by side over the three cells;
// portrait: the holds as two rows (label left, value right, as the dope card's) over Range and Wind, with From across

#define RESOLVER_GAP_PX 20
#define RESOLVER_CELL_PX 122
#define RESOLVER_REFRESH_MS 250
#define RESOLVER_ANGLE_STEP_DEG 0.5f    // the holds are worked out again when the shot's angle moves this far

typedef struct {
    lv_obj_t * group;
    lv_obj_t * caption;
    lv_obj_t * value;
    lv_obj_t * unit;        // "U" or "D" after the elevation; none for the wind
} hold_widgets_t;

typedef struct {
    lv_obj_t * button;
    lv_obj_t * value;
    lv_obj_t * unit;
} cell_widgets_t;

typedef enum {
    CELL_RANGE,
    CELL_WIND,
    CELL_FROM,
    CELL_COUNT,
} cell_t;

static lv_obj_t * screen = NULL;
static lv_obj_t * answer = NULL;
static lv_obj_t * message = NULL;       // what is missing, in place of the holds
static hold_widgets_t elevation;
static hold_widgets_t wind;
static cell_widgets_t cells[CELL_COUNT];
static value_editor_t * editor = NULL;
static lv_timer_t * refresh_timer = NULL;

static bool portrait = false;           // the layout in use: the angle goes under "Elevation" in portrait
static uint32_t shown_rifle_id = UINT32_MAX;
static float shown_inclination_deg = NAN;


// The shot's angle from the motion sensor: the level's pitch, live on any tile (the fusion runs whenever the unit is
// on, ADR-014). Its sign against the bore is not checked yet, so the tile shows the angle's size only
static bool read_inclination(float * inclination_deg) {
    float quat[4];
    float up[3];
    float cant_rad;
    float pitch_rad;
    if (bno085_get_game_rotation_quaternion(bno085_dev, quat) == 0) {
        return false;
    }
    sensor_frame_up_from_quaternion(quat, up);
    sensor_frame_cant_pitch(up, &cant_rad, &pitch_rad);
    *inclination_deg = pitch_rad * 180.0f / (float) M_PI;
    return true;
}


static void format_clock(char * buf, size_t size, int32_t half_hours) {
    const int32_t hour = half_hours / 2;
    snprintf(buf, size, "%ld:%s", hour == 0 ? 12L : (long) hour, half_hours % 2 ? "30" : "00");
}


// The holds as the dope card writes them (its signs and its 0.1 mil), from the resolver's, signed as the Kestrel's
static void show_holds(float inclination_deg) {
    ballistics_status_t s = ballistics_get_status();
    if (!s.have_rifle) {
        lv_label_set_text(message, "No rifle yet\nRead one from the Kestrel in set-up, below");
        lv_obj_set_hidden(message, false);
        lv_obj_set_hidden(elevation.group, true);
        lv_obj_set_hidden(wind.group, true);
        return;
    }
    lv_obj_set_hidden(message, true);
    lv_obj_set_hidden(elevation.group, false);
    lv_obj_set_hidden(wind.group, false);

    if (isfinite(inclination_deg)) {
        lv_label_set_text_fmt(elevation.caption, portrait ? "Elevation\n%d°" : "Elevation • %d°",
                              (int) lroundf(fabsf(inclination_deg)));
    }
    else {
        lv_label_set_text(elevation.caption, "Elevation");
    }

    resolver_holds_t holds;
    esp_err_t ret = ballistics_solve_target(isfinite(inclination_deg) ? inclination_deg : 0.0f, &holds);
    if (ret != ESP_OK) {
        // No range (Off) or out of reach: nothing to hold
        lv_label_set_text(elevation.value, "-");
        lv_label_set_text(elevation.unit, "");
        lv_label_set_text(wind.value, "-");
        lv_label_set_text(wind.caption, ret == ESP_ERR_INVALID_ARG ? "Out of reach" : "Wind");
        return;
    }
    lv_label_set_text(wind.caption, "Wind");

    dope_target_t target;
    char text[16];
    dope_target_from_kestrel(&target, holds.elevation_mil, holds.wind1_mil, holds.wind1_mil);
    const int32_t x10 = target.elevation_x10;
    dope_format_elevation(text, sizeof(text), x10 < 0 ? -x10 : x10);
    lv_label_set_text(elevation.value, text);
    lv_label_set_text(elevation.unit, x10 > 0 ? "U" : x10 < 0 ? "D" : "");
    dope_format_target_wind(text, sizeof(text), &target);
    lv_label_set_text(wind.value, text);
}


static void show_cells(void) {
    ballistics_target_t t = ballistics_get_target();
    char text[16];

    if (t.range_m < BALLISTICS_RANGE_MIN_M) {
        lv_label_set_text(cells[CELL_RANGE].value, "Off");
        lv_label_set_text(cells[CELL_RANGE].unit, "");
    }
    else {
        lv_label_set_text_fmt(cells[CELL_RANGE].value, "%u", t.range_m);
        lv_label_set_text(cells[CELL_RANGE].unit, "m");
    }
    lv_label_set_text_fmt(cells[CELL_WIND].value, "%u.%u", t.wind_x10 / 10, t.wind_x10 % 10);
    lv_label_set_text(cells[CELL_WIND].unit, "m/s");
    format_clock(text, sizeof(text), t.wind_clock);
    lv_label_set_text(cells[CELL_FROM].value, text);
    lv_label_set_text(cells[CELL_FROM].unit, "");
}


static void refresh(void) {
    float inclination_deg = NAN;
    read_inclination(&inclination_deg);
    shown_inclination_deg = inclination_deg;
    shown_rifle_id = ballistics_get_status().rifle_id;
    show_cells();
    show_holds(inclination_deg);
}


// Work the holds out again when the rifle changes or the shot's angle moves
static void refresh_timer_cb(lv_timer_t * timer) {
    float inclination_deg = NAN;
    const bool have_angle = read_inclination(&inclination_deg);
    const bool angle_moved = have_angle && (!isfinite(shown_inclination_deg) ||
                                            fabsf(inclination_deg - shown_inclination_deg) >= RESOLVER_ANGLE_STEP_DEG);
    if (angle_moved || ballistics_get_status().rifle_id != shown_rifle_id) {
        refresh();
    }
}


/*
----------------------------------------------------
The cells and their editors
----------------------------------------------------
*/

static void format_range(char * buf, size_t size, int32_t value) {
    if (value < BALLISTICS_RANGE_MIN_M) {
        snprintf(buf, size, "Off");
    }
    else {
        snprintf(buf, size, "%ld m", (long) value);
    }
}


static void format_range_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld m", direction < 0 ? '-' : '+', (long) step);
}


static void format_wind(char * buf, size_t size, int32_t value) {
    snprintf(buf, size, "%ld.%ld m/s", (long) (value / 10), (long) (value % 10));
}


static void format_wind_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld.%ld", direction < 0 ? '-' : '+', (long) (step / 10), (long) (step % 10));
}


static void format_clock_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c0:30", direction < 0 ? '-' : '+');
}


// Done: the new value is used and stored (only when it changed), and the holds follow at once
static void editor_closed(int32_t value, void * ctx) {
    ballistics_target_t t = ballistics_get_target();
    switch ((cell_t) (intptr_t) ctx) {
        case CELL_RANGE: t.range_m = (uint16_t) value; break;
        case CELL_WIND: t.wind_x10 = (uint16_t) value; break;
        case CELL_FROM: t.wind_clock = (uint16_t) value; break;
        default: return;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_target(&t));
    refresh();
}


static void cell_clicked_cb(lv_event_t * e) {
    const cell_t cell = (cell_t) (intptr_t) lv_event_get_user_data(e);
    const ballistics_target_t t = ballistics_get_target();
    value_editor_params_t params = {
        .closed = editor_closed,
        .ctx = (void *) (intptr_t) cell,
    };
    switch (cell) {
        case CELL_RANGE:
            // 10 m a press, 50 m a repeat after a second of holding; below 25 m it reads Off (ADR-023)
            params.title = "Range";
            params.value = t.range_m;
            params.min = 0;
            params.max = BALLISTICS_RANGE_MAX_M;
            params.step = 10;
            params.fast_steps = 5;
            params.format_value = format_range;
            params.format_step = format_range_step;
            break;
        case CELL_WIND:
            // 0.5 m/s a press, 0 to 20 m/s
            params.title = "Wind";
            params.value = t.wind_x10;
            params.min = 0;
            params.max = 200;
            params.step = 5;
            params.fast_steps = 2;
            params.format_value = format_wind;
            params.format_step = format_wind_step;
            break;
        case CELL_FROM:
            // Where the wind comes from, as a clock on the bore: 12:00 head, 3:00 right, in steps of 0:30
            params.title = "Wind from";
            params.value = t.wind_clock;
            params.min = 0;
            params.max = 23;
            params.step = 1;
            params.fast_steps = 2;
            params.format_value = format_clock;
            params.format_step = format_clock_step;
            break;
        default:
            return;
    }
    value_editor_open(editor, &params);
}


static void create_cell(cell_t cell, const char * caption) {
    cell_widgets_t * w = &cells[cell];
    w->button = value_editor_create_button(screen, LV_PALETTE_ORANGE);
    lv_obj_set_flex_flow(w->button, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(w->button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(w->button, 2, LV_PART_MAIN);
    lv_obj_add_event_cb(w->button, cell_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) cell);

    lv_obj_t * caption_label = value_editor_create_label(w->button, &lv_font_montserrat_20);
    lv_obj_set_style_text_color(caption_label, lv_palette_lighten(LV_PALETTE_GREY, 1), LV_PART_MAIN);
    lv_label_set_text(caption_label, caption);

    lv_obj_t * row = lv_obj_create(w->button);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(row, 4, LV_PART_MAIN);
    lv_obj_set_clickable(row, false);   // the tap goes to the cell
    w->value = value_editor_create_label(row, &lv_font_montserrat_40);
    w->unit = value_editor_create_label(row, &lv_font_montserrat_20);
    lv_obj_set_style_text_color(w->unit, lv_palette_lighten(LV_PALETTE_GREY, 2), LV_PART_MAIN);
}


static void create_hold(hold_widgets_t * w, const char * caption, bool with_unit) {
    w->group = lv_obj_create(answer);
    lv_obj_remove_style_all(w->group);
    lv_obj_set_scrollable(w->group, false);

    w->caption = value_editor_create_label(w->group, &lv_font_montserrat_24);
    lv_obj_set_style_text_color(w->caption, lv_palette_lighten(LV_PALETTE_GREY, 2), LV_PART_MAIN);
    lv_label_set_text(w->caption, caption);

    lv_obj_t * row = lv_obj_create(w->group);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(row, 6, LV_PART_MAIN);
    w->value = value_editor_create_label(row, &font_dope_digits_84);
    w->unit = with_unit ? value_editor_create_label(row, &lv_font_montserrat_24) : NULL;
    if (w->unit != NULL) {
        lv_obj_set_style_text_color(w->unit, lv_palette_lighten(LV_PALETTE_GREY, 2), LV_PART_MAIN);
    }
}


static void set_rotation_resolver_view(lv_display_rotation_t rotation) {
    portrait = rotation == LV_DISPLAY_ROTATION_0 || rotation == LV_DISPLAY_ROTATION_180;

    // Landscape: the holds over three cells of 133 x 122 px; portrait: the holds over Range and Wind, From across
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), RESOLVER_CELL_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_FR(1), RESOLVER_CELL_PX, RESOLVER_CELL_PX, LV_GRID_TEMPLATE_LAST};

    if (portrait) {
        lv_obj_set_grid_dsc_array(screen, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(answer, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(cells[CELL_RANGE].button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(cells[CELL_WIND].button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(cells[CELL_FROM].button, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 2, 1);

        // Two rows, the label left and the value right, as the dope card's portrait rows
        lv_obj_set_flex_flow(answer, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(answer, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        hold_widgets_t * holds[] = {&elevation, &wind};
        for (int i = 0; i < 2; i++) {
            lv_obj_set_size(holds[i]->group, lv_pct(100), LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(holds[i]->group, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(holds[i]->group, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                                  LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_hor(holds[i]->group, 8, LV_PART_MAIN);
            lv_obj_set_width(holds[i]->caption, LV_SIZE_CONTENT);
            lv_label_set_long_mode(holds[i]->caption, LV_LABEL_LONG_MODE_CLIP);
            lv_obj_set_style_text_align(holds[i]->caption, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
        }
        lv_obj_set_style_text_font(elevation.value, &font_dope_digits_64, LV_PART_MAIN);
        lv_obj_set_style_text_font(wind.value, &lv_font_montserrat_48, LV_PART_MAIN);
    }
    else {
        lv_obj_set_grid_dsc_array(screen, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(answer, LV_GRID_ALIGN_STRETCH, 0, 3, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(cells[CELL_RANGE].button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(cells[CELL_WIND].button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(cells[CELL_FROM].button, LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 1, 1);

        // Side by side, each its caption over its value
        lv_obj_set_flex_flow(answer, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(answer, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        hold_widgets_t * holds[] = {&elevation, &wind};
        for (int i = 0; i < 2; i++) {
            lv_obj_set_size(holds[i]->group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(holds[i]->group, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(holds[i]->group, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_hor(holds[i]->group, 0, LV_PART_MAIN);
            lv_obj_set_width(holds[i]->caption, LV_SIZE_CONTENT);
            lv_label_set_long_mode(holds[i]->caption, LV_LABEL_LONG_MODE_CLIP);
            lv_obj_set_style_text_align(holds[i]->caption, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        }
        lv_obj_set_style_text_font(elevation.value, &font_dope_digits_84, LV_PART_MAIN);
        lv_obj_set_style_text_font(wind.value, &lv_font_montserrat_48, LV_PART_MAIN);
    }
    value_editor_set_rotation(editor, rotation);
    shown_inclination_deg = NAN;    // the caption's layout changed: write it again at the next refresh
}


void create_resolver_view(lv_obj_t * parent) {
    screen = lv_obj_create(parent);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(screen, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(screen, RESOLVER_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(screen, RESOLVER_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(screen, false);

    // The answer: read only, nothing to tap
    answer = lv_obj_create(screen);
    lv_obj_remove_style_all(answer);
    lv_obj_set_scrollable(answer, false);
    create_hold(&elevation, "Elevation", true);
    create_hold(&wind, "Wind", false);
    message = value_editor_create_label(answer, &lv_font_montserrat_24);
    lv_obj_set_width(message, lv_pct(100));
    lv_label_set_long_mode(message, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(message, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_hidden(message, true);

    create_cell(CELL_RANGE, "Range");
    create_cell(CELL_WIND, "Wind");
    create_cell(CELL_FROM, "From");

    editor = value_editor_create(parent);
    ESP_ERROR_CHECK(editor == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    set_rotation_resolver_view(system_config.rotation);
    refresh();
}


void resolver_view_rotation_event_callback(lv_event_t * e) {
    set_rotation_resolver_view(system_config.rotation);
}


void enable_resolver_view(bool enable) {
    if (enable) {
        refresh();
        if (refresh_timer == NULL) {
            refresh_timer = lv_timer_create(refresh_timer_cb, RESOLVER_REFRESH_MS, NULL);
        }
    }
    else {
        // Leaving the tile keeps an edit in progress, as Done does
        value_editor_close(editor);
        if (refresh_timer != NULL) {
            lv_timer_delete(refresh_timer);
            refresh_timer = NULL;
        }
    }
}
