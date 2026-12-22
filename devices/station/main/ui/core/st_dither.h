/* To the panel's 16 bits through a 4 x 4 pattern: a soft gradient would otherwise show its steps */
#pragma once

#include <stdint.h>

static const uint8_t ST_BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

/* A colour, 0 to 255 each, at the pixel x, y */
static inline uint16_t st_dither565(float r, float g, float b, int x, int y) {
    const float d = (ST_BAYER[y & 3][x & 3] + 0.5f) / 16.0f;
    int r5 = (int)(r * 31 / 255.0f + d), g6 = (int)(g * 63 / 255.0f + d), b5 = (int)(b * 31 / 255.0f + d);
    r5 = r5 > 31 ? 31 : r5;
    g6 = g6 > 63 ? 63 : g6;
    b5 = b5 > 31 ? 31 : b5;
    return (uint16_t)((r5 << 11) | (g6 << 5) | b5);
}
