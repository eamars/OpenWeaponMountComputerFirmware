/*
 * The holds on the Tab5: from the resolver (components/resolver, ADR-023), through the care the unit takes of it too
 * (resolver_rifle), with the unit's inputs, so the same rifle and weather give the same holds on both. No compass gives
 * the direction of fire on either, so it counts as north (ADR-019).
 */
#include <math.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "kestrel_link.h"
#include "resolver_rifle.h"
#include "st_holds.h"
#include "st_platform.h"

#define KEPT 512                                /* holds worked out, by what they were worked out for */
#define TRY_AGAIN_US 2000000                    /* a rifle's file that did not read: the card may be back by then */

bool st_holds_decode(const uint8_t *record, size_t len, st_rifle_values_t *out) {
    resolver_rifle_info_t info;
    if (resolver_rifle_look(record, len, &info) != ESP_OK) {
        return false;
    }
    memset(out, 0, sizeof *out);
    st_copy(out->name, sizeof out->name, info.name);
    out->velocity_ms = info.muzzle_velocity_ms;
    out->zero_m = info.zero_range_m;
    out->sight_mm = info.sight_height_mm;
    out->twist_mm = info.twist_mm;
    out->bc = info.bc;
    out->bullet_g = info.bullet_mass_g;
    out->diameter_mm = info.bullet_diameter_mm;
    st_copy(out->drag, sizeof out->drag, info.drag_model);
    return true;
}

bool st_holds_resolver(void) {
    return resolver_present();
}

typedef struct {
    float range_m, inclination_deg, wind_ms, gust_ms, from_deg;
} shot_t;
typedef struct {
    shot_t shot;
    bool used, has;
    st_hold_t hold;
} kept_t;
static kept_t *s_kept;
static bool s_rifle;                            /* the rifle in use is the resolver's */
static resolver_weather_t s_air;

static void forget_kept(void) {
    if (s_kept) {
        memset(s_kept, 0, KEPT * sizeof *s_kept);
    }
}

static bool s_looked;                           /* the rifle in use was given since the last change */

/* A rifle's record as it is solved with: its velocity the one given, or the one its hits gave, or the Kestrel's */
static bool rifle_given(const char *name, double velocity_ms) {
    static uint8_t record[ST_RIFLE_RECORD_SIZE];
    resolver_rifle_info_t info;
    st_rifle_t r;
    if (!st_rifles_record(name, record)) {
        return false;
    }
    if (velocity_ms <= 0 && st_rifles_in_use(&r)) {
        velocity_ms = r.trued_ms;
    }
    if (velocity_ms > 0) {
        kl_gun_record_set_velocity(record, (float)velocity_ms);
    }
    return resolver_rifle_use(record, sizeof record, &info) == ESP_OK;
}

/* The rifle in use given to the resolver, after each change to the rifles; true when there is one */
static bool rifle_ready(void) {
    static uint32_t seen;
    static int64_t again_us;
    const uint32_t now = st_rifles_changes();
    if (s_looked && now == seen && (!again_us || esp_timer_get_time() < again_us)) {
        return s_rifle;
    }
    s_looked = true;
    seen = now;
    again_us = 0;
    char name[48];
    const bool chosen = resolver_present() && st_platform_setting("rifle", name, sizeof name) && name[0];
    s_rifle = chosen && rifle_given(name, 0);
    if (!s_rifle) {
        resolver_rifle_none();
        again_us = chosen ? esp_timer_get_time() + TRY_AGAIN_US : 0;
    } else {
        ESP_LOGI("st_holds", "holds for the rifle in use");
    }
    forget_kept();
    return s_rifle;
}

bool st_holds_try(double velocity_ms) {
    char name[48];
    s_looked = false;                           /* whatever comes of it, the rifle is given again after */
    return resolver_present() && st_platform_setting("rifle", name, sizeof name) && name[0] && rifle_given(name, velocity_ms);
}

