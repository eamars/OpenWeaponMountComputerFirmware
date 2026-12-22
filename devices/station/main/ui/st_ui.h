/* The station's screens (ADR-035): started once LVGL and the card are up, on the Tab5 or a PC. */
#pragma once

/* The skin worn, from the settings: before anything is drawn */
void st_ui_look(void);

/* What the pages need and takes time: the match in use read, the picture under every page made. On any task with a
 * stack for a match's file (24 KB), once the card is up, before st_ui_start */
void st_ui_prepare(void);

/* The first page, or the match over it. In the LVGL task */
void st_ui_start(void);

/* The screen dark now, as when it was left untouched for Sleep after. In the LVGL task */
void st_ui_sleep(void);

/* For the remote control: as if Wi-Fi had been unused on the battery for so many seconds. In the LVGL task */
void st_ui_wifi_unused(int seconds);
