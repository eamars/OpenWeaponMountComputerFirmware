/*
 * The second stage bootloader of the Tab5 (ADR-035, step 9), in place of ESP-IDF's bootloader_start.c (6.1.1), which
 * it follows. One choice more: the loader, at the flash's end, or the app between.
 *   Switched on, or reset: the loader, which starts the app unless it is asked for its list.
 *   Restarted by itself: the app, unless it asked for the loader (st_boot.h).
 * Whichever is chosen and does not start, the other does: no loader yet, or an app half copied.
 */
#include <stdbool.h>

#include "bootloader_common.h"
#include "bootloader_init.h"
#include "bootloader_utility.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "sdkconfig.h"
#include "soc/reset_reasons.h"
#include "st_boot.h"

ESP_LOG_ATTR_TAG(TAG, "boot");

static bool loader_wanted(void) {
    const bool asked = REG_READ(ST_BOOT_ASK_REG) == ST_BOOT_ASK_LOADER;
    REG_WRITE(ST_BOOT_ASK_REG, 0);
    const soc_reset_reason_t why = esp_rom_get_reset_reason(0);
    ESP_LOGI(TAG, "reset 0x%x%s", why, asked ? ", the loader asked for" : "");
    return asked || why == RESET_REASON_CHIP_POWER_ON || why == RESET_REASON_SYS_BROWN_OUT;
}

void __attribute__((noreturn)) call_start_cpu0(void) {
    if (bootloader_init() != ESP_OK) {
        bootloader_reset();
    }
    const esp_partition_pos_t loader = {.offset = ST_LOADER_APP, .size = ST_LOADER_APP_SIZE};
    bootloader_state_t bs = {0};
    const bool wanted = loader_wanted();
    const bool mapped = bootloader_utility_load_partition_table(&bs);

    if (wanted || !mapped) {
        /* ESP-IDF tries the factory app, then each slot, then the test app: the loader in the first's place, the app's
         * own factory app in the last's */
        bs.test = bs.factory;
        bs.factory = loader;
        bootloader_utility_load_boot_image(&bs, FACTORY_INDEX);
    }
    bs.test = loader;
    const int slot = bootloader_utility_get_selected_boot_partition(&bs);
    bootloader_utility_load_boot_image(&bs, slot == INVALID_INDEX ? FACTORY_INDEX : slot);
}

#if CONFIG_LIBC_NEWLIB
/* The C library's, when any of its functions are linked in */
struct _reent *__getreent(void) {
    return _GLOBAL_REENT;
}
#endif
