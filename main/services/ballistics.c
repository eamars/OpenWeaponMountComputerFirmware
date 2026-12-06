#include "ballistics.h"

#include <math.h>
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
#define WEATHER_NAMESPACE "WEATHER"
#define STAGE_NAMESPACE "STAGE"

// The rifle in use, as the Kestrel sent it. The layout is the stored format (a new layout resets the stored rifle)
typedef struct {
    uint8_t have;
    uint8_t record[RESOLVER_RECORD_SIZE];
} rifle_store_t;

HEAPS_CAPS_ATTR static rifle_store_t rifle_store;
static const rifle_store_t rifle_store_default = {0};
static SemaphoreHandle_t status_mutex = NULL;
HEAPS_CAPS_ATTR static ballistics_status_t status;

// Standard air at sea level, until the shooter enters theirs
static const ballistics_weather_t weather_default = {
    .temperature_c = 15,
    .pressure_hpa = 1013,
    .humidity_pct = 50,
    .latitude_x10 = 0,
};
HEAPS_CAPS_ATTR static ballistics_weather_t weather;

// An empty stage, no target aimed, the wind from 3:00
static const ballistics_stage_t stage_default = {
    .wind_clock = 6,
    .target = {[0 ... BALLISTICS_STAGE_MAX - 1] = {.angle_x10 = BALLISTICS_NOT_AIMED}},
};
HEAPS_CAPS_ATTR static ballistics_stage_t stage;
static uint32_t change_count;           // the stage, the weather or the rifle changed
// A copy of the stage to store or to solve, off the callers' stacks; any task, one at a time
static SemaphoreHandle_t scratch_mutex = NULL;
HEAPS_CAPS_ATTR static ballistics_stage_t scratch;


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
    status.rifle_id++;
    status.rifle = info;
    change_count++;
    xSemaphoreGive(status_mutex);

    if (live != NULL) {
        check_against_kestrel(live);
    }
    // The decode and the solve run on the Kestrel service's stack
    ESP_LOGI(TAG, "kestrel stack: %u of %u bytes never used", (unsigned) uxTaskGetStackHighWaterMark(NULL),
             (unsigned) KESTREL_SERVICE_TASK_STACK);
}


ballistics_weather_t ballistics_get_weather(void) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    ballistics_weather_t copy = weather;
    xSemaphoreGive(status_mutex);
    return copy;
}


esp_err_t ballistics_set_weather(const ballistics_weather_t * value) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool changed = memcmp(&weather, value, sizeof(weather)) != 0;
    weather = *value;
    change_count += changed;
    xSemaphoreGive(status_mutex);
    return changed ? save_config(WEATHER_NAMESPACE, (void *) value, sizeof(*value)) : ESP_OK;
}


void ballistics_get_stage(ballistics_stage_t * copy) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    *copy = stage;
    xSemaphoreGive(status_mutex);
}


// Store the stage if `changed`, after a change under the lock; a copy is written, outside it
static esp_err_t save_stage(bool changed) {
    if (!changed) {
        return ESP_OK;
    }
    xSemaphoreTake(scratch_mutex, portMAX_DELAY);
    ballistics_get_stage(&scratch);
    const esp_err_t ret = save_config(STAGE_NAMESPACE, &scratch, sizeof(scratch));
    xSemaphoreGive(scratch_mutex);
    return ret;
}


esp_err_t ballistics_set_stage_wind(uint16_t wind_x10, uint16_t gust_x10, uint16_t wind_clock) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool changed = stage.wind_x10 != wind_x10 || stage.gust_x10 != gust_x10 || stage.wind_clock != wind_clock;
    stage.wind_x10 = wind_x10;
    stage.gust_x10 = gust_x10;
    stage.wind_clock = wind_clock;
    change_count += changed;
    xSemaphoreGive(status_mutex);
    return save_stage(changed);
}


