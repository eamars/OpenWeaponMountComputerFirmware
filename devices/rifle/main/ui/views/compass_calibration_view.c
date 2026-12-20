#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "app_cfg.h"
#include "app.h"
#include "bno085.h"
#include "buzzer.h"
#include "compass.h"
#include "compass_calibration_view.h"
#include "display_shape.h"
#include "low_power_mode.h"
#include "main_tileview.h"
#include "pmic_axp2101.h"
#include "sensor_config.h"
#include "system_config.h"
#include "value_editor.h"
#include "ui_theme.h"


#define TAG "CompassCalibration"

// The compass's calibration by the user (ADR-025; the boards in its mockups folder). On the bare unit, held in the
// hand: set down on a table or the ground for 3 s (the gyroscope's zero), judged by the sensor's own stability
// classifier, not by our threshold; then turned about 180 degrees and back about each of its three axes, as the BNO085's maker asks for the magnetometer (datasheet 1000-3927, figure 3-2). Held upright in rotation 0,
// screen towards you, the three turns are a steering wheel (about the screen's normal, the sensor's Z), tipping it
// over (about the screen's left-right axis, X) and a door (about its long axis, Y). Each is a full turn (ADR-026 step
// 9), so the screen faces the user again when it is done: the game rotation vector's turn about the move's axis is
// added up from one report to the next, either way round. The routine moves on by itself with a beep between moves,
// never during one: the beeper adds about 0.85 uT while it sounds (ADR-025 progress), so its field is not read either.
//
// After the three moves the field is judged once: the sensor's status 2 or more, its strength near the Earth's, and
// steady while it turned. A pass saves the sensor's calibration data (Save DCD) and keeps a record. A strong field
// warns and lets the user save it anyway; any other failure says why. A failure or Cancel saves nothing. The
// thresholds are placeholders until ADR-025 step 1 measures them; every judgement is logged.

#define CC_TIMER_MS 50
#define CC_STILL_S 3                    // the still step: how long on the table, hands off
#define CC_STABILITY_MS 100             // the sensor's stability classifier, while the routine runs
#define CC_TURN_DONE_DEG 330.0f         // a move is done this far round about its own axis (the other axes are the
                                        // hand's); the ring is full at 360
#define CC_SETTLED_STATUS 2             // the sensor's own accuracy, medium or better
#define CC_SETTLED_MIN_S 2              // the field judged over at least this long at that accuracy
#define CC_STEADY_SD_UT 5.0f            // steady: the strength's standard deviation over the moves (placeholder,
                                        // step 1; a good pass measured 2 to 3)
#define CC_EARTH_MIN_UT 20.0f           // the Earth's field is 25 to 65 uT; under this it is not settled
#define CC_CLEAR_MAX_UT 65.0f           // the gauge: Clear up to this (and from CC_EARTH_MIN_UT), Some to the next
#define CC_EARTH_MAX_UT 80.0f           // above this, with the sensor sure of itself: something magnetic is near
#define CC_GAUGE_MAX_UT 120.0f          // the gauge's bar ends here
#define CC_WATCH_MS 1000                // the first screen keeps the field reported this often
#define CC_BEEP_ON_MS 80
#define CC_BEEP_QUIET_MS 300            // the field is not read for this long after a beep starts
#define CC_LOG_EVERY 4                  // one log line every 4 ticks: 5 a second

#define CC_SCREEN_W 280                 // the routine runs in rotation 0
#define CC_SCREEN_H 456
#define CC_TEXT_SIDE_PX 20
#define CC_TITLE_Y 16
#define CC_CAPTION_Y 52
#define CC_PILLS_Y 80
#define CC_RING_Y 96
#define CC_RING_PX 150
#define CC_BODY_Y 254
#define CC_BODY_TOP_Y 84                // the body on a screen with no ring, over two buttons
#define CC_GAUGE_Y 88                   // the gauge under the caption, the body under it
#define CC_GAUGE_BODY_Y 146
#define CC_GAUGE_W 248
#define CC_GAUGE_X ((CC_SCREEN_W - CC_GAUGE_W) / 2)
#define CC_GAUGE_ROW_H 29
#define CC_GAUGE_BAR_Y 39
#define CC_GAUGE_BAR_H 8
#define CC_GAUGE_MARK_W 6
#define CC_GAUGE_MARK_H 16
#define CC_GAUGE_H 51
#define CC_RESULT_Y 110                 // Pass: the accuracy, then the gauge, then how steady
#define CC_PASS_GAUGE_Y 210
#define CC_SQUARE_PX UI_ACTION_PX       // Cancel and Save side by side
#define CC_BUTTON_H UI_ACTION_PX
#define CC_GAP UI_GAP_PX
#define CC_PILL_W 40
#define CC_PILL_H 8
#define CC_ARC_POINTS 24                // one of a pictogram's two arrows: 23 steps of 6 degrees
#define CC_ARC_STEP_DEG 6.0f

typedef enum {
    CC_INTRO = 0,
    CC_STILL,
    CC_MOVE_ROLL,
    CC_MOVE_TIP,
    CC_MOVE_TURN,
    CC_PASS,
    CC_WARN_STRONG,         // the field far stronger than the Earth's: Save anyway, Try again or Cancel
    CC_FAIL_SETTLE,
    CC_FAIL_UNSTEADY,
    CC_FAIL_RESTART,        // the sensor restarted during the turns: what it learnt is not saved
} cc_step_t;

typedef enum {
    PICTO_NONE = 0,
    PICTO_STILL,
    PICTO_ROLL,
    PICTO_TIP,
    PICTO_TURN,
    PICTO_COUNT,
} picto_t;

static const char * const step_names[] = {"intro", "still", "roll", "tip", "turn", "pass", "strong", "settle",
                                          "unsteady", "restart"};

lv_obj_t * last_tile_before_enter_compass_calibration = NULL;

