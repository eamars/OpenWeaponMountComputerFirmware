/*
 * An app as a file on the card and as it stands in the flash. A file is a whole firmware as `esptool merge-bin` or
 * M5Stack's burner writes it, from the flash's start (or from its bootloader, 0x2000): its bootloader is passed over,
 * its partition table and all after it go where they belong, up to the loader's own place (st_boot.h).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char path[128];
    char name[32], version[32];     /* as its build named it */
    uint32_t base;                  /* where in the flash the file's first byte belongs */
    uint32_t size;                  /* the file's */
    bool shortened;                 /* its last file area reaches into the loader's place: made shorter */
    char why[64];                   /* it can't be loaded, and why; "" when it can */
} app_file_t;

typedef struct {
    uint32_t done, total;           /* bytes of the file */
    uint32_t read_ms, erase_ms, write_ms;
} app_copy_t;

/* What a file holds; false when it is no firmware */
bool app_file_read(const char *path, app_file_t *out);

/* The app the flash holds now: false when there is none whole enough to have a name */
bool app_flash_read(char name[32], char version[32]);

/* The file into the flash: its table first erased and last written, so a copy cut short holds no app. `step` is told
 * how far it is after each block. NULL when done, else what failed */
const char *app_copy(const app_file_t *app, void (*step)(const app_copy_t *at));
