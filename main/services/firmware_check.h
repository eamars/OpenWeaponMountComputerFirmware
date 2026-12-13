#ifndef FIRMWARE_CHECK_H_
#define FIRMWARE_CHECK_H_

#include <stdbool.h>
#include <stddef.h>

// A firmware installed over the air proves itself before it is kept (ADR-029). The bootloader boots it pending
// verify; this confirms it once it has run a minute and, with Wi-Fi on and set up, an update source has answered. If
// no source answers within three minutes it gives up, and the unit restarts into the firmware before. Any restart while
// pending (a crash, a hang caught by the watchdog) does the same. Each call from any task.

typedef enum {
    FIRMWARE_FALLBACK_UNKNOWN = 0,  // not known until a firmware arrives over the air (one flashed over USB is not checked)
    FIRMWARE_FALLBACK_NO,           // the bootloader predates the fallback: one flash over USB gives the unit it
    FIRMWARE_FALLBACK_YES,
} firmware_fallback_e;

/** @brief Before any service starts: reads how this firmware was booted and which version did not start, if one */
void firmware_check_init(void);
/** @brief At the end of start-up: says what firmware_check_init read and, if pending, starts the check */
void firmware_check_start(void);
/** @brief Keeps this firmware now, if it is still to prove itself: an update is about to be installed over it */
void firmware_check_keep_now(void);
/**
 * @brief Before a restart or a power-off asked for on the unit or by the remote control: any restart while pending
 * falls back, so the firmware is kept first when an update source has answered (or Wi-Fi is not in use). The user
 * working the unit stands for its minute. With no answer yet it is left pending, and the restart falls back
 */
void firmware_check_restart_asked(void);
/** @brief True while this firmware is still to prove itself */
bool firmware_check_pending(void);
firmware_fallback_e firmware_check_fallback(void);
const char * firmware_fallback_name(firmware_fallback_e fallback);
/** @brief The version that did not start, after which the unit came back to this one; false when none since */
bool firmware_check_fell_back(char * version, size_t size);
/** @brief True for the version that did not start: it is not offered again */
bool firmware_check_is_failed_version(const char * version);

#endif  // FIRMWARE_CHECK_H_
