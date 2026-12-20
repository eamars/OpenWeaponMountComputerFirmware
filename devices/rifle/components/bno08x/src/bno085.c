#include <inttypes.h>
#include <string.h>
#include <math.h>

#include "esp_log.h"
#include "esp_err.h"
#include "esp_task.h"
#include "esp_timer.h"
#include "esp_rom_crc.h"
#include "driver/gpio.h"

#include "bno085.h"
#include "bno085_private.h"
#include "sh2_err.h"


#define TAG "BNO085"

// Reset pulse width, and how long to wait for the sensor's ready signal after it (H_INTN low)
#define BNO085_RESET_PULSE_MS 10
#define BNO085_RESET_READY_TIMEOUT_MS 500

// Forward declaration
float q_to_roll_sf(float dqw, float dqx, float dqy, float dqz);
float q_to_pitch_sf(float dqw, float dqx, float dqy, float dqz);
float q_to_yaw_sf(float dqw, float dqx, float dqy, float dqz);

static inline void sh2_lock(bno085_ctx_t *ctx) {
    xSemaphoreTakeRecursive(ctx->sh2_lock, portMAX_DELAY);
}

static inline void sh2_unlock(bno085_ctx_t *ctx) {
    xSemaphoreGiveRecursive(ctx->sh2_lock);
}

static inline esp_err_t create_sensor_event_group(bno085_ctx_t *ctx) {
    // If not created, then create the event group. This function may be called before the `bno085_init()`. 
    if (ctx->sensor_event_control == NULL) {
        ctx->sensor_event_control = xEventGroupCreate();
        if (ctx->sensor_event_control == NULL) {
            ESP_LOGE(TAG, "Failed to create sensor_event_control");
            return ESP_FAIL;
        }
    }
    return ESP_OK;
}


esp_err_t _bno085_wait_for_interrupt(bno085_ctx_t *ctx) {
    if (xEventGroupWaitBits(ctx->sensor_event_control, SENSOR_INTERRUPT_EVENT_BIT, pdTRUE, pdTRUE, pdMS_TO_TICKS(500)) == pdTRUE) {
        return ESP_OK;
    }
    return ESP_ERR_TIMEOUT;
}

uint32_t get_time_us(sh2_Hal_t *self) {
    uint32_t time_us = esp_timer_get_time() & 0xFFFFFFFFul;

    return time_us;
}


void _bno085_disable_interrupt(bno085_ctx_t *ctx) {
    ESP_ERROR_CHECK(create_sensor_event_group(ctx));

    if (ctx->interrupt_pin != GPIO_NUM_NC) {
        // Clear event bit prior to the disable
        xEventGroupClearBits(ctx->sensor_event_control, SENSOR_INTERRUPT_EVENT_BIT);
        gpio_intr_disable(ctx->interrupt_pin);
    }
}

void _bno085_enable_interrupt(bno085_ctx_t *ctx) {
    ESP_ERROR_CHECK(create_sensor_event_group(ctx));

    if (ctx->interrupt_pin != GPIO_NUM_NC) {
        // Clear event bit prior to the enable
        xEventGroupClearBits(ctx->sensor_event_control, SENSOR_INTERRUPT_EVENT_BIT);
        gpio_intr_enable(ctx->interrupt_pin);
    }
}