// The screen
static lv_obj_t * title_label = NULL;
static lv_obj_t * caption_label = NULL;
static lv_obj_t * body_label = NULL;
static lv_obj_t * pills[3];
static lv_obj_t * ring = NULL;
static lv_obj_t * pictos[PICTO_COUNT];
static lv_obj_t * result_box = NULL;
static lv_obj_t * accuracy_value = NULL;
static lv_obj_t * spread_label = NULL;
static lv_obj_t * gauge = NULL;
static lv_obj_t * gauge_label = NULL;
static lv_obj_t * gauge_number = NULL;
static lv_obj_t * gauge_word = NULL;
static lv_obj_t * gauge_mark = NULL;
static lv_obj_t * save_button = NULL;
static lv_obj_t * primary_button = NULL;
static lv_obj_t * primary_label = NULL;
static lv_obj_t * secondary_button = NULL;
static lv_obj_t * secondary_label = NULL;
static lv_timer_t * cc_timer = NULL;
static lv_display_rotation_t rotation_before = LV_DISPLAY_ROTATION_0;

// The routine
static cc_step_t cc_step = CC_INTRO;
static bool routine_running = false;
static uint32_t last_report_count = 0;
static uint32_t tick = 0;
static float q_prev[4];                 // the last report's pose during a move
static bool have_prev = false;
static float turned_deg = 0;            // the move's turn about its axis so far, signed
static int64_t still_since_us = 0;    // on the table since; 0 while it is not
static uint8_t stability = STABILITY_CLASSIFIER_UNKNOWN;
static bool moved = false;
static int64_t quiet_until_us = 0;
static int64_t watched_at_us = 0;
static bool intro_on_charger = false;  // the first screen asks to unplug the charger
static int64_t routine_start_us = 0;
// The moves' field, read at the sensor's status CC_SETTLED_STATUS or better and not during a beep
static int field_count = 0;
static float field_sum = 0;
static float field_sq_sum = 0;
// Every reading, however sure the sensor is: near steel it never becomes sure, and the strength is what says why
static int all_count = 0;
static float all_sum = 0;
static float field_min = 0;
static float field_max = 0;
static uint8_t last_status = 0;
static float result_mean = 0;
static float result_sd = 0;


/*
----------------------------------------------------
Quaternions (real, i, j, k)
----------------------------------------------------
*/

// conj(a) * b: the turn from a to b, in a's (the unit's) frame
static void relative_turn(const float a[4], const float b[4], float r[4]) {
    const float aw = a[0], ax = -a[1], ay = -a[2], az = -a[3];
    r[0] = aw * b[0] - ax * b[1] - ay * b[2] - az * b[3];
    r[1] = aw * b[1] + ax * b[0] + ay * b[3] - az * b[2];
    r[2] = aw * b[2] - ax * b[3] + ay * b[0] + az * b[1];
    r[3] = aw * b[3] + ax * b[2] - ay * b[1] + az * b[0];
}


// The part of a turn about one of the unit's axes (0 X, 1 Y, 2 Z), degrees, -180 to 180 (its twist)
static float twist_deg(const float r[4], int axis) {
    float w = r[0];
    float v = r[1 + axis];
    if (w < 0) {
        w = -w;
        v = -v;
    }
    return 2.0f * atan2f(v, w) * 180.0f / (float) M_PI;
}


/*
----------------------------------------------------
The screen
----------------------------------------------------
*/

// On USB power: the current charging the unit bends the field near the compass several times over the Earth's
// (ADR-026 step 9), so the first screen asks to unplug it
static bool on_charger(void) {
#if USE_PMIC
    return pmic_get_status().is_usb_connected;
#else
    return false;
#endif
}


static void beep(void) {
    buzzer_run(CC_BEEP_ON_MS, 0, 1, false);
    quiet_until_us = esp_timer_get_time() + CC_BEEP_QUIET_MS * 1000;
}


static void show_picto(picto_t picto) {
    for (int i = 1; i < PICTO_COUNT; i++) {
        lv_obj_set_hidden(pictos[i], i != (int) picto);
    }
    lv_obj_set_hidden(ring, picto == PICTO_NONE);
}


static void show_pills(int now) {
    for (int i = 0; i < 3; i++) {
        lv_obj_set_hidden(pills[i], now < 0);
        const lv_color_t colour = i < now ? UI_COLOUR_ACCENT :
                                  i == now ? UI_COLOUR_TEXT : UI_COLOUR_TRACK;
        lv_obj_set_style_bg_color(pills[i], colour, LV_PART_MAIN);
    }
}


static void set_ring(int32_t value, lv_color_t colour) {
    lv_obj_set_style_arc_color(ring, colour, LV_PART_INDICATOR);
    lv_arc_set_value(ring, value);
}


// One button: the lower slot. Two: primary above, secondary below. With Save, the secondary (Cancel) and Save share
// the lower slot side by side, as a question's two answers
static void set_buttons(const char * primary, const char * secondary, bool save) {
    const int32_t lower_y = CC_SCREEN_H - DISPLAY_MARGIN_PX - CC_BUTTON_H;
    lv_obj_set_hidden(primary_button, primary == NULL);
    lv_obj_set_hidden(secondary_button, secondary == NULL);
    lv_obj_set_hidden(save_button, !save);
    if (primary != NULL) {
        lv_label_set_text(primary_label, primary);
        lv_obj_set_y(primary_button, secondary != NULL ? lower_y - CC_GAP - CC_BUTTON_H : lower_y);
    }
    if (secondary != NULL) {
        lv_label_set_text(secondary_label, secondary);
        lv_obj_set_width(secondary_button, save ? CC_SQUARE_PX : CC_SCREEN_W - 2 * DISPLAY_MARGIN_PX);
        lv_obj_set_style_text_font(secondary_label, save ? &lv_font_montserrat_28 : &lv_font_montserrat_32,
                                   LV_PART_MAIN);
    }
}


