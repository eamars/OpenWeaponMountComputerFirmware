/*
 * The holds on the Tab5: from the resolver (components/resolver, ADR-023) once a station's rifle can be given to it.
 * Its interface takes a rifle as the Kestrel sends it; a rifle typed on the station (35.5) needs it to take a rifle's
 * values too, which comes with the Rifles page. Until then the station works out no holds and says so.
 */
#include "resolver.h"
#include "st_holds.h"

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
