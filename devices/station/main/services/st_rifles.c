#include "st_rifles.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "st_card.h"
#include "st_holds.h"
#include "st_platform.h"

static void folder_of(char *out, int len) {
    snprintf(out, len, "%s/rifles", st_platform_card());
}

static void path_of(char *out, int len, const char *name) {
    char folder[200];
    folder_of(folder, sizeof folder);
    snprintf(out, len, "%s/%s.json", folder, name);
}

static cJSON *read_json(const char *path) {
    char *text = st_card_read(path, NULL);
    cJSON *j = text ? cJSON_Parse(text) : NULL;
    free(text);
    return j;
}

static bool write_json(const char *path, const cJSON *j) {
    char *text = cJSON_Print(j);
    bool ok = text && st_card_write(path, text, strlen(text));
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

static bool load(const char *name, st_rifle_t *r) {
    char path[256];
    path_of(path, sizeof path, name);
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
    str(j, "drag", r->drag, sizeof r->drag);
    r->velocity_ms = num(j, "velocity_ms");
    r->trued_ms = cJSON_IsNumber(cJSON_GetObjectItemCaseSensitive(j, "trued_ms")) ? num(j, "trued_ms") : 0;
    str(j, "trued_on", r->trued_on, sizeof r->trued_on);
    if (cJSON_IsNumber(cJSON_GetObjectItemCaseSensitive(j, "measured_shots"))) {
        r->measured_shots = (int)num(j, "measured_shots");
        r->measured_at = (int64_t)num(j, "measured_at");
    }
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
    int c = strcmp(y->used, x->used);
    return c ? c : strcmp(x->name, y->name);
}

/* The list, grown to what the card holds */
static struct {
    st_rifle_t *at;
    int n, room;
} s_list;

st_rifle_t *st_rifles_list(int *n) {
    char folder[200];
    folder_of(folder, sizeof folder);
    s_list.n = 0;
    int named;
    char (*names)[sizeof s_list.at->name] =
        (char (*)[sizeof s_list.at->name])st_card_names(folder, ".json", sizeof s_list.at->name, &named);
    if (named > s_list.room) {
        st_rifle_t *more = realloc(s_list.at, (size_t)named * sizeof *more);
        if (more) {
            s_list.at = more;
            s_list.room = named;
        }                           /* out of memory: the list shows the rifles it has room for */
    }
    for (int i = 0; i < named && s_list.n < s_list.room; i++) {
        s_list.n += load(names[i], &s_list.at[s_list.n]);
    }
    free(names);
    if (!st_platform_setting("rifle", s_in_use, sizeof s_in_use)) {
        s_in_use[0] = 0;
    }
    if (s_list.n > 1) {
        qsort(s_list.at, (size_t)s_list.n, sizeof *s_list.at, newest_first);
    }
    *n = s_list.n;
    return s_list.at;
}

static volatile uint32_t s_changes;             /* counted by whichever task keeps a rifle; read by the one that shows it */

uint32_t st_rifles_changes(void) {
    return s_changes;
}

static void changed(void) {
    s_changes = s_changes + 1;
}

bool st_rifles_in_use(st_rifle_t *out) {
    char name[48];
    return st_platform_setting("rifle", name, sizeof name) && load(name, out);
}

bool st_rifles_record(const char *name, uint8_t record[ST_RIFLE_RECORD_SIZE]) {
    char path[256];
    path_of(path, sizeof path, name);
    cJSON *j = read_json(path);
    const cJSON *hex = cJSON_GetObjectItemCaseSensitive(j, "record");
    bool ok = cJSON_IsString(hex) && strlen(hex->valuestring) == 2 * ST_RIFLE_RECORD_SIZE;
    for (int i = 0; ok && i < ST_RIFLE_RECORD_SIZE; i++) {
        unsigned b;
        ok = sscanf(hex->valuestring + 2 * i, "%2x", &b) == 1;
        record[i] = (uint8_t)b;
    }
    cJSON_Delete(j);
    return ok;
}

static bool set_field(const char *name, const char *key, const char *value) {
    char path[256];
    path_of(path, sizeof path, name);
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

static bool set_velocity(const char *name, double velocity_ms, int shots, int64_t session) {
    static const char *const KEYS[] = {"trued_ms", "trued_on", "measured_shots", "measured_at"};
    char path[256], today[11];
    path_of(path, sizeof path, name);
    cJSON *j = read_json(path);
    if (!j) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        cJSON_DeleteItemFromObjectCaseSensitive(j, KEYS[i]);
    }
    if (velocity_ms > 0) {
        st_platform_date(today);
        cJSON_AddNumberToObject(j, "trued_ms", round(velocity_ms * 10) / 10);
        cJSON_AddStringToObject(j, "trued_on", today);
        if (shots > 0) {
            cJSON_AddNumberToObject(j, "measured_shots", shots);
            cJSON_AddNumberToObject(j, "measured_at", (double)session);
        }
    }
    const bool ok = write_json(path, j);
    cJSON_Delete(j);
    changed();
    return ok;
}

bool st_rifles_true(const char *name, double velocity_ms) {
    return set_velocity(name, velocity_ms, 0, 0);
}

bool st_rifles_measured(const char *name, double velocity_ms, int shots, int64_t session) {
    return set_velocity(name, velocity_ms, shots, session);
}

bool st_rifles_use(const char *name) {
    char today[11];
    st_platform_date(today);
    if (today[0]) {
        set_field(name, "used", today);
    }
    st_platform_set_setting("rifle", name);
    changed();
    return true;
}

/* A file's name from a gun's: what a FAT card can't hold in one becomes '-' */
static void file_name(const char *gun, char *out, size_t len) {
    st_copy(out, len, gun);
    for (char *c = out; *c; c++) {
        if ((unsigned char)*c < 0x20 || strchr("/\\:*?\"<>|", *c)) {
            *c = '-';
        }
    }
    size_t n = strlen(out);
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '.')) {
        out[--n] = 0;               /* FAT drops a name's trailing spaces and dots */
    }
}

