/* The Tab5's weather and wind (st_air_esp.c), behind st_platform.h's weather and wind */
#pragma once

#include "st_platform.h"

/* Once the Kestrel service has started: takes its live solutions, and its stream when the weather is from the Kestrel */
void st_air_start(void);

/* For tests with no Kestrel: a reading as if it had just told it, the wind from a side of its line (0 ahead, 90 from the
 * right). Gone at a restart or with the next real one; never written on the card */
void st_air_pretend(double temperature_c, double pressure_hpa, double wind_ms, double gust_ms, double clock_deg);

/* The Kestrel, as the top row shows it */
st_link_t st_air_link(void);

/* The Kestrel connected or let go, as the source, the Bluetooth switch and its own say */
void st_air_follow(void);
