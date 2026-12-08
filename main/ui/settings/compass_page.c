#include "compass_page.h"

#include <math.h>
#include <stdio.h>

#include "compass.h"
#include "compass_calibration_view.h"
#include "main_tileview.h"

// The Compass page (ADR-025): the routine, then what the unit knows. No Reset: clearing the sensor's calibration
// would wipe the factory's accelerometer calibration too

#define COMPASS_PAGE_OFF_UT 15.0f       // the field this far from the recorded one: worth calibrating again (step 1)


// The field now, while the page shows (its rows are read twice a second, which keeps the field reported)
static bool field_now(float * strength, uint8_t * status) {
    float field[3];
    compass_watch();
    return compass_field(field, strength, status);
}


static void calibrate_text(char * buf, size_t size, void * ctx) {
    const compass_record_t rec = compass_record();
    float strength = 0;
    uint8_t status = 0;
    const bool off = rec.calibrated && field_now(&strength, &status) && fabsf(strength - rec.field_ut) >
                     COMPASS_PAGE_OFF_UT;
    snprintf(buf, size, "%s", off ? "Field off the recorded" : "About a minute");
}


static void state_text(char * buf, size_t size, void * ctx) {
    const compass_record_t rec = compass_record();
    float strength = 0;
    uint8_t status = 0;
    char first[32];
    if (rec.calibrated) {
        snprintf(first, sizeof(first), "Calibrated, %d uT", (int) lroundf(rec.field_ut));
    }
    if (field_now(&strength, &status)) {
        snprintf(buf, size, "%s\nField now %d uT\nAccuracy now: %s", rec.calibrated ? first : "Not calibrated",
                 (int) lroundf(strength), compass_accuracy_name(status));
    }
    else {
        snprintf(buf, size, "%s", rec.calibrated ? first : "Not calibrated");
    }
}


static void start_compass_calibration(void * ctx) {
    last_tile_before_enter_compass_calibration = main_tileview_jump_to(tile_compass_calibration_view);
}


void compass_settings_summary(char * buf, size_t size, void * ctx) {
    const compass_record_t rec = compass_record();
    if (rec.calibrated) {
        snprintf(buf, size, "Calibrated, %d uT", (int) lroundf(rec.field_ut));
    }
    else {
        snprintf(buf, size, "Not calibrated");
    }
}


settings_page_t * create_compass_settings_page(void) {
    settings_page_t * page = settings_page_create("Compass");
    settings_row_action(page, NULL, "Calibrate", calibrate_text, NULL, start_compass_calibration, NULL, NULL, false);
    settings_row_status(page, state_text, NULL);
    return page;
}
