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
    char title[64];                 /* as its file is called, without .bin: what the pages say */
    char name[32], version[32];     /* as its build named it */
    uint8_t id[32];                 /* its build's own mark (its ELF's SHA-256): two files of one version differ in it */
    uint32_t base;                  /* where in the flash the file's first byte belongs */
    uint32_t size;                  /* the file's */
    bool shortened;                 /* its last file area reaches into the loader's place: made shorter */
    char why[64];                   /* it can't be loaded, and why; "" when it can */
} app_file_t;

typedef struct {
    uint32_t done, total;           /* bytes of the file */
    uint32_t read_ms, erase_ms, write_ms;
} app_copy_t;

/* The buffer of whoever has the card and the flash (loader_take): files are read and written through it. Asked for once
 * at the start, and kept: later no piece of internal memory this long may be free. NULL: there was not enough */
#define APP_WORK (64 * 1024)
uint8_t *app_work(void);

/* What a file holds, from its start; false when it is no firmware */
bool app_file_read(const char *path, app_file_t *out);

/* Whether the application in it is whole, each byte as it was built: its own SHA-256 says so. Some 70 ms for each MB */
bool app_file_whole(const char *path);

/* The app the flash holds now, the one it would start: its name, version and mark. False when there is none whole
 * enough to have a name */
bool app_flash_read(app_file_t *out);

/* Whether settings an app of this name left are on the card */
bool app_settings_kept(const char *name);

/* Where the app in the flash keeps its settings (its NVS); false when it has none */
bool app_flash_settings(uint32_t *at, uint32_t *size);

/* What a write that never ended left on the card ("<name>.part") */
void app_parts_clear(void);

/* What stopped a copy: the card not answering, a file that holds no app, the flash, the card not taking the app in the
 * flash or its settings (that app is then still whole), memory */
typedef enum { APP_DONE, APP_CARD, APP_FILE, APP_FLASH, APP_KEEP, APP_MEMORY } app_result_t;

/* The app in the flash into a file, as app_copy takes one: its partition table, the app where a first load puts it
 * (whichever of its slots it runs from), and its file areas; not its settings, which app_copy keeps by themselves */
app_result_t app_save(const char *path, void (*step)(const app_copy_t *at));

/* The file into the flash: its table first erased and last written, so a copy cut short holds no app. `step` is told
 * how far it is after each block. `stop_at`: tried as if the card stopped answering at that percent; -1: not */
app_result_t app_copy(const app_file_t *app, void (*step)(const app_copy_t *at), int stop_at);
