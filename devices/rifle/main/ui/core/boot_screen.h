#ifndef BOOT_SCREEN_H_
#define BOOT_SCREEN_H_

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

// The boot screen (ADR-032, board 32.1): a turning ring and a line saying what the unit is starting, while it starts.
// In a girl's skin, her level's picture above them. It is deleted once the UI shows, with everything on it.

/**
 * @brief Build the boot screen and load it, in the display's rotation. The panel, left dark by display_init(), lights
 * once the boot screen's first frame is drawn. LVGL lock held.
 */
void boot_screen_show(void);

/**
 * @brief What the unit is starting now: a caption over the part's name ("Starting", "Wi-Fi"). Main task, during the
 * start-up; takes the LVGL lock.
 */
void boot_screen_set_step(const char * caption, const char * value);

/**
 * @brief A part did not start: says so in the alert colour, and holds it long enough to read. The caller then stops
 * as it did before (the restart). Main task; takes the LVGL lock.
 */
void boot_screen_fail(const char * part);

// Waiting for charge (ADR-034, board 34.1): the same screen in Standard's layout in every skin, no picture, the
// battery in the ring's place, at the menu's lowest brightness

/** @brief Before the display starts: the boot screen is built waiting for charge. Main task. */
void boot_screen_charge_prepare(void);

/** @brief The brightness the panel lights to: the menu's lowest while waiting for charge, else the setting. */
uint8_t boot_screen_brightness_pct(void);

/**
 * @brief The battery filled to pct and the line over it; alert: in the alert colour (too low to start); charger: the
 * bolt. Main task; takes the LVGL lock.
 */
void boot_screen_charge_show(int pct, const char * line, bool alert, bool charger);

/** @brief The panel dark, or back to its brightness; the panel fades (ADR-031). Main task; takes the LVGL lock. */
void boot_screen_set_dark(bool dark);

/**
 * @brief The unit starts from waiting: the ring in the battery's place (her own boot screen in a girl's skin), and
 * the panel up to the brightness setting. Main task; takes the LVGL lock.
 */
void boot_screen_charge_done(void);

/**
 * @brief The UI is built and only its first layout is left: the panel starts to fade to dark. LVGL lock held or not.
 */
void boot_screen_fade_out(void);

/**
 * @brief The UI on `screen` is ready: the panel fades to dark, `screen` is loaded, the boot screen is deleted, and
 * the panel fades in once the UI's first frame is drawn. Main task, LVGL lock not held.
 */
void boot_screen_finish(lv_obj_t * screen);

#ifdef __cplusplus
}
#endif

#endif  // BOOT_SCREEN_H_
