/*
 * The card's files (ADR-035, Storage): every file the station keeps is read and written whole through here, so a
 * power cut loses nothing kept. A write goes to "<file>.part", becomes "<file>.new" once whole, and then takes the
 * old one's place; a read that finds only the ".new" (the cut came between) finishes the swap first, and a ".part"
 * is never read. Folders are listed with no limit.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* A file whole, ended by a 0 past `len` (text can be read as a string); free() it. NULL when there is none */
char *st_card_read(const char *path, size_t *len);

/* A file written whole; false when it was not, the old one then still in place */
bool st_card_write(const char *path, const void *data, size_t len);

/* A file deleted; true when it is gone, also when there was none */
bool st_card_remove(const char *path);

/* A file moved to `to`, written there whole before it leaves `from` */
bool st_card_move(const char *from, const char *to);

/* Each name in a folder (files and folders, not the parts of a write), in no order; how many */
int st_card_each(const char *folder, void (*fn)(const char *name, void *ctx), void *ctx);

bool st_card_mkdir(const char *folder);
