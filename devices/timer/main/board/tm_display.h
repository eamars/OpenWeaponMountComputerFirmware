/*
 * The StopWatch's screen (ADR-036): its CO5300 panel on QSPI, the LVGL port that draws on it, and its touch.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "lvgl.h"

/* The panel as LVGL draws it: 468 x 468 from its 6th column (M5Stack's window: the CO5300 takes a window only on even
 * columns and rows); the round screen, 466 across, is its middle (tm_screen.h) */
#define TM_LCD_W        468
#define TM_LCD_H        468
#define TM_LCD_X_GAP    6
#define TM_LCD_Y_GAP    0

typedef struct {
    bool panel;             /* the panel took its start-up commands */
    const char *touch;      /* "cst816s", "cst9217 (not read yet)" or "none" */
    uint32_t touches;       /* presses read since start */
    int16_t last_x;         /* the last point read, as LVGL sees it */
    int16_t last_y;
    uint8_t brightness;     /* 0 to 255 */
} tm_display_state_t;

/* The panel, the LVGL port (its task, with this stack) and the touch. The caller holds no LVGL lock. */
esp_err_t tm_display_start(uint32_t lvgl_task_stack);

/* The panel's brightness, 0 to 255 (0x51, the CO5300's own) */
void tm_display_brightness(uint8_t level);

tm_display_state_t tm_display_state(void);

/* For s seconds, every point the touch reads goes to the log as raw and as LVGL sees it */
void tm_display_touch_trace(uint32_t seconds);
