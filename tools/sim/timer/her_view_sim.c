/* The PC's stand-in for her face (devices/timer/main/her): no pack of hers, so the timer's screens are drawn in
 * Standard. Drawing her here, from her pack through the same engine, is still to come (ADR-036, 36.10) */

#include "her_view.h"

void her_pack_start(void) {
}

bool her_present(void) {
    return false;
}

void her_view_create(lv_obj_t *parent, uint8_t dim) {
    (void)parent;
    (void)dim;
}

void her_view_delete(void) {
}

bool her_view_shown(void) {
    return false;
}

bool her_view_express(const char *name) {
    (void)name;
    return false;
}

void her_view_dim(uint8_t dim) {
    (void)dim;
}

const char *her_view_touch(int32_t x, int32_t y) {
    (void)x;
    (void)y;
    return NULL;
}

const char *her_name(void) {
    return "none";
}

void her_view_stats(uint32_t *frames, uint32_t *mean_us, uint32_t *max_us, uint32_t *area_pct) {
    *frames = *mean_us = *max_us = *area_pct = 0;
}
