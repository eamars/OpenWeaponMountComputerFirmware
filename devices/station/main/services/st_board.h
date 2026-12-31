/*
 * The Tab5's own hardware for the station (st_board_esp.c): started once at boot, after the screen. The station reads
 * it through st_platform.h; these are for app_main and the remote control.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void st_board_start(void);

/* The time asked of the internet from now on (once Wi-Fi has started), and every hour, and kept by the clock chip */
void st_board_clock_sync(void);

/* Switched off, and on again by the clock at a minute's turn, 5 to 65 s later: a real switching on without a hand.
 * False when the clock does not answer */
bool st_board_off_and_on(void);

/* The motion sensor's newest readings, for the remote control's `motion` */
void st_board_motion_raw(char *out, size_t len);

/* The GNSS module's compass and its calibration, for `compass` */
void st_board_compass_raw(char *out, size_t len);

/* The time by satellite, seconds since 1970 UTC, as each comes: the clock is set by it unless Wi-Fi has set it */
void st_board_clock_told(int64_t utc);

/* The GNSS module's barometer, hPa as it stands here (ADR-039); false with none, or none that answers */
bool st_board_pressure(double *hpa);

/* The backlight at this moment, 0 to 1023, for the remote control's `light` */
int st_board_light(void);