// The gauge's reading: its number, its word in its colour, the mark on the bar
static void set_gauge(float ut) {
    const bool clear = ut >= CC_EARTH_MIN_UT && ut <= CC_CLEAR_MAX_UT;
    const bool strong = ut > CC_EARTH_MAX_UT;
    lv_label_set_text_fmt(gauge_number, "%d uT", (int) lroundf(ut));
    lv_label_set_text(gauge_word, strong ? "Strong" : clear ? "Clear" : "Some");
    lv_obj_set_style_text_color(gauge_word, strong ? UI_COLOUR_FAIL : clear ? UI_COLOUR_PASS : UI_COLOUR_WARN,
                                LV_PART_MAIN);
    const float at = fminf(fmaxf(ut, 0.0f), CC_GAUGE_MAX_UT - 2.0f) / CC_GAUGE_MAX_UT;
    lv_obj_set_x(gauge_mark, (int32_t) lroundf(at * CC_GAUGE_W) - CC_GAUGE_MARK_W / 2);
}


// The gauge at `y`, or hidden (y < 0)
static void show_gauge(int32_t y, const char * label, float ut) {
    lv_obj_set_hidden(gauge, y < 0);
    if (y >= 0) {
        lv_obj_set_y(gauge, y);
        lv_label_set_text(gauge_label, label);
        set_gauge(ut);
    }
}


// The body with its first words in the text colour, the rest grey, as boards 2.2 and 2.3 draw them
static void set_body_lead(const char * lead, const char * rest) {
    lv_label_set_text_fmt(body_label, "#%06lx %s# %s", (unsigned long) ui_palette->text, lead, rest);
}


static void set_caption(const char * text, bool orange) {
    lv_obj_set_hidden(caption_label, text == NULL);
    if (text != NULL) {
        lv_label_set_text(caption_label, text);
        lv_obj_set_style_text_color(caption_label, orange ? UI_COLOUR_ACCENT :
                                    UI_COLOUR_CAPTION, LV_PART_MAIN);
    }
}


