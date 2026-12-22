#include <inttypes.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_core_dump.h"
#include "esp_cpu.h"
#include "esp_debug_helpers.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_private/panic_internal.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "esp_task_wdt.h"

#include "crash_report.h"

#define TAG "CrashReport"

#define BT_MAX_DEPTH 16
#define WDT_USERS_MAGIC 0x55544457  // "WDTU"

// The task watchdog panics from its interrupt, so the core dump names the task it interrupted, not the
// watchdog users that missed their feed. The watchdog's ISR hook saves their names here; RTC memory keeps
// them through the panic reset, and the magic tells a saved list from power-on contents (ADR-005 B20)
typedef struct {
    uint32_t magic;
    uint32_t len;
    char names[96];
} wdt_users_record_t;

static RTC_NOINIT_ATTR wdt_users_record_t wdt_users_record;

// What this boot's reset was, as logged at boot, for the remote control: the boot's first lines go to the USB
// console only, before the log over Wi-Fi starts (ADR-024)
static char last_reset_text[384] = "reason=not_read";


static void wdt_users_append(void *opaque, const char *msg) {
    // esp_task_wdt_print_triggered_tasks sends a caption first, then "\n - ", the name and the CPU per user
    int *calls = (int *) opaque;
    if ((*calls)++ == 0) {
        return;
    }
    if (strcmp(msg, "\n - ") == 0) {
        msg = (wdt_users_record.len == 0) ? "" : ", ";
    }

    size_t room = sizeof(wdt_users_record.names) - 1 - wdt_users_record.len;
    size_t n = strnlen(msg, room);
    memcpy(wdt_users_record.names + wdt_users_record.len, msg, n);
    wdt_users_record.len += n;
    wdt_users_record.names[wdt_users_record.len] = '\0';
}


// Called by the task watchdog's ISR after it printed the users that missed their feed, before the panic
void esp_task_wdt_isr_user_handler(void) {
    int calls = 0;
    wdt_users_record.len = 0;
    wdt_users_record.names[0] = '\0';
    esp_task_wdt_print_triggered_tasks(wdt_users_append, &calls, NULL);
    wdt_users_record.magic = WDT_USERS_MAGIC;
}


// Before the dump is written, by the panic handler: no interrupt on this core any more (the other is stopped). While the
// flash is erased the cache is off, and an interrupt whose code runs from the flash, as the ESP32-S3's Bluetooth's does,
// would crash the crash's own record. The restart after it needs none
void __real_esp_core_dump_write(panic_info_t *info);
void IRAM_ATTR __wrap_esp_core_dump_write(panic_info_t *info) {
    esp_cpu_intr_disable(UINT32_MAX);
    __real_esp_core_dump_write(info);
}


static const char *reset_reason_name(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_UNKNOWN:       return "UNKNOWN";
        case ESP_RST_POWERON:       return "POWERON";
        case ESP_RST_EXT:           return "EXT";
        case ESP_RST_SW:            return "SW";
        case ESP_RST_PANIC:         return "PANIC";
        case ESP_RST_INT_WDT:       return "INT_WDT";
        case ESP_RST_TASK_WDT:      return "TASK_WDT";
        case ESP_RST_WDT:           return "WDT";
        case ESP_RST_DEEPSLEEP:     return "DEEPSLEEP";
        case ESP_RST_BROWNOUT:      return "BROWNOUT";
        case ESP_RST_SDIO:          return "SDIO";
        case ESP_RST_USB:           return "USB";
        case ESP_RST_JTAG:          return "JTAG";
        case ESP_RST_EFUSE:         return "EFUSE";
        case ESP_RST_PWR_GLITCH:    return "PWR_GLITCH";
        case ESP_RST_CPU_LOCKUP:    return "CPU_LOCKUP";
        default:                    return "OTHER";
    }
}

static bool reset_reason_is_crash(esp_reset_reason_t reason) {
    return reason == ESP_RST_PANIC ||
           reason == ESP_RST_INT_WDT ||
           reason == ESP_RST_TASK_WDT ||
           reason == ESP_RST_WDT;
}

static void last_reset_append(const char *fmt, ...) {
    size_t len = strlen(last_reset_text);
    va_list args;
    va_start(args, fmt);
    vsnprintf(last_reset_text + len, sizeof(last_reset_text) - len, fmt, args);
    va_end(args);
}

#if __riscv
extern const uint8_t _instruction_reserved_start, _instruction_reserved_end, _iram_text_start, _iram_text_end;

static bool is_code(uint32_t address) {
    return (address >= (uint32_t) &_instruction_reserved_start && address < (uint32_t) &_instruction_reserved_end) ||
           (address >= (uint32_t) &_iram_text_start && address < (uint32_t) &_iram_text_end);
}
#endif

