#include "ballistics.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "app_cfg.h"
#include "common.h"
#include "kestrel_service.h"

#define TAG "Ballistics"
#define RIFLE_NAMESPACE "RIFLE"

// The rifle in use, as the Kestrel sent it. The layout is the stored format (a new layout resets the stored rifle)
typedef struct {
    uint8_t have;
    uint8_t record[RESOLVER_RECORD_SIZE];
} rifle_store_t;

HEAPS_CAPS_ATTR static rifle_store_t rifle_store;
static const rifle_store_t rifle_store_default = {0};
static SemaphoreHandle_t status_mutex = NULL;
static ballistics_status_t status;


ballistics_status_t ballistics_get_status(void) {
    ballistics_status_t copy;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    copy = status;
    xSemaphoreGive(status_mutex);
    return copy;
}


// The unit's holds for the Kestrel's own shot: its range, angles, wind and weather, as its live solution gives them
static void check_against_kestrel(const kl_live_t * live) {
    const resolver_weather_t weather = {
        .temperature_c = live->temperature_c,
        .station_pressure_hpa = live->pressure_hpa,
        .humidity_pct = live->humidity_pct,
        .latitude_deg = live->latitude_deg,
    };
    const resolver_shot_t shot = {
        .range_m = live->range_m,
        .inclination_deg = live->inclination_deg,
        .direction_of_fire_deg = live->direction_of_fire_deg,
        .wind1_ms = live->wind_speed1_ms,
        .wind2_ms = live->wind_speed2_ms,
        .wind_from_deg = live->wind_direction_deg,
    };
    resolver_holds_t holds = {0};
    int64_t start = esp_timer_get_time();
    esp_err_t ret = resolver_solve(&weather, &shot, &holds);
    uint32_t took_ms = (uint32_t) ((esp_timer_get_time() - start) / 1000);

    ESP_LOGI(TAG, "check: %.0f m, inclination %.1f deg, fire %.0f deg, wind %.1f/%.1f m/s from %.0f deg, %.1f C, "
             "%.1f hPa, %.0f %%, latitude %.2f", live->range_m, live->inclination_deg, live->direction_of_fire_deg,
             live->wind_speed1_ms, live->wind_speed2_ms, live->wind_direction_deg, live->temperature_c,
             live->pressure_hpa, live->humidity_pct, live->latitude_deg);
    ESP_LOGI(TAG, "check: Kestrel elevation %.2f wind %.2f/%.2f mil; unit %.2f %.2f/%.2f mil (%s, %" PRIu32 " ms)",
             live->elevation_mil, live->wind1_mil, live->wind2_mil, holds.elevation_mil, holds.wind1_mil,
             holds.wind2_mil, esp_err_to_name(ret), took_ms);

    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.have_check = true;
    status.kestrel = *live;
    status.check_result = ret;
    status.unit = holds;
    status.check_ms = took_ms;
    xSemaphoreGive(status_mutex);
}


// On the Kestrel service's task, after a rifle read
static void on_rifle_read(const uint8_t * record, size_t len, const kl_live_t * live) {
    resolver_rifle_info_t info;
    esp_err_t ret = resolver_set_rifle(record, len, &info);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "the Kestrel's rifle was not taken: %s", esp_err_to_name(ret));
        return;
    }
    rifle_store.have = 1;
    memcpy(rifle_store.record, record, sizeof(rifle_store.record));
    ret = save_config(RIFLE_NAMESPACE, &rifle_store, sizeof(rifle_store));
    ESP_LOGI(TAG, "rifle %s in use (%s): MV %.1f m/s, %s BC %.3f, %.1f g, zero %.0f m, sight %.1f mm, twist %.0f mm",
             info.name, ret == ESP_OK ? "saved" : esp_err_to_name(ret), info.muzzle_velocity_ms, info.drag_model,
             info.bc, info.bullet_mass_g, info.zero_range_m, info.sight_height_mm, info.twist_mm);

    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.have_rifle = true;
    status.rifle = info;
    xSemaphoreGive(status_mutex);

    if (live != NULL) {
        check_against_kestrel(live);
    }
    // The decode and the solve run on the Kestrel service's stack
    ESP_LOGI(TAG, "kestrel stack: %u of %u bytes never used", (unsigned) uxTaskGetStackHighWaterMark(NULL),
             (unsigned) KESTREL_SERVICE_TASK_STACK);
}


esp_err_t ballistics_init(void) {
    status_mutex = xSemaphoreCreateMutex();
    if (status_mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t ret = load_config(RIFLE_NAMESPACE, &rifle_store, &rifle_store_default, sizeof(rifle_store));
    if (ret == ESP_OK && rifle_store.have) {
        resolver_rifle_info_t info;
        ret = resolver_set_rifle(rifle_store.record, sizeof(rifle_store.record), &info);
        if (ret == ESP_OK) {
            status.have_rifle = true;
            status.rifle = info;
            ESP_LOGI(TAG, "rifle %s in use", info.name);
        }
        else {
            ESP_LOGW(TAG, "the stored rifle does not decode: %s", esp_err_to_name(ret));
        }
    }

    kestrel_set_rifle_listener(on_rifle_read);
    return ESP_OK;
}
