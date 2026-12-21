/*
 * The timer's settings (tm_settings.h), kept through the platform (tm_platform.h).
 */
#include "tm_settings.h"

#include <string.h>

#include "tm_platform.h"
#include "tm_run.h"

static const tm_settings_t DEFAULTS = {
    .timer = TM_TIMER_IPSC,
    .ipsc_start = TM_START_RANDOM,
    .prs_start = TM_START_RANDOM,
    .prs_warnings = TM_WARN_30_10,
    .prs_stage_ms = 90000,                  /* the rules' example; the station's stage gives its own later */
    .loudness = TM_LOUD_FULL,
};

static tm_settings_t s_settings;

const tm_settings_t *tm_settings(void) {
    return &s_settings;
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
    if (s_settings.prs_stage_ms < TM_STAGE_MIN_MS || s_settings.prs_stage_ms > TM_STAGE_MAX_MS) {
        s_settings.prs_stage_ms = DEFAULTS.prs_stage_ms;
    }
}

void tm_settings_set(const tm_settings_t *s) {
    if (memcmp(s, &s_settings, sizeof *s) == 0) {
        return;
    }
    s_settings = *s;
    tm_platform_settings_save(&s_settings, sizeof s_settings);
}
