/*
 * What the timer's run and its screens read from the StopWatch (tm_platform.h): the codec's sample clock, its beep,
 * the battery from the power manager.
 */
#include "esp_random.h"
#include "tm_audio.h"
#include "tm_board.h"
#include "tm_platform.h"

#define BEEP_VOLUME     100

/* A LiPo's resting voltage to its charge, roughly: 3.40 V empty, 4.15 V full (the timer shows it as a guide) */
#define CELL_EMPTY_MV   3400
#define CELL_FULL_MV    4150

uint64_t tm_platform_samples(void) {
    return tm_audio_samples();
}

void tm_platform_beep(uint32_t hz, uint32_t ms) {
    tm_audio_beep(hz, ms, BEEP_VOLUME, TM_TONE_SQUARE);
}

int tm_platform_battery_pct(void) {
    tm_board_power_t p = tm_board_power();
    if (!p.pmic || p.battery_mv == 0) {
        return -1;
    }
    int pct = ((int)p.battery_mv - CELL_EMPTY_MV) * 100 / (CELL_FULL_MV - CELL_EMPTY_MV);
    return pct < 0 ? 0 : pct > 100 ? 100 : pct;
}

uint32_t tm_platform_random(void) {
    return esp_random();
}
