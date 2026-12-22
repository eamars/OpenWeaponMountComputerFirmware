/*
 * The timer's hardware on a PC (tools/sim): the sample clock is the sim's own clock (the window's ticks, or a script's
 * time in --snap), a beep is played at once, the battery is the world's, chance is seeded so a snap is the same each run.
 */
#include <stdint.h>
#include <stdio.h>

#include "her_view.h"
#include "sim_timer.h"
#include "tm_platform.h"
#include "tm_run.h"

static uint64_t s_ms;
static int s_battery = 82;
static uint32_t s_seed = 12345;

void sim_timer_set_ms(uint64_t ms) {
    s_ms = ms;
}

uint64_t sim_timer_ms(void) {
    return s_ms;
}

uint64_t tm_platform_samples(void) {
    return s_ms * (TM_SAMPLE_RATE / 1000);
}

void tm_platform_beep(uint32_t hz, uint32_t ms) {
    fprintf(stderr, "beep %u Hz %u ms at %.2f s\n", (unsigned)hz, (unsigned)ms, (double)s_ms / 1000.0);
    tm_run_beep_started(tm_platform_samples());
}

void sim_timer_battery(int pct) {
    s_battery = pct;
}

int tm_platform_battery_pct(void) {
    return s_battery;
}

uint32_t tm_platform_random(void) {
    s_seed = s_seed * 1103515245u + 12345u;         /* the same wait every run: snaps are reproducible */
    return (s_seed >> 8) & 0xFFFFFF;
}

void tm_platform_keep(const tm_kept_t *kept, size_t size) {
    (void)kept;
    (void)size;                                     /* a PC keeps nothing: every run of the sim starts afresh */
}

bool tm_platform_kept(tm_kept_t *kept) {
    (void)kept;
    return false;
}

void tm_platform_settings_save(const tm_settings_t *s, size_t size) {
    (void)s;
    (void)size;
}

bool tm_platform_settings_load(tm_settings_t *s, const tm_settings_t *defaults, size_t size) {
    (void)s;
    (void)defaults;
    (void)size;
    return false;
}

static float s_level = -55.0f, s_line = -12.0f;

void sim_timer_sound(float peak_db) {
    s_level = peak_db;
    if (peak_db >= s_line) {
        tm_run_sound(tm_platform_samples(), peak_db);
    }
}

void tm_platform_shot_line(float line_db) {
    s_line = line_db;
}

float tm_platform_level(void) {
    float l = s_level;
    s_level = -55.0f;                               /* a quiet room, but for the sound just made */
    return l;
}

void tm_platform_brightness(uint8_t percent) {
    fprintf(stderr, "brightness %u%% at %.2f s\n", percent, (double)s_ms / 1000.0);
}

bool tm_platform_has_skin(uint8_t skin) {
    return skin == TM_SKIN_STANDARD || her_pack_in_flash(skin);
}

void tm_platform_dark(bool dark) {
    fprintf(stderr, "screen %s at %.2f s\n", dark ? "dark" : "on", (double)s_ms / 1000.0);
}

void tm_platform_power_off(void) {
    fprintf(stderr, "off at %.2f s\n", (double)s_ms / 1000.0);
}

void tm_platform_reboot(void) {
    fprintf(stderr, "reboot at %.2f s\n", (double)s_ms / 1000.0);
}

void tm_platform_buzz(uint32_t ms) {
    fprintf(stderr, "buzz %u ms at %.2f s\n", (unsigned)ms, (double)s_ms / 1000.0);
}

void tm_platform_test_beep(void) {
    fprintf(stderr, "test beep at %.2f s\n", (double)s_ms / 1000.0);
}

void tm_platform_identity(char *name, size_t name_size, char *version, size_t version_size) {
    snprintf(name, name_size, "owmc-timer-sim");
    snprintf(version, version_size, "the sim");
}
