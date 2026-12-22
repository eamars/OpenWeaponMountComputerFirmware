/* The station's start on the screen (ADR-035): its first page as soon as the panel can be lit, or, while there is still
 * something to wait for, the start's own screen (35.23) */
#pragma once

/* The look the settings ask for, its picture read, and what the pages need made ready, all while the panel wakes. After
 * the settings, with the card up */
void starting_begin(void);

/* The panel lit with its first whole frame: the first page when what it needs is ready, as it is but for a very large
 * match; else the start's screen until it is, or until a radio due on the C6 is on it (st_c6_radio_at). With LVGL
 * locked, before st_c6_start */
void starting_show(void);
