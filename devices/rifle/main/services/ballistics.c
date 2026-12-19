#include "ballistics.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"

#include "app_cfg.h"
#include "common.h"
#include "kestrel_service.h"

#define TAG "Ballistics"
#define RIFLE_NAMESPACE "RIFLE"            // step 1's one rifle: read once, into the kept rifles
#define RIFLES_NAMESPACE "RIFLES"
#define RIFLE_SLOT_NAMESPACE "RIFLE%d"      // one kept rifle each, so a change writes one
#define WEATHER_NAMESPACE "WEATHER"
#define STAGE_NAMESPACE "STAGE3"            // with the frame's magnetic bearing (ADR-027)
// Stages kept before, dropped at start: the wind in half hours at A; then the frame with no north (ADR-025), whose
// directions would read as if its 0 were north
static const char * const old_stage_namespaces[] = {"STAGE", "STAGE2"};

// Step 1's rifle in use, as the Kestrel sent it: read at the start into the kept rifles, then left unused
typedef struct {
    uint8_t have;
    uint8_t record[RESOLVER_RECORD_SIZE];
} rifle_store_t;

// A kept rifle, as received, with its name so the list needs no decode. The layout is the stored format
typedef struct {
    uint8_t have;
    uint8_t source;                         // kestrel_gun_source_t; a spare byte, zero (the 5700) before ADR-027
    uint8_t reserved[2];
    uint32_t taken;                         // counts rifles received: the lowest was received longest ago
    char name[RESOLVER_NAME_SIZE];
    uint8_t record[RESOLVER_RECORD_SIZE];
} rifle_slot_t;

// Which kept rifle is in use. The layout is the stored format
typedef struct {
    int8_t in_use;                          // -1: none
    uint8_t reserved[3];
    uint32_t taken;                         // the last rifle received's count
} rifles_t;

HEAPS_CAPS_ATTR static rifle_slot_t slots[BALLISTICS_RIFLE_MAX];
static const rifle_slot_t slot_default = {0};
// Each kept rifle's numbers, for the list (ADR-027): worked out at start and when the rifle is received or used,
// kept in RAM only. Under the status lock
HEAPS_CAPS_ATTR static resolver_rifle_info_t slot_info[BALLISTICS_RIFLE_MAX];
static bool slot_info_known[BALLISTICS_RIFLE_MAX];
static rifles_t rifles;
static const rifles_t rifles_default = {.in_use = -1};
static SemaphoreHandle_t status_mutex = NULL;
HEAPS_CAPS_ATTR static ballistics_status_t status;

// Standard air at sea level, typed, until the shooter enters theirs or chooses the Kestrel
static const ballistics_weather_t weather_default = {
    .source = BALLISTICS_WEATHER_HAND,
    .pressure_given = BALLISTICS_PRESSURE_STATION,
    .temperature_x10 = 150,
    .station_x10 = 10132,
    .humidity_pct = 50,
    .latitude_x10 = 0,
    .altitude_m = 0,
    .sea_level_x10 = 10132,
};
HEAPS_CAPS_ATTR static ballistics_weather_t weather;
static int64_t kestrel_weather_us = -1;     // when the Kestrel's weather last arrived
static bool kestrel_wind_wanted = false;    // the live read asked for gives the stage's wind
static int kestrel_wind_count = 0;          // on the line of the reference among this many targets

// An empty stage, no target aimed, the wind from 3:00
static const ballistics_stage_t stage_default = {
    .wind_from_x10 = 900,
    .target = {[0 ... BALLISTICS_STAGE_MAX - 1] = {.angle_x10 = BALLISTICS_NOT_AIMED}},
};
HEAPS_CAPS_ATTR static ballistics_stage_t stage;
static uint32_t change_count;           // the stage, the weather or the rifle changed
static int64_t sent_us = -1;            // when Send went through, since the unit started
static esp_err_t save_stage(bool changed);


