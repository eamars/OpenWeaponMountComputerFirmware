#ifndef LVGL_DISPLAY_H_
#define LVGL_DISPLAY_H_

#include <stdbool.h>
#include "esp_err.h"
#include "driver/i2c_master.h"
#include "esp_lcd_types.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

// The panel, the touch and LVGL in the screen's rotation, and the boot screen on it (ADR-032)
esp_err_t lvgl_display_init(i2c_master_bus_handle_t tp_i2c_handle);

// The UI, built out of sight behind the boot screen, one tile at a time; returns the screen it is on, for
// boot_screen_finish()
lv_obj_t * lvgl_display_create_ui(void);

// Pause the LVGL lock-up watchdog exactly while LVGL is stopped on purpose (lvgl_port_stop()
// to lvgl_port_resume()). While paused, lvgl_watchdog_feed_while_paused() feeds it, but only while the
// LVGL lock is free, so a lock held through the whole timeout still reboots the unit.
void lvgl_watchdog_pause(bool pause);

// Called every second by the low-power task; feeds only while paused
void lvgl_watchdog_feed_while_paused();

// A pointer's press that travels further than LVGL's drag limit is a drag, never a tap: LVGL counts a release as a
// click whenever nothing scrolled, so a swipe on a list that fits the screen opened the row it started on. Call once
// per pointer input, with the LVGL lock held
void lvgl_display_drags_are_not_taps(lv_indev_t * pointer);

// Shared state, defined in lvgl_display.c
extern esp_lcd_panel_io_handle_t io_handle;
extern esp_lcd_panel_handle_t panel_handle;
extern lv_indev_t * lvgl_touch_handle;  // low power wraps its read callback
extern lv_group_t * button_input_group;

#ifdef __cplusplus
}
#endif


#endif  // LVGL_DISPLAY_H_