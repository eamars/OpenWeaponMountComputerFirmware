#ifndef BNO085_H
#define BNO085_H

#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"

#include "driver/i2c_master.h"  

#include "sh2.h"
#include "sh2_SensorValue.h"

#ifndef BNO085_SENSOR_POLLER_TASK_PRIORITY
    #define BNO085_SENSOR_POLLER_TASK_PRIORITY 8  // Higher priority for interrupt driven task
#endif  // BNO085_SENSOR_POLLER_TASK_PRIORITY

#ifndef BNO085_SENSOR_POLLER_TASK_STACK
    #define BNO085_SENSOR_POLLER_TASK_STACK 4096
#endif
// #define BNO085_SENSOR_POLLER_PERIOD_MS 10

#ifndef BNO085_EVENT_QUEUE_DEPTH
    #define BNO085_EVENT_QUEUE_DEPTH 1
#endif  // BNO085_EVENT_QUEUE_DEPTH


#ifndef BNO085_USE_SOFTWARE_CONTROLLED_CS_PIN
    #define BNO085_USE_SOFTWARE_CONTROLLED_CS_PIN 0
#endif  // BNO085_USE_SOFTWARE_CONTROLLED_CS_PIN


#define DEG_TO_RAD(deg) ((deg) * M_PI / 180.0f)
#define RAD_TO_DEG(rad) ((rad) * 180.0f / M_PI)

// One slot per sensor ID (0 .. SH2_MAX_SENSOR_ID); the sh2 decoder rejects any other ID before the table is used
#define BNO085_REPORT_TABLE_LEN (SH2_MAX_SENSOR_ID + 1)


typedef struct {
    float real;
    float i;
    float j;
    float k;
} quaternion_t;


typedef struct {
    sh2_SensorConfig_t config;
    QueueHandle_t sensor_value_queue;
} sensor_report_config_t;


typedef struct {
    sh2_Hal_t _HAL; // SH2 HAL interface -> Align the memory with the context structure allowing better type casting
    TaskHandle_t sensor_poller_task_handle;
    sensor_report_config_t enabled_sensor_report_list[BNO085_REPORT_TABLE_LEN];
    EventGroupHandle_t sensor_event_control;
    // The sh2 library keeps one shared, single-threaded state: every sh2_*() call holds this lock.
    // Recursive, because sh2 callbacks run inside sh2_service() and may call into sh2 again.
    SemaphoreHandle_t sh2_lock;

    gpio_num_t interrupt_pin;
    gpio_num_t reset_pin;
    gpio_num_t boot_pin;
    gpio_num_t ps0_wake_pin;

    // Resets the hub announced (SH2_RESET): each restarts its sensors, which drops state built from their reports
    volatile uint32_t reset_count;

    // The newest game rotation vector (real, i, j, k) and how many have arrived; written by the sensor callback,
    // read under sh2_lock (ADR-011)
    float grv_quat[4];
    uint32_t grv_count;

    // The newest gyro rotation vector (real, i, j, k), its angular velocity (rad/s) and how many have arrived
    // (ADR-019); written and read as the game rotation vector's
    float girv_quat[4];
    float girv_rate[3];
    uint32_t girv_count;

    // The newest rotation vector (real, i, j, k; with the magnetometer, from magnetic north), its heading accuracy
    // estimate (radians) and status (0 unreliable .. 3 high), and the newest calibrated magnetic field (uT, the
    // sensor's axes) with its status (ADR-023 step 7); written and read as the game rotation vector's
    float rv_quat[4];
    float rv_accuracy_rad;
    uint8_t rv_status;
    uint32_t rv_count;
    float mag_ut[3];
    uint8_t mag_status;
    uint32_t mag_count;

    // Which sensors may calibrate themselves (SH2_CAL_* bits) once the host has set it, and whether it still has to
    // be sent: the setting does not persist across the hub's resets (datasheet 3.1.1), so each reset sets it pending
    // again and the poller task sends it (ADR-011)
    bool cal_config_set;
    uint8_t cal_config;
    volatile bool cal_config_pending;

    // The calibration data's periodic saving, kept and sent again after each reset the same way (ADR-025)
    bool autosave_set;
    bool autosave;
    volatile bool autosave_pending;

    // A reset turns every report off; the poller task enables the saved ones again (not the event callback, which
    // runs inside the SH-2 receive path, possibly in another task's SH-2 operation)
    volatile bool reports_pending;
} bno085_ctx_t;