static void show_step(cc_step_t step) {
    cc_step = step;
    lv_obj_set_style_text_color(title_label, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_obj_set_hidden(result_box, true);
    show_gauge(-1, NULL, 0);
    lv_obj_set_y(body_label, CC_BODY_Y);

    switch (step) {
    case CC_INTRO: {
        const compass_record_t rec = compass_record();
        lv_label_set_text(title_label, "Compass");
        intro_on_charger = on_charger();
        if (intro_on_charger) {
            set_caption("On the charger", true);
            set_body_lead("Unplug the charger.", "Its current bends the field.");
            lv_obj_set_y(body_label, CC_BODY_TOP_Y);
        }
        else if (rec.calibrated) {
            // Calibrated before: the field where it stands, live (the timer). Before a calibration it would read the
            // unit's own magnet, about three times the Earth's (ADR-025), so no gauge then
            char caption[40];
            snprintf(caption, sizeof(caption), "Calibrated, %d uT", (int) lroundf(rec.field_ut));
            set_caption(caption, false);
            float field[3];
            float strength = 0;
            uint8_t status = 0;
            compass_watch();
            watched_at_us = esp_timer_get_time();
            compass_field(field, &strength, &status);
            show_gauge(CC_GAUGE_Y, "Field here", strength);
            set_body_lead("Outdoors,", "off the rifle.");
            lv_obj_set_y(body_label, CC_GAUGE_BODY_Y);
        }
        else {
            set_caption("Not calibrated", true);
            set_body_lead("Off the rifle, outdoors,", "away from steel. Phone and keys in another pocket.");
            lv_obj_set_y(body_label, CC_BODY_TOP_Y);
        }
        show_pills(-1);
        show_picto(PICTO_NONE);
        set_buttons("Start", "Cancel", false);
        break;
    }
    case CC_STILL:
        lv_label_set_text(title_label, "Set it down");
        set_caption("Still", false);
        if (moved) {
            set_body_lead("It moved.", "Hands off until it beeps.");
        }
        else {
            lv_label_set_text(body_label, "On a table or the ground. Hands off until it beeps.");
        }
        show_pills(-1);
        show_picto(PICTO_STILL);
        set_ring(0, UI_COLOUR_ACCENT);
        set_buttons(NULL, "Cancel", false);
        break;
    case CC_MOVE_ROLL:
    case CC_MOVE_TIP:
    case CC_MOVE_TURN: {
        static const char * const titles[] = {"Steering wheel", "Somersault", "Revolving door"};
        static const char * const bodies[] = {
            "All the way round, like a steering wheel. It beeps when done.",
            "Top away, all the way over and round. It beeps when done.",
            "All the way round, like a revolving door. It beeps when done.",
        };
        static const char * const counts[] = {"1 of 3", "2 of 3", "3 of 3"};
        const int move = step - CC_MOVE_ROLL;
        lv_label_set_text(title_label, titles[move]);
        set_caption(counts[move], false);
        lv_label_set_text(body_label, bodies[move]);
        show_pills(move);
        show_picto((picto_t) (PICTO_ROLL + move));
        set_ring(0, UI_COLOUR_ACCENT);
        set_buttons(NULL, "Cancel", false);
        break;
    }
    case CC_PASS:
        lv_label_set_text(title_label, "Pass");
        lv_obj_set_style_text_color(title_label, UI_COLOUR_PASS, LV_PART_MAIN);
        set_caption("Saved", false);
        lv_label_set_text(accuracy_value, compass_accuracy_name(last_status));
        lv_label_set_text_fmt(spread_label, "steady to %.1f uT", (double) result_sd);
        lv_obj_set_hidden(result_box, false);
        show_gauge(CC_PASS_GAUGE_Y, "Field", result_mean);
        lv_label_set_text(body_label, "");
        show_pills(-1);
        show_picto(PICTO_NONE);
        set_buttons("Done", NULL, false);
        break;
    case CC_WARN_STRONG:
        lv_label_set_text(title_label, "Strong field");
        lv_obj_set_style_text_color(title_label, UI_COLOUR_WARN, LV_PART_MAIN);
        set_caption("Not saved yet", false);
        show_gauge(CC_GAUGE_Y, "Field", result_mean);
        set_body_lead("Move away", "from metal.");
        lv_obj_set_y(body_label, CC_GAUGE_BODY_Y);
        show_pills(-1);
        show_picto(PICTO_NONE);
        set_buttons("Try again", "Cancel", true);
        break;
    case CC_FAIL_SETTLE:
    case CC_FAIL_UNSTEADY:
    case CC_FAIL_RESTART:
        lv_label_set_text(title_label, step == CC_FAIL_UNSTEADY ? "Not steady" :
                                       step == CC_FAIL_RESTART ? "Sensor restarted" : "Did not settle");
        lv_obj_set_style_text_color(title_label, UI_COLOUR_FAIL, LV_PART_MAIN);
        // A restart may cut the sensor's save in half, so what it holds then is not known
        set_caption(step == CC_FAIL_RESTART ? "Not saved" : "Old calibration kept", false);
        if (step == CC_FAIL_UNSTEADY) {
            set_body_lead("The field changed", "as it turned. Move away from metal.");
        }
        else if (step == CC_FAIL_RESTART) {
            lv_label_set_text(body_label, "It restarted before the pass was saved. Try again.");
        }
        else {
            set_body_lead("Turn it all the way round", "each time, a little slower.");
        }
        lv_obj_set_y(body_label, CC_BODY_TOP_Y);
        show_pills(-1);
        show_picto(PICTO_NONE);
        set_buttons("Try again", "Cancel", false);
        break;
    }
}


/*
----------------------------------------------------
The steps, one game rotation vector report at a time
----------------------------------------------------
*/

static void field_reset(void) {
    field_count = 0;
    field_sum = 0;
    field_sq_sum = 0;
    all_count = 0;
    all_sum = 0;
    field_min = 0;
    field_max = 0;
}


static void start_still(void) {
    moved = false;
    still_since_us = 0;
    last_report_count = 0;
    field_reset();
    show_step(CC_STILL);
}


// Start, and Try again after a strong field: there the routine still runs, and its learning, stopped at the
// judgement, starts again
static void begin_routine(void) {
    if (!routine_running) {
        routine_start_us = esp_timer_get_time();
    }
    compass_routine_begin();
    routine_running = true;
    start_still();
}


// False when a pass could not be saved: the sensor restarted during the routine, or while it saved
static bool end_routine(bool save) {
    esp_err_t ret = ESP_OK;
    if (routine_running) {
        ret = compass_routine_end(save, result_mean);
        routine_running = false;
    }
    return !(save && ret != ESP_OK);
}


// The field, once per tick: kept for the round's judgement when the sensor is sure of it and no beep sounds
static void sample_field(float * strength, uint8_t * status) {
    float field[3];
    *strength = 0;
    *status = 0;
    if (!compass_field(field, strength, status)) {
        return;
    }
    last_status = *status;
    if (esp_timer_get_time() < quiet_until_us) {
        return;
    }
    all_sum += *strength;
    all_count++;
    if (*status < CC_SETTLED_STATUS) {
        return;
    }
    if (field_count == 0) {
        field_min = *strength;
        field_max = *strength;
    }
    field_min = fminf(field_min, *strength);
    field_max = fmaxf(field_max, *strength);
    field_sum += *strength;
    field_sq_sum += *strength * *strength;
    field_count++;
}


// After the third move, once: a pass, a strong field (the user may save it anyway), or a failure that says why
static void judge(void) {
    const int min_count = CC_SETTLED_MIN_S * 1000 / CC_TIMER_MS;
    result_mean = field_count > 0 ? field_sum / (float) field_count : 0;
    const float variance = field_count > 0 ? field_sq_sum / (float) field_count - result_mean * result_mean : 0;
    result_sd = sqrtf(fmaxf(0.0f, variance));
    const bool settled = last_status >= CC_SETTLED_STATUS && field_count >= min_count &&
                         result_mean >= CC_EARTH_MIN_UT;
    // The strength first, from every reading: a strong field keeps the sensor unsure, so judged on the sure readings
    // alone it would read as not settled and blame the turning (ADR-026 step 9, the owner's run near steel)
    const float all_mean = all_count > 0 ? all_sum / (float) all_count : 0;
    const bool strong = all_count >= min_count && all_mean > CC_EARTH_MAX_UT;
    const bool steady = result_sd < CC_STEADY_SD_UT;
    const cc_step_t verdict = strong ? CC_WARN_STRONG : !settled ? CC_FAIL_SETTLE :
                              !steady ? CC_FAIL_UNSTEADY : CC_PASS;
    ESP_LOGI(TAG, "judged status=%u n=%d mean=%.1f min=%.1f max=%.1f sd=%.1f all_n=%d all_mean=%.1f t=%" PRId64
             " -> %s", last_status, field_count, (double) result_mean, (double) field_min, (double) field_max,
             (double) result_sd, all_count, (double) all_mean, (esp_timer_get_time() - routine_start_us) / 1000,
             step_names[verdict]);
    if (strong) {
        result_mean = all_mean;     // shown on the gauge, and kept in the record if the user saves it
    }

    if (verdict == CC_PASS) {
        show_step(end_routine(true) ? CC_PASS : CC_FAIL_RESTART);
    }
    else if (verdict == CC_WARN_STRONG) {
        // The routine waits for the user's answer (Save, Try again or Cancel), learning nothing meanwhile: a Save
        // keeps what was judged
        ESP_ERROR_CHECK_WITHOUT_ABORT(compass_routine_stop_learning());
        show_step(CC_WARN_STRONG);
    }
    else {
        end_routine(false);
        show_step(verdict);
    }
}


// The first screen follows the charger, plugged or not; on a unit calibrated before, its gauge follows the field
// where it stands
static void update_intro(void) {
    if (on_charger() != intro_on_charger) {
        show_step(CC_INTRO);
        return;
    }
    if (lv_obj_is_hidden(gauge)) {
        return;
    }
    const int64_t now_us = esp_timer_get_time();
    if (now_us - watched_at_us >= CC_WATCH_MS * 1000LL) {
        compass_watch();
        watched_at_us = now_us;
    }
    float field[3];
    float strength = 0;
    uint8_t status = 0;
    if (compass_field(field, &strength, &status)) {
        set_gauge(strength);
    }
}


static void cc_timer_cb(lv_timer_t * timer) {
    if (routine_running && !compass_routine_running()) {
        // The unit idled during the routine, which ended it (compass_idle): back to the first screen
        routine_running = false;
        show_step(CC_INTRO);
        return;
    }
    if (cc_step == CC_INTRO) {
        update_intro();
        return;
    }
    if (cc_step < CC_STILL || cc_step > CC_MOVE_TURN) {
        return;
    }
    float q[4];
    const uint32_t count = bno085_get_game_rotation_quaternion(bno085_dev, q);
    if (count == last_report_count) {
        return;  // no new report
    }
    last_report_count = count;
    float strength = 0;
    uint8_t status = 0;
    sample_field(&strength, &status);
    const int64_t now_us = esp_timer_get_time();

    uint8_t classification;
    if (bno085_wait_for_stability_classification_report(bno085_dev, &classification, false) == ESP_OK &&
        classification != stability) {
        ESP_LOGI(TAG, "stability=%u t=%" PRId64, classification, (now_us - routine_start_us) / 1000);
        stability = classification;
    }

    if (cc_step == CC_STILL) {
        if (stability != STABILITY_CLASSIFIER_ON_TABLE) {
            // Not on a table (in a hand, however steady, should not be): the count waits
            if (still_since_us != 0 && now_us - still_since_us > 300 * 1000 && !moved) {
                moved = true;
                show_step(CC_STILL);
            }
            still_since_us = 0;
            set_ring(0, UI_COLOUR_ACCENT);
            return;
        }
        if (still_since_us == 0) {
            still_since_us = now_us;
        }
        const int64_t still_us = now_us - still_since_us;
        set_ring((int32_t) (still_us * 100 / (CC_STILL_S * 1000000LL)), UI_COLOUR_ACCENT);
        if (still_us >= CC_STILL_S * 1000000LL) {
            ESP_LOGI(TAG, "still t=%" PRId64, (now_us - routine_start_us) / 1000);
            beep();
            have_prev = false;
            turned_deg = 0;
            show_step(CC_MOVE_ROLL);
        }
        return;
    }

    // A move: about the screen's normal (Z), its left-right axis (X), its long axis (Y). Its turn about that axis is
    // added up report by report, so a pause or a change of grip keeps the count and turning back takes it off
    static const int axes[] = {2, 0, 1};
    const int move = cc_step - CC_MOVE_ROLL;
    if (!have_prev) {
        memcpy(q_prev, q, sizeof(q_prev));
        have_prev = true;
        return;
    }
    float r[4];
    relative_turn(q_prev, q, r);
    turned_deg += twist_deg(r, axes[move]);
    memcpy(q_prev, q, sizeof(q_prev));
    const float turned = fabsf(turned_deg);
    if ((tick++ % CC_LOG_EVERY) == 0) {
        ESP_LOGI(TAG, "cc t=%" PRId64 " step=%s turned=%.0f m=%.1f mst=%u", (now_us - routine_start_us) / 1000,
                 step_names[cc_step], (double) turned_deg, (double) strength, status);
    }
    set_ring((int32_t) fminf(100.0f, turned * 100.0f / 360.0f), UI_COLOUR_ACCENT);
    if (turned < CC_TURN_DONE_DEG) {
        return;
    }
    ESP_LOGI(TAG, "move=%s done t=%" PRId64, step_names[cc_step], (now_us - routine_start_us) / 1000);
    beep();
    have_prev = false;
    turned_deg = 0;
    if (cc_step == CC_MOVE_TURN) {
        judge();
    }
    else {
        show_step((cc_step_t) (cc_step + 1));
    }
}


/*
----------------------------------------------------
Buttons, entry and exit
----------------------------------------------------
*/

static void leave_compass_calibration(void) {
    lv_obj_t * back = last_tile_before_enter_compass_calibration != NULL ?
                      last_tile_before_enter_compass_calibration : default_tile;
    main_tileview_jump_to(back);
}


// Start; Try again (after a strong field the routine is still running: it starts again at the still step); Done
static void primary_clicked_cb(lv_event_t * e) {
    if (cc_step == CC_PASS) {
        leave_compass_calibration();
        return;
    }
    begin_routine();
}


// Cancel: nothing saved
static void secondary_clicked_cb(lv_event_t * e) {
    ESP_LOGI(TAG, "Cancelled at %s", step_names[cc_step]);
    end_routine(false);
    leave_compass_calibration();
}


// Save on a strong field: kept anyway, with the field it read. The Compass page then shows it
static void save_clicked_cb(lv_event_t * e) {
    ESP_LOGI(TAG, "Saved anyway: %.1f uT", (double) result_mean);
    if (end_routine(true)) {
        leave_compass_calibration();
    }
    else {
        show_step(CC_FAIL_RESTART);
    }
}


void enter_compass_calibration_mode(bool enable) {
    ESP_LOGI(TAG, "Compass calibration %s", enable ? "entered" : "left");

    // The unit idles here as on any screen: the moves count as use, and an idle during the routine ends it
    // (compass_idle). Left on this screen it still idles and switches itself off
    if (enable) {
        rotation_before = system_config.rotation;
        system_config_set_rotation(LV_DISPLAY_ROTATION_0);  // RAM only: the moves are told for the unit held upright
        bno085_enable_game_rotation_vector_report(bno085_dev, SENSOR_GAME_ROTATION_VECTOR_REPORT_PERIOD_MS);
        bno085_enable_stability_classification_report(bno085_dev, CC_STABILITY_MS);
        stability = STABILITY_CLASSIFIER_UNKNOWN;
        last_report_count = 0;
        show_step(CC_INTRO);
        if (cc_timer == NULL) {
            cc_timer = lv_timer_create(cc_timer_cb, CC_TIMER_MS, NULL);
        }
    }
    else {
        if (cc_timer != NULL) {
            lv_timer_delete(cc_timer);
            cc_timer = NULL;
        }
        end_routine(false);  // left in the middle (Cancel, or anything else): nothing saved
        bno085_enable_stability_classification_report(bno085_dev, 0);
        if (!sensor_config.enable_game_rotation_vector_report) {
            bno085_enable_game_rotation_vector_report(bno085_dev, 0);
        }
        system_config_set_rotation(rotation_before);
    }
}


/*
----------------------------------------------------
Building the screen
----------------------------------------------------
*/

static lv_obj_t * create_button(lv_obj_t * parent, ui_look_t look, lv_obj_t ** label, lv_event_cb_t cb) {
    lv_obj_t * button = ui_button_create(parent, look);
    lv_obj_set_size(button, CC_SCREEN_W - 2 * DISPLAY_MARGIN_PX, CC_BUTTON_H);
    *label = ui_label_create(button, &lv_font_montserrat_32);
    lv_obj_add_event_cb(button, cb, LV_EVENT_SHORT_CLICKED, NULL);
    return button;
}


static lv_obj_t * create_text(lv_obj_t * parent, int32_t y, const lv_font_t * font, lv_color_t colour) {
    lv_obj_t * label = lv_label_create(parent);
    lv_obj_set_width(label, CC_SCREEN_W - 2 * CC_TEXT_SIDE_PX);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, colour, LV_PART_MAIN);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_pos(label, CC_TEXT_SIDE_PX, y);
    return label;
}


