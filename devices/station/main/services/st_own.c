#include "st_own.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "st_card.h"
#include "st_data.h"

const double st_own_winds[4] = {1, 2, 3, 4};

static const char PRACTICE_NEW[] =
    "{\"format\":\"owmc-match/2\",\"match\":{\"name\":\"Practice\"},\"stages\":[{\"id\":\"1\",\"name\":\"Practice\","
    "\"targets\":[{\"id\":\"T1\",\"look\":\"plate\"}]}]}";
static const st_own_card_t CARD_NEW = {.from_m = 50, .to_m = 300, .step_m = 25, .wind_ms = 2};

static void file_of(char *path, size_t len, const char *name) {
    snprintf(path, len, "%s/%s/match.json", st_platform_card(), name);
}

static bool written(const char *name, const char *text) {
    char path[160];
    snprintf(path, sizeof path, "%s/own", st_platform_card());
    st_card_mkdir(path);
    snprintf(path, sizeof path, "%s/%s", st_platform_card(), name);
    st_card_mkdir(path);
    file_of(path, sizeof path, name);
    return st_card_write(path, text, strlen(text));
}

static bool loaded(const char *name) {
    char problem[160];
    return st_data_load(name, problem, sizeof problem);
}

bool st_own_open(const char *name) {
    if (strcmp(st_data_in_use(), name) == 0 || loaded(name)) {
        return true;
    }
    if (strcmp(name, ST_OWN_DOPE) == 0) {
        return st_own_set_card(&CARD_NEW);
    }
    return written(name, PRACTICE_NEW) && loaded(name);
}

bool st_own_match(void) {
    char name[96];
    return st_data_own() ? st_platform_setting("match", name, sizeof name) && name[0] : st_data_match() != NULL;
}

void st_own_leave(void) {
    char name[96];
    if (st_data_own() && !(st_platform_setting("match", name, sizeof name) && name[0] && loaded(name))) {
        st_data_unload();
    }
}

/* ---- Practice ----------------------------------------------------------------------------------------------------- */

/* The file as it stands, its targets in *targets; the caller's to delete */
static cJSON *practice(cJSON **targets) {
    char path[160];
    size_t n;
    file_of(path, sizeof path, ST_OWN_PRACTICE);
    char *text = st_card_read(path, &n);
    cJSON *file = text ? cJSON_ParseWithLength(text, n) : NULL;
    free(text);
    *targets = cJSON_GetObjectItemCaseSensitive(
        cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(file, "stages"), 0), "targets");
    return file;
}

static bool practice_kept(cJSON *file) {
    char *text = cJSON_Print(file);
    const bool ok = text && written(ST_OWN_PRACTICE, text) && loaded(ST_OWN_PRACTICE);
    cJSON_free(text);
    cJSON_Delete(file);
    if (ok) {
        st_data_touched(0);
    }
    return ok;
}

static int number_of(const cJSON *target) {
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(target, "id");
    return cJSON_IsString(id) ? atoi(id->valuestring + 1) : 0;
}

bool st_own_add(void) {
    cJSON *targets, *file = practice(&targets), *t;
    int last = 0;
    cJSON_ArrayForEach(t, targets) {
        last = number_of(t) > last ? number_of(t) : last;
    }
    if (!targets || cJSON_GetArraySize(targets) >= ST_PRACTICE_MAX) {
        cJSON_Delete(file);
        return false;
    }
    char id[16];
    snprintf(id, sizeof id, "T%d", last + 1);
    t = cJSON_CreateObject();
    cJSON_AddStringToObject(t, "id", id);
    cJSON_AddStringToObject(t, "look", "plate");
    cJSON_AddItemToArray(targets, t);
    return practice_kept(file);
}

