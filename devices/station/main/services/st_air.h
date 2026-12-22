/* The Tab5's weather and wind (st_air_esp.c), behind st_platform.h's weather and wind */
#pragma once

#include "st_platform.h"

/* Once the Kestrel service has started: takes its live solutions, and its stream when the weather is from the Kestrel */
void st_air_start(void);

/* The Kestrel, as the top row shows it */
st_link_t st_air_link(void);
