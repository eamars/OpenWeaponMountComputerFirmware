/*
 * 35.33 The compass's calibration: the unit's routine, screens and words (its compass_calibration_view.c; ADR-025,
 * ADR-026, ADR-038) at the station's size. Set down for 3 s, then three full turns, each with a beep at its end; then, its
 * own, stood where it is used and turned once more. The page follows them by itself (st_compass.h). Back leaves it, with nothing kept.
 */
#include <math.h>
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
    if (st_cal_runs(cal.step)) {
        st_turn_percent(lv_timer_get_user_data(t), cal.percent);
    }
}

static void words(lv_obj_t *scr, const char *is) {
    st_text(scr, ST_CONTENT_X + 20, WORDS_Y, ST_CONTENT_W - 40, is, ST_VALUE, st_c->ink, LV_TEXT_ALIGN_LEFT, 0);
}

/* Why it is not kept, and what to do about it */
static const char *why(const st_cal_t *cal, char *t, size_t len) {
    switch (cal->step) {
    case ST_CAL_STRONG: return "Move away from metal.";
    case ST_CAL_RESTARTED: return "It restarted before it was done.";
    case ST_CAL_WEAK:
        snprintf(t, len, "%.0f \xc2\xb5T, weaker than the Earth's own field. Move away from metal.", (double)cal->cal.field_ut);
        return t;
    case ST_CAL_UNSTEADY:
        if (cal->round_deg > 0) {
            snprintf(t, len, "Its bearings went %.0f\xc2\xb0 off as it turned (limit %.0f). Move away from metal.",
                     (double)cal->round_deg, (double)ST_COMPASS_ROUND_DEG);
            return t;
        }
        snprintf(t, len, "The field changed by %.1f \xc2\xb5T (limit %.1f) as it turned. Move away from metal.",
                 (double)cal->cal.spread_ut, (double)ST_COMPASS_STEADY_UT);
        return t;
    default:
        if (cal->dip_deg <= 0) {
            return "Turn it all the way round each time, a little slower.";
        }
        snprintf(t, len, "The compass and motion sensor disagree by %.0f\xc2\xb0. Try once more, slower. The same again is "
                 "a fault, not your turning.",
                 (double)cal->dip_deg);
        return t;
    }
}

static void build_steps(lv_obj_t *scr, const st_cal_t *cal) {
    static const char *const TITLES[] = {"Set it down", "Steering wheel", "Somersault", "Revolving door", "Stand it up",
                                         "Once more round"};
    static const st_turn_t TURNS[] = {ST_TURN_NONE, ST_TURN_WHEEL, ST_TURN_OVER, ST_TURN_DOOR, ST_TURN_STAND, ST_TURN_DOOR};
    static const char *const COUNTS[] = {"Still", "1 of 3", "2 of 3", "3 of 3", "Still", "The last"};
    static const char *const BODIES[] = {
        "On a table or the ground. Hands off until it beeps.",
        "All the way round, like a steering wheel. It beeps when done.",
        "Top away, all the way over and round. It beeps when done.",
        "All the way round, like a revolving door. It beeps when done.",
        "Upright, where you will use it. Hands off until it beeps.",
        "Turn it all the way round where it stands. It beeps when done.",
    };
    const int i = cal->step >= ST_CAL_STAND ? 4 + (int)cal->step - ST_CAL_STAND : (int)cal->step - ST_CAL_STILL;
    st_frame(scr, TITLES[i], ST_FRAME_BACK);
    lv_obj_t *p = st_panel(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_W, ST_BODY_H);
    st_turn_picture(p, TURNS[i], cal->percent);
    st_timer(p, ring_step, 100, p);
    st_text(scr, SIDE_X + 20, ST_BODY_Y + 160, SIDE_W - 40, COUNTS[i], ST_VALUE, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
    st_text(scr, SIDE_X + 20, ST_BODY_Y + 224, SIDE_W - 40,
            cal->moved ? "It moved. Hands off until it beeps." : BODIES[i], ST_HOLD, st_c->ink,
            LV_TEXT_ALIGN_LEFT, 0);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_nav_watch(scr, cal_now, 100);
    const st_cal_t cal = st_platform_cal();
    const st_compass_t c = st_platform_compass();
    char kept[32] = "Not calibrated", t[160];
    if (st_cal_runs(cal.step)) {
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
    st_frame(scr, pass ? "Pass" : strong ? "Strong field" : cal.step == ST_CAL_WEAK ? "Weak field" : cal.step == ST_CAL_UNSTEADY ? "Not steady" :
             cal.step == ST_CAL_RESTARTED ? "Sensor restarted" : "Did not settle", ST_FRAME_BACK);
    if (pass || strong) {
        snprintf(t, sizeof t, "Field \xe2\x80\xa2 steady to %.1f \xc2\xb5T", (double)cal.cal.spread_ut);
        st_field_gauge(scr, SIDE_X, ST_BODY_Y, SIDE_W, pass ? t : "Field", (double)cal.cal.field_ut);
    }
    if (pass) {
        snprintf(t, sizeof t, "Its bearings held within %.0f\xc2\xb0 all the way round.", ceil((double)cal.round_deg));
        words(scr, t);
        st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_W, "Accuracy", st_accuracy_name(c.accuracy));
        st_on_tap(st_action(scr, 0, 1, "Done", "saved", true), done_tap, NULL);
        return;
    }
    st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_W, "Compass", strong ? "Not saved yet" : c.calibrated ?
                 "Old calibration kept" : "Not calibrated");
    words(scr, why(&cal, t, sizeof t));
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
