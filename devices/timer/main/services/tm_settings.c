/*
 * The timer's settings (tm_settings.h), kept through the platform (tm_platform.h).
 */
#include "tm_settings.h"

#include <stdbool.h>
#include <string.h>

#include "tm_platform.h"
#include "tm_run.h"
#include "tm_tone.h"

static const tm_settings_t DEFAULTS = {
    .timer = TM_TIMER_IPSC,
    .ipsc_start = TM_START_RANDOM,
    .prs_start = TM_START_RANDOM,
    .prs_warnings = TM_WARN_30_10,
    .prs_stage_ms = 90000,                  /* the rules' example; the station's stage gives its own later */
    .loudness = TM_LOUD_FULL,
    .gun = TM_GUN_UNSUPPRESSED,
    .skin = TM_SKIN_STANDARD,
    .brightness = 80,
    .off_after = TM_OFF_30_MIN,
    .dark_after = TM_DARK_5_MIN,
};

/* The first is measured by hand (a loud clap at 30 cm reads -10 to -12); the others are estimates, not yet heard at a
 * range: 8 dB under the first, and 12 more for a suppressed .22 */
static const float LINE_DB[TM_GUNS] = {-12.0f, -20.0f, -32.0f};

static tm_settings_t s_settings;
static bool s_tried;                    /* in use and not kept yet */

float tm_gun_own_line_db(tm_gun_t gun) {
    return LINE_DB[gun < TM_GUNS ? gun : TM_GUN_UNSUPPRESSED];
}

float tm_gun_line_db(tm_gun_t gun) {
    const int8_t set = s_settings.line_db[gun < TM_GUNS ? gun : TM_GUN_UNSUPPRESSED];
    return set ? (float)set : tm_gun_own_line_db(gun);
}

uint32_t tm_apart_ms(uint8_t apart) {
    static const uint16_t MS[TM_APARTS] = {50, 80, 120, 250};
    return MS[apart < TM_APARTS ? apart : TM_APART_50_MS];
}

const tm_settings_t *tm_settings(void) {
    return &s_settings;
}

uint32_t tm_beep_hz(void) {
    return s_settings.tone_hz ? s_settings.tone_hz : TM_BEEP_HZ;
}

void tm_settings_load(void) {
    s_settings = DEFAULTS;
    tm_settings_t kept;
    if (tm_platform_settings_load(&kept, &DEFAULTS, sizeof kept)) {
        s_settings = kept;
    }
    if (s_settings.timer > TM_TIMER_PRS) {
        s_settings.timer = TM_TIMER_IPSC;
    }
    if (s_settings.ipsc_start > TM_START_BUTTON) {
        s_settings.ipsc_start = TM_START_RANDOM;
    }
    if (s_settings.prs_start != TM_START_BUTTON) {
        s_settings.prs_start = TM_START_RANDOM;
    }
    if (s_settings.prs_warnings > TM_WARN_NONE) {
        s_settings.prs_warnings = TM_WARN_30_10;
    }
    if (s_settings.loudness > TM_LOUD_HALF) {
        s_settings.loudness = TM_LOUD_FULL;
    }
    if (s_settings.gun >= TM_GUNS) {
        s_settings.gun = TM_GUN_UNSUPPRESSED;
    }
    if (s_settings.skin >= TM_SKINS) {
        s_settings.skin = TM_SKIN_STANDARD;
    }
    if (s_settings.tone_hz && (s_settings.tone_hz < TM_TONE_MIN_HZ || s_settings.tone_hz > TM_TONE_MAX_HZ)) {
        s_settings.tone_hz = 0;
    }
    if (s_settings.par_ms && (s_settings.par_ms < TM_PAR_MIN_MS || s_settings.par_ms > TM_PAR_MAX_MS)) {
        s_settings.par_ms = 0;
    }
    if (s_settings.off_after > TM_OFF_NEVER) {
        s_settings.off_after = TM_OFF_30_MIN;
    }
    for (int i = 0; i < TM_GUNS; i++) {
        if (s_settings.line_db[i] < TM_LINE_MIN_DB || s_settings.line_db[i] > TM_LINE_MAX_DB) {
            s_settings.line_db[i] = 0;
        }
    }
    if (s_settings.apart >= TM_APARTS) {
        s_settings.apart = TM_APART_50_MS;
    }
    if (s_settings.dark_after > TM_DARK_NEVER) {
        s_settings.dark_after = TM_DARK_5_MIN;
    }
    if (s_settings.brightness < TM_BRIGHT_MIN || s_settings.brightness > TM_BRIGHT_MAX) {
        s_settings.brightness = DEFAULTS.brightness;
    }
    if (s_settings.prs_stage_ms < TM_STAGE_MIN_MS || s_settings.prs_stage_ms > TM_STAGE_MAX_MS) {
        s_settings.prs_stage_ms = DEFAULTS.prs_stage_ms;
    }
}

void tm_settings_set(const tm_settings_t *s) {
    if (memcmp(s, &s_settings, sizeof *s) == 0 && !s_tried) {
        return;
    }
    s_settings = *s;
    s_tried = false;
    tm_platform_settings_save(&s_settings, sizeof s_settings);
}

void tm_settings_try(const tm_settings_t *s) {
    if (memcmp(s, &s_settings, sizeof *s) != 0) {
        s_settings = *s;
        s_tried = true;
    }
}