esp_err_t ballistics_set_target_range(int index, uint16_t range_m) {
    if (index < 0 || index >= BALLISTICS_STAGE_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    if (range_m < BALLISTICS_RANGE_MIN_M) {
        range_m = 0;
    }
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    ballistics_target_t * t = &stage.target[index];
    const bool changed = t->range_m != range_m;
    t->range_m = range_m;
    if (range_m == 0) {
        // Off the card: its aim goes with it
        t->angle_x10 = BALLISTICS_NOT_AIMED;
        t->inclination_x10 = 0;
    }
    change_count += changed;
    xSemaphoreGive(status_mutex);
    return save_stage(changed);
}


uint32_t ballistics_change_count(void) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const uint32_t count = change_count;
    xSemaphoreGive(status_mutex);
    return count;
}


void ballistics_solve_stage(int count, ballistics_answer_t * answers) {
    xSemaphoreTake(scratch_mutex, portMAX_DELAY);
    ballistics_stage_t * const s = &scratch;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool have_rifle = status.have_rifle;
    const ballistics_weather_t w = weather;
    *s = stage;
    xSemaphoreGive(status_mutex);

    const resolver_weather_t air = {
        .temperature_c = w.temperature_c,
        .station_pressure_hpa = w.pressure_hpa,
        .humidity_pct = w.humidity_pct,
        .latitude_deg = w.latitude_x10 / 10.0f,
    };
    if (count > BALLISTICS_STAGE_MAX) {
        count = BALLISTICS_STAGE_MAX;
    }
    for (int i = 0; i < count; i++) {
        const ballistics_target_t * t = &s->target[i];
        ballistics_answer_t * a = &answers[i];
        memset(a, 0, sizeof(*a));

        // The wind is one direction on the ground: on a target aimed right of A it comes more from ahead
        float from_deg = s->wind_clock * 15.0f;
        if (t->angle_x10 != BALLISTICS_NOT_AIMED) {
            from_deg -= t->angle_x10 / 10.0f;
        }
        from_deg = fmodf(from_deg + 360.0f, 360.0f);
        a->wind_clock_deg = (uint16_t) lroundf(from_deg) % 360;

        if (!have_rifle || t->range_m < BALLISTICS_RANGE_MIN_M) {
            a->result = ESP_ERR_INVALID_STATE;
            continue;
        }
        // No compass: the direction of fire counts as north (ADR-019), and the wind is given on the bore
        const resolver_shot_t shot = {
            .range_m = t->range_m,
            .inclination_deg = t->inclination_x10 / 10.0f,
            .direction_of_fire_deg = 0.0f,
            .wind1_ms = s->wind_x10 / 10.0f,
            .wind2_ms = s->gust_x10 / 10.0f,
            .wind_from_deg = from_deg,
        };
        a->result = resolver_solve(&air, &shot, &a->holds);
    }
    xSemaphoreGive(scratch_mutex);
}


esp_err_t ballistics_init(void) {
    status_mutex = xSemaphoreCreateMutex();
    scratch_mutex = xSemaphoreCreateMutex();
    if (status_mutex == NULL || scratch_mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t ret = load_config(RIFLE_NAMESPACE, &rifle_store, &rifle_store_default, sizeof(rifle_store));
    if (ret == ESP_OK && rifle_store.have) {
        resolver_rifle_info_t info;
        ret = resolver_set_rifle(rifle_store.record, sizeof(rifle_store.record), &info);
        if (ret == ESP_OK) {
            status.have_rifle = true;
            status.rifle_id++;
            status.rifle = info;
            ESP_LOGI(TAG, "rifle %s in use", info.name);
        }
        else {
            ESP_LOGW(TAG, "the stored rifle does not decode: %s", esp_err_to_name(ret));
        }
    }

    ESP_ERROR_CHECK_WITHOUT_ABORT(load_config(WEATHER_NAMESPACE, &weather, &weather_default, sizeof(weather)));
    ESP_ERROR_CHECK_WITHOUT_ABORT(load_config(STAGE_NAMESPACE, &stage, &stage_default, sizeof(stage)));

    kestrel_set_rifle_listener(on_rifle_read);
    return ESP_OK;
}
