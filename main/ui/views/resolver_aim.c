#include "resolver_aim.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "esp_err.h"
#include "esp_log.h"

#include "app.h"
#include "ballistics.h"
#include "bno085.h"
#include "display_shape.h"
#include "dope_view.h"
#include "sensor_frame.h"
#include "value_editor.h"

// One tap a target: aim and tap Set. The angle kept is the heading from A's, taken when A was set; with the sensor's
// self-calibration off the heading holds over a stage (ADR-025). A's heading counts only while A is aimed and the
// sensor has not restarted since (a restart starts the heading afresh): otherwise the screen offers A first. The
// inclination is the pitch at Set. The wind: its clock at A follows the rifle from A until ±0:30 is touched, after
// which it is set by hand.

#define AIM_GAP_PX 20
#define AIM_CELL_PX 122
#define AIM_SMALL_CELL_PX 96
#define AIM_STEP_CELL_PX 80             // portrait, the wind's -0:30 and +0:30, and Cancel above them
#define AIM_REFRESH_MS 100

#define TAG "ResolverAim"

static lv_obj_t * screen = NULL;
static lv_obj_t * cancel_button = NULL;
static lv_obj_t * clear_button = NULL;
static lv_obj_t * readout = NULL;
static lv_obj_t * title = NULL;
static lv_obj_t * value = NULL;
static lv_obj_t * hint = NULL;
static lv_obj_t * minus_button = NULL;
static lv_obj_t * plus_button = NULL;
static lv_obj_t * set_button = NULL;
static lv_obj_t * set_label = NULL;
static lv_timer_t * timer = NULL;
static bool portrait = false;

static int target_index = -1;           // the target aimed; -1 for the wind's direction
static int return_index = -1;           // A opened from this target (or the wind) for want of A's heading; -2: none
static bool have_heading_a = false;     // A's heading taken since the unit started
static float heading_a = 0.0f;          // the heading when A was set
static uint32_t heading_a_resets = 0;   // the sensor's reset count then
static bool wind_aimed = false;         // the stage's wind was aimed (not set by hand) since A's heading was taken
static uint16_t wind_aimed_clock = 0;   // the clock it was aimed to: a wind changed since (by hand, the Kestrel) is not
static int32_t clock_value = 0;         // the wind: half hours from 12:00
static bool clock_by_hand = false;      // ±0:30 touched: the clock no longer follows the rifle
static bool lost_heading = false;       // the last tap found no heading (the unit held too steep)


/*
----------------------------------------------------
Reading the unit
----------------------------------------------------
*/

static bool read_heading(float * heading) {
    float quat[4];
    if (bno085_get_game_rotation_quaternion(bno085_dev, quat) == 0) {
        return false;
    }
    return sensor_frame_heading_deg(quat, heading);
}


// A's heading counts while A is aimed and the sensor has not restarted since it was taken
static bool heading_a_valid(void) {
    if (!have_heading_a || bno085_get_reset_count(bno085_dev) != heading_a_resets) {
        return false;
    }
    ballistics_stage_t stage;
    ballistics_get_stage(&stage);
    return stage.target[0].angle_x10 != BALLISTICS_NOT_AIMED;
}


// The angle from A, degrees, > 0 right; false while there is no heading
static bool read_swing(float * swing) {
    float heading;
    if (!read_heading(&heading)) {
        return false;
    }
    float turned = fmodf(heading - heading_a + 540.0f, 360.0f) - 180.0f;    // -180 to 180, > 0 left
    *swing = -turned;
    return true;
}


// From the newest game rotation vector, as the level works it out: the level's own reading stops with its tile
static float read_inclination(void) {
    float quat[4];
    if (bno085_get_game_rotation_quaternion(bno085_dev, quat) == 0) {
        return 0.0f;
    }
    float up[3];
    float cant_rad;
    float pitch_rad;
    sensor_frame_up_from_quaternion(quat, up);
    sensor_frame_cant_pitch(up, &cant_rad, &pitch_rad);
    return pitch_rad * 180.0f / (float) M_PI;
}


/*
----------------------------------------------------
Text
----------------------------------------------------
*/

static void format_swing(char * buf, size_t size, float deg) {
    const long whole = lroundf(deg);
    snprintf(buf, size, "%ld°%s", labs(whole), whole == 0 ? "" : whole > 0 ? " R" : " L");
}