bool st_own_remove(int i) {
    cJSON *targets, *file = practice(&targets), *t = cJSON_GetArrayItem(targets, i);
    if (!t || cJSON_GetArraySize(targets) < 2) {            /* the last one stays: there is always a target to type */
        cJSON_Delete(file);
        return false;
    }
    st_data_forget_target(0, cJSON_GetObjectItemCaseSensitive(t, "id")->valuestring);
    cJSON_DeleteItemFromArray(targets, i);
    return practice_kept(file);
}

bool st_own_size(int i, double mm) {
    cJSON *targets, *file = practice(&targets), *t = cJSON_GetArrayItem(targets, i);
    if (!t) {
        cJSON_Delete(file);
        return false;
    }
    cJSON_DeleteItemFromObjectCaseSensitive(t, "w_mm");
    if (mm > 0) {
        cJSON_AddNumberToObject(t, "w_mm", mm);
    }
    return practice_kept(file);
}

/* ---- the dope card ------------------------------------------------------------------------------------------------ */

static double number(const cJSON *o, const char *key, double otherwise) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? v->valuedouble : otherwise;
}

st_own_card_t st_own_card(void) {
    const cJSON *c = strcmp(st_data_in_use(), ST_OWN_DOPE) == 0
                         ? cJSON_GetObjectItemCaseSensitive(st_data_match()->json, "card") : NULL;
    return (st_own_card_t){.from_m = number(c, "from_m", CARD_NEW.from_m), .to_m = number(c, "to_m", CARD_NEW.to_m),
                           .step_m = number(c, "step_m", CARD_NEW.step_m), .wind_ms = number(c, "wind_ms", CARD_NEW.wind_ms)};
}

int st_own_card_ranges(const st_own_card_t *c, char *why, size_t len) {
    why[0] = 0;
    if (c->from_m < 1 || c->to_m > 3000) {
        snprintf(why, len, "1 to 3000 m");
        return 0;
    }
    if (c->to_m < c->from_m) {
        snprintf(why, len, "From is past To");
        return 0;
    }
    const double least = ceil((c->to_m - c->from_m) / (ST_TARGETS_MAX - 1));
    if (c->step_m < 1 || c->step_m < least) {
        snprintf(why, len, "at least %.0f m", least < 1 ? 1 : least);
        return 0;
    }
    return (int)floor((c->to_m - c->from_m) / c->step_m + 1e-6) + 1;
}

bool st_own_set_card(const st_own_card_t *c) {
    char why[32], name[48], id[16];
    const int n = st_own_card_ranges(c, why, sizeof why);
    if (n < 1) {
        return false;
    }
    const bool was = strcmp(st_data_in_use(), ST_OWN_DOPE) == 0;
    cJSON *file = cJSON_CreateObject();
    cJSON_AddStringToObject(file, "format", "owmc-match/2");
    snprintf(name, sizeof name, "Dope card, wind %g m/s", c->wind_ms);
    cJSON_AddStringToObject(cJSON_AddObjectToObject(file, "match"), "name", name);
    cJSON *card = cJSON_AddObjectToObject(file, "card");
    cJSON_AddNumberToObject(card, "from_m", c->from_m);
    cJSON_AddNumberToObject(card, "to_m", c->to_m);
    cJSON_AddNumberToObject(card, "step_m", c->step_m);
    cJSON_AddNumberToObject(card, "wind_ms", c->wind_ms);
    cJSON *stage = cJSON_CreateObject();
    cJSON_AddItemToArray(cJSON_AddArrayToObject(file, "stages"), stage);
    cJSON_AddStringToObject(stage, "id", "1");
    cJSON_AddStringToObject(stage, "name", "Dope card");
    cJSON *targets = cJSON_AddArrayToObject(stage, "targets");
    for (int i = 0; i < n; i++) {
        const double m = c->from_m + i * c->step_m;
        cJSON *t = cJSON_CreateObject();
        snprintf(id, sizeof id, "%g m", m);
        cJSON_AddStringToObject(t, "id", id);
        cJSON_AddStringToObject(t, "look", "plate");
        cJSON_AddNumberToObject(cJSON_AddObjectToObject(t, "range"), "m", m);
        cJSON_AddItemToArray(targets, t);
    }
    char *text = cJSON_PrintUnformatted(file);
    const bool ok = text && written(ST_OWN_DOPE, text) && loaded(ST_OWN_DOPE);
    cJSON_free(text);
    cJSON_Delete(file);
    if (ok && was) {
        st_data_touched(0);
    }
    return ok;
}