// Under status_mutex: the stage, the weather or the rifle changed, so the holds on the dope card are no longer the
// stage's. True when that turned a sent stage to Changed since sent, which is stored with the stage
static bool note_change(bool changed) {
    if (!changed) {
        return false;
    }
    change_count++;
    if (stage.sent == BALLISTICS_SENT) {
        stage.sent = BALLISTICS_CHANGED_SINCE_SENT;
        return true;
    }
    return false;
}
// A copy of the stage to store or to solve, off the callers' stacks; any task, one at a time
static SemaphoreHandle_t scratch_mutex = NULL;
// The rifle the resolver holds and the one the unit says is in use change in one step under this lock: a rifle taken
// from the Kestrel (its task) and one chosen on the unit (LVGL, the remote control) never cross. Taken before the two
// locks above
static SemaphoreHandle_t rifle_mutex = NULL;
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
    xSemaphoreTake(scratch_mutex, portMAX_DELAY);    // the resolver, one caller at a time
    int64_t start = esp_timer_get_time();
    esp_err_t ret = resolver_solve(&weather, &shot, &holds);
    uint32_t took_ms = (uint32_t) ((esp_timer_get_time() - start) / 1000);
    xSemaphoreGive(scratch_mutex);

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


static esp_err_t save_slot(int index) {
    char ns[16];
    snprintf(ns, sizeof(ns), RIFLE_SLOT_NAMESPACE, index);
    return save_config(ns, &slots[index], sizeof(slots[index]));
}


// Decode a rifle for the resolver: the one in use from now on. Under the resolver's lock
static esp_err_t set_resolver_rifle(const uint8_t * record, size_t len, resolver_rifle_info_t * info) {
    xSemaphoreTake(scratch_mutex, portMAX_DELAY);
    const esp_err_t ret = resolver_set_rifle(record, len, info);
    xSemaphoreGive(scratch_mutex);
    return ret;
}


// Kept rifle `index`'s numbers, NULL when it has none
static void note_slot_info(int index, const resolver_rifle_info_t * info) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    slot_info_known[index] = info != NULL;
    if (info != NULL) {
        slot_info[index] = *info;
    }
    status.rifle_id++;      // the list shows the kept rifles' numbers
    xSemaphoreGive(status_mutex);
}


// The rifle in use is now kept rifle `index` (-1: none), with these numbers; stored. `changed`: the holds may differ
// (another rifle, or the same one with a new record), so the card is no longer as sent
static void set_in_use(int index, const resolver_rifle_info_t * info, bool changed) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    rifles.in_use = (int8_t) index;
    status.have_rifle = index >= 0;
    status.rifle_id++;
    if (info != NULL) {
        status.rifle = *info;
        slot_info[index] = *info;
        slot_info_known[index] = true;
    }
    const bool save_sent = note_change(changed);
    xSemaphoreGive(status_mutex);
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_config(RIFLES_NAMESPACE, &rifles, sizeof(rifles)));
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_stage(save_sent));
}


// The resolver holds the rifle in use again, after a record that did not decode or was only looked at. rifle_mutex held
static void reload_rifle_in_use(void) {
    const int using = ballistics_rifle_in_use();
    if (using >= 0 && slots[using].have) {
        resolver_rifle_info_t info;
        ESP_ERROR_CHECK_WITHOUT_ABORT(set_resolver_rifle(slots[using].record, sizeof(slots[using].record), &info));
    }
}