static void format_inclination(char * buf, size_t size, float deg) {
    const long whole = lroundf(deg);
    if (whole == 0) {
        snprintf(buf, size, "level");
    }
    else {
        snprintf(buf, size, "%ld° %s", labs(whole), whole > 0 ? "up" : "down");
    }
}


static void format_clock(char * buf, size_t size, int32_t half_hours) {
    const int32_t hour = half_hours / 2;
    snprintf(buf, size, "%ld:%s", hour == 0 ? 12L : (long) hour, half_hours % 2 ? "30" : "00");
}


/*
----------------------------------------------------
Showing
----------------------------------------------------
*/

static void show(void) {
    char text[32];
    char line[64];
    char name[DOPE_TARGET_NAME_SIZE];
    const bool wind = target_index < 0;
    const bool have_a = heading_a_valid();

    lv_obj_set_hidden(minus_button, !wind);
    lv_obj_set_hidden(plus_button, !wind);
    if (wind) {
        lv_label_set_text(title, "Wind from, at A");
        float swing;
        const bool following = have_a && !clock_by_hand && read_swing(&swing);
        if (following) {
            clock_value = ((lroundf(swing / 15.0f) % 24) + 24) % 24;
        }
        format_clock(text, sizeof(text), clock_value);
        lv_label_set_text(value, text);
        if (clock_by_hand) {
            lv_label_set_text(hint, "Set by hand");
        }
        else if (!have_a) {
            lv_label_set_text(hint, "Aim A first, or ±0:30");
        }
        else if (!following) {
            lv_label_set_text(hint, "Hold the rifle level");
        }
        else {
            lv_label_set_text(hint, "Aim into the wind, tap Set");
        }
        lv_label_set_text(set_label, !have_a && !clock_by_hand ? "Aim A" : "Set");
        lv_obj_set_hidden(clear_button, true);
        return;
    }

    dope_target_name(name, sizeof(name), target_index);
    snprintf(line, sizeof(line), "%s  Aim", name);
    lv_label_set_text(title, line);
    char inclination[24];
    format_inclination(inclination, sizeof(inclination), read_inclination());
    ballistics_stage_t stage;
    ballistics_get_stage(&stage);
    const bool aimed = stage.target[target_index].angle_x10 != BALLISTICS_NOT_AIMED;
    lv_obj_set_hidden(clear_button, target_index == 0 || !aimed);
    lv_label_set_text(set_label, "Set");

    if (target_index == 0) {
        // A: the angles count from here; its inclination is kept with it
        lv_label_set_text(value, inclination);
        lv_label_set_text(hint, lost_heading ? "Hold the rifle level, tap again" : "The angles count from A: aim, tap Set");
        return;
    }
    if (!have_a) {
        lv_label_set_text(value, "Aim A first");
        lv_label_set_text(hint, "The angles count from A");
        lv_label_set_text(set_label, "Aim A");
        return;
    }
    float swing;
    if (read_swing(&swing)) {
        format_swing(text, sizeof(text), swing);
        lv_label_set_text(value, text);
        snprintf(line, sizeof(line), "%s • from A, tap Set", inclination);
        lv_label_set_text(hint, line);
    }
    else {
        lv_label_set_text(value, "--");
        lv_label_set_text(hint, "Hold the rifle level");
    }
}


static void timer_cb(lv_timer_t * t) {
    show();
}


/*
----------------------------------------------------
Taps
----------------------------------------------------
*/

static void open_screen(int index);

// A aimed again in the same session, `turned` degrees (> 0 left) from where it was: the other targets keep their real
// directions, so their angles from A grow by as much, and so does an aimed wind's clock (a wind given by hand or by the
// Kestrel was judged against A itself, and stays). Never a reset of the others (owner, ADR-025)
static void rebase_on_a(float turned) {
    ballistics_stage_t stage;
    ballistics_get_stage(&stage);
    const int32_t turned_x10 = lroundf(turned * 10.0f);
    if (turned_x10 == 0) {
        return;
    }
    int moved = 0;
    for (int i = 1; i < BALLISTICS_STAGE_MAX; i++) {
        const ballistics_target_t * t = &stage.target[i];
        if (t->angle_x10 == BALLISTICS_NOT_AIMED) {
            continue;
        }
        int32_t angle_x10 = t->angle_x10 + turned_x10;
        angle_x10 = ((angle_x10 + 1800) % 3600 + 3600) % 3600 - 1800;
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_target_aim(i, (int16_t) angle_x10, t->inclination_x10));
        moved++;
    }
    if (wind_aimed && stage.wind_clock == wind_aimed_clock) {
        const int32_t half_hours = ((lroundf((stage.wind_clock * 15.0f + turned) / 15.0f) % 24) + 24) % 24;
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_stage_wind(stage.wind_x10, stage.gust_x10, (uint16_t) half_hours));
        wind_aimed_clock = (uint16_t) half_hours;
    }
    ESP_LOGI(TAG, "A aimed again, %.1f deg from before: %d targets' angles moved with it", turned, moved);
}


