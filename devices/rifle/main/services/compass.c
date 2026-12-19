#include <inttypes.h>
#include <math.h>
#include <stdatomic.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "common.h"
#include "compass.h"
#include "sensor_frame.h"


#define TAG "Compass"
#define NVS_NAMESPACE "compass"

#define COMPASS_ROUTINE_REPORT_MS 20    // the field during the routine
#define COMPASS_WATCH_REPORT_MS 100     // the field while the Compass page shows
#define COMPASS_WATCH_US (3 * 1000000)  // how long one compass_watch() keeps it reported
#define COMPASS_BEARING_REPORT_MS 50    // the rotation vector while a bearing is watched

static const compass_record_t compass_record_default = {
    .calibrated = false,
    .field_ut = 0,
    .passes = 0,
};

static compass_record_t record;
static bno085_ctx_t * sensor = NULL;
static esp_timer_handle_t watch_timer = NULL;
static atomic_bool routine_running = false;
static atomic_bool watching = false;
static uint32_t routine_resets = 0;     // the sensor's reset count when the routine began
static esp_timer_handle_t bearing_timer = NULL;
static atomic_bool bearing_watched = false;
static atomic_uint_fast32_t bearing_first = 0;    // the rotation vector's count when the watch began
// Who wants a report and what the sensor is told change together under this lock: the routine and the screens (LVGL
// task), the watches' timers (esp_timer task) and an idle (low power task) each decide it
static SemaphoreHandle_t report_lock = NULL;
static StaticSemaphore_t report_lock_storage;
static int64_t watch_until_us = 0;      // a watch asked again runs to here: a timer that fired before then is stale
static int64_t bearing_until_us = 0;


// The field report as the routine and the watch want it. Lock held
static esp_err_t send_field_report(void) {
    return bno085_enable_magnetic_field_report(sensor, atomic_load(&routine_running) ? COMPASS_ROUTINE_REPORT_MS :
                                               atomic_load(&watching) ? COMPASS_WATCH_REPORT_MS : 0);
}


// The watch ran out: the field report stops, unless the routine has it
static void watch_timer_cb(void * arg) {
    xSemaphoreTake(report_lock, portMAX_DELAY);
    if (esp_timer_get_time() >= watch_until_us) {
        atomic_store(&watching, false);
        send_field_report();
    }
    xSemaphoreGive(report_lock);
}


// The bearing's watch ran out: the rotation vector stops
static void bearing_timer_cb(void * arg) {
    xSemaphoreTake(report_lock, portMAX_DELAY);
    if (esp_timer_get_time() >= bearing_until_us) {
        atomic_store(&bearing_watched, false);
        bno085_enable_rotation_vector_report(sensor, 0);
    }
    xSemaphoreGive(report_lock);
}


esp_err_t compass_init(bno085_ctx_t * dev) {
    sensor = dev;
    report_lock = xSemaphoreCreateMutexStatic(&report_lock_storage);
    esp_err_t ret = load_config(NVS_NAMESPACE, &record, &compass_record_default, sizeof(record));
    if (ret != ESP_OK) {
        record = compass_record_default;
    }
    ESP_LOGI(TAG, "%s, field %.1f uT, passes %" PRIu32, record.calibrated ? "Calibrated" : "Not calibrated",
             (double) record.field_ut, record.passes);

    // What the routine saved is what is used: the sensor's own periodic saving would keep whatever it learns in use
    // (ADR-025). Its magnetometer calibration is already off: sensor_frame_init switches the dynamic calibration off
    esp_err_t save_ret = bno085_set_calibration_autosave(dev, false);

    const esp_timer_create_args_t args = {
        .callback = watch_timer_cb,
        .name = "compass_watch",
    };
    ret = esp_timer_create(&args, &watch_timer);
    if (ret == ESP_OK) {
        const esp_timer_create_args_t bearing_args = {
            .callback = bearing_timer_cb,
            .name = "compass_bearing",
        };
        ret = esp_timer_create(&bearing_args, &bearing_timer);
    }
    return ret != ESP_OK ? ret : save_ret;
}


compass_record_t compass_record(void) {
    return record;
}


esp_err_t compass_routine_begin(void) {
    xSemaphoreTake(report_lock, portMAX_DELAY);
    routine_resets = bno085_get_reset_count(sensor);
    atomic_store(&routine_running, true);
    esp_err_t ret = bno085_set_dynamic_calibration(sensor, SH2_CAL_GYRO | SH2_CAL_MAG);
    if (ret == ESP_OK) {
        ret = send_field_report();
    }
    xSemaphoreGive(report_lock);
    ESP_LOGI(TAG, "Routine began: %s", esp_err_to_name(ret));
    return ret;
}


bool compass_routine_running(void) {
    return atomic_load(&routine_running);
}


esp_err_t compass_routine_stop_learning(void) {
    return bno085_set_dynamic_calibration(sensor, 0);
}