// The call path of the task that crashed, the innermost first. RISC-V keeps no chain of frames, so there it is the
// crash's own address, its caller's, then every address of code found on the stack: the path is among them, in order
static uint32_t backtrace(const esp_core_dump_summary_t *summary, uint32_t bt[BT_MAX_DEPTH]) {
    uint32_t depth = 0;
#if __riscv
    const esp_core_dump_bt_info_t *stack = &summary->exc_bt_info;
    bt[depth++] = summary->exc_pc;
    if (is_code(summary->ex_info.ra)) {
        bt[depth++] = summary->ex_info.ra;
    }
    for (uint32_t at = 0; at + 4 <= stack->dump_size && at + 4 <= sizeof(stack->stackdump) && depth < BT_MAX_DEPTH; at += 4) {
        uint32_t word;
        memcpy(&word, stack->stackdump + at, sizeof(word));
        if (is_code(word) && word != bt[depth - 1]) {
            bt[depth++] = word;
        }
    }
#else
    while (depth < summary->exc_bt_info.depth && depth < BT_MAX_DEPTH) {
        bt[depth] = summary->exc_bt_info.bt[depth];
        depth++;
    }
    if (summary->exc_bt_info.corrupted) {
        ESP_LOGW(TAG, "The backtrace is corrupted");
    }
#endif
    return depth;
}

static void log_core_dump_summary(void) {
    esp_err_t ret = esp_core_dump_image_check();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "No valid core dump in flash: %s", esp_err_to_name(ret));
        last_reset_append(" dump=none");
        return;
    }

    esp_core_dump_summary_t *summary = malloc(sizeof(esp_core_dump_summary_t));
    if (summary == NULL) {
        ESP_LOGE(TAG, "No memory for core dump summary");
        return;
    }

    ret = esp_core_dump_get_summary(summary);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read core dump summary: %s", esp_err_to_name(ret));
        free(summary);
        return;
    }

    uint32_t bt[BT_MAX_DEPTH];
    const uint32_t depth = backtrace(summary, bt);

    // " 0x%08x" per entry: 11 characters
    char bt_line[BT_MAX_DEPTH * 11 + 1];
    size_t len = 0;
    bt_line[0] = '\0';
    for (uint32_t i = 0; i < depth; i++) {
        len += snprintf(bt_line + len, sizeof(bt_line) - len, " 0x%08" PRIx32, bt[i]);
    }

    ESP_LOGW(TAG, "Stored core dump: task=%.*s pc=0x%08" PRIx32,
             (int) sizeof(summary->exc_task), summary->exc_task,
             summary->exc_pc);
    ESP_LOGW(TAG, "Backtrace:%s", bt_line);
    last_reset_append(" dump_task=%.*s pc=0x%08" PRIx32,
                      (int) strnlen(summary->exc_task, sizeof(summary->exc_task)), summary->exc_task, summary->exc_pc);
    // The backtrace too, so a unit out of reach of a cable can be read over Wi-Fi
    last_reset_append(" bt=");
    for (uint32_t i = 0; i < depth; i++) {
        last_reset_append(i == 0 ? "%08" PRIx32 : ",%08" PRIx32, bt[i]);
    }

    free(summary);
}

// Runs in any context, including ISRs and critical sections: no allocation, ROM printing only
static void IRAM_ATTR alloc_failed(size_t size, uint32_t caps, const char *function_name) {
    esp_rom_printf(DRAM_STR("alloc_failed: size=%u caps=0x%08x func=%s\n"),
                   (unsigned) size, (unsigned) caps, function_name);
#if __XTENSA__
    esp_backtrace_print(8);
#endif
}

void crash_report_watch_memory(void) {
    esp_err_t ret = heap_caps_register_failed_alloc_callback(alloc_failed);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register alloc failure hook: %s", esp_err_to_name(ret));
    }
}

void crash_report_log_last_reset(void) {
    esp_reset_reason_t reason = esp_reset_reason();

    // Read once: a later reset of another kind must not report this list again
    uint32_t saved_magic = wdt_users_record.magic;
    wdt_users_record.magic = 0;

    snprintf(last_reset_text, sizeof(last_reset_text), "reason=%s", reset_reason_name(reason));
    if (!reset_reason_is_crash(reason)) {
        ESP_LOGI(TAG, "Reset reason: %s (%d)", reset_reason_name(reason), (int) reason);
        return;
    }

    ESP_LOGW(TAG, "Reset reason: %s (%d)", reset_reason_name(reason), (int) reason);
    if (reason == ESP_RST_TASK_WDT && saved_magic == WDT_USERS_MAGIC &&
        wdt_users_record.len < sizeof(wdt_users_record.names)) {
        // The core dump below names the interrupted task, not these
        ESP_LOGW(TAG, "Task watchdog: not fed in time by %s", wdt_users_record.names);
        last_reset_append(" wdt=\"%s\"", wdt_users_record.names);
    }
    log_core_dump_summary();
}


const char *crash_report_last_reset(void) {
    return last_reset_text;
}