static void sh2_sensor_callback(void *cookie, sh2_SensorEvent_t *event) {
    // Cast cookie back to the context
    bno085_ctx_t * ctx = (bno085_ctx_t *) cookie;

    // Decode event into the value
    sh2_SensorValue_t sensor_value;
    if (sh2_decodeSensorEvent(&sensor_value, event) == SH2_ERR) {
        ESP_LOGW(TAG, "sh2_decodeSensorEvent failed");
        return;
    }

    // Read sensor type and send it to the corresponding 
    sensor_report_config_t * target_report_config = &ctx->enabled_sensor_report_list[sensor_value.sensorId];
    if (target_report_config->sensor_value_queue == NULL) {
        ESP_LOGE(TAG, "Sensor value queue is not initialized for sensor ID %d", sensor_value.sensorId);
        return;
    }

    // Send it to the corresponding queue
    // ESP_LOGI(TAG, "Event Received %p", sensor_value.sensorId);

    if (sensor_value.sensorId == SH2_GAME_ROTATION_VECTOR) {
        ctx->grv_quat[0] = sensor_value.un.gameRotationVector.real;
        ctx->grv_quat[1] = sensor_value.un.gameRotationVector.i;
        ctx->grv_quat[2] = sensor_value.un.gameRotationVector.j;
        ctx->grv_quat[3] = sensor_value.un.gameRotationVector.k;
        ctx->grv_count++;
    }
    else if (sensor_value.sensorId == SH2_GYRO_INTEGRATED_RV) {
        ctx->girv_quat[0] = sensor_value.un.gyroIntegratedRV.real;
        ctx->girv_quat[1] = sensor_value.un.gyroIntegratedRV.i;
        ctx->girv_quat[2] = sensor_value.un.gyroIntegratedRV.j;
        ctx->girv_quat[3] = sensor_value.un.gyroIntegratedRV.k;
        ctx->girv_rate[0] = sensor_value.un.gyroIntegratedRV.angVelX;
        ctx->girv_rate[1] = sensor_value.un.gyroIntegratedRV.angVelY;
        ctx->girv_rate[2] = sensor_value.un.gyroIntegratedRV.angVelZ;
        ctx->girv_count++;
    }
    else if (sensor_value.sensorId == SH2_ROTATION_VECTOR) {
        ctx->rv_quat[0] = sensor_value.un.rotationVector.real;
        ctx->rv_quat[1] = sensor_value.un.rotationVector.i;
        ctx->rv_quat[2] = sensor_value.un.rotationVector.j;
        ctx->rv_quat[3] = sensor_value.un.rotationVector.k;
        ctx->rv_accuracy_rad = sensor_value.un.rotationVector.accuracy;
        ctx->rv_status = sensor_value.status & 0x03;
        ctx->rv_count++;
    }
    else if (sensor_value.sensorId == SH2_MAGNETIC_FIELD_CALIBRATED) {
        ctx->mag_ut[0] = sensor_value.un.magneticField.x;
        ctx->mag_ut[1] = sensor_value.un.magneticField.y;
        ctx->mag_ut[2] = sensor_value.un.magneticField.z;
        ctx->mag_status = sensor_value.status & 0x03;
        ctx->mag_count++;
    }

    xQueueOverwrite(target_report_config->sensor_value_queue, &sensor_value);
}


/**
 * @brief Interrupt handler for the BNO085 sensor
 */
