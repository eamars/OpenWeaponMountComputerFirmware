/*
 * The StopWatch's own hardware (ADR-036): its pins and buses, its power manager (M5PM1) and its expander (M5IOE1),
 * the two buttons and the vibration motor. Pins and the power-on order are M5Stack's own, from their board support
 * (M5GFX's board spec for the StopWatch and M5Unified); the panel, its touch and the codec start in their own files.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

/* The internal I2C bus: the power manager, the expander, the touch, the codec, the clock, the motion sensor */
#define TM_I2C_PORT         (I2C_NUM_1)
#define TM_I2C_SDA          (47)
#define TM_I2C_SCL          (48)

/* The panel: a CO5300 on QSPI, its tear signal on 38 */
#define TM_LCD_HOST         (SPI2_HOST)
#define TM_LCD_CS           (39)
#define TM_LCD_SCLK         (40)
#define TM_LCD_D0           (41)
#define TM_LCD_D1           (42)
#define TM_LCD_D2           (46)
#define TM_LCD_D3           (45)
#define TM_LCD_TE           (38)

#define TM_TOUCH_INT        (13)
#define TM_PMIC_INT         (12)

/* The buttons: yellow at 10:30, blue at 1:30, each low while pressed */
#define TM_GPIO_YELLOW    (2)
#define TM_GPIO_BLUE      (1)

/* The codec: an ES8311, its I2S shared by the speaker and the microphone */
#define TM_I2S_MCLK         (18)
#define TM_I2S_BCLK         (17)
#define TM_I2S_WS           (15)
#define TM_I2S_DOUT         (21)
#define TM_I2S_DIN          (16)

/* The expander's pins this firmware drives, numbered as M5Stack's schematic names them (PYG1 to PYG14) */
#define TM_IOE_AUDIO_POWER  (3)     /* the codec's and the microphone's supply */
#define TM_IOE_TOUCH_RESET  (4)
#define TM_IOE_PANEL_RESET  (5)
#define TM_IOE_PANEL_POWER  (8)
#define TM_IOE_MOTOR        (9)     /* the vibration motor, on the expander's PWM channel 1 */
#define TM_IOE_AMPLIFIER    (10)    /* the speaker's amplifier (AW8737A) */

typedef enum {
    TM_BUTTON_ID_YELLOW = 0,
    TM_BUTTON_ID_BLUE = 1,
} tm_button_id_t;

/* A button's edge, posted to whoever listens: the moment is the board's clock in microseconds */
typedef void (*tm_button_cb_t)(tm_button_id_t button, bool pressed, int64_t at_us, void *ctx);

typedef struct {
    bool pmic;              /* the power manager answered */
    bool expander;          /* the expander answered */
    uint16_t battery_mv;    /* 0 when unknown */
    uint16_t vin_mv;        /* the USB supply, 0 when none or unknown */
    bool charging;
} tm_board_power_t;

/* The bus, the power manager and the expander, then the panel's and the touch's supply and resets, in M5Stack's order.
 * Fails only when the bus itself cannot start; a part that does not answer is said in the log and in tm_board_power() */
esp_err_t tm_board_start(void);

i2c_master_bus_handle_t tm_board_i2c(void);

/* An expander pin as an output, driven high or low */
esp_err_t tm_board_ioe_write(int pyg, bool high);

/* The buttons: polled every 5 ms, each edge to cb once it has held for 15 ms (one listener) */
esp_err_t tm_board_buttons_start(tm_button_cb_t cb, void *ctx);
bool tm_board_button_down(tm_button_id_t button);

tm_board_power_t tm_board_power(void);

/* The vibration motor for ms milliseconds (0 stops it), at duty 0 to 100; returns when it stops */
void tm_board_vibrate(uint32_t ms, int duty);

/* The vibration motor on at duty 0 to 100, or off (0); returns at once */
void tm_board_motor(int duty);

/* The red button, asked of the power manager over the bus (under 1 ms): down now, and whether it was pressed at all
 * since last asked */
bool tm_board_power_button(bool *pressed);

/* The green light, off from the start. The power manager flashes it itself at a restart and in download mode, whatever
 * is set here */
esp_err_t tm_board_led(bool on);

/* The clock chip's seconds, counted from when it last lost its power; it is not set to the time of day. False when it
 * does not answer */
bool tm_board_clock(uint32_t *seconds);

/* Off, and on again by the power manager after so many seconds: a test of what an off keeps */
void tm_board_power_off_for(uint32_t seconds);

/* Off, by the power manager: the power button starts it again */
void tm_board_power_off(void);

/* Reads a power-manager or expander register, for the remote control (`reg`) */
esp_err_t tm_board_reg_read(bool expander, uint8_t reg, uint8_t *value);

/* The addresses that answer on the internal bus, as text ("0x15 0x18 ...") */
void tm_board_i2c_scan(char *out, size_t size);
