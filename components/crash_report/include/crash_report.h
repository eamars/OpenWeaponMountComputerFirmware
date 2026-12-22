#ifndef CRASH_REPORT_H
#define CRASH_REPORT_H

#ifdef __cplusplus
extern "C" {
#endif

// From now on, memory that could not be given is said on the console: how much, of which kind, asked by whom
void crash_report_watch_memory(void);

void crash_report_log_last_reset(void);

// This boot's reset as crash_report_log_last_reset() found it, as reason=<name>, then for a crash wdt="<tasks>"
// (task watchdog) and dump_task=<task> pc=0x<pc> bt=<call path> or dump=none. Before that call: reason=not_read
const char *crash_report_last_reset(void);

#ifdef __cplusplus
}
#endif

#endif // CRASH_REPORT_H
