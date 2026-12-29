/*
 * 35.33 The compass's calibration: the unit's routine, screens and words (its compass_calibration_view.c; ADR-025,
 * ADR-026, ADR-038) at the station's size. Set down for 3 s, then three full turns, each with a beep at its end; the page
 * follows them by itself (st_compass.h). Back leaves it, with nothing kept.
 */
#include <stdio.h>

#include "st_frame.h"
#include "st_kit.h"
#include "st_nav.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"

#define SIDE_X (ST_CONTENT_X + ST_LIST_W + ST_GAP)
#define SIDE_W (ST_CONTENT_W - ST_LIST_W - ST_GAP)
#define WORDS_Y (ST_BODY_Y + 96 + 2 * ST_GAP)

/* USB power bends the field near the compass several times over the Earth's (the unit's ADR-026, step 9) */
static bool on_charger(void) {
    const st_power_t p = st_platform_power();
    return p.known && !p.on_battery;
}

static bool turning(st_cal_step_t step) {
    return step >= ST_CAL_STILL && step <= ST_CAL_DOOR;
}

/* Made again at each step, and before the first as the charger or the field changes; the ring follows by itself */
static uint32_t cal_now(void) {
    const st_cal_t cal = st_platform_cal();
    const st_compass_t c = st_platform_compass();
    uint32_t now = (uint32_t)cal.step << 24 | (uint32_t)cal.moved << 23 | (uint32_t)c.fitted << 22;
    if (cal.step == ST_CAL_OFF) {
        now |= (uint32_t)on_charger() << 21 | (uint32_t)c.calibrated << 20 | ((uint32_t)c.field_ut & 0xFFFF);
    }
    return now;
}

static void start_tap(void *arg) {
    (void)arg;
    st_platform_cal_begin();                            /* the page follows it */
}

static void save_tap(void *arg) {
    (void)arg;
    st_platform_cal_save();
    st_nav_back();
}

static void done_tap(void *arg) {
    (void)arg;
    st_nav_back();
}

static void ring_step(lv_timer_t *t) {
    const st_cal_t cal = st_platform_cal();
    if (turning(cal.step)) {
        st_turn_percent(lv_timer_get_user_data(t), cal.percent);
    }
}

static void words(lv_obj_t *scr, const char *is) {
    st_text(scr, ST_CONTENT_X + 20, WORDS_Y, ST_CONTENT_W - 40, is, ST_VALUE, st_c->ink, LV_TEXT_ALIGN_LEFT, 0);
}

static void build_steps(lv_obj_t *scr, const st_cal_t *cal) {
    static const char *const TITLES[] = {"Set it down", "Steering wheel", "Somersault", "Revolving door"};
    static const char *const COUNTS[] = {"Still", "1 of 3", "2 of 3", "3 of 3"};
    static const char *const BODIES[] = {
        "On a table or the ground. Hands off until it beeps.",
        "All the way round, like a steering wheel. It beeps when done.",
        "Top away, all the way over and round. It beeps when done.",
        "All the way round, like a revolving door. It beeps when done.",
    };
    const int i = (int)cal->step - ST_CAL_STILL;
    st_frame(scr, TITLES[i], ST_FRAME_BACK);
    lv_obj_t *p = st_panel(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_W, ST_BODY_H);
    st_turn_picture(p, (st_turn_t)i, cal->percent);
    st_timer(p, ring_step, 100, p);
    st_text(scr, SIDE_X + 20, ST_BODY_Y + 160, SIDE_W - 40, COUNTS[i], ST_VALUE, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
    st_text(scr, SIDE_X + 20, ST_BODY_Y + 224, SIDE_W - 40,
            cal->step == ST_CAL_STILL && cal->moved ? "It moved. Hands off until it beeps." : BODIES[i], ST_HOLD, st_c->ink,
            LV_TEXT_ALIGN_LEFT, 0);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_nav_watch(scr, cal_now, 100);
    const st_cal_t cal = st_platform_cal();
    const st_compass_t c = st_platform_compass();
    char kept[32] = "Not calibrated", t[48];
    if (turning(cal.step)) {
        build_steps(scr, &cal);
        return;
    }
    if (c.calibrated) {
        snprintf(kept, sizeof kept, "Calibrated, %.0f \xc2\xb5T", c.calibrated_ut);
    }
    if (cal.step == ST_CAL_OFF) {
        const bool plugged = on_charger();
        st_frame(scr, "Compass", ST_FRAME_BACK);
        st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_W, plugged ? "On the charger" : "Compass", kept);
        if (c.calibrated && !plugged) {                 /* before that it reads the station's own iron: no gauge */
            st_field_gauge(scr, SIDE_X, ST_BODY_Y, SIDE_W, "Field here", c.field_ut);
        }
        words(scr, plugged ? "Unplug the charger." : c.calibrated ? "Outdoors, away from the rifle." :
              "Outdoors, away from the rifle and other steel. Phone and keys in another pocket.");
        if (c.fitted) {
            st_on_tap(st_action(scr, 0, 1, "Start", "about a minute", true), start_tap, NULL);
        }
        return;
    }
    const bool strong = cal.step == ST_CAL_STRONG, pass = cal.step == ST_CAL_PASS;
    st_frame(scr, pass ? "Pass" : strong ? "Strong field" : cal.step == ST_CAL_UNSTEADY ? "Not steady" :
             cal.step == ST_CAL_RESTARTED ? "Sensor restarted" : "Did not settle", ST_FRAME_BACK);
    if (pass || strong) {
        snprintf(t, sizeof t, "Field \xe2\x80\xa2 steady to %.1f \xc2\xb5T", (double)cal.cal.spread_ut);
        st_field_gauge(scr, SIDE_X, ST_BODY_Y, SIDE_W, pass ? t : "Field", (double)cal.cal.field_ut);
    }
    if (pass) {
        st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_W, "Accuracy", st_accuracy_name(c.accuracy));
        st_on_tap(st_action(scr, 0, 1, "Done", "saved", true), done_tap, NULL);
        return;
    }
    st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_W, "Compass", strong ? "Not saved yet" : c.calibrated ?
                 "Old calibration kept" : "Not calibrated");
    words(scr, strong ? "Move away from metal." :
          cal.step == ST_CAL_UNSTEADY ? "The field changed as it turned. Move away from metal." :
          cal.step == ST_CAL_RESTARTED ? "It restarted before it was done." :
          "Turn it all the way round each time, a little slower.");
    if (strong) {
        st_on_tap(st_action(scr, 0, 2, "Save", NULL, false), save_tap, NULL);
    }
    if (c.fitted) {
        st_on_tap(st_action(scr, strong ? 1 : 0, strong ? 2 : 1, "Try again", NULL, true), start_tap, NULL);
    }
}

/* Left on the way or answered: nothing more of it is kept */
static void left(void) {
    st_platform_cal_end();
}

const char *st_accuracy_name(int accuracy) {
    return accuracy >= 3 ? "High" : accuracy == 2 ? "Medium" : "Low";
}

const st_page_t st_page_compass = {.name = "compass", .build = build, .left = left};
