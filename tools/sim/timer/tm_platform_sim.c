/*
 * The timer's hardware on a PC (tools/sim): the sample clock is the sim's own clock (the window's ticks, or a script's
 * time in --snap), a beep is played at once, the battery is the world's, chance is seeded so a snap is the same each run.
 */
#include <math.h>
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

static bool s_usb;
static tm_update_t s_update = {.percent = -1};

void sim_timer_usb(bool usb) {
    s_usb = usb;
}

bool tm_platform_on_usb(void) {
    return s_usb;
}

static bool s_charging, s_fell_back;
static tm_wifi_t s_wifi = {.state = TM_WIFI_JOINED, .known = true};

bool tm_platform_charging(void) {
    return s_charging;
}

void sim_timer_charging(bool on) {
    s_charging = on;
}

bool tm_platform_fell_back(char *version, size_t size) {
    snprintf(version, size, "v1.6.0");
    return s_fell_back;
}

void sim_timer_fell_back(bool on) {
    s_fell_back = on;
}

/* The state as a number of tm_wifi_state_t; the code is a timer's that is not real */
void sim_timer_wifi(int state, bool known, bool gave_up) {
    s_wifi.state = (tm_wifi_state_t)state;
    s_wifi.known = known;
    s_wifi.gave_up = gave_up;
    snprintf(s_wifi.code, sizeof s_wifi.code, "%s", state == TM_WIFI_SET_UP ?
             "{\"ver\":\"v1\",\"name\":\"OWMC_TIMER_7654321\",\"pop\":\"1a2b3c4d\",\"transport\":\"softap\"}" : "");
}

tm_wifi_t tm_platform_wifi(void) {
    return s_wifi;
}

void tm_platform_wifi_on(bool on) {
    sim_timer_wifi(!on ? TM_WIFI_OFF : s_wifi.known ? TM_WIFI_JOINING : TM_WIFI_SET_UP, s_wifi.known, false);
}

void tm_platform_wifi_forget(void) {
    sim_timer_wifi(TM_WIFI_SET_UP, false, false);
}

void tm_platform_remote(bool on) {
    s_wifi.remote = on;
}

/* The state as a number of tm_update_state_t, the percent installed */
void sim_timer_update(int state, int percent) {
    s_update = (tm_update_t){.state = (tm_update_state_t)state, .percent = percent};
    if (state >= TM_UPDATE_OFFERED && state <= TM_UPDATE_INSTALLED) {
        snprintf(s_update.version, sizeof s_update.version, "v1.6.0");
    }
}

tm_update_t tm_platform_update(void) {
    return s_update;
}

void tm_platform_update_check(void) {
    s_update.state = TM_UPDATE_CHECKING;
}

void tm_platform_update_install(void) {
    s_update.state = TM_UPDATE_INSTALLING;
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

uint32_t tm_platform_beep_lead_ms(void) {
    return 0;
}

void tm_platform_test_beep(void) {
    fprintf(stderr, "test beep at %.2f s\n", (double)s_ms / 1000.0);
}

void tm_platform_identity(char *name, size_t name_size, char *version, size_t version_size) {
    snprintf(name, name_size, "owmc-timer-sim");
    snprintf(version, version_size, "the sim");
}

/* The sweep: a tone 50 Hz up every 60 ms or so, loud near 2 kHz, as a small speaker is */
static uint64_t s_sweep_at;

void tm_platform_sweep(bool start) {
    s_sweep_at = start ? s_ms : 0;
}

int tm_platform_sweep_points(tm_sweep_point_t *out, int max, bool *running) {
    const int whole = 100;
    int n = s_sweep_at ? (int)((s_ms - s_sweep_at) * whole / TM_SWEEP_MS) : 0;
    *running = s_sweep_at && n < whole;
    n = n < whole ? n : whole;
    n = n < max ? n : max;
    for (int i = 0; i < n; i++) {
        double hz = TM_TONE_MIN_HZ * pow((double)TM_TONE_MAX_HZ / TM_TONE_MIN_HZ, (double)i / whole), o = log2(hz / 2000.0);
        out[i] = (tm_sweep_point_t){.hz = (uint16_t)hz, .db = (float)(-12.0 - 16.0 * o * o + sin(i * 0.7))};
    }
    return n;
}

static uint32_t s_clock_s = 1000000;

void sim_timer_clock(uint32_t add_s) {
    s_clock_s += add_s;
}

uint32_t tm_platform_clock_s(void) {
    return s_clock_s + (uint32_t)(s_ms / 1000);
}
