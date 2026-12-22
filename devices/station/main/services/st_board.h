/*
 * The Tab5's own hardware for the station (st_board_esp.c): started once at boot, after the screen. The station reads
 * it through st_platform.h; these are for app_main and the remote control.
 */
#pragma once

#include <stddef.h>

void st_board_start(void);

/* The time asked of the internet from now on (once Wi-Fi has started), and every hour, and kept by the clock chip */
void st_board_clock_sync(void);

/* The motion sensor's newest readings, for the remote control's `motion` */
void st_board_motion_raw(char *out, size_t len);

/* The backlight at this moment, 0 to 1023, for the remote control's `light` */
int st_board_light(void);
