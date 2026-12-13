#include "resolver_aim.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"

#include "app.h"
#include "ballistics.h"
#include "bno085.h"
#include "compass.h"
#include "display_shape.h"
#include "dope_view.h"
#include "sensor_frame.h"
#include "value_editor.h"
#include "ui_confirm.h"
#include "ui_theme.h"

// One tap a target: aim and tap Set. Each target keeps its bearing in the stage's frame (ballistics.h), read from the
// gyroscope's heading, which holds over a stage with the sensor's self-calibration off (ADR-025). The heading counts
// once lined up with the frame: by the first target set since the sensor last restarted (a restart starts the heading
// afresh). That target keeps its bearing; a target not yet aimed waits for one that is. The first target set on a stage
// with none aimed starts the frame: its 0, with the compass's bearing then as the frame's north (ADR-027). Every
// direction shown is magnetic: the frame turned by that north while the heading counts, the compass's own before.
// The inclination is the pitch at Set. The wind has the same screen (ADR-027 step 7): where it comes from as the bore's
// bearing, live, and the clock that gives on the reference's line; Set keeps the bearing. By hand hands over to the
// card's editor, a clock on the reference's line, for a wind the rifle cannot point into.

#define AIM_GAP_PX UI_GAP_PX
#define AIM_CELL_PX UI_ACTION_PX        // every button a full target (board 27.2)
#define AIM_DIAL_PORTRAIT_PX 100        // the dial: north at the top, the bore's direction (board 27.2)
#define AIM_DIAL_LANDSCAPE_PX 88
#define AIM_NEEDLE_SHARE 0.58f          // the bore's needle, of the dial's radius: short of the north mark
#define AIM_DIAL_INSET_PX 8             // the dial from the screen's margin (board 27.2)
#define AIM_VALUES_GAP_PX 16            // the values from the dial (board 27.2)
#define AIM_HINT_CLEAR_PX 8             // landscape: a hint in the dial's place, kept this far from the values
#define AIM_REFRESH_MS 100

#define TAG "ResolverAim"

static lv_obj_t * screen = NULL;
static lv_obj_t * cancel_button = NULL;
static lv_obj_t * clear_button = NULL;
static lv_obj_t * readout = NULL;
static lv_obj_t * title = NULL;
static lv_obj_t * target_box = NULL;     // a target: the dial beside Direction and Inclination
static lv_obj_t * side = NULL;           // landscape: the title over the dial, left of the values (board 27.2)
static lv_obj_t * dial = NULL;
static lv_obj_t * needle = NULL;
static lv_point_precise_t needle_points[2];
static int32_t dial_px = AIM_DIAL_PORTRAIT_PX;
static lv_obj_t * direction_caption = NULL;     // "Direction" (a target), "From" (the wind)
static lv_obj_t * direction = NULL;
static lv_obj_t * second_caption = NULL;        // "Inclination" (a target), "At A" (the wind)
static lv_obj_t * inclination_value = NULL;     // a target's inclination, or the wind's clock on the reference's line
static lv_obj_t * hint = NULL;           // what to do, when it is not plain (ADR-027's table)
static lv_obj_t * by_hand_button = NULL; // the wind, in Clear's place
static void (*by_hand_cb)(void) = NULL;
static lv_obj_t * set_button = NULL;
static lv_obj_t * set_label = NULL;
static ui_confirm_t * confirm = NULL;    // clearing a target's aim asks first
static lv_timer_t * timer = NULL;
static bool portrait = false;

static int target_index = -1;           // the target aimed; -1 for the wind's direction
static int return_index = -2;           // opened from this target (or -1, the wind) to line up first; -2: none
static bool lined_up = false;           // the heading has been lined up with the stage's frame
static float zero_heading = 0.0f;       // the heading at the frame's 0
static uint32_t lined_up_resets = 0;    // the sensor's reset count then
static bool lost_heading = false;       // the last tap found no heading (the unit held too steep)