// A first, for want of its heading; back to where it was opened from once A is set
static void open_a_for(int from) {
    open_screen(0);
    return_index = from;
}


static void set_clicked_cb(lv_event_t * e) {
    if (target_index < 0) {
        if (!heading_a_valid() && !clock_by_hand) {
            open_a_for(-1);
            return;
        }
        ballistics_stage_t stage;
        ballistics_get_stage(&stage);
        ESP_LOGI(TAG, "wind from %ld half hours at A (%s)", (long) clock_value, clock_by_hand ? "by hand" : "aimed");
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_stage_wind(stage.wind_x10, stage.gust_x10,
                                                                (uint16_t) clock_value));
        wind_aimed = !clock_by_hand;
        wind_aimed_clock = (uint16_t) clock_value;
        resolver_aim_close();
        return;
    }

    const float inclination = read_inclination();
    if (target_index == 0) {
        float heading;
        if (!read_heading(&heading)) {
            lost_heading = true;
            show();
            return;
        }
        if (heading_a_valid()) {
            rebase_on_a(fmodf(heading - heading_a + 540.0f, 360.0f) - 180.0f);
        }
        else {
            wind_aimed = false;     // aimed in a session that has ended: its real direction is not known now
        }
        heading_a = heading;
        heading_a_resets = bno085_get_reset_count(bno085_dev);
        have_heading_a = true;
        ESP_LOGI(TAG, "target 0: heading %.1f deg, inclination %.1f deg", heading, inclination);
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_target_aim(0, 0, (int16_t) lroundf(inclination * 10.0f)));
        const int back = return_index;
        if (back != -2) {
            open_screen(back);
        }
        else {
            resolver_aim_close();
        }
        return;
    }
    if (!heading_a_valid()) {
        open_a_for(target_index);
        return;
    }
    float swing;
    if (!read_swing(&swing)) {
        show();
        return;
    }
    ESP_LOGI(TAG, "target %d: %.1f deg from A, inclination %.1f deg", target_index, swing, inclination);
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_target_aim(target_index, (int16_t) lroundf(swing * 10.0f),
                                                            (int16_t) lroundf(inclination * 10.0f)));
    resolver_aim_close();
}


static void clear_clicked_cb(lv_event_t * e) {
    if (target_index > 0) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_target_aim(target_index, BALLISTICS_NOT_AIMED, 0));
    }
    resolver_aim_close();
}


static void cancel_clicked_cb(lv_event_t * e) {
    resolver_aim_close();
}


static void step_clicked_cb(lv_event_t * e) {
    const int32_t step = (int32_t) (intptr_t) lv_event_get_user_data(e);
    clock_value = ((clock_value + step) % 24 + 24) % 24;
    clock_by_hand = true;
    show();
}


/*
----------------------------------------------------
Opening and closing
----------------------------------------------------
*/

static void layout(void);

static void open_screen(int index) {
    target_index = index;
    return_index = -2;
    clock_by_hand = false;
    lost_heading = false;
    if (index < 0) {
        ballistics_stage_t stage;
        ballistics_get_stage(&stage);
        clock_value = stage.wind_clock;
    }
    layout();
    lv_obj_set_hidden(screen, false);
    lv_obj_move_foreground(screen);
    show();
    if (timer == NULL) {
        timer = lv_timer_create(timer_cb, AIM_REFRESH_MS, NULL);
    }
}


void resolver_aim_open_target(int index) {
    if (index >= 0 && index < BALLISTICS_STAGE_MAX) {
        open_screen(index);
    }
}


