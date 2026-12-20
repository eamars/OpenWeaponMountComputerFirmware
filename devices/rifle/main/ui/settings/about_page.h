#ifndef ABOUT_PAGE_H_
#define ABOUT_PAGE_H_

#include <stdint.h>
#include "lvgl.h"
#include "settings_ui.h"

/** @brief The About page of the settings, and its line on the hub (ADR-008) */
settings_page_t * create_about_settings_page(void);
void about_settings_summary(char * buf, size_t size, void * ctx);

/** @brief The firmware's version to its first "-" (v1.4.1) */
void about_short_version(char * buf, size_t size);

#endif  // ABOUT_PAGE_H_