bool st_holds_tried(double range_m, double inclination_deg, const double air[ST_W_N], double *drop) {
    const resolver_weather_t in = {.temperature_c = (float)air[ST_W_TEMPERATURE], .station_pressure_hpa = (float)air[ST_W_PRESSURE],
                                   .humidity_pct = (float)air[ST_W_HUMIDITY], .latitude_deg = (float)air[ST_W_LATITUDE]};
    const resolver_shot_t to = {.range_m = (float)range_m, .inclination_deg = (float)inclination_deg};
    resolver_holds_t r = {0};
    if (resolver_holds(&in, &to, &r) != ESP_OK) {
        return false;
    }
    *drop = -r.elevation_mil;
    return true;
}

void st_holds_try_end(void) {
    s_looked = false;
    rifle_ready();
}

bool st_holds_present(void) {
    return rifle_ready();
}

bool st_holds_air(void) {
    const st_weather_t w = st_platform_weather();
    return w.known[ST_W_TEMPERATURE] && w.known[ST_W_PRESSURE];
}

/* The air in use, rounded as the unit keeps it; the holds kept for another are let go */
static bool air_ready(void) {
    const st_weather_t w = st_platform_weather();
    if (!w.known[ST_W_TEMPERATURE] || !w.known[ST_W_PRESSURE]) {
        return false;
    }
    const resolver_weather_t air = {
        .temperature_c = roundf((float)w.value[ST_W_TEMPERATURE] * 10) / 10,
        .station_pressure_hpa = roundf((float)w.value[ST_W_PRESSURE] * 10) / 10,
        .humidity_pct = w.known[ST_W_HUMIDITY] ? roundf((float)w.value[ST_W_HUMIDITY]) : 50,
        .latitude_deg = w.known[ST_W_LATITUDE] ? roundf((float)w.value[ST_W_LATITUDE] * 10) / 10 : 0,
    };
    if (memcmp(&air, &s_air, sizeof air) != 0) {
        s_air = air;
        forget_kept();
    }
    return true;
}

bool st_holds_for(double range_m, double inclination_deg, double wind_ms, double gust_ms, double from_deg,
                  st_hold_t *out) {
    if (!rifle_ready() || !air_ready()) {
        return false;
    }
    const bool still = wind_ms == 0 && gust_ms == 0;    /* no wind comes from nowhere: one place for it */
    const shot_t shot = {(float)range_m, (float)inclination_deg, (float)wind_ms, (float)gust_ms,
                         still ? 0 : (float)(fmod(fmod(from_deg, 360) + 360, 360))};
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < sizeof shot; i++) {
        h = (h ^ ((const uint8_t *)&shot)[i]) * 16777619u;
    }
    s_kept = s_kept ? s_kept : st_platform_big(KEPT * sizeof *s_kept);
    static bool cleared;
    if (s_kept && !cleared) {
        forget_kept();
        cleared = true;
    }
    kept_t one = {0}, *k = s_kept ? &s_kept[(h ^ h >> 16) % KEPT] : &one;
    if (!k->used || memcmp(&k->shot, &shot, sizeof shot) != 0) {
        const resolver_shot_t to = {.range_m = shot.range_m, .inclination_deg = shot.inclination_deg,
                                    .wind1_ms = shot.wind_ms, .wind2_ms = shot.gust_ms, .wind_from_deg = shot.from_deg};
        resolver_holds_t r = {0};
        k->shot = shot;
        k->used = true;
        k->has = resolver_holds(&s_air, &to, &r) == ESP_OK;
        /* the resolver signs them as the Kestrel does: up and right negative */
        k->hold = (st_hold_t){.drop = -r.elevation_mil, .wind = fabsf(r.wind1_mil), .gust = fabsf(r.wind2_mil),
                              .right = r.wind1_mil <= 0, .gust_right = r.wind2_mil <= 0};
    }
    *out = k->hold;
    return k->has;
}
