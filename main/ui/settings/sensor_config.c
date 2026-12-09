#include "sensor_config.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_check.h"
#include "lvgl.h"
#include "bno085.h"
#include "app_cfg.h"
#include "settings_ui.h"
#include "common.h"
#include "app.h"
#include "main_tileview.h"
#include "sensor_calibration_view.h"
#include "sensor_frame.h"

#define TAG "SensorConfig"
#define NVS_NAMESPACE "SEC"

HEAPS_CAPS_ATTR sensor_config_t sensor_config;
const sensor_config_t sensor_config_default = {
    .recoil_acceleration_trigger_level = 10,
    .trigger_edge = TRIGGER_RISING_EDGE,
    .enable_game_rotation_vector_report = true,
    .enable_linear_acceleration_report = true,
    .enable_rotation_vector_report = true,
};



esp_err_t save_sensor_config() {
    return save_config(NVS_NAMESPACE, &sensor_config, sizeof(sensor_config));
}


esp_err_t load_sensor_config() {
    return load_config(NVS_NAMESPACE, &sensor_config, &sensor_config_default, sizeof(sensor_config));
}


// Apply the settings to the running unit, as the page's switches do (Reload, Reset). The game rotation vector starts or
// stops now; another report switched on starts when the view that uses it is enabled
static void apply_sensor_config() {
    bno085_enable_game_rotation_vector_report(bno085_dev, sensor_config.enable_game_rotation_vector_report ?
                                              SENSOR_GAME_ROTATION_VECTOR_REPORT_PERIOD_MS : 0);  // a failure is logged by the driver
    if (!sensor_config.enable_linear_acceleration_report) {
        bno085_enable_linear_acceleration_report(bno085_dev, 0);
    }
    if (!sensor_config.enable_rotation_vector_report) {
        bno085_enable_rotation_vector_report(bno085_dev, 0);
    }
}

/*
----------------------------------------------------
Settings: Shot sensitivity in Stage, the sensor's rows of Developer (ADR-008: each change stored when made)
----------------------------------------------------
*/

static void save_sensor(void) {
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_sensor_config());
}


static int32_t get_recoil_level(void * ctx) {
    return (int32_t) sensor_config.recoil_acceleration_trigger_level;
}


static void set_recoil_level(int32_t value, void * ctx) {
    sensor_config.recoil_acceleration_trigger_level = value;
    save_sensor();
}


static void format_recoil_level(char * buf, size_t size, int32_t value) {
    snprintf(buf, size, "%ld m/s^2", (long) value);
}


static bool get_report(void * ctx) {
    return *(bool *) ctx;
}


static void set_report(bool on, void * ctx) {
    *(bool *) ctx = on;
    apply_sensor_config();
    save_sensor();
}


// A shot is noticed from the linear acceleration report: a switch that acts on a shot turns it on
void sensor_settings_need_shots(void) {
    if (!sensor_config.enable_linear_acceleration_report) {
        sensor_config.enable_linear_acceleration_report = true;
        save_sensor();
        ESP_LOGI(TAG, "Linear acceleration report on: a shot switch needs it");
    }
}


static void start_sensor_calibration(void * ctx) {
    last_tile_before_enter_calibration = main_tileview_jump_to(tile_sensor_calibration_view);
}


static void factory_calibration_text(char * buf, size_t size, void * ctx) {
    snprintf(buf, size, "%s", sensor_frame_get().calibrated ? "Calibrated" : "Not calibrated");
}


void sensor_settings_add_shot_row(settings_page_t * page) {
    // Steps of 1 (owner: steps of 10 were too coarse); from 1, for the light recoil of a .22LR
    static const settings_number_t recoil_level = {.min = 1, .max = 100, .step = 1, .fast_steps = 5,
                                                   .format_value = format_recoil_level};
    settings_row_number(page, "Shot sensitivity", &recoil_level, get_recoil_level, set_recoil_level, NULL);
}


void sensor_settings_reset_shot(void) {
    sensor_config.recoil_acceleration_trigger_level = sensor_config_default.recoil_acceleration_trigger_level;
    save_sensor();
}


void sensor_settings_add_developer_rows(settings_page_t * page) {
    settings_row_toggle(page, "Game rotation", get_report, set_report,
                        &sensor_config.enable_game_rotation_vector_report);
    settings_row_careful(page, "Game rotation off? The level stops.", "Turn off",
                         sensor_config_default.enable_game_rotation_vector_report);
    settings_row_toggle(page, "Linear accel", get_report, set_report,
                        &sensor_config.enable_linear_acceleration_report);
    settings_row_careful(page, "Linear accel off? Shots are no longer noticed.", "Turn off",
                         sensor_config_default.enable_linear_acceleration_report);
    settings_row_toggle(page, "Rotation vector", get_report, set_report,
                        &sensor_config.enable_rotation_vector_report);
    settings_row_careful(page, "Rotation vector off? The compass stops.", "Turn off",
                         sensor_config_default.enable_rotation_vector_report);
    // The factory calibration routine (ADR-011); it asks nothing here: its first screen has Start and Cancel
    settings_row_action(page, NULL, "Factory calibration", factory_calibration_text, NULL, start_sensor_calibration,
                        NULL, NULL, false);
}


// The reports; Shot sensitivity is Stage's
void sensor_settings_reset_developer(void) {
    sensor_config.enable_game_rotation_vector_report = sensor_config_default.enable_game_rotation_vector_report;
    sensor_config.enable_linear_acceleration_report = sensor_config_default.enable_linear_acceleration_report;
    sensor_config.enable_rotation_vector_report = sensor_config_default.enable_rotation_vector_report;
    apply_sensor_config();
    save_sensor();
}