typedef struct {
    bno085_ctx_t parent;

    // I2C specific attributes
    i2c_master_dev_handle_t dev_handle;
    TickType_t write_refused_since;     // the first of a run of refused writes; 0: the last write went through
} bno085_i2c_ctx_t;


/**
 * @brief Initialize the BNO085 sensor using I2C communication
 *
 * @param ctx Pointer to the BNO085 context.
 * @param i2c_bus_handle I2C bus handle for communication.
 * @param interrupt_pin GPIO pin for the interrupt.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_init_i2c(bno085_i2c_ctx_t *ctx, i2c_master_bus_handle_t i2c_bus_handle, gpio_num_t interrupt_pin, gpio_num_t reset_pin, gpio_num_t boot_pin);


/**
 * @brief How many resets the hub has announced since init. A reset restarts every sensor without a report, so
 * state built from a sensor's earlier reports (for example the stability detector's still or moving) no longer holds
 */
uint32_t bno085_get_reset_count(bno085_ctx_t *ctx);

/**
 * @brief The newest game rotation vector as a quaternion (real, i, j, k) and how many have arrived since init
 * (ADR-011). Returns 0 before the first report
 */
uint32_t bno085_get_game_rotation_quaternion(bno085_ctx_t *ctx, float quat[4]);

/**
 * @brief The gyro rotation vector (datasheet 2.2.6): the gyroscope integrated at a high rate and corrected toward
 * the game rotation vector, made for head tracking. A report every interval_us (down to 1000); 0 stops it (ADR-019)
 */
esp_err_t bno085_enable_gyro_rotation_vector_report(bno085_ctx_t *ctx, uint32_t interval_us);

/**
 * @brief The newest gyro rotation vector as a quaternion (real, i, j, k) and its angular velocity in rad/s about
 * the sensor's axes; returns how many have arrived since start-up. `rate` may be NULL
 */
uint32_t bno085_get_gyro_rotation_quaternion(bno085_ctx_t *ctx, float quat[4], float rate[3]);

/**
 * @brief The newest rotation vector (real, i, j, k), fused with the magnetometer so its heading is from magnetic
 * north, with the hub's heading accuracy estimate (radians) and its status (0 unreliable .. 3 high); returns how many
 * have arrived since start-up (ADR-023 step 7). Enabled with bno085_enable_rotation_vector_report()
 */
uint32_t bno085_get_rotation_vector(bno085_ctx_t *ctx, float quat[4], float *accuracy_rad, uint8_t *status);

/** @brief The calibrated magnetic field report: a report every interval_ms; 0 stops it (ADR-023 step 7) */
esp_err_t bno085_enable_magnetic_field_report(bno085_ctx_t *ctx, uint32_t interval_ms);

/**
 * @brief The newest calibrated magnetic field (uT, the sensor's axes) and its status (0 unreliable .. 3 high);
 * returns how many have arrived since start-up
 */
uint32_t bno085_get_magnetic_field(bno085_ctx_t *ctx, float field_ut[3], uint8_t *status);

/**
 * @brief Write the hub's dynamic calibration data (DCD: every sensor's, the accelerometer's included) from its RAM
 * to its flash now (SH-2 6.4.5), so it survives a power-up (ADR-025)
 */
esp_err_t bno085_save_calibration(bno085_ctx_t *ctx);

/** @brief Switch the hub's periodic saving of its calibration data on or off (SH-2 6.4.7; ADR-025) */
esp_err_t bno085_set_calibration_autosave(bno085_ctx_t *ctx, bool enabled);

/**
 * @brief If a tare is persisted (the master sensor orientation record, FRS 0x2D3E, holds data), clear it: the
 * run-time reorientation and the record (SH-2 6.4.3.3). *cleared says whether there was one; nothing is written when
 * there is none. The level does not use tares (ADR-011)
 */
esp_err_t bno085_clear_persisted_tare(bno085_ctx_t *ctx, bool *cleared);

/**
 * @brief Read the calibration data as the hub's flash holds it (FRS record 0x1F1F, the DCD): its length in words and a
 * CRC-32 of it, to tell whether it changed (ADR-026)
 */
