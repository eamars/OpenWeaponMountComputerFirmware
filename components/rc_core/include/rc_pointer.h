#ifndef RC_POINTER_H_
#define RC_POINTER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

// The remote control's finger: a pointer LVGL reads as it reads the touch screen, fed a gesture a point at a time

#define RC_POINTER_QUEUE_LEN 8      // a gesture's points at most: a press, six moves, a release

typedef struct {
    int32_t x;          // logical coordinates, as LVGL sees them at the current rotation
    int32_t y;
    bool pressed;
    uint32_t hold_ms;   // how long this point stays current before the next one
} rc_point_t;

/**
 * @brief Create the pointer; its read timer only runs while a gesture is queued. Call once, with the LVGL lock held.
 * @return the pointer, for what a device adds to it; NULL without memory
 */
lv_indev_t * rc_pointer_create(void);

/**
 * @brief Queue a gesture, its last point the release. Call with the LVGL lock held, after rc_pointer_create().
 * @param count at most RC_POINTER_QUEUE_LEN
 */
void rc_pointer_start(const rc_point_t * points, size_t count);

/**
 * @brief Wait until LVGL has read the gesture to its release. Call without the LVGL lock: LVGL must run to read it.
 * @param duration_ms the gesture's own length
 * @return false when LVGL did not read it in time (the device idle, or its screen blocked): the gesture is dropped
 */
bool rc_pointer_wait(uint32_t duration_ms);

#ifdef __cplusplus
}
#endif

#endif  // RC_POINTER_H_