/*
----------------------------------------------------
Reading the unit
----------------------------------------------------
*/

static float wrap_180(float deg) {
    return fmodf(fmodf(deg + 180.0f, 360.0f) + 360.0f, 360.0f) - 180.0f;
}


static bool read_heading(float * heading) {
    float quat[4];
    if (bno085_get_game_rotation_quaternion(bno085_dev, quat) == 0) {
        return false;
    }
    return sensor_frame_heading_deg(quat, heading);
}


// The heading counts in the stage's frame: lined up by one of its aimed targets, the sensor not restarted since.
// With no target aimed (a stage cleared, its reference's aim or range taken off) the frame has ended, and the next
// target aimed starts another from its own 0: nothing is read against the old one
static bool heading_counts(const ballistics_stage_t * stage) {
    return lined_up && bno085_get_reset_count(bno085_dev) == lined_up_resets &&
           ballistics_reference(stage, dope_target_count()) >= 0;
}


// The bearing the unit points along, degrees, > 0 right; false while there is no heading. The heading grows to the left
static bool read_bearing(float * bearing) {
    float heading;
    if (!read_heading(&heading)) {
        return false;
    }
    *bearing = wrap_180(zero_heading - heading);
    return true;
}


// The bore's magnetic bearing now: the stage's frame turned by its north while the heading counts (the gyroscope),
// else the compass's own
static bool read_magnetic(const ballistics_stage_t * stage, float * bearing) {
    if (!heading_counts(stage)) {
        return compass_bearing(bearing);
    }
    float frame;
    if (!read_bearing(&frame)) {
        return false;
    }
    *bearing = ballistics_magnetic_x10(stage, lroundf(frame * 10.0f)) / 10.0f;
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

// "247°": a magnetic bearing in whole degrees, 0 to 359
static void format_bearing(char * buf, size_t size, float deg) {
    snprintf(buf, size, "%ld°", (lroundf(deg) % 360 + 360) % 360);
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


// A clock on a line from degrees off it, to the nearest half hour: 90 is 3:00, 100 is 3:30
static void format_clock_deg(char * buf, size_t size, float deg) {
    const int32_t half_hours = ((lroundf(deg / 15.0f) % 24) + 24) % 24;
    const int32_t hour = half_hours / 2;
    snprintf(buf, size, "%ld:%s", hour == 0 ? 12L : (long) hour, half_hours % 2 ? "30" : "00");
}


// The reference (the first target aimed on the card), or the first on the card while none is aimed
static int shown_reference(const ballistics_stage_t * stage) {
    const int count = dope_target_count();
    int index = ballistics_reference(stage, count);
    for (int i = 0; index < 0 && i < count && i < BALLISTICS_STAGE_MAX; i++) {
        if (stage->target[i].range_m != 0) {
            index = i;
        }
    }
    return index < 0 ? 0 : index;
}


/*
----------------------------------------------------
Showing
----------------------------------------------------
*/

// The bore's needle on the dial, its magnetic bearing; hidden when there is no direction
static void show_needle(bool shown, float deg) {
    lv_obj_set_hidden(needle, !shown);
    if (!shown) {
        return;
    }
    const float rad = deg * (float) M_PI / 180.0f;
    const float centre = dial_px / 2.0f;
    const float length = centre * AIM_NEEDLE_SHARE;
    needle_points[0].x = (lv_value_precise_t) centre;
    needle_points[0].y = (lv_value_precise_t) centre;
    needle_points[1].x = (lv_value_precise_t) (centre + length * sinf(rad));
    needle_points[1].y = (lv_value_precise_t) (centre - length * cosf(rad));
    lv_line_set_points(needle, needle_points, 2);
}


// In landscape a target's hint, when there is one, takes the dial's place: the row has no height for both. Elsewhere
// the hint keeps its line while empty, so nothing above it moves as it comes and goes
static void show_hint(const char * text, bool accent) {
    const bool beside = !portrait;
    lv_obj_set_hidden(hint, beside && text == NULL);
    lv_obj_set_hidden(dial, beside && text != NULL);
    lv_label_set_text(hint, text != NULL ? text : "");
    lv_obj_set_style_text_color(hint, accent ? UI_COLOUR_ACCENT : UI_COLOUR_CAPTION, LV_PART_MAIN);
}


// A value beside the dial at the largest size that fits its column: 32 px (28 in landscape), 28 or 24, so a long one
// ("86° down", "Aim A first") is never cut. The font is set only when it changes: a style set lays the screen out again
static void show_value(lv_obj_t * label, const char * text) {
    static const lv_font_t * const fonts[] = {&lv_font_montserrat_32, &lv_font_montserrat_28, &lv_font_montserrat_24};
    const int32_t room = lv_obj_get_content_width(lv_obj_get_parent(label));
    const lv_font_t * font = fonts[2];
    for (int i = portrait ? 0 : 1; i < 3; i++) {
        lv_point_t size;
        lv_text_get_size(&size, text, fonts[i], 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (room <= 0 || size.x <= room) {
            font = fonts[i];
            break;
        }
    }
    if (lv_obj_get_style_text_font(label, LV_PART_MAIN) != font) {
        lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    }
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
    }
}


static void set_text(lv_obj_t * label, const char * text) {
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
    }
}


// The wind: the bore's bearing and the clock it gives on the reference's line, live, while the heading counts. Before,
// a target already aimed lines the heading up first; with none aimed the stage has no bearing, and By hand sets it
static void show_wind(const ballistics_stage_t * stage) {
    char text[32];
    char line[48];
    char reference[DOPE_TARGET_NAME_SIZE];
    const int count = dope_target_count();
    const int aimed_reference = ballistics_reference(stage, count);
    dope_target_name(reference, sizeof(reference), shown_reference(stage));

    set_text(title, "Aim into the wind");
    set_text(direction_caption, "From");
    snprintf(line, sizeof(line), "At %s", reference);
    set_text(second_caption, line);
    set_text(set_label, "Set");

    if (!heading_counts(stage)) {
        show_needle(false, 0.0f);
        format_clock_deg(text, sizeof(text), stage->wind_from_x10 / 10.0f - ballistics_reference_deg(stage, count));
        show_value(inclination_value, text);
        if (aimed_reference >= 0) {
            // The heading has started afresh: a target already aimed lines it up again
            snprintf(line, sizeof(line), "Aim %s first", reference);
            show_value(direction, line);
            snprintf(line, sizeof(line), "Directions count from %s", reference);
            show_hint(line, false);
            snprintf(line, sizeof(line), "Aim %s", reference);
            set_text(set_label, line);
        }
        else {
            show_value(direction, "--");
            show_hint("Aim a target first, or By hand", false);
        }
        return;
    }
    float frame;
    const bool live = read_bearing(&frame);
    if (live) {
        const float magnetic = ballistics_magnetic_x10(stage, lroundf(frame * 10.0f)) / 10.0f;
        format_bearing(text, sizeof(text), magnetic);
        show_value(direction, text);
        show_needle(true, magnetic);
        format_clock_deg(text, sizeof(text), frame - ballistics_reference_deg(stage, count));
        show_value(inclination_value, text);
    }
    else {
        show_value(direction, "--");
        show_value(inclination_value, "--");
        show_needle(false, 0.0f);
    }
    if (lost_heading) {
        show_hint("Hold the rifle level, tap again", false);
    }
    else if (!live) {
        show_hint("Hold the rifle level", false);
    }
    else if (!compass_record().calibrated) {
        show_hint("Compass not calibrated", false);
    }
    else {
        show_hint(NULL, false);
    }
}


static void layout(void);

static void show(void) {
    char text[32];
    char line[64];
    char name[DOPE_TARGET_NAME_SIZE];
    char reference[DOPE_TARGET_NAME_SIZE];
    const bool wind = target_index < 0;
    ballistics_stage_t stage;
    ballistics_get_stage(&stage);

    if (wind) {
        show_wind(&stage);
        return;
    }

    dope_target_name(name, sizeof(name), target_index);
    snprintf(line, sizeof(line), "Aim at %s", name);
    set_text(title, line);
    set_text(direction_caption, "Direction");
    set_text(second_caption, "Inclination");
    format_inclination(text, sizeof(text), read_inclination());
    show_value(inclination_value, text);
    const ballistics_target_t * t = &stage.target[target_index];
    const bool aimed = t->angle_x10 != BALLISTICS_NOT_AIMED;
    const int ref = ballistics_reference(&stage, dope_target_count());
    if (ref >= 0) {
        dope_target_name(reference, sizeof(reference), ref);
    }
    if (lv_obj_is_hidden(clear_button) == aimed) {
        lv_obj_set_hidden(clear_button, !aimed);
        layout();       // Cancel takes Clear's place while there is no aim to clear
    }
    lv_label_set_text(set_label, "Set");

    if (!heading_counts(&stage) && !aimed && ref >= 0) {
        // The heading has started afresh: a target already aimed lines it up again
        snprintf(line, sizeof(line), "Aim %s first", reference);
        show_value(direction, line);
        show_needle(false, 0.0f);
        snprintf(line, sizeof(line), "Directions count from %s", reference);
        show_hint(line, false);
        snprintf(line, sizeof(line), "Aim %s", reference);
        lv_label_set_text(set_label, line);
        return;
    }
    // The bore's bearing, live, whichever target this is
    float bearing = 0.0f;
    const bool live = read_magnetic(&stage, &bearing);
    if (live) {
        format_bearing(text, sizeof(text), bearing);
        show_value(direction, text);
    }
    else {
        show_value(direction, "--");
    }
    show_needle(live, bearing);
    float heading;
    if (lost_heading) {
        show_hint("Hold the rifle level, tap again", false);
    }
    else if (!read_heading(&heading)) {
        show_hint("Hold the rifle level", false);
    }
    else if (!heading_counts(&stage) && aimed) {
        snprintf(line, sizeof(line), "Aim %s as before, tap Set", name);
        show_hint(line, false);
    }
    else if (!compass_record().calibrated) {
        show_hint("Compass not calibrated", false);
    }
    else {
        show_hint(NULL, false);
    }
}


static void timer_cb(lv_timer_t * t) {
    compass_bearing_watch();
    show();
}


/*
----------------------------------------------------
Taps
----------------------------------------------------
*/

static void open_screen(int index);

// A target already aimed first, to line the heading up; back to where it was opened from once it is set
static void open_reference_for(int from, int reference) {
    open_screen(reference);
    return_index = from;
}


static void set_clicked_cb(lv_event_t * e) {
    ballistics_stage_t stage;
    ballistics_get_stage(&stage);
    const int count = dope_target_count();
    const int ref = ballistics_reference(&stage, count);

    if (target_index < 0) {
        // The wind: the bore's bearing as it stands; with no heading lined up, a target aimed first lines it up, and
        // with none aimed there is no bearing to keep (the hint says By hand)
        if (!heading_counts(&stage)) {
            if (ref >= 0) {
                open_reference_for(-1, ref);
            }
            return;
        }
        float frame;
        if (!read_bearing(&frame)) {
            lost_heading = true;
            show();
            return;
        }
        const int32_t from_x10 = lroundf(frame * 10.0f);
        ESP_LOGI(TAG, "wind from %.1f deg in the frame, %.1f deg magnetic", from_x10 / 10.0,
                 ballistics_magnetic_x10(&stage, from_x10) / 10.0);
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_stage_wind(stage.wind_x10, stage.gust_x10,
                                                                (uint16_t) ((from_x10 % 3600 + 3600) % 3600)));
        resolver_aim_close();
        return;
    }

    const ballistics_target_t * t = &stage.target[target_index];
    const bool aimed = t->angle_x10 != BALLISTICS_NOT_AIMED;
    if (!heading_counts(&stage) && !aimed && ref >= 0) {
        open_reference_for(target_index, ref);
        return;
    }
    const float inclination = read_inclination();
    float heading;
    float north = 0.0f;
    const bool starts = ref < 0;    // no target aimed on the card: this one starts the frame
    if (!read_heading(&heading) || (starts && !compass_bearing(&north))) {
        lost_heading = true;
        show();
        return;
    }
    int16_t bearing_x10;
    if (heading_counts(&stage) && !starts) {
        bearing_x10 = (int16_t) lroundf(wrap_180(zero_heading - heading) * 10.0f);
    }
    else {
        // Lined up by this target: it keeps its bearing, or starts the frame at 0 with the compass's north
        bearing_x10 = starts ? 0 : t->angle_x10;
        zero_heading = heading + bearing_x10 / 10.0f;
        lined_up_resets = bno085_get_reset_count(bno085_dev);
        lined_up = true;
        if (starts) {
            ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_start_frame((uint16_t) (lroundf(north * 10.0f) % 3600), count));
        }
        ESP_LOGI(TAG, "heading lined up by target %d, at %.1f deg%s, north %.1f deg", target_index,
                 bearing_x10 / 10.0, starts ? " (the frame starts)" : "", starts ? north : stage.north_x10 / 10.0);
    }
    ESP_LOGI(TAG, "target %d: bearing %.1f deg, inclination %.1f deg", target_index, bearing_x10 / 10.0,
             inclination);
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_target_aim(target_index, bearing_x10,
                                                            (int16_t) lroundf(inclination * 10.0f)));
    const int back = return_index;
    if (back != -2) {
        open_screen(back);
    }
    else {
        resolver_aim_close();
    }
}


