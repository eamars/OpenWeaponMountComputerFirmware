#include "rc_lvgl.h"

#include <stdbool.h>
#include <stddef.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "esp_lvgl_port.h"
#include "lvgl.h"

// The job waiting for the LVGL task. It is on the caller's stack; rc_lvgl_job changes only with the LVGL lock held,
// so a job is either run or withdrawn
typedef struct {
    void (*run)(void * arg);
    void * arg;
} rc_lvgl_job_t;
static rc_lvgl_job_t * rc_lvgl_job = NULL;
static SemaphoreHandle_t rc_lvgl_done = NULL;


static void rc_lvgl_job_async(void * p) {
    (void) p;
    rc_lvgl_job_t * job = rc_lvgl_job;
    if (job == NULL) {
        return;  // withdrawn: LVGL was stopped (the device idle) and the command gave up
    }
    job->run(job->arg);
    rc_lvgl_job = NULL;
    xSemaphoreGive(rc_lvgl_done);
}


rc_lvgl_result_t rc_lvgl_run(void (*run)(void * arg), void * arg, uint32_t wait_ms) {
    if (rc_lvgl_done == NULL) {
        rc_lvgl_done = xSemaphoreCreateBinary();
        if (rc_lvgl_done == NULL) {
            return RC_LVGL_NOMEM;
        }
    }
    rc_lvgl_job_t job = {.run = run, .arg = arg};
    if (!lvgl_port_lock(wait_ms)) {
        return RC_LVGL_BUSY;
    }
    xSemaphoreTake(rc_lvgl_done, 0);
    rc_lvgl_job = &job;
    if (lv_async_call(rc_lvgl_job_async, NULL) != LV_RESULT_OK) {
        rc_lvgl_job = NULL;
        lvgl_port_unlock();
        return RC_LVGL_NOMEM;
    }
    lvgl_port_unlock();
    lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);

    if (xSemaphoreTake(rc_lvgl_done, pdMS_TO_TICKS(wait_ms)) == pdTRUE) {
        return RC_LVGL_RAN;
    }
    // Not run yet: withdraw it under the lock (a job that holds the lock is running and finishes first). Waits as
    // long as it takes: the job is on this stack, and a hung LVGL task ends in the task watchdog's reset
    lvgl_port_lock(0);
    const bool withdrawn = rc_lvgl_job != NULL;
    rc_lvgl_job = NULL;
    lvgl_port_unlock();
    if (withdrawn) {
        return RC_LVGL_BUSY;
    }
    xSemaphoreTake(rc_lvgl_done, 0);
    return RC_LVGL_RAN;
}
