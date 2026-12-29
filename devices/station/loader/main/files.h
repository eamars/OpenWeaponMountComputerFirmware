/* The card's applications as files (the folder apps): one taken in, from the USB port or over Wi-Fi alike, renamed, and
 * taken away. Each while its caller has the card (loader_take) */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "app_image.h"

/* Where a file comes from */
typedef struct {
    bool (*read)(void *ctx, uint8_t *to, size_t len);   /* the next `len` bytes, all of them; false: no more come */
    void (*kept)(void *ctx, uint32_t at);               /* the first `at` bytes are on the card, and more is to come */
    void *ctx;
    uint32_t len;                                       /* the whole file's */
} file_source_t;

typedef enum {
    FILE_DONE,
    FILE_CARD,                          /* the card does not take it: not in, full, or stopped answering */
    FILE_STOPPED,                       /* whoever sends it stopped */
    FILE_NO_APP,                        /* no whole firmware file, or one that can't be loaded: not kept */
    FILE_NOT_SAME,                      /* not the bytes it was said to be */
    FILE_NONE,                          /* no file of that name */
    FILE_THERE,                         /* one of the new name is there already */
} file_result_t;

typedef struct {
    app_file_t app;
    uint8_t sha[32];                    /* the file's SHA-256 */
    char why[200];                      /* what went wrong, for a person; "" when done */
} file_taken_t;

/* A name a file may have: "<what the list calls it>.bin", no folder in it */
bool files_name_ok(const char *name);

/* A file onto the card, whole or not at all: it is an application's, or it is not kept. One of that name is replaced.
 * `sha`: the 32 bytes it must have as its SHA-256, or NULL. The screen says how far it is */
file_result_t files_take_in(const char *name, const file_source_t *from, const uint8_t *sha, file_taken_t *out);

/* One already there: its SHA-256 and its size */
file_result_t files_sum(const char *name, uint8_t sha[32], uint32_t *size);
file_result_t files_rename(const char *name, const char *to);
file_result_t files_remove(const char *name);

/* The card's free room, and all of it, in bytes; false with no card */
bool files_room(uint64_t *free_bytes, uint64_t *total);

/* A SHA-256 as 64 characters */
void files_hex(const uint8_t *bytes, size_t n, char *hex);
