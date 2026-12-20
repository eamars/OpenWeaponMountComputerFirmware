#include "st_rifles.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "st_holds.h"
#include "st_platform.h"

#define MAX_RIFLES 64

static void path_of(char *out, int len, const char *name, bool removed) {
    snprintf(out, len, "%s/rifles/%s%s.json", st_platform_card(), removed ? "removed/" : "", name);
}

static cJSON *read_json(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    char buf[4096];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    return cJSON_Parse(buf);
}

static bool write_json(const char *path, const cJSON *j) {
    char *text = cJSON_Print(j);
    FILE *f = text ? fopen(path, "wb") : NULL;
    bool ok = f && fwrite(text, 1, strlen(text), f) == strlen(text);
    if (f) {
        ok &= fclose(f) == 0;
    }
    cJSON_free(text);
    return ok;
}

static void str(const cJSON *j, const char *key, char *out, size_t len) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(j, key);
    st_copy(out, len, cJSON_IsString(v) ? v->valuestring : "");
}

static double num(const cJSON *j, const char *key) {
    return cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(j, key));
}

static bool load(const char *name, bool removed, st_rifle_t *r) {
    char path[256];
    path_of(path, sizeof path, name, removed);
    cJSON *j = read_json(path);
    if (!j) {
        return false;
    }
    memset(r, 0, sizeof *r);
    st_copy(r->name, sizeof r->name, name);
    str(j, "calibre", r->calibre, sizeof r->calibre);
    str(j, "source", r->source, sizeof r->source);
    str(j, "added", r->added, sizeof r->added);
    str(j, "used", r->used, sizeof r->used);
    str(j, "removed", r->removed, sizeof r->removed);
    str(j, "drag", r->drag, sizeof r->drag);
    r->velocity_ms = num(j, "velocity_ms");
    r->zero_m = num(j, "zero_m");
    r->sight_mm = num(j, "sight_height_mm");
    r->twist_in = num(j, "twist_in");
    r->bc = num(j, "bc");
    r->bullet_gr = num(j, "bullet_gr");
    r->diameter_in = num(j, "diameter_in");
    char twist[8];
    str(j, "twist", twist, sizeof twist);
    r->twist_right = strcmp(twist, "left") != 0;
    cJSON_Delete(j);
    return true;
}

static char s_in_use[48];

static int newest_first(const void *a, const void *b) {
    const st_rifle_t *x = a, *y = b;
    bool xu = strcmp(x->name, s_in_use) == 0, yu = strcmp(y->name, s_in_use) == 0;
    if (xu != yu) {
        return xu ? -1 : 1;
    }
    const char *dx = x->removed[0] ? x->removed : x->used, *dy = y->removed[0] ? y->removed : y->used;
    int c = strcmp(dy, dx);
    return c ? c : strcmp(x->name, y->name);
}

int st_rifles_list(st_rifle_t *out, int max, bool removed) {
    static char names[MAX_RIFLES][64];
    char folder[256];
    snprintf(folder, sizeof folder, "%s/rifles%s", st_platform_card(), removed ? "/removed" : "");
    int n = st_platform_list(folder, names, MAX_RIFLES), kept = 0;
    for (int i = 0; i < n && kept < max; i++) {
        size_t len = strlen(names[i]);
        if (len > 5 && strcmp(names[i] + len - 5, ".json") == 0) {
            names[i][len - 5] = 0;
            kept += load(names[i], removed, &out[kept]);
        }
    }
    if (!st_platform_setting("rifle", s_in_use, sizeof s_in_use)) {
        s_in_use[0] = 0;
    }
    qsort(out, (size_t)kept, sizeof *out, newest_first);
    return kept;
}

bool st_rifles_in_use(st_rifle_t *out) {
    char name[48];
    return st_platform_setting("rifle", name, sizeof name) && load(name, false, out);
}

static bool set_field(const char *name, bool removed, const char *key, const char *value) {
    char path[256];
    path_of(path, sizeof path, name, removed);
    cJSON *j = read_json(path);
    if (!j) {
        return false;
    }
    cJSON_DeleteItemFromObjectCaseSensitive(j, key);
    if (value) {
        cJSON_AddStringToObject(j, key, value);
    }
    bool ok = write_json(path, j);
    cJSON_Delete(j);
    return ok;
}

bool st_rifles_use(const char *name) {
    char today[11];
    st_platform_date(today);
    if (today[0]) {
        set_field(name, false, "used", today);
    }
    st_platform_set_setting("rifle", name);
    return true;
}

/* Moves a rifle's file between the kept and the removed, saying when it was removed */
static bool move(const char *name, bool to_removed) {
    char from[256], to[256], today[11], folder[256];
    path_of(from, sizeof from, name, !to_removed);
    path_of(to, sizeof to, name, to_removed);
    snprintf(folder, sizeof folder, "%s/rifles/removed", st_platform_card());
    st_platform_mkdir(folder);
    cJSON *j = read_json(from);
    if (!j) {
        return false;
    }
    cJSON_DeleteItemFromObjectCaseSensitive(j, "removed");
    st_platform_date(today);
    if (to_removed && today[0]) {
        cJSON_AddStringToObject(j, "removed", today);
    }
    bool ok = write_json(to, j) && remove(from) == 0;
    cJSON_Delete(j);
    return ok;
}

bool st_rifles_remove(const char *name) {
    char in_use[48];
    if (st_platform_setting("rifle", in_use, sizeof in_use) && strcmp(in_use, name) == 0) {
        return false;                   /* the rifle in use can't be removed */
    }
    return move(name, true);
}

bool st_rifles_put_back(const char *name) {
    return move(name, false);
}

bool st_rifles_forget(const char *name) {
    char path[256];
    path_of(path, sizeof path, name, true);         /* only one in Removed rifles */
    return remove(path) == 0;
}

bool st_rifles_duplicate(const char *name) {
    char from[256], to[256], copy[64];
    path_of(from, sizeof from, name, false);
    cJSON *j = read_json(from);
    if (!j) {
        return false;
    }
    snprintf(copy, sizeof copy, "%s copy", name);
    path_of(to, sizeof to, copy, false);
    cJSON_DeleteItemFromObjectCaseSensitive(j, "used");
    bool ok = write_json(to, j);
    cJSON_Delete(j);
    return ok;
}

void st_rifles_day(const char *iso, char *out, int len) {
    static const char *const MONTHS[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                           "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char today[11];
    st_platform_date(today);
    int y, m, d;
    if (today[0] && strcmp(today, iso) == 0) {
        snprintf(out, len, "today");
    } else if (sscanf(iso, "%d-%d-%d", &y, &m, &d) == 3 && m >= 1 && m <= 12) {
        snprintf(out, len, "%d %s", d, MONTHS[m - 1]);
    } else {
        out[0] = 0;
    }
}

bool st_holds_rifle(char *name, int name_len, char *line, int line_len) {
    st_rifle_t r;
    if (!st_rifles_in_use(&r)) {
        return false;
    }
    st_copy(name, name_len, r.name);
    snprintf(line, line_len, "%.0f m/s \xe2\x80\xa2 zero %.0f m", r.velocity_ms, r.zero_m);
    return true;
}