/* A page any browser opens and prints, about a palm wide: text, so it stays sharp at any size */
bool st_own_print(char *name, size_t len) {
    char rifle[40] = "", line[64] = "", date[11], path[240], file[96];
    const st_own_card_t c = st_own_card();
    const st_weather_t wx = st_platform_weather();
    if (!st_holds_rifle(rifle, sizeof rifle, line, sizeof line)) {
        return false;
    }
    st_platform_date(date);
    char plain[40];
    int k = 0;
    for (const char *r = rifle; *r && k < (int)sizeof plain - 1; r++) {     /* a file's name on any computer */
        plain[k++] = strchr("\\/:*?\"<>| ", *r) ? '-' : *r;
    }
    plain[k] = 0;
    snprintf(file, sizeof file, "%.24s %g to %g m%s%s.html", plain, c.from_m, c.to_m, date[0] ? " " : "", date);
    const size_t room = 8192;
    char *t = malloc(room);
    if (!t) {
        return false;
    }
    int n = snprintf(t, room,
                     "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>%s</title><style>\n"
                     "@page{margin:10mm}body{font:11pt Arial,sans-serif;color:#000}table{border-collapse:collapse;width:90mm}\n"
                     "th,td{border-bottom:.2mm solid #999;padding:1mm 2mm;text-align:right}th{font-weight:normal;font-size:9pt}\n"
                     "td:nth-child(2){font-weight:bold}tr:nth-child(even) td{background:#eee}p{margin:0 0 2mm}\n"
                     "</style></head><body><p><b>%s</b><br>%s</p><p>%.0f &deg;C, %.0f hPa. Holds in mil: U up, D down, and "
                     "into a wind straight across.</p>\n<table><tr><th>Range</th><th>Elevation</th>",
                     rifle, rifle, line, wx.value[ST_W_TEMPERATURE], wx.value[ST_W_PRESSURE]);
    for (int w = 0; w < 4; w++) {
        n += snprintf(t + n, room - (size_t)n, "<th>%g m/s</th>", st_own_winds[w]);
    }
    n += snprintf(t + n, room - (size_t)n, "</tr>\n");
    char why[32];
    const int rows = st_own_card_ranges(&c, why, sizeof why);
    for (int i = 0; i < rows && n < (int)room - 400; i++) {
        const double m = c.from_m + i * c.step_m;
        st_hold_t h;
        if (!st_holds_for(m, 0, 0, 0, 0, &h)) {
            continue;                                       /* past the rifle's reach */
        }
        char up[16];
        st_data_elevation_words(h.drop, up, sizeof up);
        n += snprintf(t + n, room - (size_t)n, "<tr><td>%g m</td><td>%s</td>", m, up);
        for (int w = 0; w < 4; w++) {
            const bool has = st_holds_for(m, 0, st_own_winds[w], st_own_winds[w], 90, &h);
            n += has ? snprintf(t + n, room - (size_t)n, "<td>%.1f</td>", h.wind) : 0;
        }
        n += snprintf(t + n, room - (size_t)n, "</tr>\n");
    }
    n += snprintf(t + n, room - (size_t)n, "</table></body></html>\n");
    snprintf(path, sizeof path, "%s/dope cards", st_platform_card());
    st_card_mkdir(path);
    snprintf(path, sizeof path, "%s/dope cards/%s", st_platform_card(), file);
    const bool ok = st_card_write(path, t, (size_t)n);
    free(t);
    snprintf(name, len, "dope cards/%s", file);
    return ok;
}
