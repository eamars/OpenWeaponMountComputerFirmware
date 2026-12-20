/*
 * The holds on the Tab5: from the resolver (components/resolver, ADR-023), which takes a rifle as the Kestrel sends
 * it, as the unit's does. It reads a rifle's values when the rifle is kept; the holds themselves are still to come,
 * so until then the station works out none and says so.
 */
#include <string.h>

#include "resolver.h"
#include "st_holds.h"
#include "st_platform.h"

bool st_holds_decode(const uint8_t *record, size_t len, st_rifle_values_t *out) {
    resolver_rifle_info_t info;
    if (resolver_set_rifle(record, len, &info) != ESP_OK) {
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
    return false;
}

bool st_holds_present(void) {
    return false;
}

bool st_holds_for(double range_m, double wind_ms, double gust_ms, double from_deg, st_hold_t *out) {
    (void)range_m;
    (void)wind_ms;
    (void)gust_ms;
    (void)from_deg;
    (void)out;
    return false;
}
