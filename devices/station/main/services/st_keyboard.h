/*
 * The Tab5 Keyboard (st_keyboard_esp.c): read in a task of its own from boot, its keys handed to the pages through
 * st_platform_key(), its two lights the station's. These are for app_main and the remote control.
 */
#pragma once

#include <stddef.h>

void st_keyboard_start(void);

/* For the remote control's `keyboard`: whether it answers, its firmware, the events read, the lights shown */
void st_keyboard_status(char *out, size_t len);