// A rifle received (read from the Kestrel, or sent by the app): kept, and in use. Its name's place, else an empty
// one, else the one received longest ago. rifle_mutex held
static esp_err_t take_rifle(const uint8_t * record, size_t len, kestrel_gun_source_t source, bool replace_kept) {
    resolver_rifle_info_t info;
    esp_err_t ret = set_resolver_rifle(record, len, &info);
    if (ret != ESP_OK) {
        reload_rifle_in_use();
        return ret;
    }
    // The app's Override: the kept rifles go once this one is known to be good
    for (int i = 0; i < BALLISTICS_RIFLE_MAX && replace_kept; i++) {
        if (slots[i].have) {
            ESP_LOGI(TAG, "rifle %s, kept as %d, replaced by the app's guns", slots[i].name, i);
            slots[i] = slot_default;
            note_slot_info(i, NULL);
            ESP_ERROR_CHECK_WITHOUT_ABORT(save_slot(i));
        }
    }
    int index = -1;
    for (int i = 0; i < BALLISTICS_RIFLE_MAX && index < 0; i++) {
        if (slots[i].have && strncmp(slots[i].name, info.name, sizeof(slots[i].name)) == 0) {
            index = i;
        }
    }
    for (int i = 0; i < BALLISTICS_RIFLE_MAX && index < 0; i++) {
        if (!slots[i].have) {
            index = i;
        }
    }
    if (index < 0) {
        index = 0;
        for (int i = 1; i < BALLISTICS_RIFLE_MAX; i++) {
            if (slots[i].taken < slots[index].taken) {
                index = i;
            }
        }
        ESP_LOGI(TAG, "rifle %s replaces %s, received longest ago", info.name, slots[index].name);
    }
    rifle_slot_t * s = &slots[index];
    const bool changed = !s->have || index != ballistics_rifle_in_use() ||
                         memcmp(s->record, record, sizeof(s->record)) != 0;
    s->have = 1;
    s->source = (uint8_t) source;
    s->taken = ++rifles.taken;
    strlcpy(s->name, info.name, sizeof(s->name));
    memcpy(s->record, record, sizeof(s->record));
    ret = save_slot(index);
    ESP_LOGI(TAG, "rifle %s in use, kept as %d (%s): MV %.1f m/s, %s BC %.3f, %.1f g, zero %.0f m, sight %.1f mm, "
             "twist %.0f mm", info.name, index, ret == ESP_OK ? "saved" : esp_err_to_name(ret),
             info.muzzle_velocity_ms, info.drag_model, info.bc, info.bullet_mass_g, info.zero_range_m,
             info.sight_height_mm, info.twist_mm);
    set_in_use(index, &info, changed);
    return ret;
}


bool ballistics_rifle_name(int index, char * buf, size_t size) {
    if (index < 0 || index >= BALLISTICS_RIFLE_MAX || !slots[index].have) {
        return false;
    }
    strlcpy(buf, slots[index].name, size);
    return true;
}


bool ballistics_rifle_info(int index, resolver_rifle_info_t * info) {
    if (index < 0 || index >= BALLISTICS_RIFLE_MAX) {
        return false;
    }
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool known = slots[index].have && slot_info_known[index];
    if (known) {
        *info = slot_info[index];
    }
    xSemaphoreGive(status_mutex);
    return known;
}


int ballistics_rifle_in_use(void) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const int index = rifles.in_use;
    xSemaphoreGive(status_mutex);
    return index;
}


esp_err_t ballistics_use_rifle(int index) {
    if (index < 0 || index >= BALLISTICS_RIFLE_MAX || !slots[index].have) {
        return ESP_ERR_INVALID_ARG;
    }
    resolver_rifle_info_t info;
    xSemaphoreTake(rifle_mutex, portMAX_DELAY);
    const esp_err_t ret = set_resolver_rifle(slots[index].record, sizeof(slots[index].record), &info);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "kept rifle %d does not decode: %s", index, esp_err_to_name(ret));
        reload_rifle_in_use();
    }
    else {
        ESP_LOGI(TAG, "rifle %s in use, kept as %d", info.name, index);
        set_in_use(index, &info, index != ballistics_rifle_in_use());
    }
    xSemaphoreGive(rifle_mutex);
    return ret;
}


