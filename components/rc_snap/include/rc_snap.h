/*
 * The remote control's copy of the screen (snap), as the unit's and the station's remote controls print it (ADR-006,
 * ADR-035): "@snap <w> <h> rgb565rle", then lines "@sd <i> <data>", i counting from 0, data base64 of little-endian
 * (uint16 count, uint16 pixel) run-length pairs, pixels in row order, a run free to cross rows; every line but the
 * last holds 96 pairs. tools/remote_control/rc_run.py reads it back.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Prints one line of the snap; `line` has no line ending */
typedef void (*rc_snap_line_fn)(const char *line, void *ctx);

/*
 * Prints an RGB565 image (LVGL's byte order; `stride` bytes a row) as the header line and its data lines, and returns
 * how many data lines it printed, for the reply ("@ok snap <w> <h> lines=<n>"). One call at a time: its buffers are
 * static, out of the caller's stack.
 */
uint32_t rc_snap_print(const uint8_t *data, uint32_t w, uint32_t h, uint32_t stride, rc_snap_line_fn line, void *ctx);

/*
 * Prints data line `index` of the same image alone, as rc_snap_print printed it, for a line the PC lost (the station's
 * USB console loses a packet now and then); false when the image has no such line.
 */
bool rc_snap_print_line(const uint8_t *data, uint32_t w, uint32_t h, uint32_t stride, uint32_t index,
                        rc_snap_line_fn line, void *ctx);

#ifdef __cplusplus
}
#endif