void IRAM_ATTR bno085_interrupt_handler(void *arg) {
    bno085_ctx_t *ctx = (bno085_ctx_t *) arg;

    // Allow the consumer to unblock
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if (xEventGroupSetBitsFromISR(ctx->sensor_event_control, SENSOR_INTERRUPT_EVENT_BIT, &xHigherPriorityTaskWoken) != pdFAIL) {
        // Yield a context switch if needed
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

static esp_err_t sh2_enable_report(bno085_ctx_t *ctx, sh2_SensorId_t sensor_id, sh2_SensorConfig_t *config);

void sensor_poller_task(void *self) {
    bno085_ctx_t *ctx = (bno085_ctx_t *) self;

    ESP_ERROR_CHECK(create_sensor_event_group(ctx));

    while (1) {
        // Wait until the interrupt happens. Work a reset left pending is done even without one: a callback that ran
        // in another task's SH-2 operation leaves it, and a sensor with its reports off sends nothing more
        const bool interrupt = _bno085_wait_for_interrupt(ctx) == ESP_OK;
        if (interrupt || ctx->reports_pending || ctx->cal_config_pending || ctx->autosave_pending) {
            sh2_lock(ctx);
            if (interrupt) {
                sh2_service();
            }
            if (ctx->reports_pending) {
                ctx->reports_pending = false;
                for (uint8_t i = 0; i < BNO085_REPORT_TABLE_LEN; i += 1) {
                    if (ctx->enabled_sensor_report_list[i].config.reportInterval_us != 0) {
                        ESP_LOGI(TAG, "Re-enabling report for sensor ID %d with interval %" PRIu32 " us", i, ctx->enabled_sensor_report_list[i].config.reportInterval_us);
                        sh2_enable_report(ctx, i, &ctx->enabled_sensor_report_list[i].config);
                    }
                }
            }
            if (ctx->cal_config_pending) {
                ctx->cal_config_pending = false;
                int status = sh2_setCalConfig(ctx->cal_config);
                if (status != SH2_OK) {
                    ESP_LOGE(TAG, "Failed to set the dynamic calibration after a reset: %d", status);
                }
                else {
                    ESP_LOGI(TAG, "Dynamic calibration set again after a reset: 0x%02x", ctx->cal_config);
                }
            }
            if (ctx->autosave_pending) {
                ctx->autosave_pending = false;
                int status = sh2_setDcdAutoSave(ctx->autosave);
                if (status != SH2_OK) {
                    ESP_LOGE(TAG, "Failed to set the calibration data's periodic save after a reset: %d", status);
                }
                else {
                    ESP_LOGI(TAG, "Calibration data's periodic save set again after a reset: %s",
                             ctx->autosave ? "on" : "off");
                }
            }
            sh2_unlock(ctx);
        }
    }
}


static esp_err_t sh2_enable_report(bno085_ctx_t *ctx, sh2_SensorId_t sensor_id, sh2_SensorConfig_t *config) {
    sh2_lock(ctx);
    int status = sh2_setSensorConfig(sensor_id, config);
    sh2_unlock(ctx);

    if (status != SH2_OK) {
        ESP_LOGE(TAG, "Failed to configure report for sensor ID %d (interval %" PRIu32 " us): %d", sensor_id, config->reportInterval_us, status);
        return ESP_FAIL;
    }

    return ESP_OK;
}

static void sh2_event_callback(void *cookie, sh2_AsyncEvent_t *pEvent) {
    // Cast cookie back to the context
    bno085_ctx_t * ctx = (bno085_ctx_t *) cookie;

    // If we see a reset, set a flag so that sensors will be reconfigured.
    switch (pEvent->eventId) {
        case SH2_RESET: {
            ESP_LOGW(TAG, "BNO085 Reset Unexpectedly");
            ctx->reset_count++;
            // Both sent by the poller task, not from this callback
            ctx->reports_pending = true;
            ctx->cal_config_pending = ctx->cal_config_set;
            ctx->autosave_pending = ctx->autosave_set;
            break;
        }
        case SH2_SHTP_EVENT: {
            // ESP_LOGI(TAG, "EventHandler id:SHTP, %d", pEvent->shtpEvent);
            break;
        }
        case SH2_GET_FEATURE_RESP: {
            ESP_LOGI(TAG, "EventHandler Sensor Config, %d", pEvent->sh2SensorConfigResp.sensorId);
            break;
        }
        default: {
            ESP_LOGW(TAG, "EventHandler, unknown event Id: %d", pEvent->eventId);
        }
    }

}


esp_err_t _bno085_ctx_init(bno085_ctx_t *ctx, gpio_num_t interrupt_pin, gpio_num_t reset_pin, gpio_num_t boot_pin, gpio_num_t ps0_wake_pin) {
    if (ctx == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    // Initialize the context structure
    memset(ctx, 0, sizeof(bno085_ctx_t));

    // Reset all pin assignments
    ctx->interrupt_pin = interrupt_pin;
    ctx->reset_pin = reset_pin;
    ctx->boot_pin = boot_pin;
    ctx->ps0_wake_pin = ps0_wake_pin;

    // Create sensor event group if not created before
    ESP_ERROR_CHECK(create_sensor_event_group(ctx));

    ctx->sh2_lock = xSemaphoreCreateRecursiveMutex();
    if (ctx->sh2_lock == NULL) {
        ESP_LOGE(TAG, "Failed to create sh2_lock");
        return ESP_ERR_NO_MEM;
    }

    // Configure interrupt
    if (ctx->interrupt_pin != GPIO_NUM_NC) {
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << ctx->interrupt_pin),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,  // enable internal pull up to avoid floating state during BNO085 chip reset
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_NEGEDGE, // Trigger on falling edge (active low)
        };
        ESP_ERROR_CHECK(gpio_config(&io_conf));

        // Setup interrupt handler
        ESP_ERROR_CHECK(gpio_isr_handler_add(ctx->interrupt_pin, bno085_interrupt_handler, (void *) ctx));

        ESP_LOGI(TAG, "Configured interrupt on pin %d", ctx->interrupt_pin);
    }

    // Configure the boot pin before the reset: the BNO085 samples BOOTN when it leaves reset, and low
    // starts its firmware-update bootloader instead of the sensor hub (ADR-005 B7)
    if (ctx->boot_pin != GPIO_NUM_NC) {
        gpio_config_t io_conf = {
            .intr_type = GPIO_INTR_DISABLE,
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = (1ULL << ctx->boot_pin),
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .pull_up_en = GPIO_PULLUP_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&io_conf));

        // Set boot pin to high (normal mode)
        gpio_set_level(ctx->boot_pin, 1);

        ESP_LOGI(TAG, "Configured boot on pin %d", ctx->boot_pin);
    }

    // Hardware reset, so the sensor starts from a known state whatever reset the ESP32 had. After a chip
    // reset (flash, esptool) the reset line was undriven until now; after a software reset it stayed high
    // and the sensor kept running. Without the pulse and the wait, the first boot after a chip reset probed
    // the sensor before it was ready and aborted (ADR-005 B7).
    if (ctx->reset_pin != GPIO_NUM_NC) {
        gpio_config_t io_conf = {
            .intr_type = GPIO_INTR_DISABLE,
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = (1ULL << ctx->reset_pin),
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .pull_up_en = GPIO_PULLUP_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&io_conf));

        gpio_set_level(ctx->reset_pin, 0);
        vTaskDelay(pdMS_TO_TICKS(BNO085_RESET_PULSE_MS));

        // The sensor pulls H_INTN low once it is ready after reset; drop any edge seen while in reset
        xEventGroupClearBits(ctx->sensor_event_control, SENSOR_INTERRUPT_EVENT_BIT);
        gpio_set_level(ctx->reset_pin, 1);
        const int64_t released_us = esp_timer_get_time();

        if (ctx->interrupt_pin != GPIO_NUM_NC) {
            EventBits_t bits = xEventGroupWaitBits(ctx->sensor_event_control, SENSOR_INTERRUPT_EVENT_BIT, pdTRUE, pdTRUE,
                                                   pdMS_TO_TICKS(BNO085_RESET_READY_TIMEOUT_MS));
            if (!(bits & SENSOR_INTERRUPT_EVENT_BIT)) {
                ESP_LOGW(TAG, "No ready signal within %d ms of reset", BNO085_RESET_READY_TIMEOUT_MS);
            }
        }
        else {
            vTaskDelay(pdMS_TO_TICKS(BNO085_RESET_READY_TIMEOUT_MS));
        }

        ESP_LOGI(TAG, "Reset on pin %d done, ready after %d ms", ctx->reset_pin,
                 (int) ((esp_timer_get_time() - released_us) / 1000));
    }

    // Configure ps0_wake pin
    if (ctx->ps0_wake_pin != GPIO_NUM_NC) {
        gpio_config_t io_conf = {
            .intr_type = GPIO_INTR_DISABLE,
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = (1ULL << ctx->ps0_wake_pin),
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .pull_up_en = GPIO_PULLUP_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&io_conf));

        ESP_LOGI(TAG, "Configured ps0_wake on pin %d", ctx->ps0_wake_pin);
    }

    return ESP_OK;
}


