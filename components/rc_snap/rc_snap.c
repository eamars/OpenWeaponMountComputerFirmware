/*
 * The snap's encoding, moved here from the unit's remote control when the station's took it up too. Its buffers are in
 * PSRAM where the device allows it, as they were on the unit: the remote control's tasks have little stack to spare.
 */
#include "rc_snap.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "esp_attr.h"

#define PAIRS_PER_LINE 96   /* 384 bytes of pairs, 512 characters of base64 a line */

static const char BASE64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

EXT_RAM_BSS_ATTR static uint8_t s_pairs[PAIRS_PER_LINE * 4];
EXT_RAM_BSS_ATTR static char s_line[4 + 11 + (PAIRS_PER_LINE * 4 / 3 + 1) * 4 + 2];

/* Prints data line `index` from the first `len` bytes of s_pairs: "@sd <index> <base64>" */
static void data_line(size_t len, uint32_t index, rc_snap_line_fn line, void *ctx) {
    size_t out = (size_t)snprintf(s_line, sizeof s_line, "@sd %" PRIu32 " ", index);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = (uint32_t)s_pairs[i] << 16;
        if (i + 1 < len) {
            v |= (uint32_t)s_pairs[i + 1] << 8;
        }
        if (i + 2 < len) {
            v |= s_pairs[i + 2];
        }
        s_line[out++] = BASE64[(v >> 18) & 0x3F];
        s_line[out++] = BASE64[(v >> 12) & 0x3F];
        s_line[out++] = (i + 1 < len) ? BASE64[(v >> 6) & 0x3F] : '=';
        s_line[out++] = (i + 2 < len) ? BASE64[v & 0x3F] : '=';
    }
    s_line[out] = '\0';
    line(s_line, ctx);
}

/* The data lines in order; only line `only` is printed when it is not ALL. Each line holds whole pairs, so the
 * same image always splits into the same lines */
#define ALL UINT32_MAX

static uint32_t encode(const uint8_t *data, uint32_t w, uint32_t h, uint32_t stride, uint32_t only,
                       rc_snap_line_fn line, void *ctx) {
    size_t n = 0;
    uint32_t lines = 0;
    uint16_t run_pixel = 0;
    uint32_t run = 0;
    for (uint32_t y = 0; y < h; y++) {
        const uint16_t *row = (const uint16_t *)(data + y * stride);
        for (uint32_t x = 0; x < w; x++) {
            uint16_t pixel = row[x];
            if (run > 0 && pixel == run_pixel && run < UINT16_MAX) {
                run++;
                continue;
            }
            if (run > 0) {
                s_pairs[n++] = (uint8_t)(run & 0xFF);
                s_pairs[n++] = (uint8_t)(run >> 8);
                s_pairs[n++] = (uint8_t)(run_pixel & 0xFF);
                s_pairs[n++] = (uint8_t)(run_pixel >> 8);
                if (n == sizeof s_pairs) {
                    if (only == ALL || only == lines) {
                        data_line(n, lines, line, ctx);
                    }
                    n = 0;
                    lines++;
                }
            }
            run_pixel = pixel;
            run = 1;
        }
    }
    if (run > 0) {
        s_pairs[n++] = (uint8_t)(run & 0xFF);
        s_pairs[n++] = (uint8_t)(run >> 8);
        s_pairs[n++] = (uint8_t)(run_pixel & 0xFF);
        s_pairs[n++] = (uint8_t)(run_pixel >> 8);
    }
    if (n > 0) {
        if (only == ALL || only == lines) {
            data_line(n, lines, line, ctx);
        }
        lines++;
    }
    return lines;
}

uint32_t rc_snap_print(const uint8_t *data, uint32_t w, uint32_t h, uint32_t stride, rc_snap_line_fn line, void *ctx) {
    char header[48];
    snprintf(header, sizeof header, "@snap %" PRIu32 " %" PRIu32 " rgb565rle", w, h);
    line(header, ctx);
    return encode(data, w, h, stride, ALL, line, ctx);
}

bool rc_snap_print_line(const uint8_t *data, uint32_t w, uint32_t h, uint32_t stride, uint32_t index,
                        rc_snap_line_fn line, void *ctx) {
    return index != ALL && index < encode(data, w, h, stride, index, line, ctx);
}
