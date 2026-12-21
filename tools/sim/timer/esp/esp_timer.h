/* The PC's stand-in for ESP-IDF's esp_timer.h: microseconds from the PC's clock */
#pragma once
#include <stdint.h>
#include <time.h>
static inline int64_t esp_timer_get_time(void) {
    return (int64_t)clock() * 1000000 / CLOCKS_PER_SEC;
}