esp_err_t _bno085_sh2_init(bno085_ctx_t *ctx) {
    ctx->_HAL.getTimeUs = get_time_us;

    // Assume other HAL functions are already assigned
    // Open SH2 interface
    int status;
    sh2_lock(ctx);
    status = sh2_open((sh2_Hal_t *) ctx, sh2_event_callback, (void *) ctx);
    if (status != SH2_OK) {
        sh2_unlock(ctx);
        ESP_LOGE(TAG, "Failed to run sh2_open(): %d", status);
        return ESP_FAIL;
    }

    sh2_ProductIds_t prodIds;
    memset(&prodIds, 0, sizeof(prodIds));
    status = sh2_getProdIds(&prodIds);
    if (status != SH2_OK) {
        sh2_unlock(ctx);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "ProdIds Read");


    // Register sensor callback
    status = sh2_setSensorCallback(sh2_sensor_callback, (void *) ctx);
    sh2_unlock(ctx);
    if (status != SH2_OK) {
        return ESP_FAIL;
    }

    // Create task to process event
    BaseType_t rtos_return = xTaskCreateWithCaps(
        sensor_poller_task, 
        "sensor_poller",
        BNO085_SENSOR_POLLER_TASK_STACK,
        (void *) ctx, 
        BNO085_SENSOR_POLLER_TASK_PRIORITY,
        &ctx->sensor_poller_task_handle,
        // Mirrors HEAPS_CAPS_ALLOC_DEFAULT_FLAGS (the unit's main/app/app_cfg.h); this component cannot see main/
        MALLOC_CAP_SPIRAM
    );
    if (rtos_return != pdPASS) {
        ESP_LOGE(TAG, "Failed to allocate memory for sensor_poller");
        return ESP_FAIL;
    }

    return ESP_OK;
}


esp_err_t bno085_configure_report(bno085_ctx_t *ctx, sh2_SensorId_t sensor_id, sh2_SensorConfig_t *config) {
    // look for a slot to save the config
    sensor_report_config_t * target_report_config = &ctx->enabled_sensor_report_list[sensor_id];

    // Create queue if not created already
    if (target_report_config->sensor_value_queue == NULL) {
        target_report_config->sensor_value_queue = xQueueCreate(BNO085_EVENT_QUEUE_DEPTH, sizeof(sh2_SensorValue_t));
        if (target_report_config->sensor_value_queue == NULL) {
            ESP_LOGE(TAG, "Failed to create queue for sensor report");
            return ESP_FAIL;
        }
    }

    // Kept and sent under one lock: after a reset the poller sends this table again, and must not read an entry
    // half copied
    sh2_lock(ctx);
    memcpy(&target_report_config->config, config, sizeof(sh2_SensorConfig_t));
    esp_err_t ret = sh2_enable_report(ctx, sensor_id, &target_report_config->config);
    sh2_unlock(ctx);
    return ret;
}



uint32_t bno085_get_reset_count(bno085_ctx_t *ctx) {
    return ctx->reset_count;
}


uint32_t bno085_get_game_rotation_quaternion(bno085_ctx_t *ctx, float quat[4]) {
    sh2_lock(ctx);
    memcpy(quat, ctx->grv_quat, sizeof(ctx->grv_quat));
    const uint32_t count = ctx->grv_count;
    sh2_unlock(ctx);
    return count;
}


