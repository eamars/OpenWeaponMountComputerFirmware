#include "st_started.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "crash_report.h"
#include "esp_log.h"
#include "esp_system.h"
#include "soc/reset_reasons.h"
#include "st_boot.h"

#define TAG "started"
#define OFF_SETTING "off_why"

static char s_words[320] = "not read", s_line[480] = "reason=not_read";
static const char *s_reason = "not_read";

static const struct {
    const char *kept, *words;
} OFF[] = {
    [ST_OFF_SETTINGS] = {"settings", " after Switch off in Settings"},
    [ST_OFF_UNUSED] = {"unused", " after it switched itself off, left untouched"},
    [ST_OFF_BATTERY] = {"battery", " after it switched itself off, its battery empty"},
    [ST_OFF_MENU] = {"menu", " after Switch off in the status corner"},
    [ST_OFF_REMOTE] = {"remote", " after the remote control's off"},
};

static const char *reset_name(esp_reset_reason_t r) {
    switch (r) {
    case ESP_RST_POWERON: return "POWERON";
    case ESP_RST_SW: return "SW";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_USB: return "USB";
    case ESP_RST_CPU_LOCKUP: return "CPU_LOCKUP";
    default: return "OTHER";
    }
}

static bool by_watchdog(uint32_t r) {
    return r == RESET_REASON_CORE_MWDT || r == RESET_REASON_CORE_RWDT || r == RESET_REASON_CPU_MWDT ||
           r == RESET_REASON_CPU_RWDT || r == RESET_REASON_SYS_RWDT || r == RESET_REASON_SYS_SUPER_WDT;
}

void st_started_off_now(st_off_t why) {
    st_platform_set_setting(OFF_SETTING, OFF[why].kept);
}

void st_started_read(void) {
    const uint32_t noted = REG_READ(ST_BOOT_RESETS_REG);
    const uint32_t took = REG_READ(ST_BOOT_TOOK_REG);
    REG_WRITE(ST_BOOT_RESETS_REG, 0);
    REG_WRITE(ST_BOOT_TOOK_REG, 0);
    esp_reset_reason_t reason = esp_reset_reason();
    crash_report_log_last_reset();
    const char *crash = strchr(crash_report_last_reset(), ' ');       /* after the reason: the tasks waited for, the dump */
    char resets[24] = "";
    uint32_t first = 0;
    int tries = 1;
    for (int shift = 5 * ST_BOOT_RESET_BITS; shift >= 0; shift -= ST_BOOT_RESET_BITS) {
        const uint32_t r = noted >> shift & ST_BOOT_RESET_MASK;
        if (!r) {
            continue;
        }
        tries += first && by_watchdog(r);
        first = first ? first : r;
        const size_t at = strlen(resets);
        snprintf(resets + at, sizeof resets - at, at ? ",%x" : "%x", (unsigned)r);
    }
    /* the loader passed through, or a start that failed: what the chip says of the last reset hides the first */
    if (first == RESET_REASON_CHIP_POWER_ON) {
        reason = ESP_RST_POWERON;
    } else if (first == RESET_REASON_SYS_BROWN_OUT) {
        reason = ESP_RST_BROWNOUT;
    }
    s_reason = reset_name(reason);
    snprintf(s_line, sizeof s_line, "reason=%s resets=%s", s_reason, resets[0] ? resets : "-");
    switch (reason) {
    case ESP_RST_POWERON: {
        char kept[16];
        const char *off = "not_known", *words = "";
        if (st_platform_setting(OFF_SETTING, kept, sizeof kept)) {
            off = "cut";
            words = " after its power went without the station switching it off";
            for (size_t i = 0; i < sizeof OFF / sizeof OFF[0]; i++) {
                if (strcmp(OFF[i].kept, kept) == 0) {
                    off = OFF[i].kept;
                    words = OFF[i].words;
                }
            }
        }
        const size_t at = strlen(s_line);
        snprintf(s_line + at, sizeof s_line - at, " off=%s", off);
        snprintf(s_words, sizeof s_words, "switched on%s", words);
        break;
    }
    case ESP_RST_SW: snprintf(s_words, sizeof s_words, "restarted as asked"); break;
    case ESP_RST_USB: snprintf(s_words, sizeof s_words, "restarted over USB"); break;
    case ESP_RST_BROWNOUT: snprintf(s_words, sizeof s_words, "after its supply dropped"); break;
    default: {
        const size_t at = strlen(s_line);
        snprintf(s_words, sizeof s_words, "after a crash: %s%s", s_reason, crash ? crash : "");
        snprintf(s_line + at, sizeof s_line - at, "%s", crash ? crash : "");
        break;
    }
    }
    if (took) {
        const size_t at = strlen(s_line);
        snprintf(s_line + at, sizeof s_line - at, " loader_ms=%u touch_ms=%u", (unsigned)(took & 0xFFFF),
                 (unsigned)(took >> 16));
    }
    if (tries > 1) {
        const size_t at = strlen(s_words);
        snprintf(s_words + at, sizeof s_words - at, ", at try %d", tries);
    }
    st_platform_set_setting(OFF_SETTING, "on");         /* a power cut from here on is not the last one's */
    ESP_LOGI(TAG, "%s (%s)", s_words, s_line);
}

const char *st_started_words(void) {
    return s_words;
}

const char *st_started_reason(void) {
    return s_reason;
}

const char *st_started_line(void) {
    return s_line;
}
