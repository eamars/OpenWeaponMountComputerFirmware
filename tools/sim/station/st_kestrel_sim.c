/*
 * The station's Kestrel on a PC (tools/sim): no radio. A read gives the four guns 35.5's board draws, the read still
 * going, so the page shows as drawn; Kestrel LiNK waits as a Kestrel and never hears a phone.
 */
#include <string.h>

#include "st_kestrel.h"
#include "st_platform.h"

static st_kestrel_status_t s = {.state = ST_K_IDLE, .selected = -1, .receive_name = "ELITE - 7654321"};

static const struct {
    const char *name;
    double v, zero, sight, twist_mm, bc, grains, inch;
    const char *drag;
} GUNS[] = {
    {"6.5cm-147-24", 838, 100, 48, 203.2, 0.315, 147, 0.264, "G7"},
    {"22-lapua-mm", 327, 50, 50, 406.4, 0.13, 40, 0.223, "G1"},
    {"308-175-20", 830, 100, 50, 254, 0.243, 175, 0.308, "G7"},
    {"243-105-24", 905, 100, 50, 190.5, 0.28, 105, 0.243, "G7"},
};
#define N_GUNS 4

void st_kestrel_start(void) {
}

void st_kestrel_status(st_kestrel_status_t *out) {
    *out = s;
}

bool st_kestrel_search(void) {
    s.state = ST_K_DONE;
    s.found = 1;
    strcpy(s.found_names[0], "ELITE - 2613496");
    s.seq++;
    return true;
}

bool st_kestrel_pick(int found) {
    if (found < 0 || found >= s.found) {
        return false;
    }
    st_copy(s.kestrel, sizeof s.kestrel, s.found_names[found]);
    s.seq++;
    return true;
}

void st_kestrel_forget(void) {
}

bool st_kestrel_read_guns(void) {
    s.state = ST_K_READING;
    strcpy(s.message, "Reading the guns");
    s.guns = s.read = N_GUNS;
    s.selected = 0;
    s.all = false;
    s.seq++;
    return true;
}

bool st_kestrel_gun(int slot, st_gun_t *out) {
    memset(out, 0, sizeof *out);
    if (slot < 0 || slot >= s.read) {
        return false;
    }
    out->slot = slot;
    out->known = true;
    st_copy(out->v.name, sizeof out->v.name, GUNS[slot].name);
    out->v.velocity_ms = GUNS[slot].v;
    out->v.zero_m = GUNS[slot].zero;
    out->v.sight_mm = GUNS[slot].sight;
    out->v.twist_mm = GUNS[slot].twist_mm;
    out->v.bc = GUNS[slot].bc;
    out->v.bullet_g = GUNS[slot].grains / 15.4323584;
    out->v.diameter_mm = GUNS[slot].inch * 25.4;
    st_copy(out->v.drag, sizeof out->v.drag, GUNS[slot].drag);
    return true;
}

bool st_kestrel_keep(uint32_t slots, int in_use) {
    (void)slots;
    (void)in_use;
    s.state = ST_K_DONE;
    strcpy(s.message, "Kept");
    s.seq++;
    return true;
}

bool st_kestrel_receive(void) {
    s.state = ST_K_RECEIVING;
    strcpy(s.message, "Waiting for the phone");
    s.seq++;
    return true;
}

void st_kestrel_stop(void) {
    s.state = ST_K_IDLE;
    s.seq++;
}