uint32_t bno085_get_gyro_rotation_quaternion(bno085_ctx_t *ctx, float quat[4], float rate[3]) {
    sh2_lock(ctx);
    memcpy(quat, ctx->girv_quat, sizeof(ctx->girv_quat));
    if (rate != NULL) {
        memcpy(rate, ctx->girv_rate, sizeof(ctx->girv_rate));
    }
    const uint32_t count = ctx->girv_count;
    sh2_unlock(ctx);
    return count;
}


uint32_t bno085_get_rotation_vector(bno085_ctx_t *ctx, float quat[4], float *accuracy_rad, uint8_t *status) {
    sh2_lock(ctx);
    memcpy(quat, ctx->rv_quat, sizeof(ctx->rv_quat));
    *accuracy_rad = ctx->rv_accuracy_rad;
    *status = ctx->rv_status;
    const uint32_t count = ctx->rv_count;
    sh2_unlock(ctx);
    return count;
}


uint32_t bno085_get_magnetic_field(bno085_ctx_t *ctx, float field_ut[3], uint8_t *status) {
    sh2_lock(ctx);
    memcpy(field_ut, ctx->mag_ut, sizeof(ctx->mag_ut));
    *status = ctx->mag_status;
    const uint32_t count = ctx->mag_count;
    sh2_unlock(ctx);
    return count;
}


esp_err_t bno085_enable_magnetic_field_report(bno085_ctx_t *ctx, uint32_t interval_ms) {
    sh2_SensorConfig_t config = {
        .changeSensitivityEnabled = false,
        .wakeupEnabled = false,
        .changeSensitivityRelative = false,
        .alwaysOnEnabled = false,
        .changeSensitivity = 0,
        .batchInterval_us = 0,
        .sensorSpecific = 0,
    };

    config.reportInterval_us = interval_ms * 1000;

    return bno085_configure_report(ctx, SH2_MAGNETIC_FIELD_CALIBRATED, &config);
}


esp_err_t bno085_enable_gyro_rotation_vector_report(bno085_ctx_t *ctx, uint32_t interval_us) {
    sh2_SensorConfig_t config = {
        .changeSensitivityEnabled = false,
        .wakeupEnabled = false,
        .changeSensitivityRelative = false,
        .alwaysOnEnabled = false,
        .changeSensitivity = 0,
        .batchInterval_us = 0,
        .sensorSpecific = 0,
    };

    config.reportInterval_us = interval_us;

    return bno085_configure_report(ctx, SH2_GYRO_INTEGRATED_RV, &config);
}