esp_err_t ballistics_delete_rifle(int index) {
    if (index < 0 || index >= BALLISTICS_RIFLE_MAX || !slots[index].have) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(rifle_mutex, portMAX_DELAY);
    ESP_LOGI(TAG, "rifle %s, kept as %d, deleted", slots[index].name, index);
    slots[index] = slot_default;
    note_slot_info(index, NULL);
    const esp_err_t ret = save_slot(index);
    if (ballistics_rifle_in_use() == index) {
        set_in_use(-1, NULL, true);
    }
    xSemaphoreGive(rifle_mutex);
    return ret;
}


kestrel_gun_source_t ballistics_rifle_source(int index) {
    if (index < 0 || index >= BALLISTICS_RIFLE_MAX || !slots[index].have) {
        return KESTREL_GUN_FROM_5700;
    }
    return slots[index].source == KESTREL_GUN_FROM_APP ? KESTREL_GUN_FROM_APP : KESTREL_GUN_FROM_5700;
}


// On the Kestrel service's task: the kept rifles as a meter's guns for the Kestrel app, in the list's order
static bool gun_lookup(int position, uint8_t record[KL_GUN_RECORD_SIZE], bool * in_use) {
    _Static_assert(RESOLVER_RECORD_SIZE == KL_GUN_RECORD_SIZE, "a kept rifle is a gun record");
    const int using = ballistics_rifle_in_use();
    for (int i = 0, n = 0; i < BALLISTICS_RIFLE_MAX; i++) {
        if (!slots[i].have) {
            continue;
        }
        if (n++ == position) {
            memcpy(record, slots[i].record, KL_GUN_RECORD_SIZE);
            *in_use = i == using;
            return true;
        }
    }
    return false;
}


// The guns read for picking: each one's numbers, worked out as it arrives (ADR-027 step 6)
HEAPS_CAPS_ATTR static resolver_rifle_info_t list_info[KESTREL_GUN_LIST_MAX];
static bool list_known[KESTREL_GUN_LIST_MAX];


// On the Kestrel service's task, as each gun is read for picking. Working one out makes it the resolver's rifle, so
// the one in use is put back under the same lock: no solve in between sees the listed gun
static void on_gun_listed(int slot, const uint8_t * record) {
    resolver_rifle_info_t info;
    resolver_rifle_info_t in_use_info;
    xSemaphoreTake(rifle_mutex, portMAX_DELAY);     // the rifle in use does not change under this
    const int using = ballistics_rifle_in_use();
    xSemaphoreTake(scratch_mutex, portMAX_DELAY);
    const esp_err_t ret = resolver_set_rifle(record, KL_GUN_RECORD_SIZE, &info);
    if (using >= 0 && slots[using].have) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(resolver_set_rifle(slots[using].record, sizeof(slots[using].record),
                                                         &in_use_info));
    }
    xSemaphoreGive(scratch_mutex);
    xSemaphoreGive(rifle_mutex);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "listed gun in slot %d does not decode: %s", slot, esp_err_to_name(ret));
    }
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    list_known[slot] = ret == ESP_OK;
    if (ret == ESP_OK) {
        list_info[slot] = info;
    }
    xSemaphoreGive(status_mutex);
}


bool ballistics_gun_list_info(int slot, resolver_rifle_info_t * info) {
    if (slot < 0 || slot >= KESTREL_GUN_LIST_MAX || !(kestrel_get_status().guns_read & (1U << slot))) {
        return false;
    }
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool known = list_known[slot];
    if (known) {
        *info = list_info[slot];
    }
    xSemaphoreGive(status_mutex);
    return known;
}


// On the Kestrel service's task, after a rifle read or a gun sent from the app. ESP_OK: kept and in use
static esp_err_t on_rifle_read(const uint8_t * record, size_t len, const kl_live_t * live,
                               kestrel_gun_source_t source, bool replace_kept) {
    xSemaphoreTake(rifle_mutex, portMAX_DELAY);
    const esp_err_t ret = take_rifle(record, len, source, replace_kept);
    if (ret == ESP_OK && live != NULL) {
        check_against_kestrel(live);    // under the lock: the holds compared are this rifle's
    }
    xSemaphoreGive(rifle_mutex);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "the Kestrel's rifle was not taken: %s", esp_err_to_name(ret));
        return ret;
    }
    // The decode and the solve run on the Kestrel service's stack
    ESP_LOGI(TAG, "kestrel stack: %u of %u bytes never used", (unsigned) uxTaskGetStackHighWaterMark(NULL),
             (unsigned) KESTREL_SERVICE_TASK_STACK);
    return ESP_OK;
}


