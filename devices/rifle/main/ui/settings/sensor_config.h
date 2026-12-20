#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

#include <stdint.h>
#include "esp_err.h"
#include "settings_ui.h"

typedef enum {
    TRIGGER_RISING_EDGE,
    TRIGGER_FALLING_EDGE,
} trigger_edge_t;


typedef struct {
    uint32_t crc32;
    uint32_t recoil_acceleration_trigger_level;
    trigger_edge_t trigger_edge;
    bool enable_game_rotation_vector_report;
    bool enable_linear_acceleration_report;
    bool enable_rotation_vector_report;
} sensor_config_t;


/** @brief Settings › Stage: Shot sensitivity (the recoil trigger level); its part of Reset Stage */
void sensor_settings_add_shot_row(settings_page_t * page);
void sensor_settings_reset_shot(void);

/** @brief Settings › Unit › Developer: the sensor's reports, then Factory calibration; their part of Reset Developer */
void sensor_settings_add_developer_rows(settings_page_t * page);
void sensor_settings_reset_developer(void);

/** @brief A switch that acts on a shot was turned on: the report that notices shots goes on too, and is stored */
void sensor_settings_need_shots(void);
esp_err_t load_sensor_config();
esp_err_t save_sensor_config();

// Shared state, defined in sensor_config.c
extern sensor_config_t sensor_config;

#endif // SENSOR_CONFIG_H