#ifndef COMPASS_PAGE_H
#define COMPASS_PAGE_H

#include <stddef.h>

#include "settings_ui.h"

// The Compass page (ADR-025), from the settings hub

void compass_settings_summary(char * buf, size_t size, void * ctx);
settings_page_t * create_compass_settings_page(void);

#endif  // COMPASS_PAGE_H