ballistics_weather_t ballistics_get_weather(void) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    ballistics_weather_t copy = weather;
    xSemaphoreGive(status_mutex);
    return copy;
}


float ballistics_station_pressure_hpa(const ballistics_weather_t * w) {
    if (w->source == BALLISTICS_WEATHER_HAND && w->pressure_given == BALLISTICS_PRESSURE_ALTITUDE) {
        // The standard atmosphere's pressure at that height, from the sea-level pressure (a weather report's)
        return w->sea_level_x10 / 10.0f * powf(1.0f - 2.25577e-5f * w->altitude_m, 5.25588f);
    }
    return w->station_x10 / 10.0f;
}


float ballistics_density_altitude_m(const ballistics_weather_t * w) {
    // The air's density from its pressure, temperature and water vapour, then the standard atmosphere's height of it
    const float t_c = w->temperature_x10 / 10.0f;
    const float t_k = t_c + 273.15f;
    const float vapour_hpa = w->humidity_pct / 100.0f * 6.1078f * powf(10.0f, 7.5f * t_c / (t_c + 237.3f));
    const float dry_hpa = ballistics_station_pressure_hpa(w) - vapour_hpa;
    const float density = dry_hpa * 100.0f / (287.058f * t_k) + vapour_hpa * 100.0f / (461.495f * t_k);
    return 44330.8f * (1.0f - powf(density / 1.225f, 0.234969f));
}


int32_t ballistics_kestrel_weather_age_s(void) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const int64_t at = kestrel_weather_us;
    xSemaphoreGive(status_mutex);
    return at < 0 ? -1 : (int32_t) ((esp_timer_get_time() - at) / 1000000);
}


static int16_t to_x10(float value) {
    return (int16_t) lroundf(value * 10.0f);
}


// On the Kestrel service's task: every live solution the unit reads. Its weather is taken when the weather's source is
// the Kestrel; it is stored only from a one-off read, so Stream's readings (one a second or so) write nothing
static void on_live(const kl_live_t * live, kestrel_live_source_t source) {
    bool save_weather = false;
    bool save_wind = false;     // the stage: its wind, or its sent state
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    if (weather.source == BALLISTICS_WEATHER_KESTREL) {
        ballistics_weather_t w = weather;
        if (isfinite(live->temperature_c)) {
            w.temperature_x10 = to_x10(live->temperature_c);
        }
        if (isfinite(live->pressure_hpa)) {
            w.station_x10 = to_x10(live->pressure_hpa);
        }
        if (isfinite(live->humidity_pct)) {
            w.humidity_pct = (int16_t) lroundf(live->humidity_pct);
        }
        if (isfinite(live->latitude_deg)) {
            w.latitude_x10 = to_x10(live->latitude_deg);
        }
        const bool changed = memcmp(&w, &weather, sizeof(w)) != 0;
        weather = w;
        kestrel_weather_us = esp_timer_get_time();
        save_wind |= note_change(changed);
        save_weather = changed && source != KESTREL_LIVE_STREAM;
    }
    if (source == KESTREL_LIVE_ASKED && kestrel_wind_wanted) {
        // The Kestrel's current target: its two wind speeds and where its wind comes from on that target's line, taken
        // as the reference's line
        kestrel_wind_wanted = false;
        const long wind = isfinite(live->wind_speed1_ms) ? lroundf(live->wind_speed1_ms * 10.0f) : 0;
        const long gust = isfinite(live->wind_speed2_ms) ? lroundf(live->wind_speed2_ms * 10.0f) : 0;
        const float relative = isfinite(live->wind_direction_deg) ? live->wind_direction_deg : 90.0f;
        const long from = lroundf((relative + ballistics_reference_deg(&stage, kestrel_wind_count)) * 10.0f);
        stage.wind_x10 = (uint16_t) (wind < 0 ? 0 : wind > 200 ? 200 : wind);
        stage.gust_x10 = (uint16_t) (gust == wind || gust < 0 ? 0 : gust > 200 ? 200 : gust);
        stage.wind_from_x10 = (uint16_t) (((from % 3600) + 3600) % 3600);
        note_change(true);
        save_wind = true;
        ESP_LOGI(TAG, "stage wind from the Kestrel: %.1f / %.1f m/s from %.0f deg", live->wind_speed1_ms,
                 live->wind_speed2_ms, live->wind_direction_deg);
    }
    const ballistics_weather_t copy = weather;
    xSemaphoreGive(status_mutex);

    if (save_weather) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(save_config(WEATHER_NAMESPACE, (void *) &copy, sizeof(copy)));
    }
    if (save_wind) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(save_stage(true));
    }
}


