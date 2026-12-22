#include "settings_hub.h"

#include <stdio.h>

#include "app_cfg.h"
#include "digital_level_view.h"
#include "system_config.h"
#include "sensor_config.h"
#include "about_page.h"
#include "wifi_page.h"
#include "ota_mode.h"
#include "power_page.h"
#include "timer_view.h"
#include "dope_view.h"
#include "kestrel_page.h"
#include "station_page.h"
#include "compass_page.h"
#include "compass.h"
#include "settings_ui.h"


/*
----------------------------------------------------
The settings tile (ADR-008, ADR-026): five rows, each named by what the user came to do, each saying what is set
now. The rows under them come from the modules that own the settings; no setting is stored twice
----------------------------------------------------
*/

static void screen_summary(char * buf, size_t size, void * ctx) {
#if USE_BNO085
    snprintf(buf, size, "%s, %d%%", digital_level_foreground_name(), (int) system_config.screen_brightness_normal_pct);
#else
    snprintf(buf, size, "%d%%", (int) system_config.screen_brightness_normal_pct);
#endif  // USE_BNO085
}


static void reset_screen(void * ctx) {
#if USE_BNO085
    digital_level_settings_reset();
#endif  // USE_BNO085
    system_screen_settings_reset();
}


static settings_page_t * create_screen_page(void) {
    settings_page_t * page = settings_page_create("Screen");
#if USE_BNO085
    digital_level_settings_add_rows(page);
#endif  // USE_BNO085
    system_screen_settings_add_rows(page);
#if USE_BNO085
    digital_level_settings_add_colours_row(page);
#endif  // USE_BNO085
    settings_row_reset(page, "Reset Screen", "Reset the Screen settings? The level's zero stays.", reset_screen, NULL);
    return page;
}


#if USE_BNO085
static void stage_summary(char * buf, size_t size, void * ctx) {
    snprintf(buf, size, "Timer %u s, %d target%s", (unsigned) countdown_timer_config.step_s, dope_target_count(),
             dope_target_count() == 1 ? "" : "s");
}


static void reset_stage(void * ctx) {
    countdown_timer_settings_reset();
    dope_settings_reset();
    sensor_settings_reset_shot();
    if (countdown_timer_config.start_on_first_shot || dope_next_target_on_shot()) {
        sensor_settings_need_shots();
    }
}


static settings_page_t * create_stage_page(void) {
    settings_page_t * page = settings_page_create("Stage");
    countdown_timer_settings_add_rows(page);
    dope_settings_add_rows(page);
    sensor_settings_add_shot_row(page);
    settings_row_reset(page, "Reset Stage", "Reset the Stage settings? The presets go back to their defaults; the "
                       "targets stay.", reset_stage, NULL);
    return page;
}


static void calibrate_summary(char * buf, size_t size, void * ctx) {
    snprintf(buf, size, "%s", compass_record().calibrated ? "Compass calibrated" : "Compass not done");
}


static settings_page_t * create_calibrate_page(void) {
    settings_page_t * page = settings_page_create("Calibrate");
    settings_row_status(page, digital_level_zero_text, NULL);
    settings_row_link(page, NULL, "Compass", compass_settings_summary, NULL, create_compass_settings_page());
    return page;
}
#endif  // USE_BNO085


static void unit_summary(char * buf, size_t size, void * ctx) {
    char wifi[32];
    char version[24];
    wifi_settings_summary(wifi, sizeof(wifi), NULL);
    about_short_version(version, sizeof(version));
    snprintf(buf, size, "%s, %s", wifi, version);
}


static void developer_summary(char * buf, size_t size, void * ctx) {
    snprintf(buf, size, "Log, remote control, sensor");
}


static void reset_developer(void * ctx) {
    system_settings_reset_developer();
#if USE_BNO085
    sensor_settings_reset_developer();
#endif  // USE_BNO085
}


// Developer: what a shooter does not change, the factory calibration last
static settings_page_t * create_developer_page(void) {
    settings_page_t * page = settings_page_create("Developer");
    system_settings_add_developer_rows(page);
#if USE_BNO085
    sensor_settings_add_developer_rows(page);
#endif  // USE_BNO085
    settings_row_reset(page, "Reset Developer", "Reset the Developer settings? USB remote control turns back on.",
                       reset_developer, NULL);
    return page;
}


static settings_page_t * create_unit_page(void) {
    settings_page_t * page = settings_page_create("Unit");
    settings_row_link(page, LV_SYMBOL_WIFI, "Wi-Fi", wifi_settings_summary, NULL, create_wifi_settings_page());
#if USE_PMIC
    settings_row_link(page, LV_SYMBOL_BATTERY_FULL, "Power", pmic_settings_summary, NULL,
                      create_power_settings_page());
#endif  // USE_PMIC
    settings_row_link(page, LV_SYMBOL_FILE, "Version and update", about_settings_summary, NULL,
                      create_about_settings_page());
    settings_row_link(page, LV_SYMBOL_SETTINGS, "Developer", developer_summary, NULL, create_developer_page());
    return page;
}


void create_config_view(lv_obj_t * tile) {
    settings_page_t * hub = settings_ui_create(tile);

    create_settings_update_row(hub);    // hidden until a newer firmware is found
    settings_row_link(hub, LV_SYMBOL_IMAGE, "Screen", screen_summary, NULL, create_screen_page());
#if USE_BNO085
    settings_row_link(hub, LV_SYMBOL_BELL, "Stage", stage_summary, NULL, create_stage_page());
    settings_row_link(hub, LV_SYMBOL_BLUETOOTH, "Kestrel", kestrel_settings_summary, NULL,
                      create_kestrel_settings_page());
    settings_row_link(hub, LV_SYMBOL_LIST, "Station", station_settings_summary, NULL, create_station_settings_page());
    // LVGL has no compass symbol
    settings_row_link(hub, LV_SYMBOL_GPS, "Calibrate", calibrate_summary, NULL, create_calibrate_page());
#endif  // USE_BNO085
    settings_row_link(hub, LV_SYMBOL_SETTINGS, "Unit", unit_summary, NULL, create_unit_page());

#if USE_PMIC
    create_power_menu_overlay(lv_obj_get_screen(tile));
#endif  // USE_PMIC

    settings_ui_start();
}
