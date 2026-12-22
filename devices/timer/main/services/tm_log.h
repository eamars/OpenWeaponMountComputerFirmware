/*
 * A line of the log that never makes its caller wait. The console can: with a PC slow to read it, a line was seen to
 * take 44 ms, and the microphone's buffers hold 20. So what keeps the time (the sound's task, the buttons' timer) hands
 * its lines to a task of their own, which writes them.
 */
#pragma once

/* Before the first tm_log */
void tm_log_start(void);

/* At the log's info level; at most TM_LOG_WORDS characters. With no room for it the line is dropped, and that is said */
#define TM_LOG_WORDS    120
void tm_log(const char *tag, const char *format, ...) __attribute__((format(printf, 2, 3)));