esp_err_t bno085_read_calibration_record(bno085_ctx_t *ctx, uint16_t *words, uint32_t *crc);

/**
 * @brief Which sensors' dynamic calibration runs (SH2_CAL_ACCEL | SH2_CAL_GYRO | SH2_CAL_MAG). Sent now and again
 * after every reset of the hub (ADR-011)
 */
esp_err_t bno085_set_dynamic_calibration(bno085_ctx_t *ctx, uint8_t sensors);

/**
 * @brief Pulse the reset line while running, so the sensor restarts as after an unexpected reset.
 * For tests of the reset recovery; returns ESP_ERR_NOT_SUPPORTED without a reset pin.
 */
esp_err_t bno085_hardware_reset(bno085_ctx_t *ctx);


/**
 * @brief Enable Game Rotation Vector Report
 *
 * @param ctx Pointer to the BNO085 context.
 * @param interval_ms Interval in milliseconds for the report. Setting to 0 to disable.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_enable_game_rotation_vector_report(bno085_ctx_t *ctx, uint32_t interval_ms);

/**
 * @brief Enable linear acceleration report
 *
 * @param ctx Pointer to the BNO085 context.
 * @param interval_ms Interval in milliseconds for the report. Setting to 0 to disable.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_enable_linear_acceleration_report(bno085_ctx_t *ctx, uint32_t interval_ms);

/**
 * @brief Enable Rotation Vector Report
 * @param ctx Pointer to the BNO085 context.
 * @param interval_ms Interval in milliseconds for the report. Setting to 0 to disable.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_enable_rotation_vector_report(bno085_ctx_t *ctx, uint32_t interval_ms);


/** 
 * @brief Enable stability detection and classification report
 *
 * @param ctx Pointer to the BNO085 context.
 * @param interval_ms Interval in milliseconds for the report. Setting to 0 to disable.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_enable_stability_classification_report(bno085_ctx_t *ctx, uint32_t interval_ms);


/** 
 * @brief Wait for significatn motion event report
 */

esp_err_t bno085_enable_stability_detector_report(bno085_ctx_t *ctx, uint32_t interval_ms);

/**
 * @brief Wait for BNO085 game rotation vector roll and pitch values.
 *
 * @param ctx Pointer to the BNO085 context.
 * @param roll Pointer to store the roll value.
 * @param pitch Pointer to store the pitch value.
 * @param block_wait Whether to block wait for the values.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_wait_for_game_rotation_vector_roll_pitch_yaw(bno085_ctx_t *ctx, float *roll, float *pitch, float *yaw, bool block_wait);

/** @brief As bno085_wait_for_game_rotation_vector_roll_pitch_yaw(), waiting at most `wait_ticks` for the report */
esp_err_t bno085_wait_for_game_rotation_vector_roll_pitch_yaw_ticks(bno085_ctx_t *ctx, float *roll, float *pitch,
                                                                    float *yaw, TickType_t wait_ticks);

/**
 * @brief Wait for linear acceleration report
 *
 * @param ctx Pointer to the BNO085 context.
 * @param interval_ms Interval in milliseconds for the report.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_wait_for_linear_acceleration_report(bno085_ctx_t *ctx, float *x, float *y, float *z, bool block_wait);


/**
 * @brief Wait for stability classification report
 *
 * @param ctx Pointer to the BNO085 context.
 * @param interval_ms Interval in milliseconds for the report.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_wait_for_stability_classification_report(bno085_ctx_t *ctx, uint8_t * classification, bool block_wait);


/**
 * @brief Wait for rotation vector roll pitch pan
 * @param ctx Pointer to the BNO085 context.
 * @param interval_ms Interval in milliseconds for the report.
 * @return esp_err_t ESP_OK on success, error code otherwise.
 */
esp_err_t bno085_wait_for_rotation_vector_roll_pitch_yaw(bno085_ctx_t * ctx, float *roll, float *pitch, float *yaw, float *accuracy, bool block_wait);


/** 
 * @brief Wait for stability detector report
 * @param ctx Pointer to the BNO085 context.
 */
esp_err_t bno085_wait_for_stability_detector_report(bno085_ctx_t *ctx, uint16_t *stability, bool block_wait);


#endif // BNO085_H