void resolver_aim_open_wind(void) {
    open_screen(-1);
}


void resolver_aim_close(void) {
    if (timer != NULL) {
        lv_timer_delete(timer);
        timer = NULL;
    }
    if (screen != NULL) {
        lv_obj_set_hidden(screen, true);
    }
}


/*
----------------------------------------------------
Building
----------------------------------------------------
*/

static lv_obj_t * create_button(const char * text, const lv_font_t * font, lv_event_cb_t cb, void * user_data) {
    lv_obj_t * button = value_editor_create_button(screen, LV_PALETTE_ORANGE);
    lv_obj_t * label = value_editor_create_label(button, font);
    lv_label_set_text(label, text);
    lv_obj_add_event_cb(button, cb, LV_EVENT_SHORT_CLICKED, user_data);
    return button;
}


void resolver_aim_create(lv_obj_t * parent) {
    screen = lv_obj_create(parent);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(screen, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(screen, AIM_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(screen, AIM_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_clickable(screen, true);     // a tap between the buttons stays on the screen
    lv_obj_set_hidden(screen, true);

    cancel_button = create_button("Cancel", &lv_font_montserrat_28, cancel_clicked_cb, NULL);
    lv_obj_set_style_text_color(lv_obj_get_child(cancel_button, 0), lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    clear_button = create_button("Clear", &lv_font_montserrat_28, clear_clicked_cb, NULL);
    lv_obj_set_style_bg_color(clear_button, lv_palette_darken(LV_PALETTE_RED, 2), LV_PART_MAIN);
    minus_button = create_button("-0:30", &lv_font_montserrat_28, step_clicked_cb, (void *) (intptr_t) -1);
    plus_button = create_button("+0:30", &lv_font_montserrat_28, step_clicked_cb, (void *) (intptr_t) 1);
    set_button = create_button("Set", &lv_font_montserrat_32, set_clicked_cb, NULL);
    set_label = lv_obj_get_child(set_button, 0);
    lv_obj_set_style_bg_color(set_button, lv_palette_darken(LV_PALETTE_LIGHT_BLUE, 2), LV_PART_MAIN);

    readout = lv_obj_create(screen);
    lv_obj_remove_style_all(readout);
    lv_obj_set_scrollable(readout, false);
    lv_obj_set_flex_flow(readout, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(readout, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    title = value_editor_create_label(readout, &lv_font_montserrat_24);
    lv_obj_set_style_text_color(title, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    value = value_editor_create_label(readout, &lv_font_montserrat_40);
    hint = value_editor_create_label(readout, &lv_font_montserrat_20);
    lv_obj_set_style_text_color(hint, lv_palette_lighten(LV_PALETTE_GREY, 1), LV_PART_MAIN);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(hint, lv_pct(100));
}


// The grid for what is aimed and the rotation. Landscape: Cancel and the readout over Clear and Set (a target) or
// -0:30, +0:30 and Set (the wind). Portrait: Cancel and Clear, the readout, -0:30 and +0:30 (the wind), Set
static void layout(void) {
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), AIM_CELL_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_target_rows[] = {AIM_SMALL_CELL_PX, LV_GRID_FR(1), AIM_CELL_PX,
                                                   LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_wind_rows[] = {AIM_STEP_CELL_PX, LV_GRID_FR(1), AIM_STEP_CELL_PX,
                                                 AIM_SMALL_CELL_PX, LV_GRID_TEMPLATE_LAST};
    const bool wind = target_index < 0;

    if (portrait) {
        lv_obj_set_grid_dsc_array(screen, portrait_cols, wind ? portrait_wind_rows : portrait_target_rows);
        lv_obj_set_grid_cell(cancel_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(clear_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(readout, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(minus_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
        lv_obj_set_grid_cell(plus_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
        lv_obj_set_grid_cell(set_button, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, wind ? 3 : 2, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(screen, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(cancel_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(readout, LV_GRID_ALIGN_STRETCH, 1, 2, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(clear_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(minus_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(plus_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(set_button, LV_GRID_ALIGN_STRETCH, wind ? 2 : 1, wind ? 1 : 2, LV_GRID_ALIGN_STRETCH, 1,
                             1);
    }
}


void resolver_aim_set_rotation(bool is_portrait) {
    portrait = is_portrait;
    layout();
}
