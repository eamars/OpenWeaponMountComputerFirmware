#include "st_card.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_platform.h"

/* "<file>.part" while it is written, "<file>.new" once it is whole and waits to take the old one's place */
#define PART ".part"
#define NEW ".new"

static bool with(char *out, size_t size, const char *path, const char *tail) {
    return snprintf(out, size, "%s%s", path, tail) < (int)size;
}

static bool exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
    }
    return f != NULL;
}

/* A write cut after the old file went leaves the new one whole as "<file>.new", the only copy: it takes its place.
 * False when it is there and could not */
static bool finish(const char *path) {
    char half[300];
    if (!exists(path) && with(half, sizeof half, path, NEW) && exists(half)) {
        return rename(half, path) == 0;
    }
    return true;
}

char *st_card_read(const char *path, size_t *len) {
    finish(path);
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = n >= 0 ? malloc((size_t)n + 1) : NULL;
    size_t got = buf ? fread(buf, 1, (size_t)n, f) : 0;
    fclose(f);
    if (!buf || got != (size_t)n) {
        free(buf);
        return NULL;
    }
    buf[got] = 0;
    if (len) {
        *len = got;
    }
    return buf;
}

bool st_card_finish(const char *path) {
    return finish(path) && exists(path);
}

bool st_card_forget(const char *path) {
    char whole[300];
    if (!exists(path)) {
        return false;
    }
    if (with(whole, sizeof whole, path, NEW)) {
        remove(whole);
    }
    return true;
}

bool st_card_prepare(const char *path, const void *data, size_t len) {
    char part[300], whole[300];
    if (!with(part, sizeof part, path, PART) || !with(whole, sizeof whole, path, NEW) || !finish(path)) {
        return false;
    }
    FILE *f = fopen(part, "wb");
    if (!f) {
        return false;
    }
    bool ok = fwrite(data, 1, len, f) == len;
    ok &= fclose(f) == 0;           /* FAT writes the file's size and its clusters out on close */
    if (!ok) {
        remove(part);               /* a full card: the file stays as it was */
        return false;
    }
    /* a ".new" here was left by a cut before its old file went, which is still in place (finish() saw to that):
     * this write is newer */
    remove(whole);
    if (rename(part, whole) != 0) {
        remove(part);
        return false;
    }
    return true;
}

bool st_card_write(const char *path, const void *data, size_t len) {
    char whole[300];
    if (!st_card_prepare(path, data, len) || !with(whole, sizeof whole, path, NEW)) {
        return false;
    }
    /* Neither FAT nor Windows renames over a file, so the old one goes first. From here a cut leaves the whole new
     * one, which the next read takes */
    if (exists(path) && remove(path) != 0) {
        remove(whole);
        return false;
    }
    return rename(whole, path) == 0;
}

bool st_card_append(const char *path, const void *data, size_t len) {
    FILE *f = fopen(path, "ab");
    if (!f) {
        return false;
    }
    bool ok = fwrite(data, 1, len, f) == len;
    return fclose(f) == 0 && ok;
}

bool st_card_remove(const char *path) {
    char half[300];
    if (with(half, sizeof half, path, NEW)) {
        remove(half);
    }
    if (with(half, sizeof half, path, PART)) {
        remove(half);
    }
    return remove(path) == 0 || !exists(path);
}

bool st_card_move(const char *from, const char *to) {
    size_t len;
    char *data = st_card_read(from, &len);
    bool ok = data && st_card_write(to, data, len) && st_card_remove(from);
    free(data);
    return ok;
}

typedef struct {
    void (*fn)(const char *name, void *ctx);
    void *ctx;
    int n;
} each_t;

static void one(const char *name, void *ctx) {
    each_t *e = ctx;
    static const char *const HALVES[] = {NEW, PART};
    size_t len = strlen(name);
    for (int i = 0; i < 2; i++) {
        size_t tail = strlen(HALVES[i]);
        if (len > tail && strcmp(name + len - tail, HALVES[i]) == 0) {
            return;                 /* part of a write: its file is listed by its own name */
        }
    }
    e->n++;
    e->fn(name, e->ctx);
}

int st_card_each(const char *folder, void (*fn)(const char *name, void *ctx), void *ctx) {
    each_t e = {fn, ctx, 0};
    st_platform_each(folder, one, &e);
    return e.n;
}

typedef struct {
    const char *suffix;
    size_t size;
    char *at;
    int n, room;
} names_t;

static void named(const char *name, void *ctx) {
    names_t *l = ctx;
    size_t len = strlen(name);
    if (l->suffix) {
        size_t tail = strlen(l->suffix);
        if (len <= tail || strcmp(name + len - tail, l->suffix) != 0) {
            return;
        }
        len -= tail;
    }
    if (len >= l->size) {
        return;
    }
    if (l->n == l->room) {
        int room = l->room ? l->room * 2 : 16;
        char *more = realloc(l->at, (size_t)room * l->size);
        if (!more) {
            return;                 /* out of memory: the names there is room for */
        }
        l->at = more;
        l->room = room;
    }
    char *at = l->at + (size_t)l->n++ * l->size;
    memcpy(at, name, len);
    at[len] = 0;
}

char *st_card_names(const char *folder, const char *suffix, size_t size, int *n) {
    names_t l = {.suffix = suffix, .size = size};
    st_card_each(folder, named, &l);
    *n = l.n;
    return l.at;
}

bool st_card_mkdir(const char *folder) {
    return st_platform_mkdir(folder);
}

bool st_card_exists(const char *path) {
    char half[300];
    return exists(path) || (with(half, sizeof half, path, NEW) && exists(half));
}

bool st_card_rename(const char *from, const char *to) {
    finish(from);
    if (exists(to) || st_platform_is_folder(to)) {
        return false;
    }
    return rename(from, to) == 0;
}

bool st_card_rmdir(const char *folder) {
    return st_platform_rmdir(folder);
}

bool st_card_is_folder(const char *path) {
    return st_platform_is_folder(path);
}
