/*
 * The wind in use (35.4): the Kestrel's readings of the last ten minutes averaged over the window picked, or the wind
 * given by hand, which stays until the shooter asks the Kestrel again, as on the unit. A Kestrel gives the wind set on it
 * or caught by its Wind Capture, so the same wind told again is no new reading. Times are the caller's milliseconds. No
 * lock: the caller's.
 */
#pragma once

#include <stdint.h>

#include "st_platform.h"

/* The window the wind in use is averaged over, minutes: 2, 5 or 10, kept over a restart */
int st_wind_window(void);
void st_wind_set_window(int minutes);

/* What the Kestrel tells: its average and maximum wind, where it comes from and its direction of fire (bearings). True
 * when it is a new reading */
bool st_wind_told(int64_t now, double speed_ms, double gust_ms, double from_deg, double line_deg);

/* The wind by hand: in use until another is given, or st_wind_follow() */
void st_wind_by_hand(const st_wind_t *w);

/* The Kestrel's wind taken as it was read (Read): in use until its next reading */
void st_wind_taken(int64_t now, const st_wind_t *w);

/* The Kestrel's readings again, from the one it told last */
void st_wind_follow(void);

/* The wind in use. With no reading in the window the last one stands: the Kestrel's wind is as it was set */
st_wind_t st_wind_in_use(int64_t now, int window_min);

/* The readings of the last ten minutes, oldest first */
int st_wind_readings(int64_t now, st_reading_t *out, int max);
