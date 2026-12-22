#ifndef STATION_PAGE_H_
#define STATION_PAGE_H_

#include "settings_ui.h"

// Settings › Station (ADR-035, board 35.27): the planning station this unit is linked with, once. With none linked the
// page says how, and the unit can be found only while it shows; a station that asks is answered here.

settings_page_t * create_station_settings_page(void);
void station_settings_summary(char * buf, size_t size, void * ctx);

#endif  // STATION_PAGE_H_
