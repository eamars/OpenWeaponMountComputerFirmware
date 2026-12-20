#ifndef RC_LVGL_H_
#define RC_LVGL_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    RC_LVGL_RAN,        // the job ran to its end
    RC_LVGL_BUSY,       // LVGL did not take it in time (the device idle, or its screen busy): not run
    RC_LVGL_NOMEM,      // no memory to ask: not run
} rc_lvgl_result_t;

/**
 * @brief Run job(arg) in the LVGL task and wait for it. Commands that change the screen run there, as the screen's
 * own events do: the layout pass and the rebuilds they set off need that task's stack, not the caller's (ADR-024).
 * `arg` may be on the caller's stack: a job is either run before this returns, or withdrawn. One caller at a time;
 * never from the LVGL task.
 * @param wait_ms the longest wait for the LVGL lock, and then for the job to run
 */
rc_lvgl_result_t rc_lvgl_run(void (*job)(void *arg), void *arg, uint32_t wait_ms);

#ifdef __cplusplus
}
#endif

#endif  // RC_LVGL_H_