static void clear_answered(bool confirmed, void * ctx) {
    if (!confirmed) {
        return;     // back on the aim screen
    }
    if (target_index >= 0) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_target_aim(target_index, BALLISTICS_NOT_AIMED, 0));
    }
    resolver_aim_close();
}


static void clear_clicked_cb(lv_event_t * e) {
    if (target_index < 0) {
        return;
    }
    char name[DOPE_TARGET_NAME_SIZE];
    char question[48];
    dope_target_name(name, sizeof(name), target_index);
    snprintf(question, sizeof(question), "Clear the aim of target %s?", name);
    ui_confirm_open(confirm, question, "Clear", UI_LOOK_DANGER, clear_answered, NULL);
}


static void cancel_clicked_cb(lv_event_t * e) {
    resolver_aim_close();
}


// The wind by hand: the card's editor takes over, as a clock on the reference's line
static void by_hand_clicked_cb(lv_event_t * e) {
    resolver_aim_close();
    if (by_hand_cb != NULL) {
        by_hand_cb();
    }
}


/*
----------------------------------------------------
Opening and closing
----------------------------------------------------
*/

static void open_screen(int index) {
    target_index = index;
    return_index = -2;
    lost_heading = false;
    const bool wind = index < 0;
    lv_obj_set_hidden(by_hand_button, !wind);
    lv_obj_set_hidden(clear_button, wind);
    layout();
    lv_obj_set_hidden(screen, false);
    lv_obj_move_foreground(screen);
    compass_bearing_watch();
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


bool resolver_aim_is_open(void) {
    return (screen != NULL && !lv_obj_is_hidden(screen)) || ui_confirm_is_open(confirm);
}


void resolver_aim_close(void) {
    if (timer != NULL) {
        lv_timer_delete(timer);
        timer = NULL;
    }
    if (screen != NULL) {
        lv_obj_set_hidden(screen, true);
        ui_confirm_close(confirm);
    }
}


/*
----------------------------------------------------
Building
----------------------------------------------------
*/

static lv_obj_t * create_button(const char * text, const lv_font_t * font, lv_event_cb_t cb, void * user_data) {
    lv_obj_t * button = ui_button_create(screen, UI_LOOK_NEUTRAL);
    lv_obj_t * label = ui_label_create(button, font);
    lv_label_set_text(label, text);
    lv_obj_add_event_cb(button, cb, LV_EVENT_SHORT_CLICKED, user_data);
    return button;
}


void resolver_aim_create(lv_obj_t * parent, void (*by_hand)(void)) {
    by_hand_cb = by_hand;
    screen = lv_obj_create(parent);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(screen, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(screen, AIM_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(screen, AIM_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_clickable(screen, true);     // a tap between the buttons stays on the screen
    lv_obj_set_hidden(screen, true);

    cancel_button = create_button("Cancel", &lv_font_montserrat_28, cancel_clicked_cb, NULL);
    clear_button = create_button("Clear", &lv_font_montserrat_28, clear_clicked_cb, NULL);
    ui_button_set_look(clear_button, UI_LOOK_DANGER);
    by_hand_button = create_button("By hand", &lv_font_montserrat_24, by_hand_clicked_cb, NULL);
    set_button = create_button("Set", &lv_font_montserrat_32, set_clicked_cb, NULL);
    set_label = lv_obj_get_child(set_button, 0);
    ui_button_set_look(set_button, UI_LOOK_CONFIRM);

    readout = lv_obj_create(screen);
    lv_obj_remove_style_all(readout);
    lv_obj_set_scrollable(readout, false);
    lv_obj_set_flex_flow(readout, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(readout, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    title = ui_label_create(readout, &lv_font_montserrat_20);   // boards 27.2 and 27.3
    lv_obj_set_style_text_color(title, UI_COLOUR_TEXT_SOFT, LV_PART_MAIN);

    // A target: the dial, north at its top in orange, the bore's needle in white; beside it, the direction over the
    // inclination, each under its grey caption. The dial and the values keep their places whatever the values read:
    // the row starts at the left and the values take the rest of it
    target_box = lv_obj_create(readout);
    lv_obj_remove_style_all(target_box);
    lv_obj_set_size(target_box, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_scrollable(target_box, false);
    lv_obj_set_flex_flow(target_box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(target_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    side = lv_obj_create(target_box);
    lv_obj_remove_style_all(side);
    lv_obj_set_size(side, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_scrollable(side, false);
    lv_obj_set_flex_flow(side, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(side, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(side, 4, LV_PART_MAIN);
    dial = lv_obj_create(side);
    lv_obj_remove_style_all(dial);
    lv_obj_set_size(dial, dial_px, dial_px);
    lv_obj_set_scrollable(dial, false);
    lv_obj_set_style_radius(dial, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_border_width(dial, 3, LV_PART_MAIN);
    lv_obj_set_style_border_color(dial, UI_COLOUR_TEXT_SOFT, LV_PART_MAIN);
    lv_obj_t * mark = lv_obj_create(dial);
    lv_obj_remove_style_all(mark);
    lv_obj_set_size(mark, 4, 12);
    lv_obj_set_style_bg_color(mark, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_align(mark, LV_ALIGN_TOP_MID, 0, 0);
    needle = lv_line_create(dial);
    lv_obj_set_pos(needle, -3, -3);         // the points count from the dial's outer edge, inside its border
    lv_obj_set_style_line_width(needle, 4, LV_PART_MAIN);
    lv_obj_set_style_line_rounded(needle, true, LV_PART_MAIN);
    lv_obj_set_style_line_color(needle, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_obj_t * values = lv_obj_create(target_box);
    lv_obj_remove_style_all(values);
    lv_obj_set_height(values, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(values, 1);
    lv_obj_set_scrollable(values, false);
    lv_obj_set_flex_flow(values, LV_FLEX_FLOW_COLUMN);
    direction_caption = ui_label_create(values, &lv_font_montserrat_18);
    lv_obj_set_style_text_color(direction_caption, UI_COLOUR_CAPTION, LV_PART_MAIN);
    lv_label_set_text(direction_caption, "Direction");
    direction = ui_label_create(values, &lv_font_montserrat_32);
    second_caption = ui_label_create(values, &lv_font_montserrat_18);
    lv_obj_set_style_text_color(second_caption, UI_COLOUR_CAPTION, LV_PART_MAIN);
    lv_label_set_text(second_caption, "Inclination");
    inclination_value = ui_label_create(values, &lv_font_montserrat_32);

    hint = ui_label_create(readout, &lv_font_montserrat_18);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(hint, lv_pct(100));

    confirm = ui_confirm_create(parent);    // made after the screen, so it covers it
    ESP_ERROR_CHECK(confirm == NULL ? ESP_ERR_NO_MEM : ESP_OK);
}


// The grid for the rotation (boards 27.2 and 27.3), the same for a target and the wind. Portrait: the readout, then Set,
// then Clear (By hand for the wind) and Cancel. Landscape: the readout and Clear (By hand) over Set and Cancel. With no
// aim to clear, Cancel takes Clear's place
static void layout(void) {
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), AIM_CELL_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_FR(1), AIM_CELL_PX, AIM_CELL_PX, LV_GRID_TEMPLATE_LAST};
    const bool wind = target_index < 0;
    lv_obj_t * left = wind ? by_hand_button : clear_button;     // Clear's place
    const bool clear = wind || !lv_obj_is_hidden(clear_button);

    // In landscape: the hint in the column of the dial, left of the values, and a target's title over the dial; the
    // wind's title is too long for that column and runs across the top (board 27.3)
    const bool beside = !portrait;
    lv_obj_set_parent(title, beside && !wind ? side : readout);
    lv_obj_move_to_index(title, 0);
    lv_obj_set_parent(hint, beside ? side : readout);
    lv_obj_move_to_index(hint, -1);
    // The dial as board 27.2 draws it, 8 px in from the margin, the values 16 px right of it. In landscape the
    // dial's column takes that gap too, so the title over the dial and a hint in its place have its whole width
    dial_px = portrait ? AIM_DIAL_PORTRAIT_PX : AIM_DIAL_LANDSCAPE_PX;
    lv_obj_set_size(dial, dial_px, dial_px);
    lv_obj_set_width(side, beside ? dial_px + AIM_VALUES_GAP_PX : LV_SIZE_CONTENT);
    lv_obj_set_width(hint, lv_pct(100));
    lv_obj_set_style_pad_right(hint, beside ? AIM_HINT_CLEAR_PX : 0, LV_PART_MAIN);   // clear of the values
    lv_obj_set_flex_align(side, LV_FLEX_ALIGN_START, beside ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_left(target_box, AIM_DIAL_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(target_box, beside ? 0 : AIM_VALUES_GAP_PX, LV_PART_MAIN);

    if (portrait) {
        lv_obj_set_grid_dsc_array(screen, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(readout, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(set_button, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(left, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
        lv_obj_set_grid_cell(cancel_button, LV_GRID_ALIGN_STRETCH, clear ? 1 : 0, clear ? 1 : 2,
                             LV_GRID_ALIGN_STRETCH, 2, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(screen, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(readout, LV_GRID_ALIGN_STRETCH, 0, clear ? 2 : 3, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(left, LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(set_button, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(cancel_button, LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }
}


void resolver_aim_set_rotation(bool is_portrait) {
    portrait = is_portrait;
    layout();
    ui_confirm_set_rotation(confirm, is_portrait);
}