esp_err_t ballistics_read_kestrel(bool stage_wind, int count) {
    const esp_err_t ret = kestrel_request_live();
    if (ret != ESP_OK) {
        return ret;     // not started: the read that is running keeps what it was asked for
    }
    // This read's own: set once it is accepted, well before its answer (a Bluetooth connection away)
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    kestrel_wind_wanted = stage_wind;
    kestrel_wind_count = count;
    xSemaphoreGive(status_mutex);
    return ESP_OK;
}


esp_err_t ballistics_set_weather(const ballistics_weather_t * value) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool changed = memcmp(&weather, value, sizeof(weather)) != 0;
    weather = *value;
    const bool save_sent = note_change(changed);
    xSemaphoreGive(status_mutex);
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_stage(save_sent));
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


static int shown_count(int count) {
    return count < 0 ? 0 : count > BALLISTICS_STAGE_MAX ? BALLISTICS_STAGE_MAX : count;
}


// Past the card: each target keeps its range and loses its aim. Call with status_mutex held; true when one changed
static bool drop_hidden_aims(int count) {
    bool changed = false;
    for (int i = shown_count(count); i < BALLISTICS_STAGE_MAX; i++) {
        ballistics_target_t * t = &stage.target[i];
        changed |= t->angle_x10 != BALLISTICS_NOT_AIMED;
        t->angle_x10 = BALLISTICS_NOT_AIMED;
        t->inclination_x10 = 0;
    }
    return changed;
}


int ballistics_reference(const ballistics_stage_t * stage, int count) {
    for (int i = 0; i < shown_count(count); i++) {
        if (stage->target[i].range_m != 0 && stage->target[i].angle_x10 != BALLISTICS_NOT_AIMED) {
            return i;
        }
    }
    return -1;
}


float ballistics_reference_deg(const ballistics_stage_t * stage, int count) {
    const int i = ballistics_reference(stage, count);
    return i < 0 ? 0.0f : stage->target[i].angle_x10 / 10.0f;
}


int32_t ballistics_magnetic_x10(const ballistics_stage_t * stage, int32_t frame_x10) {
    return ((frame_x10 + stage->north_x10) % 3600 + 3600) % 3600;
}


// The holds of the card's targets do not depend on it, so the dope card stays as it stands
esp_err_t ballistics_start_frame(uint16_t north_x10, int count) {
    north_x10 %= 3600;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    bool changed = stage.north_x10 != north_x10;
    stage.north_x10 = north_x10;
    changed |= drop_hidden_aims(count);
    xSemaphoreGive(status_mutex);
    return save_stage(changed);
}


