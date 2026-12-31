/*
 * The GNSS module's satellite receiver on the M5-Bus (st_gnss_esp.c, ADR-039): on while its switch is and the screen is
 * lit, asleep else. The pages read it by st_platform_gnss(); these are for the board and the remote control. The module's
 * motion sensor, compass and barometer (st_board_esp.c) go on without it.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* Once, with the module there */
void st_gnss_start(void);

/* The screen dark: asleep meanwhile */
void st_gnss_dark(bool dark);

/* The latitude as last known well, to a tenth of a degree, kept over a restart */
bool st_gnss_latitude(double *deg);

/* How it stands, for the remote control's `gnss`; no position but the latitude, to a tenth of a degree */
void st_gnss_raw(char *out, size_t len);