esp_err_t compass_routine_end(bool save, float field_ut) {
    xSemaphoreTake(report_lock, portMAX_DELAY);
    if (!atomic_load(&routine_running)) {
        // Ended already (an idle ended it): nothing to save, and the sensor was restarted then
        xSemaphoreGive(report_lock);
        return ESP_ERR_INVALID_STATE;
    }
    // Nothing learns from here on, so what is saved is what the routine judged; the driver keeps the setting for the
    // restart below. The routine's field report ends with it. The lock is given back before the save: a watch's
    // timer waiting on it would hold up every other timer
    esp_err_t ret = bno085_set_dynamic_calibration(sensor, 0);
    atomic_store(&routine_running, false);
    send_field_report();
    xSemaphoreGive(report_lock);
    if (save && bno085_get_reset_count(sensor) != routine_resets) {
        // The sensor restarted during the routine: what it learnt before may be lost or half saved, so no pass
        ESP_LOGW(TAG, "The sensor restarted during the routine: not saved");
        save = false;
        ret = ESP_ERR_INVALID_STATE;
    }
    if (save && ret == ESP_OK) {
        ret = bno085_save_calibration(sensor);
        if (ret == ESP_OK) {
            record.calibrated = true;
            record.field_ut = field_ut;
            record.passes++;
            ret = save_config(NVS_NAMESPACE, &record, sizeof(record));
        }
    }
    ESP_LOGI(TAG, "Routine ended, %s: %s (field %.1f uT, passes %" PRIu32 ")", save ? "saved" : "not saved",
             esp_err_to_name(ret), (double) record.field_ut, record.passes);

    // Always restarted: it comes up with nothing learning from a fresh start (switching the gyroscope's calibration
    // off at run time left ADR-019's sensor drifting until a restart), and after a failure with what its flash holds
    esp_err_t reset_ret = bno085_hardware_reset(sensor);
    return ret != ESP_OK ? ret : reset_ret;
}


void compass_idle(void) {
    if (sensor == NULL || !atomic_load(&routine_running)) {
        return;
    }
    ESP_LOGW(TAG, "The unit idles during the routine: ended, nothing saved");
    compass_routine_end(false, 0);
}


void compass_watch(void) {
    if (watch_timer == NULL) {
        return;
    }
    xSemaphoreTake(report_lock, portMAX_DELAY);
    watch_until_us = esp_timer_get_time() + COMPASS_WATCH_US;
    if (!atomic_exchange(&watching, true)) {
        send_field_report();
    }
    esp_timer_stop(watch_timer);
    esp_timer_start_once(watch_timer, COMPASS_WATCH_US);
    xSemaphoreGive(report_lock);
}


void compass_resume(void) {
    xSemaphoreTake(report_lock, portMAX_DELAY);
    const bool routine = atomic_load(&routine_running);
    bno085_set_dynamic_calibration(sensor, routine ? SH2_CAL_GYRO | SH2_CAL_MAG : 0);
    send_field_report();
    bno085_enable_rotation_vector_report(sensor, atomic_load(&bearing_watched) ? COMPASS_BEARING_REPORT_MS : 0);
    xSemaphoreGive(report_lock);
}


void compass_bearing_watch(void) {
    if (bearing_timer == NULL) {
        return;
    }
    xSemaphoreTake(report_lock, portMAX_DELAY);
    bearing_until_us = esp_timer_get_time() + COMPASS_WATCH_US;
    if (!atomic_exchange(&bearing_watched, true)) {
        float quat[4];
        float accuracy_rad;
        uint8_t status;
        atomic_store(&bearing_first, bno085_get_rotation_vector(sensor, quat, &accuracy_rad, &status));
        bno085_enable_rotation_vector_report(sensor, COMPASS_BEARING_REPORT_MS);
    }
    esp_timer_stop(bearing_timer);
    esp_timer_start_once(bearing_timer, COMPASS_WATCH_US);
    xSemaphoreGive(report_lock);
}


bool compass_bearing(float * bearing_deg) {
    if (sensor == NULL || !atomic_load(&bearing_watched)) {
        return false;
    }
    float quat[4];
    float accuracy_rad;
    uint8_t status;
    if (bno085_get_rotation_vector(sensor, quat, &accuracy_rad, &status) == atomic_load(&bearing_first)) {
        return false;   // nothing reported since the watch began: what is kept may be from long ago
    }
    float heading;
    if (!sensor_frame_heading_deg(quat, &heading)) {
        return false;
    }
    // The rotation vector's world is east, north, up (checked on a unit against the field, 2026-12-10): the heading
    // is the bore's angle from east, counter-clockwise; a bearing counts clockwise from north
    *bearing_deg = fmodf(fmodf(90.0f - heading, 360.0f) + 360.0f, 360.0f);
    return true;
}


bool compass_field(float field_ut[3], float * strength_ut, uint8_t * status) {
    if (sensor == NULL) {
        return false;
    }
    const uint32_t count = bno085_get_magnetic_field(sensor, field_ut, status);
    *strength_ut = sqrtf(field_ut[0] * field_ut[0] + field_ut[1] * field_ut[1] + field_ut[2] * field_ut[2]);
    return count > 0;
}


const char * compass_accuracy_name(uint8_t status) {
    return status >= 3 ? "High" : status == 2 ? "Medium" : "Low";
}