// The pictograms' lines: the points stay for the line's life
static lv_point_precise_t arc_points[3][2][CC_ARC_POINTS];
static lv_point_precise_t head_points[3][2][3];
static lv_point_precise_t axis_points[2][2];
static lv_point_precise_t still_points[3][5];

#define PICTO_C (CC_RING_PX / 2)

static lv_obj_t * create_line(lv_obj_t * parent, const lv_point_precise_t * points, uint32_t count, int32_t width,
                              lv_color_t colour) {
    lv_obj_t * line = lv_line_create(parent);
    lv_line_set_points(line, points, count);
    lv_obj_set_style_line_width(line, width, LV_PART_MAIN);
    lv_obj_set_style_line_color(line, colour, LV_PART_MAIN);
    lv_obj_set_style_line_rounded(line, true, LV_PART_MAIN);
    lv_obj_set_pos(line, 0, 0);
    return line;
}


// The unit, `dx`, `dy` from the pictogram's centre: the unit and its arrows together are centred
static void create_unit(lv_obj_t * parent, int32_t dx, int32_t dy) {
    lv_obj_t * unit = lv_obj_create(parent);
    lv_obj_remove_style_all(unit);
    lv_obj_set_size(unit, 28, 46);
    lv_obj_set_style_radius(unit, 7, LV_PART_MAIN);
    lv_obj_set_style_bg_color(unit, UI_COLOUR_SURFACE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(unit, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(unit, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_obj_set_style_border_width(unit, 2, LV_PART_MAIN);
    lv_obj_align(unit, LV_ALIGN_CENTER, dx, dy);
    lv_obj_t * mark = lv_obj_create(unit);
    lv_obj_remove_style_all(mark);
    lv_obj_set_size(mark, 14, 4);
    lv_obj_set_style_radius(mark, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(mark, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_center(mark);
}


// Two arrows chasing each other round an ellipse centred `cx`, `cy` from the pictogram's centre (screen angles, y
// down), each starting half a turn from the other: keep turning, one way, all the way round (board 2.3)
static void create_cycle(lv_obj_t * parent, int index, float cx, float cy, float rx, float ry, float start_deg,
                         int32_t width) {
    const lv_color_t orange = UI_COLOUR_ACCENT;
    for (int half = 0; half < 2; half++) {
        lv_point_precise_t * arc = arc_points[index][half];
        for (int i = 0; i < CC_ARC_POINTS; i++) {
            const float t = (start_deg + 180.0f * (float) half + CC_ARC_STEP_DEG * (float) i) * (float) M_PI / 180.0f;
            arc[i].x = PICTO_C + cx + rx * cosf(t);
            arc[i].y = PICTO_C + cy + ry * sinf(t);
        }
        create_line(parent, arc, CC_ARC_POINTS, width, orange);
        // The head points back along the arc, from its tip
        const lv_point_precise_t tip = arc[CC_ARC_POINTS - 1];
        const lv_point_precise_t prev = arc[CC_ARC_POINTS - 3];
        const float bx = (float) (prev.x - tip.x);
        const float by = (float) (prev.y - tip.y);
        const float n = sqrtf(bx * bx + by * by);
        const float ux = bx / n;
        const float uy = by / n;
        const float c = cosf(0.6f);
        const float s = sinf(0.6f);
        const float len = 2.0f * (float) width;
        lv_point_precise_t * head = head_points[index][half];
        head[0].x = tip.x + len * (ux * c - uy * s);
        head[0].y = tip.y + len * (ux * s + uy * c);
        head[1] = tip;
        head[2].x = tip.x + len * (ux * c + uy * s);
        head[2].y = tip.y + len * (-ux * s + uy * c);
        create_line(parent, head, 3, width, orange);
    }
}


// The move's axis, dashed: from `from` to `to` along it, from the pictogram's centre
static lv_obj_t * create_axis(lv_obj_t * parent, int index, bool vertical, int32_t from, int32_t to) {
    axis_points[index][0].x = vertical ? PICTO_C : PICTO_C + from;
    axis_points[index][0].y = vertical ? PICTO_C + from : PICTO_C;
    axis_points[index][1].x = vertical ? PICTO_C : PICTO_C + to;
    axis_points[index][1].y = vertical ? PICTO_C + to : PICTO_C;
    lv_obj_t * line = create_line(parent, axis_points[index], 2, 2, UI_COLOUR_DIM);
    lv_obj_set_style_line_dash_width(line, 4, LV_PART_MAIN);
    lv_obj_set_style_line_dash_gap(line, 5, LV_PART_MAIN);
    lv_obj_set_style_line_rounded(line, false, LV_PART_MAIN);
    return line;
}


static lv_obj_t * create_picto_layer(lv_obj_t * parent) {
    lv_obj_t * layer = lv_obj_create(parent);
    lv_obj_remove_style_all(layer);
    lv_obj_set_size(layer, CC_RING_PX, CC_RING_PX);
    lv_obj_set_pos(layer, (CC_SCREEN_W - CC_RING_PX) / 2, CC_RING_Y);
    lv_obj_set_clickable(layer, false);
    lv_obj_set_scrollable(layer, false);
    return layer;
}


static void create_pictos(lv_obj_t * screen) {
    pictos[PICTO_NONE] = NULL;

    // Set down: the unit lying on a table
    pictos[PICTO_STILL] = create_picto_layer(screen);
    static const float still[3][5][2] = {
        {{-52, 22}, {52, 22}},
        {{-42, 19}, {-22, -1}, {42, -1}, {22, 19}, {-42, 19}},
        {{-4, 9}, {10, 9}},
    };
    static const uint32_t still_count[] = {2, 5, 2};
    for (int l = 0; l < 3; l++) {
        for (uint32_t i = 0; i < still_count[l]; i++) {
            still_points[l][i].x = PICTO_C + still[l][i][0];
            still_points[l][i].y = PICTO_C + still[l][i][1];
        }
    }
    create_line(pictos[PICTO_STILL], still_points[0], 2, 3, UI_COLOUR_DIM);
    create_line(pictos[PICTO_STILL], still_points[1], 5, 3, UI_COLOUR_TEXT);
    create_line(pictos[PICTO_STILL], still_points[2], 2, 4, UI_COLOUR_ACCENT);

    // A steering wheel, about the screen's normal, which points at the user: the arrows round the unit
    pictos[PICTO_ROLL] = create_picto_layer(screen);
    create_unit(pictos[PICTO_ROLL], 0, 0);
    create_cycle(pictos[PICTO_ROLL], 0, 0, 0, 37, 37, -60, 4);

    // A somersault, about the left-right axis: the arrows on the axis, beside the unit
    pictos[PICTO_TIP] = create_picto_layer(screen);
    create_axis(pictos[PICTO_TIP], 0, false, -53, 44);
    create_unit(pictos[PICTO_TIP], -15, 0);
    create_cycle(pictos[PICTO_TIP], 1, 22, 0, 10, 22, -110, 3);

    // A revolving door, about the long axis: the arrows on the axis, under the unit
    pictos[PICTO_TURN] = create_picto_layer(screen);
    create_axis(pictos[PICTO_TURN], 1, true, -53, 44);
    create_unit(pictos[PICTO_TURN], 0, -11);
    create_cycle(pictos[PICTO_TURN], 2, 0, 26, 26, 8, 160, 3);
}


// The field gauge (boards 2.2 and 2.4): a label and the number in uT, the word (Clear, Some, Strong) at the right, a
// bar of the Earth's range under them, a white mark where the field reads
static void create_gauge(lv_obj_t * screen) {
    gauge = lv_obj_create(screen);
    lv_obj_remove_style_all(gauge);
    lv_obj_set_size(gauge, CC_GAUGE_W, CC_GAUGE_H);
    lv_obj_set_pos(gauge, CC_GAUGE_X, CC_GAUGE_Y);
    lv_obj_set_scrollable(gauge, false);
    lv_obj_set_clickable(gauge, false);

    lv_obj_t * row = lv_obj_create(gauge);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, CC_GAUGE_ROW_H);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(row, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(row, 2, LV_PART_MAIN);
    gauge_label = ui_label_create(row, &lv_font_montserrat_20);
    lv_obj_set_style_text_color(gauge_label, UI_COLOUR_CAPTION, LV_PART_MAIN);
    gauge_number = ui_label_create(row, &lv_font_montserrat_18);
    lv_obj_set_style_text_color(gauge_number, UI_COLOUR_CAPTION, LV_PART_MAIN);
    gauge_word = ui_label_create(gauge, &lv_font_montserrat_24);
    lv_obj_align(gauge_word, LV_ALIGN_TOP_RIGHT, 0, 0);

    // The bar: amber under the Earth's range, green across it, amber to the strong field, red beyond
    lv_obj_t * bar = lv_obj_create(gauge);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, CC_GAUGE_W, CC_GAUGE_BAR_H);
    lv_obj_set_pos(bar, 0, CC_GAUGE_BAR_Y);
    lv_obj_set_style_radius(bar, CC_GAUGE_BAR_H / 2, LV_PART_MAIN);
    lv_obj_set_style_clip_corner(bar, true, LV_PART_MAIN);
    const float edges[] = {0, CC_EARTH_MIN_UT, CC_CLEAR_MAX_UT, CC_EARTH_MAX_UT, CC_GAUGE_MAX_UT};
    const lv_color_t colours[] = {UI_COLOUR_WARN, UI_COLOUR_PASS, UI_COLOUR_WARN, UI_COLOUR_FAIL};
    for (int i = 0; i < 4; i++) {
        const int32_t x0 = (int32_t) lroundf(edges[i] / CC_GAUGE_MAX_UT * CC_GAUGE_W);
        const int32_t x1 = (int32_t) lroundf(edges[i + 1] / CC_GAUGE_MAX_UT * CC_GAUGE_W);
        lv_obj_t * zone = lv_obj_create(bar);
        lv_obj_remove_style_all(zone);
        lv_obj_set_size(zone, x1 - x0, CC_GAUGE_BAR_H);
        lv_obj_set_pos(zone, x0, 0);
        lv_obj_set_style_bg_color(zone, colours[i], LV_PART_MAIN);
        lv_obj_set_style_bg_opa(zone, LV_OPA_80, LV_PART_MAIN);
    }

    gauge_mark = lv_obj_create(gauge);
    lv_obj_remove_style_all(gauge_mark);
    lv_obj_set_size(gauge_mark, CC_GAUGE_MARK_W, CC_GAUGE_MARK_H);
    lv_obj_set_y(gauge_mark, CC_GAUGE_BAR_Y - (CC_GAUGE_MARK_H - CC_GAUGE_BAR_H) / 2);
    lv_obj_set_style_radius(gauge_mark, CC_GAUGE_MARK_W / 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(gauge_mark, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(gauge_mark, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_outline_color(gauge_mark, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_outline_width(gauge_mark, 2, LV_PART_MAIN);
    lv_obj_set_style_outline_opa(gauge_mark, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_hidden(gauge, true);
}


void create_compass_calibration_view(lv_obj_t * parent) {
    lv_obj_t * screen = lv_obj_create(parent);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_scrollable(screen, false);

    const lv_color_t grey = UI_COLOUR_CAPTION;
    title_label = create_text(screen, CC_TITLE_Y, &lv_font_montserrat_28, UI_COLOUR_TEXT);
    caption_label = create_text(screen, CC_CAPTION_Y, &lv_font_montserrat_20, grey);
    body_label = create_text(screen, CC_BODY_Y, &lv_font_montserrat_20, grey);
    lv_label_set_recolor(body_label, true);     // set_body_lead's white words

    // The moves: one pill each, orange when done, white for the one now
    const int32_t pills_x = (CC_SCREEN_W - 3 * CC_PILL_W - 2 * 8) / 2;
    for (int i = 0; i < 3; i++) {
        pills[i] = lv_obj_create(screen);
        lv_obj_remove_style_all(pills[i]);
        lv_obj_set_size(pills[i], CC_PILL_W, CC_PILL_H);
        lv_obj_set_pos(pills[i], pills_x + i * (CC_PILL_W + 8), CC_PILLS_Y);
        lv_obj_set_style_radius(pills[i], CC_PILL_H / 2, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(pills[i], LV_OPA_COVER, LV_PART_MAIN);
    }

    // The ring, as the factory routine's: orange, filling while still and as it turns (full at a whole turn)
    ring = lv_arc_create(screen);
    lv_obj_set_size(ring, CC_RING_PX, CC_RING_PX);
    lv_obj_set_pos(ring, (CC_SCREEN_W - CC_RING_PX) / 2, CC_RING_Y);
    lv_arc_set_range(ring, 0, 100);
    lv_arc_set_bg_angles(ring, 0, 360);
    lv_arc_set_rotation(ring, 270);
    lv_obj_set_clickable(ring, false);
    lv_obj_set_style_arc_width(ring, 11, LV_PART_MAIN);
    lv_obj_set_style_arc_width(ring, 11, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(ring, UI_COLOUR_TRACK, LV_PART_MAIN);
    lv_obj_set_style_opa(ring, LV_OPA_TRANSP, LV_PART_KNOB);
    create_pictos(screen);

    // The pass: the accuracy reached; the field is the gauge, then how steady it was
    result_box = lv_obj_create(screen);
    lv_obj_remove_style_all(result_box);
    lv_obj_set_size(result_box, CC_SCREEN_W, 190);
    lv_obj_set_pos(result_box, 0, CC_RESULT_Y);
    lv_obj_t * accuracy_caption = create_text(result_box, 0, &lv_font_montserrat_20, grey);
    lv_label_set_text(accuracy_caption, "Accuracy");
    accuracy_value = create_text(result_box, 26, &lv_font_montserrat_40, UI_COLOUR_TEXT);
    spread_label = create_text(result_box, CC_PASS_GAUGE_Y - CC_RESULT_Y + CC_GAUGE_H + 6, &lv_font_montserrat_20,
                               grey);
    lv_obj_set_width(spread_label, CC_GAUGE_W);
    lv_obj_set_x(spread_label, CC_GAUGE_X);
    lv_obj_set_style_text_align(spread_label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
    create_gauge(screen);

    const int32_t lower_y = CC_SCREEN_H - DISPLAY_MARGIN_PX - CC_BUTTON_H;
    primary_button = create_button(screen, UI_LOOK_ACTION, &primary_label,
                                   primary_clicked_cb);
    lv_obj_set_pos(primary_button, DISPLAY_MARGIN_PX, lower_y - CC_GAP - CC_BUTTON_H);
    secondary_button = create_button(screen, UI_LOOK_NEUTRAL, &secondary_label,
                                     secondary_clicked_cb);
    lv_obj_set_pos(secondary_button, DISPLAY_MARGIN_PX, lower_y);
    lv_obj_t * save_label = NULL;
    save_button = create_button(screen, UI_LOOK_DANGER, &save_label, save_clicked_cb);
    lv_obj_set_size(save_button, CC_SQUARE_PX, CC_BUTTON_H);
    lv_obj_set_pos(save_button, CC_SCREEN_W - DISPLAY_MARGIN_PX - CC_SQUARE_PX, lower_y);
    lv_obj_set_style_text_font(save_label, &lv_font_montserrat_28, LV_PART_MAIN);
    lv_label_set_text(save_label, "Save");

    show_step(CC_INTRO);
}