static double round_to(double v, double step) {
    return round(v / step) * step;
}

void st_rifles_from_values(const st_rifle_values_t *v, st_rifle_t *out) {
    memset(out, 0, sizeof *out);
    st_copy(out->name, sizeof out->name, v->name);
    out->velocity_ms = round_to(v->velocity_ms, 0.1);
    out->zero_m = round_to(v->zero_m, 0.1);
    out->sight_mm = round_to(v->sight_mm, 0.1);
    out->twist_in = round_to(fabs(v->twist_mm) / 25.4, 0.01);
    out->twist_right = v->twist_mm >= 0;
    st_copy(out->drag, sizeof out->drag, v->drag);
    out->bc = round_to(v->bc, 0.001);
    out->bullet_gr = round_to(v->bullet_g * 15.4323584, 0.1);
    out->diameter_in = round_to(v->diameter_mm / 25.4, 0.001);
}

bool st_rifles_keep(const uint8_t *record, size_t len, const char *source, char *name, size_t name_len) {
    st_rifle_values_t v;
    char file[48], path[256], folder[200], today[11];
    if (len != ST_RIFLE_RECORD_SIZE || !st_holds_decode(record, len, &v)) {
        return false;
    }
    file_name(v.name, file, sizeof file);
    if (!file[0]) {
        st_copy(file, sizeof file, "rifle");
    }
    folder_of(folder, sizeof folder);
    st_card_mkdir(folder);
    path_of(path, sizeof path, file);
    st_platform_date(today);

    st_rifle_t r;
    st_rifles_from_values(&v, &r);
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "name", v.name);
    cJSON_AddStringToObject(j, "source", source);
    cJSON_AddStringToObject(j, "added", today);
    cJSON_AddStringToObject(j, "used", today);
    /* Its values as read from the record, rounded as they are shown; the record is the rifle */
    cJSON_AddNumberToObject(j, "velocity_ms", r.velocity_ms);
    cJSON_AddNumberToObject(j, "zero_m", r.zero_m);
    cJSON_AddNumberToObject(j, "sight_height_mm", r.sight_mm);
    cJSON_AddNumberToObject(j, "twist_in", r.twist_in);
    cJSON_AddStringToObject(j, "twist", r.twist_right ? "right" : "left");
    cJSON_AddStringToObject(j, "drag", r.drag);
    cJSON_AddNumberToObject(j, "bc", r.bc);
    cJSON_AddNumberToObject(j, "bullet_gr", r.bullet_gr);
    cJSON_AddNumberToObject(j, "diameter_in", r.diameter_in);
    char hex[2 * ST_RIFLE_RECORD_SIZE + 1];
    for (size_t i = 0; i < len; i++) {
        snprintf(hex + 2 * i, 3, "%02x", record[i]);
    }
    cJSON_AddStringToObject(j, "record", hex);
    bool ok = write_json(path, j);
    cJSON_Delete(j);
    if (ok) {
        st_platform_set_setting("rifle", file);
        changed();
        st_copy(name, name_len, file);
    }
    return ok;
}

/* Deletes a rifle's file; the one in use gone, none is */
static bool delete_one(const char *name) {
    char path[256], in_use[48];
    path_of(path, sizeof path, name);
    bool ok = st_card_remove(path);
    if (ok && st_platform_setting("rifle", in_use, sizeof in_use) && strcmp(in_use, name) == 0) {
        st_platform_set_setting("rifle", "");
    }
    return ok;
}

bool st_rifles_remove(const char *name) {
    bool ok = delete_one(name);
    changed();
    return ok;
}

bool st_rifles_remove_others(const char *kept) {
    char folder[200];
    folder_of(folder, sizeof folder);
    int n;                          /* the names gathered before any goes: a folder is not changed while it is read */
    char (*names)[48] = (char (*)[48])st_card_names(folder, ".json", 48, &n);
    bool ok = true;
    for (int i = 0; i < n; i++) {
        ok &= strcmp(names[i], kept) == 0 || delete_one(names[i]);
    }
    free(names);
    changed();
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
    snprintf(line, line_len, "%.0f m/s%s \xe2\x80\xa2 zero %.0f m", r.trued_ms > 0 ? r.trued_ms : r.velocity_ms,
             r.trued_ms <= 0 ? "" : r.measured_shots ? " measured" : " trued", r.zero_m);
    return true;
}