esp_err_t ballistics_set_stage_wind(uint16_t wind_x10, uint16_t gust_x10, uint16_t wind_from_x10) {
    wind_from_x10 %= 3600;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool changed = stage.wind_x10 != wind_x10 || stage.gust_x10 != gust_x10 ||
                         stage.wind_from_x10 != wind_from_x10;
    stage.wind_x10 = wind_x10;
    stage.gust_x10 = gust_x10;
    stage.wind_from_x10 = wind_from_x10;
    note_change(changed);
    xSemaphoreGive(status_mutex);
    return save_stage(changed);
}


esp_err_t ballistics_clear_stage(int count) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const uint16_t sent = stage.sent;       // the dope card keeps what was sent
    drop_hidden_aims(count);
    ballistics_target_t hidden[BALLISTICS_STAGE_MAX];
    memcpy(hidden, stage.target, sizeof(hidden));
    stage = stage_default;
    stage.sent = sent;
    for (int i = shown_count(count); i < BALLISTICS_STAGE_MAX; i++) {
        stage.target[i] = hidden[i];
    }
    note_change(true);
    xSemaphoreGive(status_mutex);
    return save_stage(true);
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
    note_change(changed);
    xSemaphoreGive(status_mutex);
    return save_stage(changed);
}


esp_err_t ballistics_set_target_aim(int index, int16_t angle_x10, int16_t inclination_x10) {
    if (index < 0 || index >= BALLISTICS_STAGE_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    if (angle_x10 == BALLISTICS_NOT_AIMED) {
        inclination_x10 = 0;
    }
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    ballistics_target_t * t = &stage.target[index];
    const bool changed = t->angle_x10 != angle_x10 || t->inclination_x10 != inclination_x10;
    t->angle_x10 = angle_x10;
    t->inclination_x10 = inclination_x10;
    note_change(changed);
    xSemaphoreGive(status_mutex);
    return save_stage(changed);
}


esp_err_t ballistics_mark_sent(uint32_t solved_count) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool current = solved_count == change_count;
    stage.sent = current ? BALLISTICS_SENT : BALLISTICS_CHANGED_SINCE_SENT;
    sent_us = current ? esp_timer_get_time() : -1;
    xSemaphoreGive(status_mutex);
    return save_stage(true);
}


