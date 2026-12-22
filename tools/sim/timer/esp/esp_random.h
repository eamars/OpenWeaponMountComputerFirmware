/* The PC's stand-in for ESP-IDF's esp_random.h: a fixed sequence, so a snap of her is the same each time */
#pragma once
#include <stdint.h>
static inline uint32_t esp_random(void) {
    static uint32_t x = 2463534242u;        /* xorshift32 */
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}
