#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"

#include "esp_attr.h"
#include "esp_err.h"
#include "esp_log.h"
#include "driver/usb_serial_jtag.h"

#include "rc_serial.h"

// The reader of command lines on the USB console, the same on every device (ADR-004, ADR-035): each gives its own
// commands (rc_serial_config_t)

#define TAG "RCSerial"

// rc_serial_stop() waits this long for the task to reach its stop point.
// Longest command path: LVGL lock wait (1 s) or a gesture plus its margin (~1.2 s).
// The switch calls stop from the LVGL task, so this must stay well under the 5 s LVGL watchdog.
#define RC_SERIAL_STOP_TIMEOUT_MS 2000
#define RC_SERIAL_STOP_POLL_MS 10

// Large enough for `stats` with the per-task stack report
#define RC_SERIAL_REPLY_SIZE 1024

#define RC_SERIAL_READ_CHUNK 32


static const rc_serial_config_t * rc_serial_config = NULL;
static TaskHandle_t rc_serial_task_handle = NULL;
static volatile bool rc_serial_stop_requested = false;
static volatile bool rc_serial_parked = false;

// In PSRAM where the device allows its data there
EXT_RAM_BSS_ATTR static char rc_serial_line[RC_LINE_MAX + 1];
EXT_RAM_BSS_ATTR static char rc_serial_reply[RC_SERIAL_REPLY_SIZE];


// A command's lines before its reply (the snap data), each whole into the console's driver, waiting while the PC reads.
// The console's own writes wait 50 ms at most, then drop the rest without waiting: a large screen's snap was lost
// and kept its task from ever yielding. A line the PC does not take within the wait ends the command's lines.
#define RC_SERIAL_LINE_WAIT_MS 1000
EXT_RAM_BSS_ATTR static char rc_serial_out[RC_SERIAL_REPLY_SIZE + 1];
static bool rc_serial_out_stalled;

static void rc_serial_write_line(const char *line, void *ctx) {
    if (rc_serial_out_stalled) {
        return;
    }
    int n = snprintf(rc_serial_out, sizeof(rc_serial_out), "%s\n", line);
    if (n >= (int)sizeof(rc_serial_out)) {
        n = sizeof(rc_serial_out) - 1;
    }
    flockfile(stdout);      // the log's lines are not split by ours
    fflush(stdout);
    rc_serial_out_stalled = usb_serial_jtag_write_bytes(rc_serial_out, n, pdMS_TO_TICKS(RC_SERIAL_LINE_WAIT_MS)) != n;
    funlockfile(stdout);
}


static void rc_serial_print_reply() {
    // One printf per reply, so the line is not interleaved with log output
    printf("%s\n", rc_serial_reply);
    fflush(stdout);
}


// The only place the task stops: no LVGL lock, no stdout lock, no command half done
static void rc_serial_park_if_requested() {
    if (rc_serial_stop_requested) {
        rc_serial_parked = true;
        vTaskSuspend(NULL);  // rc_serial_stop() deletes the task from here
    }
}


static void rc_serial_task(void *p) {
    char chunk[RC_SERIAL_READ_CHUNK];
    size_t line_len = 0;
    bool discarding = false;  // dropping the rest of an over-long line until its line ending

    // The driver buffers input while the reader is off; never run commands typed before it started
    while (usb_serial_jtag_read_bytes(chunk, sizeof(chunk), 0) > 0) {
    }

    while (1) {
        rc_serial_park_if_requested();

        // Console driver read (installed in app_main): returns as soon as input arrives, 0 when the wait ends.
        // A wait, not a poll: a 20 ms poll woke the chip out of light sleep 50 times a second (ADR-009)
        int received;
        while ((received = usb_serial_jtag_read_bytes(chunk, sizeof(chunk),
                                                      pdMS_TO_TICKS(rc_serial_config->read_wait_ms))) > 0) {
            for (int i = 0; i < received; i++) {
                char c = chunk[i];

                // CR, LF and CRLF all end a line; the empty line between CR and LF is ignored
                if (c == '\r' || c == '\n') {
                    if (!discarding && line_len > 0) {
                        rc_serial_line[line_len] = '\0';

                        rc_serial_park_if_requested();
                        rc_serial_out_stalled = false;
                        rc_serial_config->execute(rc_serial_line, rc_serial_reply, sizeof(rc_serial_reply),
                                                  rc_serial_write_line, NULL);
                        rc_serial_print_reply();
                    }
                    line_len = 0;
                    discarding = false;
                    continue;
                }

                if (discarding) {
                    continue;
                }

                if (line_len == RC_LINE_MAX) {
                    discarding = true;
                    line_len = 0;
                    snprintf(rc_serial_reply, sizeof(rc_serial_reply), "@err too_long");
                    rc_serial_print_reply();
                    continue;
                }

                rc_serial_line[line_len++] = c;
            }

            rc_serial_park_if_requested();
        }
    }
}


esp_err_t rc_serial_start(const rc_serial_config_t *config) {
    if (config == NULL || config->execute == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (rc_serial_task_handle != NULL) {
        if (!rc_serial_stop_requested) {
            return ESP_OK;
        }

        // An earlier stop timed out; finish it before starting again
        rc_serial_stop();
        if (rc_serial_task_handle != NULL) {
            return ESP_ERR_INVALID_STATE;
        }
    }

    rc_serial_config = config;
    rc_serial_stop_requested = false;
    rc_serial_parked = false;

    BaseType_t rtos_return = xTaskCreateWithCaps(
        rc_serial_task,
        "rc_serial",
        config->stack_size,
        NULL,
        config->priority,
        &rc_serial_task_handle,
        config->stack_caps
    );
    if (rtos_return != pdPASS) {
        rc_serial_task_handle = NULL;
        ESP_LOGE(TAG, "Failed to allocate memory for rc_serial_task");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "Serial remote control started");

    return ESP_OK;
}


void rc_serial_stop(void) {
    if (rc_serial_task_handle == NULL) {
        return;
    }

    // Let the task finish its command and stop where it holds no lock; never delete it mid-command
    rc_serial_stop_requested = true;
    uint32_t waited_ms = 0;
    while (!rc_serial_parked && waited_ms < RC_SERIAL_STOP_TIMEOUT_MS) {
        vTaskDelay(pdMS_TO_TICKS(RC_SERIAL_STOP_POLL_MS));
        waited_ms += RC_SERIAL_STOP_POLL_MS;
    }

    if (!rc_serial_parked) {
        // Leave the request set: the task parks when its command ends, and the next stop or start deletes it
        ESP_LOGE(TAG, "rc_serial did not stop within %d ms", RC_SERIAL_STOP_TIMEOUT_MS);
        return;
    }

    vTaskDeleteWithCaps(rc_serial_task_handle);
    rc_serial_task_handle = NULL;
    rc_serial_stop_requested = false;
    rc_serial_parked = false;

    ESP_LOGI(TAG, "Serial remote control stopped");
}


bool rc_serial_is_running(void) {
    return rc_serial_task_handle != NULL && !rc_serial_stop_requested;
}
