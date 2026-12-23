/*
 * The Tab5's flash as the bootloader, the loader and an app share it (ADR-035, step 9). The bootloader is at its
 * start and the loader at its end; between them stands one app with its own partition table, at the usual 0x8000: the
 * station (its two slots), or any other from the card. An app's own map must end where the loader's begins.
 */
#pragma once

#include <stdint.h>

#include "soc/lp_system_reg.h"
#include "soc/soc.h"

#define ST_LOADER_MAP 0xE60000              /* the loader's own partition table, then its settings */
#define ST_LOADER_SETTINGS 0xE61000         /* its table's nvs: kept whatever app is in the flash, and never on the card */
#define ST_LOADER_SETTINGS_SIZE 0x6000
#define ST_LOADER_APP 0xE70000
#define ST_LOADER_APP_SIZE 0x190000         /* to the flash's end */

/* A word the chip keeps over a restart, not over a power-off: an app asks the bootloader for the loader with it.
 * ESP-IDF uses STORE0 to 11 */
#define ST_BOOT_ASK_REG LP_SYSTEM_REG_LP_STORE13_REG
#define ST_BOOT_ASK_LOADER 0x4C4F4144

/* Kept likewise: a pass through the loader tried without switching off (its as_on), and how long the last pass took: ms
 * in the loader, and in the upper half ms until the touch answered */
#define ST_BOOT_TEST_REG LP_SYSTEM_REG_LP_STORE14_REG
#define ST_BOOT_TEST_AS_ON 0x41534F4E
#define ST_BOOT_TOOK_REG LP_SYSTEM_REG_LP_STORE15_REG

/* Kept likewise: each reset since the station last came up, the chip's own reason for it in five bits, the newest
 * lowest. The bootloader adds its own, the station reads them and clears them; a power-off does too */
#define ST_BOOT_RESETS_REG LP_SYSTEM_REG_LP_STORE12_REG
#define ST_BOOT_RESET_BITS 5
#define ST_BOOT_RESET_MASK 0x1F

/* The next restart starts the loader */
static inline void st_boot_ask_loader(void) {
    REG_WRITE(ST_BOOT_ASK_REG, ST_BOOT_ASK_LOADER);
}

/* The next restart starts the app */
static inline void st_boot_ask_app(void) {
    REG_WRITE(ST_BOOT_ASK_REG, 0);
}
