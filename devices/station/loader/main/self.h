/* The loader puts another build of itself in its own place at the flash's end. It runs from the PSRAM, so it writes over
 * its own flash as over any other. The power lost meanwhile leaves no loader: the application still starts, and a cable
 * brings the loader back (AGENTS.md, The Tab5's loader) */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The most it may be */
size_t self_room(void);

/* `image`, build/owmc_loader.bin, into its place, and read back: NULL, or why not. What is wrong with the file is said
 * before anything is written. `written`: whether anything was. Its caller's stack is in internal memory */
const char *self_put(const uint8_t *image, size_t len, bool *written);
