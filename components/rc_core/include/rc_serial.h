#ifndef RC_SERIAL_H_
#define RC_SERIAL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Longest command line accepted, without the line ending
#define RC_LINE_MAX 128

/**
 * @brief How a transport takes the lines a command sends before its reply (the snap's data): one line, no line
 * ending. Called from the task executing the command.
 */
typedef void (*rc_line_fn)(const char *line, void *ctx);

/**
 * @brief A device's commands: execute one command line (no newline) and write one reply line (no newline) into
 * reply. Lines the command sends before its reply go to `write`.
 * @return true for an `@ok` reply, false for an `@err` reply.
 */
typedef bool (*rc_execute_fn)(const char *line, char *reply, size_t reply_size, rc_line_fn write, void *write_ctx);

// What a device gives the reader: its commands, and its task's stack (bytes, and where: MALLOC_CAP_SPIRAM, or
// MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT for commands that map the flash), priority and longest wait for input
// before it looks for a stop request (well under rc_serial_stop()'s 2 s)
typedef struct {
    rc_execute_fn execute;
    uint32_t stack_size;
    uint32_t stack_caps;
    unsigned priority;
    uint32_t read_wait_ms;
} rc_serial_config_t;

/**
 * @brief Start the serial remote control: one task reading command lines from the console. Idempotent. `config` is
 * kept by its address: it lives as long as the reader runs.
 */
esp_err_t rc_serial_start(const rc_serial_config_t *config);

/**
 * @brief Stop the serial remote control and delete its task. Idempotent.
 * Safe from LVGL callbacks: the task stops at a point where it holds no lock, after finishing the
 * command it is executing and printing its reply.
 */
void rc_serial_stop(void);

bool rc_serial_is_running(void);

#ifdef __cplusplus
}
#endif

#endif  // RC_SERIAL_H_