int32_t ballistics_sent_age_s(void) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const int64_t at = stage.sent == BALLISTICS_SENT ? sent_us : -1;
    xSemaphoreGive(status_mutex);
    return at < 0 ? -1 : (int32_t) ((esp_timer_get_time() - at) / 1000000);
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
    const float reference_deg = ballistics_reference_deg(s, count);

    const resolver_weather_t air = {
        .temperature_c = w.temperature_x10 / 10.0f,
        .station_pressure_hpa = ballistics_station_pressure_hpa(&w),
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

        // The wind is one direction on the ground: on a target to the right it comes more from ahead
        float from_deg = s->wind_from_x10 / 10.0f;
        from_deg -= t->angle_x10 != BALLISTICS_NOT_AIMED ? t->angle_x10 / 10.0f : reference_deg;
        from_deg = fmodf(fmodf(from_deg, 360.0f) + 360.0f, 360.0f);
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


esp_err_t ballistics_resolver_solve(const resolver_weather_t * weather, const resolver_shot_t * shot,
                                    resolver_holds_t * holds) {
    xSemaphoreTake(scratch_mutex, portMAX_DELAY);    // the resolver, one caller at a time
    esp_err_t ret = resolver_solve(weather, shot, holds);
    xSemaphoreGive(scratch_mutex);
    return ret;
}


esp_err_t ballistics_init(void) {
    status_mutex = xSemaphoreCreateMutex();
    scratch_mutex = xSemaphoreCreateMutex();
    rifle_mutex = xSemaphoreCreateMutex();
    if (status_mutex == NULL || scratch_mutex == NULL || rifle_mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }

    ESP_ERROR_CHECK_WITHOUT_ABORT(load_config(WEATHER_NAMESPACE, &weather, &weather_default, sizeof(weather)));
    ESP_ERROR_CHECK_WITHOUT_ABORT(load_config(STAGE_NAMESPACE, &stage, &stage_default, sizeof(stage)));
    for (size_t i = 0; i < sizeof(old_stage_namespaces) / sizeof(old_stage_namespaces[0]); i++) {
        nvs_iterator_t old_entry = NULL;
        if (nvs_entry_find(NVS_DEFAULT_PART_NAME, old_stage_namespaces[i], NVS_TYPE_ANY, &old_entry) != ESP_OK) {
            continue;
        }
        nvs_release_iterator(old_entry);
        nvs_handle_t old_stage;
        if (nvs_open(old_stage_namespaces[i], NVS_READWRITE, &old_stage) == ESP_OK) {
            ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_erase_all(old_stage));
            ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_commit(old_stage));
            nvs_close(old_stage);
            ESP_LOGI(TAG, "The stage kept as %s dropped", old_stage_namespaces[i]);
        }
    }

    // The kept rifles, and the one in use
    ESP_ERROR_CHECK_WITHOUT_ABORT(load_config(RIFLES_NAMESPACE, &rifles, &rifles_default, sizeof(rifles)));
    bool any_kept = false;
    for (int i = 0; i < BALLISTICS_RIFLE_MAX; i++) {
        char ns[16];
        snprintf(ns, sizeof(ns), RIFLE_SLOT_NAMESPACE, i);
        ESP_ERROR_CHECK_WITHOUT_ABORT(load_config(ns, &slots[i], &slot_default, sizeof(slots[i])));
        any_kept |= slots[i].have != 0;
    }
    if (!any_kept) {
        // Step 1's one rifle, kept as the first; emptied once read, so deleting every kept rifle does not bring it back
        rifle_store_t * old = heap_caps_calloc(1, sizeof(rifle_store_t), MALLOC_CAP_SPIRAM);
        static const rifle_store_t old_default = {0};
        if (old != NULL && load_config(RIFLE_NAMESPACE, old, &old_default, sizeof(*old)) == ESP_OK && old->have) {
            ESP_ERROR_CHECK_WITHOUT_ABORT(take_rifle(old->record, sizeof(old->record), KESTREL_GUN_FROM_5700, false));
            old->have = 0;
            ESP_ERROR_CHECK_WITHOUT_ABORT(save_config(RIFLE_NAMESPACE, old, sizeof(*old)));
        }
        heap_caps_free(old);
    }
    else {
        // Each kept rifle's numbers for the list, the one in use last, so it is the resolver's
        for (int i = 0; i < BALLISTICS_RIFLE_MAX; i++) {
            resolver_rifle_info_t info;
            if (slots[i].have && i != rifles.in_use &&
                set_resolver_rifle(slots[i].record, sizeof(slots[i].record), &info) == ESP_OK) {
                note_slot_info(i, &info);
            }
        }
    }
    if (any_kept && rifles.in_use >= 0 && rifles.in_use < BALLISTICS_RIFLE_MAX && slots[rifles.in_use].have) {
        resolver_rifle_info_t info;
        const esp_err_t ret = set_resolver_rifle(slots[rifles.in_use].record, sizeof(slots[rifles.in_use].record),
                                                 &info);
        if (ret == ESP_OK) {
            status.have_rifle = true;
            status.rifle_id++;
            status.rifle = info;
            note_slot_info(rifles.in_use, &info);
            ESP_LOGI(TAG, "rifle %s in use, kept as %d", info.name, rifles.in_use);
        }
        else {
            ESP_LOGW(TAG, "the rifle in use does not decode: %s", esp_err_to_name(ret));
        }
    }

    kestrel_set_rifle_listener(on_rifle_read);
    kestrel_set_gun_lookup(gun_lookup);
    kestrel_set_gun_listed_listener(on_gun_listed);
    kestrel_set_live_listener(on_live);
    return ESP_OK;
}
