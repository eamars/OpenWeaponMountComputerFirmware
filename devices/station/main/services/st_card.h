/*
 * The card's files (ADR-035, Storage): every file the station keeps is read and written whole through here, so a
 * power cut loses nothing kept. A write goes to "<file>.part", becomes "<file>.new" once whole, and then takes the
 * old one's place; a read or a write that finds only the ".new" (the cut came between) finishes the swap first, a
 * write that fails leaves both as they were, and a ".part" is never read. Folders are listed with no limit.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* A file whole, ended by a 0 past `len` (text can be read as a string); free() it. NULL when there is none */
char *st_card_read(const char *path, size_t *len);

/* A file written whole; false when it was not, the old one then still in place */
bool st_card_write(const char *path, const void *data, size_t len);

/* The same in two steps, for an old file that is moved elsewhere between them: the new one whole beside the old, then,
 * the old one gone, in its place. A cut between the two leaves the new one, which the next read takes. Forget: the new
 * one dropped, the old one kept; false when the old one is gone already */
bool st_card_prepare(const char *path, const void *data, size_t len);
bool st_card_finish(const char *path);
bool st_card_forget(const char *path);

/* Added to the end of a file, begun when there is none: for what is written down a line at a time. A power cut may lose
 * the line being written, never those before it */
bool st_card_append(const char *path, const void *data, size_t len);

/* A file deleted; true when it is gone, also when there was none */
bool st_card_remove(const char *path);

/* A file moved to `to`, written there whole before it leaves `from` */
bool st_card_move(const char *from, const char *to);

/* Each name in a folder (files and folders, not the parts of a write), in no order; how many */
int st_card_each(const char *folder, void (*fn)(const char *name, void *ctx), void *ctx);

/* The names in a folder, as st_card_each gives them, all of them: with `suffix` (".json"), only those ending in it,
 * the suffix cut. Each in `size` chars, a name too long for them left out. A block of *n names `size` apart, in no
 * order; free() it (NULL with none). Its own memory each call: callable from any task */
char *st_card_names(const char *folder, const char *suffix, size_t size, int *n);

bool st_card_mkdir(const char *folder);

/* True when a file is there, whole: also when only its ".new" is (a cut came before it took the old one's place) */
bool st_card_exists(const char *path);

/* A file or a whole folder renamed, as the card's folders do it: false when `to` is there already, or it failed */
bool st_card_rename(const char *from, const char *to);

/* An empty folder removed */
bool st_card_rmdir(const char *folder);

/* True when the path is a folder */
bool st_card_is_folder(const char *path);