esp_err_t bno085_save_calibration(bno085_ctx_t *ctx) {
    sh2_lock(ctx);
    int status = sh2_saveDcdNow();
    sh2_unlock(ctx);
    if (status != SH2_OK) {
        ESP_LOGE(TAG, "Failed to save the calibration data: %d", status);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Calibration data saved");
    return ESP_OK;
}


esp_err_t bno085_set_calibration_autosave(bno085_ctx_t *ctx, bool enabled) {
    sh2_lock(ctx);
    ctx->autosave = enabled;
    ctx->autosave_set = true;
    ctx->autosave_pending = false;
    int status = sh2_setDcdAutoSave(enabled);
    sh2_unlock(ctx);
    if (status != SH2_OK) {
        ESP_LOGE(TAG, "Failed to set the calibration data's periodic save: %d", status);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Calibration data's periodic save: %s", enabled ? "on" : "off");
    return ESP_OK;
}


esp_err_t bno085_set_dynamic_calibration(bno085_ctx_t *ctx, uint8_t sensors) {
    sh2_lock(ctx);
    ctx->cal_config = sensors;
    ctx->cal_config_set = true;
    ctx->cal_config_pending = false;
    int status = sh2_setCalConfig(sensors);
    sh2_unlock(ctx);
    if (status != SH2_OK) {
        ESP_LOGE(TAG, "Failed to set the dynamic calibration: %d", status);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Dynamic calibration: 0x%02x", sensors);
    return ESP_OK;
}


esp_err_t bno085_clear_persisted_tare(bno085_ctx_t *ctx, bool *cleared) {
    uint32_t record[16];
    uint16_t words = sizeof(record) / sizeof(record[0]);
    *cleared = false;
    sh2_lock(ctx);
    int ret = sh2_getFrs(SYSTEM_ORIENTATION, record, &words);
    if (ret == SH2_OK && words > 0) {
        *cleared = true;
        ret = sh2_clearTare();
        if (ret == SH2_OK) {
            ret = sh2_setFrs(SYSTEM_ORIENTATION, NULL, 0);  // no data: deletes the record
        }
    }
    sh2_unlock(ctx);
    if (ret != SH2_OK) {
        ESP_LOGE(TAG, "Failed to read or clear the persisted tare: %d", ret);
        return ESP_FAIL;
    }
    return ESP_OK;
}


esp_err_t bno085_read_calibration_record(bno085_ctx_t *ctx, uint16_t *words, uint32_t *crc) {
    uint32_t record[128];
    uint16_t count = sizeof(record) / sizeof(record[0]);
    sh2_lock(ctx);
    int ret = sh2_getFrs(DYNAMIC_CALIBRATION, record, &count);
    sh2_unlock(ctx);
    if (ret != SH2_OK) {
        ESP_LOGE(TAG, "Failed to read the calibration data's record: %d", ret);
        return ESP_FAIL;
    }
    *words = count;
    *crc = esp_rom_crc32_le(0, (const uint8_t *) record, count * sizeof(record[0]));
    for (uint16_t i = 0; i < count; i += 8) {
        char line[8 * 9 + 1];
        size_t used = 0;
        for (uint16_t j = i; j < count && j < i + 8; j++) {
            used += snprintf(line + used, sizeof(line) - used, "%08" PRIx32 " ", record[j]);
        }
        ESP_LOGI(TAG, "dcd %02u: %s", i, line);
    }
    return ESP_OK;
}


esp_err_t bno085_hardware_reset(bno085_ctx_t *ctx) {
    if (ctx->reset_pin == GPIO_NUM_NC) {
        return ESP_ERR_NOT_SUPPORTED;
    }

    // Under the sh2 lock, so the pulse never cuts a transfer in half, and held until the sensor says it is ready
    // (H_INTN low), as at boot: a write sent into its start-up is refused, and the soft reset the read path then
    // sends left it answering but never acting on a report setting (bno085_hal_i2c_open). The pin's level is read:
    // its event is the poller's, which reads the sensor's reset notice once the lock is free
    sh2_lock(ctx);
    gpio_set_level(ctx->reset_pin, 0);
    vTaskDelay(pdMS_TO_TICKS(BNO085_RESET_PULSE_MS));
    gpio_set_level(ctx->reset_pin, 1);
    const int64_t released_us = esp_timer_get_time();
    bool ready = false;
    while (!ready && esp_timer_get_time() - released_us < BNO085_RESET_READY_TIMEOUT_MS * 1000LL) {
        vTaskDelay(pdMS_TO_TICKS(BNO085_RESET_PULSE_MS));
        ready = ctx->interrupt_pin != GPIO_NUM_NC && gpio_get_level(ctx->interrupt_pin) == 0;
    }
    sh2_unlock(ctx);

    ESP_LOGW(TAG, "Hardware reset pulsed on pin %d, %s after %d ms", ctx->reset_pin,
             ready ? "ready" : "no ready signal", (int) ((esp_timer_get_time() - released_us) / 1000));
    return ESP_OK;
}


esp_err_t bno085_enable_game_rotation_vector_report(bno085_ctx_t *ctx, uint32_t interval_ms) {
    sh2_SensorConfig_t config = {
        .changeSensitivityEnabled = false,
        .wakeupEnabled = false,
        .changeSensitivityRelative = false,
        .alwaysOnEnabled = false,
        .changeSensitivity = 0,
        .batchInterval_us = 0,
        .sensorSpecific = 0,
    };

    config.reportInterval_us = interval_ms * 1000;

    return bno085_configure_report(ctx, SH2_GAME_ROTATION_VECTOR, &config);
}


esp_err_t bno085_enable_linear_acceleration_report(bno085_ctx_t *ctx, uint32_t interval_ms) {
    sh2_SensorConfig_t config = {
        .changeSensitivityEnabled = false,
        .wakeupEnabled = false,
        .changeSensitivityRelative = false,
        .alwaysOnEnabled = false,
        .changeSensitivity = 0,
        .batchInterval_us = 0,
        .sensorSpecific = 0,
    };

    config.reportInterval_us = interval_ms * 1000;

    return bno085_configure_report(ctx, SH2_LINEAR_ACCELERATION, &config);
}

esp_err_t bno085_enable_stability_classification_report(bno085_ctx_t *ctx, uint32_t interval_ms) {
    sh2_SensorConfig_t config = {
        .changeSensitivityEnabled = false,
        .wakeupEnabled = false,
        .changeSensitivityRelative = false,
        .alwaysOnEnabled = false,
        .changeSensitivity = 0,
        .batchInterval_us = 0,
        .sensorSpecific = 0,
    };

    config.reportInterval_us = interval_ms * 1000;

    return bno085_configure_report(ctx, SH2_STABILITY_CLASSIFIER, &config);
}

esp_err_t bno085_enable_rotation_vector_report(bno085_ctx_t *ctx, uint32_t interval_ms) {
    sh2_SensorConfig_t config = {
        .changeSensitivityEnabled = false,
        .wakeupEnabled = false,
        .changeSensitivityRelative = false,
        .alwaysOnEnabled = false,
        .changeSensitivity = 0,
        .batchInterval_us = 0,
        .sensorSpecific = 0,
    };

    config.reportInterval_us = interval_ms * 1000;

    return bno085_configure_report(ctx, SH2_ROTATION_VECTOR, &config);
}


esp_err_t bno085_enable_stability_detector_report(bno085_ctx_t *ctx, uint32_t interval_ms) {
    sh2_SensorConfig_t config = {   
        .changeSensitivityEnabled = true,
        .wakeupEnabled = true,
        .changeSensitivityRelative = false,
        .alwaysOnEnabled = true,
        .changeSensitivity = 0,
        .batchInterval_us = 0,
        .sensorSpecific = 0,
    };

    config.reportInterval_us = interval_ms * 1000;
    return bno085_configure_report(ctx, SH2_STABILITY_DETECTOR, &config);
}


esp_err_t bno085_wait_for_game_rotation_vector_roll_pitch_yaw(bno085_ctx_t *ctx, float *roll, float *pitch, float *yaw, bool block_wait) {
    return bno085_wait_for_game_rotation_vector_roll_pitch_yaw_ticks(ctx, roll, pitch, yaw,
                                                                    block_wait ? portMAX_DELAY : 0);
}


esp_err_t bno085_wait_for_game_rotation_vector_roll_pitch_yaw_ticks(bno085_ctx_t *ctx, float *roll, float *pitch,
                                                                    float *yaw, TickType_t wait_ticks) {
    sh2_SensorValue_t sensor_value;

    // Wait for the queue from the corresponding report
    if (xQueueReceive(ctx->enabled_sensor_report_list[SH2_GAME_ROTATION_VECTOR].sensor_value_queue, &sensor_value, wait_ticks) != pdPASS) {
        // ESP_LOGE(TAG, "Failed to receive game rotation vector report");
        return ESP_FAIL;
    }

    // Decode sensor event
    if (sensor_value.sensorId == SH2_GAME_ROTATION_VECTOR) {
        if (roll) {
            *roll = q_to_roll_sf(
                sensor_value.un.gameRotationVector.real,
                sensor_value.un.gameRotationVector.i,
                sensor_value.un.gameRotationVector.j,
                sensor_value.un.gameRotationVector.k
            );
        }

        if (pitch) {
            *pitch = q_to_pitch_sf(
                sensor_value.un.gameRotationVector.real,
                sensor_value.un.gameRotationVector.i,
                sensor_value.un.gameRotationVector.j,
                sensor_value.un.gameRotationVector.k
            );
        }

        if (yaw) {
            *yaw = q_to_yaw_sf(
                sensor_value.un.gameRotationVector.real,
                sensor_value.un.gameRotationVector.i,
                sensor_value.un.gameRotationVector.j,
                sensor_value.un.gameRotationVector.k
            );
        }

        return ESP_OK;
    }

    return ESP_FAIL;
}

esp_err_t bno085_wait_for_rotation_vector_roll_pitch_yaw(bno085_ctx_t * ctx, float * roll, float * pitch, float * yaw, float * accuracy, bool block_wait) {
    TickType_t wait_ticks;
    if (block_wait) {
        wait_ticks = portMAX_DELAY;
    }
    else {
        wait_ticks = 0;
    }

    sh2_SensorValue_t sensor_value;

    // Wait for the queue from the corresponding report
    if (xQueueReceive(ctx->enabled_sensor_report_list[SH2_ROTATION_VECTOR].sensor_value_queue, &sensor_value, wait_ticks) != pdPASS) {
        // ESP_LOGE(TAG, "Failed to receive game rotation vector report");
        return ESP_FAIL;
    }

    // Decode sensor envent
    if (sensor_value.sensorId == SH2_ROTATION_VECTOR) {
        if (roll) {
            *roll = q_to_roll_sf(
                sensor_value.un.rotationVector.real, 
                sensor_value.un.rotationVector.i, 
                sensor_value.un.rotationVector.j, 
                sensor_value.un.rotationVector.k
            );
        }

        if (pitch) {
            *pitch = q_to_pitch_sf(
                sensor_value.un.rotationVector.real, 
                sensor_value.un.rotationVector.i, 
                sensor_value.un.rotationVector.j, 
                sensor_value.un.rotationVector.k
            );
        }

        if (yaw) {
            *yaw = q_to_yaw_sf(
                sensor_value.un.rotationVector.real, 
                sensor_value.un.rotationVector.i, 
                sensor_value.un.rotationVector.j, 
                sensor_value.un.rotationVector.k
            );
        }

        if (accuracy) {
            *accuracy = sensor_value.un.rotationVector.accuracy;
        }

        return ESP_OK;
    }

    return ESP_FAIL;
}

esp_err_t bno085_wait_for_linear_acceleration_report(bno085_ctx_t *ctx, float *x, float *y, float *z, bool block_wait) {
    TickType_t wait_ticks;
    if (block_wait) {
        wait_ticks = portMAX_DELAY;
    }
    else {
        wait_ticks = 0;
    }

    sh2_SensorValue_t sensor_value;

    // Wait for the queue from the corresponding report
    if (xQueueReceive(ctx->enabled_sensor_report_list[SH2_LINEAR_ACCELERATION].sensor_value_queue, &sensor_value, wait_ticks) != pdPASS) {
        // ESP_LOGE(TAG, "Failed to receive linear acceleration report");
        return ESP_FAIL;
    }

    // Decode sensor event
    if (sensor_value.sensorId == SH2_LINEAR_ACCELERATION) {
        *x = sensor_value.un.linearAcceleration.x;
        *y = sensor_value.un.linearAcceleration.y;
        *z = sensor_value.un.linearAcceleration.z;

        return ESP_OK;
    }

    return ESP_FAIL;
}


esp_err_t bno085_wait_for_stability_classification_report(bno085_ctx_t *ctx, uint8_t * classification, bool block_wait) {
    TickType_t wait_ticks;
    if (block_wait) {
        wait_ticks = portMAX_DELAY;
    }
    else {
        wait_ticks = 0;
    }

    sh2_SensorValue_t sensor_value;

    // Wait for the queue from the corresponding report
    if (xQueueReceive(ctx->enabled_sensor_report_list[SH2_STABILITY_CLASSIFIER].sensor_value_queue, &sensor_value, wait_ticks) != pdPASS) {
        // ESP_LOGE(TAG, "Failed to receive stability classification report");
        return ESP_FAIL;
    }

    // Decode sensor event
    if (sensor_value.sensorId == SH2_STABILITY_CLASSIFIER) {
        *classification = sensor_value.un.stabilityClassifier.classification;
        return ESP_OK;
    }

    return ESP_FAIL;
}


esp_err_t bno085_wait_for_stability_detector_report(bno085_ctx_t *ctx, uint16_t *stability, bool block_wait) {
    TickType_t wait_ticks;
    if (block_wait) {
        wait_ticks = portMAX_DELAY;
    }
    else {
        wait_ticks = 0;
    }

    sh2_SensorValue_t sensor_value;

    // Wait for the queue from the corresponding report
    if (xQueueReceive(ctx->enabled_sensor_report_list[SH2_STABILITY_DETECTOR].sensor_value_queue, &sensor_value, wait_ticks) != pdPASS) {
        // ESP_LOGE(TAG, "Failed to receive stability detector report");
        return ESP_FAIL;
    }

    // Decode sensor event
    if (sensor_value.sensorId == SH2_STABILITY_DETECTOR) {
        *stability = sensor_value.un.stabilityDetector.stability;
        return ESP_OK;
    }

    return ESP_FAIL;
}


float q_to_roll_sf(float dqw, float dqx, float dqy, float dqz) {
    float norm = sqrt(dqw*dqw + dqx*dqx + dqy*dqy + dqz*dqz);
	dqw = dqw/norm;
	dqx = dqx/norm;
	dqy = dqy/norm;
	dqz = dqz/norm;

	float ysqr = dqy * dqy;

	// roll (x-axis rotation)
	float t0 = +2.0 * (dqw * dqx + dqy * dqz);
	float t1 = +1.0 - 2.0 * (dqx * dqx + ysqr);
	float roll = atan2(t0, t1);

	return (roll);
}


float q_to_pitch_sf(float dqw, float dqx, float dqy, float dqz) {
	float norm = sqrt(dqw*dqw + dqx*dqx + dqy*dqy + dqz*dqz);
	dqw = dqw/norm;
	dqx = dqx/norm;
	dqy = dqy/norm;
	dqz = dqz/norm;

	//float ysqr = dqy * dqy;

	// pitch (y-axis rotation)
	float t2 = +2.0 * (dqw * dqy - dqz * dqx);
	t2 = t2 > 1.0 ? 1.0 : t2;
	t2 = t2 < -1.0 ? -1.0 : t2;
	float pitch = asin(t2);

	return (pitch);
}
float q_to_yaw_sf(float dqw, float dqx, float dqy, float dqz) {
    float norm = sqrt(dqw*dqw + dqx*dqx + dqy*dqy + dqz*dqz);
	dqw = dqw/norm;
	dqx = dqx/norm;
	dqy = dqy/norm;
	dqz = dqz/norm;

	float ysqr = dqy * dqy;

	// yaw (z-axis rotation)
	float t3 = +2.0 * (dqw * dqz + dqx * dqy);
	float t4 = +1.0 - 2.0 * (ysqr + dqz * dqz);
	float yaw = atan2(t3, t4);

	return (yaw);
}