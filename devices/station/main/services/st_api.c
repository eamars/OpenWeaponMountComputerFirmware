/*
 * The station's interface for an agent (st_api.h): the router and each path's answer, as the stand-in rehearsed them
 * (ADR-035 step 4b). The card holds the match files and the station's record beside each (plan.json); what the station
 * keeps of its own (the match in use, how many times it started) is in its settings, off the card.
 */
#include "st_api.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "match_model.h"
#include "st_card.h"
#include "st_data.h"
#include "st_holds.h"
#include "st_platform.h"
#include "st_record.h"
#include "st_reading.h"
#include "st_run.h"

/* Compiled in by devices/station/cmake/st_texts.cmake */
extern const char st_text_guide[], st_text_schema[], st_text_paths[];
extern const size_t st_text_guide_len, st_text_schema_len, st_text_paths_len;

#define EVENTS 64               /* the events kept: an agent that falls further behind reads `first` */
#define NAME_MAX_LEN 64
#define PICTURE_MAX (1024 * 1024)
#define PATH_LEN 320

/* The words for why a stage changed, as the interface names them, beside the screen's (st_reasons) */
static const char *const REASON_KEYS[ST_REASONS] = {"damaged", "time", "match_director", "other"};
static const char *const WORDS[] = {"NAME", "ID", "FILE", "DATE"};
static const char *const TARGET_FIELDS[] = {"range", "from", "bearing_deg", "inclination_deg", "aimed"};

static cJSON *s_table;          /* st_api_paths.json */
static cJSON *s_events;         /* the last EVENTS */
static int s_seq, s_boot;
static char s_agent[33];
static unsigned s_requests;
static bool s_borrowed;

/* ---- small helpers ---------------------------------------------------------------------------------------------- */

#if defined(__GNUC__)
#define PRINTF_LIKE(f, a) __attribute__((format(printf, f, a)))
#else
#define PRINTF_LIKE(f, a)
#endif

/* snprintf, saying whether it all fitted: paths and words here are bounded (a match's name at most 64 characters, a
 * path's room PATH_LEN), so nothing is cut in use */
static bool PRINTF_LIKE(3, 4) fmt(char *out, size_t size, const char *f, ...) {
    va_list ap;
    va_start(ap, f);
    int n = vsnprintf(out, size, f, ap);
    va_end(ap);
    return n >= 0 && (size_t)n < size;
}

/* A path on the card: its folder, then the rest as `f` says */
static void PRINTF_LIKE(3, 4) card_path(char *out, size_t size, const char *f, ...) {
    size_t n = strlen(st_platform_card());
    fmt(out, size, "%s/", st_platform_card());
    va_list ap;
    va_start(ap, f);
    if (n + 1 < size) {
        vsnprintf(out + n + 1, size - n - 1, f, ap);
    }
    va_end(ap);
}

static void now_iso(char out[20]) {
    char d[11], c[8];
    st_platform_date(d);
    st_platform_clock(c);
    if (d[0] && c[0]) {
        fmt(out, 20, "%sT%s", d, c);
    } else {
        out[0] = 0;
    }
}

static void add_now(cJSON *o, const char *key) {
    char at[20];
    now_iso(at);
    if (at[0]) {
        cJSON_AddStringToObject(o, key, at);
    } else {
        cJSON_AddNullToObject(o, key);
    }
}

static void in_use(char out[96]) {
    if (!st_platform_setting("match", out, 96)) {
        out[0] = 0;
    }
}

static cJSON *read_json(const char *path) {
    size_t n;
    char *text = st_card_read(path, &n);
    cJSON *j = text ? cJSON_ParseWithLength(text, n) : NULL;
    free(text);
    return j;
}

static bool write_json(const char *path, const cJSON *j) {
    char *text = cJSON_Print(j);
    bool ok = text && st_card_write(path, text, strlen(text));
    cJSON_free(text);
    return ok;
}

static cJSON *obj(cJSON *o, const char *key) {
    cJSON *c = cJSON_GetObjectItemCaseSensitive(o, key);
    if (!cJSON_IsObject(c)) {
        cJSON_DeleteItemFromObjectCaseSensitive(o, key);
        c = cJSON_AddObjectToObject(o, key);
    }
    return c;
}

static const char *str(const cJSON *o, const char *key) {
    const cJSON *s = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(s) ? s->valuestring : NULL;
}

/* A stage's id as text: the file may give a number */
static void id_of(const cJSON *stage, char out[24]) {
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(stage, "id");
    if (cJSON_IsString(id)) {
        st_copy(out, 24, id->valuestring);
    } else if (cJSON_IsNumber(id)) {
        fmt(out, 24, "%g", id->valuedouble);
    } else {
        out[0] = 0;
    }
}

static cJSON *find_stage(const cJSON *match, const char *sid) {
    const cJSON *s;
    cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(match, "stages")) {
        char id[24];
        id_of(s, id);
        if (strcmp(id, sid) == 0) {
            return (cJSON *)s;
        }
    }
    return NULL;
}

static cJSON *strings(const char *const *list, int n) {
    cJSON *a = cJSON_CreateArray();
    for (int i = 0; i < n; i++) {
        cJSON_AddItemToArray(a, cJSON_CreateString(list[i]));
    }
    return a;
}

static int by_name_desc(const void *a, const void *b) {
    return strcmp(b, a);
}

static int by_name(const void *a, const void *b) {
    return strcmp(a, b);
}

static int by_text(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

/* The names in a folder that pass `keep`, sorted (newest first when `desc`); free() the block */
#define NAME_SIZE 128
static char *names(const char *folder, const char *suffix, bool desc, int *n) {
    char *list = st_card_names(folder, suffix, NAME_SIZE, n);
    if (list && *n > 1) {
        qsort(list, (size_t)*n, NAME_SIZE, desc ? by_name_desc : by_name);
    }
    return list;
}

/* ---- replies ---------------------------------------------------------------------------------------------------- */

static st_api_reply_t raw(int status, const char *type, const char *data, size_t len) {
    st_api_reply_t r = {.status = status, .type = type, .body = malloc(len + 1), .len = len};
    if (r.body) {
        memcpy(r.body, data, len);
        r.body[len] = 0;
    } else {
        r.len = 0;
    }
    return r;
}

static st_api_reply_t json(int status, cJSON *o) {
    char *text = cJSON_Print(o);
    cJSON_Delete(o);
    size_t n = text ? strlen(text) : 0;
    st_api_reply_t r = {.status = status, .type = "application/json", .body = malloc(n + 2), .len = n + 1};
    if (r.body) {
        memcpy(r.body, text ? text : "", n);
        r.body[n] = '\n';
        r.body[n + 1] = 0;
    } else {
        r.len = 0;
    }
    cJSON_free(text);
    return r;
}

/* {"error": {code, message, ...more, see}}: what went wrong, and where to read how it goes right */
static st_api_reply_t error(int status, const char *code, const char *message, const char *see, cJSON *more) {
    cJSON *o = cJSON_CreateObject();
    cJSON *e = cJSON_AddObjectToObject(o, "error");
    cJSON_AddStringToObject(e, "code", code);
    cJSON_AddStringToObject(e, "message", message);
    if (more) {
        cJSON *c = more->child;
        while (c) {
            cJSON *next = c->next;
            cJSON_AddItemToObject(e, c->string, cJSON_DetachItemViaPointer(more, c));
            c = next;
        }
        cJSON_Delete(more);
    }
    cJSON_AddStringToObject(e, "see", see ? see : "/api/v1");
    return json(status, o);
}

static st_api_reply_t errorf(int status, const char *code, const char *see, cJSON *more, const char *fmt, ...) {
    char m[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(m, sizeof m, fmt, ap);
    va_end(ap);
    return error(status, code, m, see, more);
}

/* ---- the table: st_api_paths.json --------------------------------------------------------------------------------- */

static cJSON *table(void) {
    if (!s_table) {
        s_table = cJSON_ParseWithLength(st_text_paths, st_text_paths_len);
    }
    return s_table;
}

/* A copy of a usage with "@added" put back as the fields it stands for */
static cJSON *expand(const cJSON *j) {
    if (cJSON_IsString(j) && strcmp(j->valuestring, "@added") == 0) {
        return cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(table(), "added_fields"), true);
    }
    cJSON *c = cJSON_Duplicate(j, false);
    if (cJSON_IsObject(j) || cJSON_IsArray(j)) {
        const cJSON *item;
        cJSON_ArrayForEach(item, j) {
            if (cJSON_IsObject(c)) {
                cJSON_AddItemToObject(c, item->string, expand(item));
            } else {
                cJSON_AddItemToArray(c, expand(item));
            }
        }
    }
    return c;
}

static const cJSON *entry(const char *tpl) {
    const cJSON *p;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(table(), "paths")) {
        if (strcmp(str(p, "path"), tpl) == 0) {
            return p;
        }
    }
    return NULL;
}

static bool takes(const cJSON *e, const char *method) {
    const cJSON *m;
    cJSON_ArrayForEach(m, cJSON_GetObjectItemCaseSensitive(e, "methods")) {
        if (strcmp(m->valuestring, method) == 0) {
            return true;
        }
    }
    return false;
}

static cJSON *usage(const cJSON *e) {
    cJSON *u = cJSON_CreateObject();
    cJSON_AddStringToObject(u, "path", str(e, "path"));
    cJSON_AddItemToObject(u, "methods", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(e, "methods"), true));
    cJSON_AddStringToObject(u, "what", str(e, "what"));
    const cJSON *m;
    cJSON_ArrayForEach(m, cJSON_GetObjectItemCaseSensitive(e, "methods")) {
        const cJSON *one = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(e, "usage"), m->valuestring);
        if (one) {
            cJSON_AddItemToObject(u, m->valuestring, expand(one));
        }
    }
    return u;
}

/* ---- routing ---------------------------------------------------------------------------------------------------- */

#define SEGMENTS 8
typedef struct {
    const cJSON *e;             /* the table's entry */
    const char *tpl;
    char name[NAME_SIZE], id[24], file[NAME_SIZE], date[16];
} route_t;

static int split(char *path, char *seg[SEGMENTS]) {
    int n = 0;
    for (char *t = strtok(path, "/"); t && n < SEGMENTS; t = strtok(NULL, "/")) {
        seg[n++] = t;
    }
    return n;
}

static int hex(int c) {
    return isdigit(c) ? c - '0' : tolower(c) - 'a' + 10;
}

/* Percent-encoding undone, in place */
static void decode(char *s) {
    char *o = s;
    for (; *s; s++) {
        if (*s == '%' && isxdigit((unsigned char)s[1]) && isxdigit((unsigned char)s[2])) {
            *o++ = (char)(hex(s[1]) * 16 + hex(s[2]));
            s += 2;
        } else if (*s == '+') {
            *o++ = ' ';
        } else {
            *o++ = *s;
        }
    }
    *o = 0;
}

/* The table's path for a request's path and its values; a fixed word wins over a value ("removed") */
static bool route(const char *path, route_t *out) {
    char want[PATH_LEN];
    st_copy(want, sizeof want, path);
    char *ws[SEGMENTS];
    int wn = split(want, ws);
    int best = -1;
    const cJSON *p;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(table(), "paths")) {
        char tpl[PATH_LEN];
        st_copy(tpl, sizeof tpl, str(p, "path"));
        char *ts[SEGMENTS];
        if (split(tpl, ts) != wn) {
            continue;
        }
        route_t r = {.e = p, .tpl = str(p, "path")};
        int values = 0;
        bool ok = true;
        for (int i = 0; i < wn && ok; i++) {
            int w = -1;
            for (int k = 0; k < 4; k++) {
                w = strcmp(ts[i], WORDS[k]) == 0 ? k : w;
            }
            if (w < 0) {
                ok = strcmp(ts[i], ws[i]) == 0;
                continue;
            }
            values++;
            char v[NAME_SIZE];
            st_copy(v, sizeof v, ws[i]);
            decode(v);
            char *to[] = {r.name, r.id, r.file, r.date};
            size_t size[] = {sizeof r.name, sizeof r.id, sizeof r.file, sizeof r.date};
            st_copy(to[w], size[w], v);
        }
        if (ok && (best < 0 || values < best)) {
            best = values;
            *out = r;
        }
    }
    return best >= 0;
}

/* ---- the station's events --------------------------------------------------------------------------------------- */

/* The event in the station's log: "record changed on the screen, 2027-03-06_club-day, stage 3" */
static void log_event(const char *kind, const char *by, const char *match, const char *stage) {
    char words[24], line[200], who[48] = "";
    st_copy(words, sizeof words, kind);
    for (char *c = words; *c; c++) {
        *c = *c == '_' ? ' ' : *c;
    }
    if (strcmp(by, "api") == 0) {
        fmt(who, sizeof who, "by %s", s_agent[0] ? s_agent : "an agent");
    } else {
        fmt(who, sizeof who, "%s", strcmp(by, "screen") == 0 ? "on the screen" : "by the rifle's Pull");
    }
    fmt(line, sizeof line, "%s %s%s%s%s%s", words, who, match ? ", " : "", match ? match : "", stage ? ", stage " : "",
        stage ? stage : "");
    st_record_log(line);
}

static void event(const char *kind, const char *by, const char *match, const char *stage, cJSON *more) {
    log_event(kind, by, match, stage);
    if (!s_events) {
        s_events = cJSON_CreateArray();
    }
    cJSON *e = cJSON_CreateObject();
    cJSON_AddNumberToObject(e, "seq", ++s_seq);
    add_now(e, "at");
    cJSON_AddStringToObject(e, "kind", kind);
    cJSON_AddStringToObject(e, "by", by);
    if (strcmp(by, "api") == 0 && s_agent[0]) {
        cJSON_AddStringToObject(e, "agent", s_agent);
    }
    if (match) {
        cJSON_AddStringToObject(e, "match", match);
    }
    if (stage) {
        cJSON_AddStringToObject(e, "stage", stage);
    }
    for (cJSON *c = more ? more->child : NULL; c;) {
        cJSON *next = c->next;
        cJSON_AddItemToObject(e, c->string, cJSON_DetachItemViaPointer(more, c));
        c = next;
    }
    cJSON_Delete(more);
    cJSON_AddItemToArray(s_events, e);
    while (cJSON_GetArraySize(s_events) > EVENTS) {
        cJSON_DeleteItemFromArray(s_events, 0);
    }
}

void st_api_event(const char *kind, const char *by, const char *match, const char *stage) {
    event(kind, by, match, stage, NULL);
}

static st_api_reply_t events(const char *after_q, const char *wait_q) {
    char *end = NULL;
    long after = after_q ? strtol(after_q, &end, 10) : 0;
    bool bad = after_q && (*end || !*after_q);
    long wait = wait_q ? strtol(wait_q, &end, 10) : 0;
    bad |= wait_q && (*end || !*wait_q);
    if (bad) {
        return error(400, "bad_value", "after and wait are whole numbers", NULL, NULL);
    }
    wait = wait < 0 ? 0 : wait > 30 ? 30 : wait;
    cJSON *o = cJSON_CreateObject();
    cJSON_AddNumberToObject(o, "boot", s_boot);
    cJSON *first = s_events ? cJSON_GetArrayItem(s_events, 0) : NULL;
    cJSON_AddNumberToObject(o, "first", first ? cJSON_GetObjectItem(first, "seq")->valuedouble : s_seq + 1);
    cJSON_AddNumberToObject(o, "next", s_seq + 1);
    cJSON *list = cJSON_AddArrayToObject(o, "events");
    const cJSON *e;
    cJSON_ArrayForEach(e, s_events) {
        if (cJSON_GetObjectItem(e, "seq")->valuedouble > after) {
            cJSON_AddItemToArray(list, cJSON_Duplicate(e, true));
        }
    }
    bool none = cJSON_GetArraySize(list) == 0;
    st_api_reply_t r = json(200, o);
    r.wait_s = none ? (int)wait : 0;
    return r;
}

/* ---- the matches on the card ------------------------------------------------------------------------------------ */

static bool good_name(const char *n) {
    size_t len = strlen(n);
    if (len > NAME_MAX_LEN || len < 6) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        if (!isdigit((unsigned char)n[i])) {
            return false;
        }
    }
    const char *p = n + 4;
    for (int k = 0; k < 2 && p[0] == '-'; k++) {
        if (!isdigit((unsigned char)p[1]) || !isdigit((unsigned char)p[2])) {
            return false;
        }
        p += 3;
    }
    if (*p++ != '_' || !*p) {
        return false;
    }
    for (; *p; p++) {
        if (!(islower((unsigned char)*p) || isdigit((unsigned char)*p) || *p == '-')) {
            return false;
        }
    }
    return true;
}

static void match_file(char *out, size_t size, const char *name) {
    card_path(out, size, "matches/%s/match.json", name);
}

static bool has_record(const char *folder) {
    char p[PATH_LEN];
    fmt(p, sizeof p, "%s/plan.json", folder);
    return st_card_exists(p);
}

static cJSON *summary(const char *name) {
    char use[96], folder[PATH_LEN], file[PATH_LEN];
    in_use(use);
    card_path(folder, sizeof folder, "matches/%s", name);
    match_file(file, sizeof file, name);
    cJSON *item = cJSON_CreateObject();
    cJSON_AddStringToObject(item, "name", name);
    char path[PATH_LEN];
    fmt(path, sizeof path, "/api/v1/matches/%s", name);
    cJSON_AddStringToObject(item, "path", path);
    cJSON_AddBoolToObject(item, "in_use", strcmp(use, name) == 0);
    cJSON_AddBoolToObject(item, "has_record", has_record(folder));
    cJSON *m = read_json(file);
    if (m) {
        const cJSON *head = cJSON_GetObjectItemCaseSensitive(m, "match");
        const char *mn = str(head, "name"), *md = str(head, "date");
        cJSON_AddItemToObject(item, "match", mn ? cJSON_CreateString(mn) : cJSON_CreateNull());
        cJSON_AddItemToObject(item, "date", md ? cJSON_CreateString(md) : cJSON_CreateNull());
        cJSON_AddNumberToObject(item, "stages", cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(m, "stages")));
        cJSON_Delete(m);
    } else {
        cJSON_AddFalseToObject(item, "can_use");
    }
    return item;
}

static st_api_reply_t list_matches(void) {
    char folder[PATH_LEN];
    card_path(folder, sizeof folder, "matches");
    int n;
    char *list = names(folder, NULL, true, &n);
    cJSON *o = cJSON_CreateObject();
    cJSON *a = cJSON_AddArrayToObject(o, "matches");
    for (int i = 0; i < n; i++) {
        const char *name = list + (size_t)i * NAME_SIZE;
        char file[PATH_LEN];
        match_file(file, sizeof file, name);
        if (strcmp(name, "removed") != 0 && st_card_exists(file)) {
            cJSON_AddItemToArray(a, summary(name));
        }
    }
    free(list);
    return json(200, o);
}

/* Move a match's files (`from`'s entries) to removed/<name>.<when>/, with when and why; its folder's name in `dest` */
static bool put_aside(const char *name, const char *why, const char *from, const char *const *entries, int n,
                      char dest[NAME_SIZE]) {
    char date[11], clock[8], stamp[24], removed[PATH_LEN], to[PATH_LEN];
    st_platform_date(date);
    st_platform_clock(clock);
    if (date[0] && clock[0]) {
        fmt(stamp, sizeof stamp, "%s_%.2s%.2s", date, clock, clock + 3);
    } else {
        st_copy(stamp, sizeof stamp, "undated");
    }
    card_path(removed, sizeof removed, "matches/removed");
    st_card_mkdir(removed);
    fmt(dest, NAME_SIZE, "%s.%s", name, stamp);
    fmt(to, sizeof to, "%s/%s", removed, dest);
    for (int k = 2; st_card_is_folder(to); k++) {
        fmt(dest, NAME_SIZE, "%s.%s-%d", name, stamp, k);
        fmt(to, sizeof to, "%s/%s", removed, dest);
    }
    if (!st_card_mkdir(to)) {
        return false;
    }
    bool ok = true;
    for (int i = 0; i < n; i++) {
        char a[PATH_LEN], b[PATH_LEN];
        fmt(a, sizeof a, "%s/%s", from, entries[i]);
        fmt(b, sizeof b, "%s/%s", to, entries[i]);
        ok &= st_card_rename(a, b);
    }
    cJSON *info = cJSON_CreateObject();
    cJSON_AddStringToObject(info, "name", name);
    add_now(info, "when");
    cJSON_AddStringToObject(info, "why", why);
    char f[PATH_LEN];
    fmt(f, sizeof f, "%s/removed.json", to);
    ok &= write_json(f, info);
    cJSON_Delete(info);
    return ok;
}

/* Removed copies of this name that hold the shooter's record, newest first, with how to put one back */
static cJSON *removed_records(const char *name) {
    char removed[PATH_LEN];
    card_path(removed, sizeof removed, "matches/removed");
    int n;
    char *list = names(removed, NULL, true, &n);
    cJSON *out = cJSON_CreateArray();
    size_t len = strlen(name);
    for (int i = 0; i < n; i++) {
        const char *d = list + (size_t)i * NAME_SIZE;
        char folder[PATH_LEN], info_path[PATH_LEN];
        fmt(folder, sizeof folder, "%s/%s", removed, d);
        if (strncmp(d, name, len) != 0 || d[len] != '.' || !has_record(folder)) {
            continue;
        }
        fmt(info_path, sizeof info_path, "%s/removed.json", folder);
        cJSON *info = read_json(info_path);
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "file", d);
        const char *when = str(info, "when");
        cJSON_AddItemToObject(item, "removed", when ? cJSON_CreateString(when) : cJSON_CreateNull());
        char how[400];
        fmt(how, sizeof how, "POST /api/v1/matches/removed/%s/restore: the shooter's record comes back with it; "
                 "then PUT this file again", d);
        cJSON_AddStringToObject(item, "restore", how);
        cJSON_AddItemToArray(out, item);
        cJSON_Delete(info);
    }
    free(list);
    return out;
}

static st_api_reply_t list_removed(void) {
    char removed[PATH_LEN];
    card_path(removed, sizeof removed, "matches/removed");
    int n;
    char *list = names(removed, NULL, true, &n);
    cJSON *o = cJSON_CreateObject();
    cJSON *a = cJSON_AddArrayToObject(o, "removed");
    for (int i = 0; i < n; i++) {
        const char *d = list + (size_t)i * NAME_SIZE;
        char info_path[PATH_LEN], how[200];
        fmt(info_path, sizeof info_path, "%s/%s/removed.json", removed, d);
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "file", d);
        cJSON *info = read_json(info_path);
        for (cJSON *c = info ? info->child : NULL; c; c = c->next) {
            cJSON_AddItemToObject(item, c->string, cJSON_Duplicate(c, true));
        }
        cJSON_Delete(info);
        fmt(how, sizeof how, "POST /api/v1/matches/removed/%s/restore", d);
        cJSON_AddStringToObject(item, "restore", how);
        cJSON_AddItemToArray(a, item);
    }
    free(list);
    return json(200, o);
}

/* ---- the station's reading, of the match in use or of another borrowed for it ---------------------------------- */

/* The match st_data holds: the one in use, or `name` borrowed in its place until give_back() */
static bool hold(const char *name, char *problem, int len) {
    const char *now = st_data_in_use();
    if (st_data_match() && strcmp(now, name) == 0) {
        return true;
    }
    s_borrowed = st_data_borrow(name, problem, len);
    return s_borrowed;
}

static void give_back(void) {
    if (s_borrowed) {
        st_data_give_back();
        s_borrowed = false;
    }
}

static cJSON *reading(const char *name) {
    char problem[160];
    if (!hold(name, problem, sizeof problem)) {
        return st_reading_refusal(problem);
    }
    cJSON *r = st_reading();
    give_back();
    return r;
}

/* The match in use read again after a write to its files: the screen catches up */
static st_api_screen_t reload_if_in_use(const char *name) {
    char use[96], problem[160];
    in_use(use);
    if (strcmp(use, name) != 0 || st_data_own()) {     /* Practice or the dope card open: the match is read again after */
        return ST_API_SCREEN_SAME;
    }
    if (!st_data_load(name, problem, sizeof problem)) {
        st_data_unload();
    }
    return ST_API_SCREEN_RESTART;
}

/* ---- a stage's four parts --------------------------------------------------------------------------------------- */

typedef struct {
    char label[32];
    char target[16];
    int rounds;                 /* 0: not printed */
} shot_t;

/* The shot order as printed: one shot an engagement, labelled by its place (as the firmware does) */
static int printed_shots(const cJSON *stage, shot_t *out, int max) {
    int n = 0;
    const cJSON *step;
    cJSON_ArrayForEach(step, cJSON_GetObjectItemCaseSensitive(stage, "steps")) {
        const char *pid = str(step, "place");
        const cJSON *place = NULL, *p;
        cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(stage, "places")) {
            place = pid && str(p, "id") && strcmp(str(p, "id"), pid) == 0 ? p : place;
        }
        const cJSON *e;
        cJSON_ArrayForEach(e, cJSON_GetObjectItemCaseSensitive(step, "engage")) {
            if (n == max) {
                return n;
            }
            shot_t *s = &out[n];
            const char *label = place ? str(place, "label") : NULL;
            if (label && label[0]) {
                st_copy(s->label, sizeof s->label, label);
            } else {
                fmt(s->label, sizeof s->label, "Shot %d", n + 1);
            }
            st_copy(s->target, sizeof s->target, str(e, "target") ? str(e, "target") : "");
            const cJSON *r = cJSON_GetObjectItemCaseSensitive(e, "rounds");
            s->rounds = cJSON_IsNumber(r) ? r->valueint : 0;
            n++;
        }
    }
    return n;
}

static cJSON *shots_json(const shot_t *s, int n) {
    cJSON *a = cJSON_CreateArray();
    for (int i = 0; i < n; i++) {
        cJSON *one = cJSON_CreateObject();
        cJSON_AddStringToObject(one, "target", s[i].target);
        if (s[i].rounds) {
            cJSON_AddNumberToObject(one, "rounds", s[i].rounds);
        }
        cJSON_AddItemToArray(a, one);
    }
    return a;
}

static int target_ids(const cJSON *printed, const char *ids[ST_TARGETS_MAX]) {
    int n = 0;
    const cJSON *t;
    cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(printed, "targets")) {
        if (n < ST_TARGETS_MAX && str(t, "id")) {
            ids[n++] = str(t, "id");
        }
    }
    return n;
}

static bool known(const char *id, const char *const *ids, int n) {
    for (int i = 0; id && i < n; i++) {
        if (strcmp(id, ids[i]) == 0) {
            return true;
        }
    }
    return false;
}

static const char *reason_key(const char *words) {
    for (int i = 0; words && i < ST_REASONS; i++) {
        if (strcmp(words, st_reasons[i]) == 0) {
            return REASON_KEYS[i];
        }
    }
    return "other";
}

static int reason_of(const char *key) {
    for (int i = 0; key && i < ST_REASONS; i++) {
        if (strcmp(key, REASON_KEYS[i]) == 0) {
            return i;
        }
    }
    return -1;
}

/* The interface's `added`, from what the station keeps (plan.json) */
static cJSON *added_of(const cJSON *ps) {
    const cJSON *a = cJSON_GetObjectItemCaseSensitive(ps, "added");
    cJSON *out = cJSON_CreateObject();
    cJSON *targets = cJSON_AddObjectToObject(out, "targets");
    const cJSON *t;
    cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(a, "targets")) {
        cJSON *one = cJSON_AddObjectToObject(targets, t->string);
        static const char *const UNITS[][2] = {{"range_m", "m"}, {"range_yd", "yd"}};
        for (int k = 0; k < 2; k++) {
            const cJSON *v = cJSON_GetObjectItemCaseSensitive(t, UNITS[k][0]);
            if (cJSON_IsNumber(v)) {      /* the station keeps range_m; the interface, the file's form */
                cJSON_AddNumberToObject(cJSON_AddObjectToObject(one, "range"), UNITS[k][1], v->valuedouble);
            }
        }
        static const char *const KEPT[] = {"from", "bearing_deg", "inclination_deg", "aimed"};
        for (int k = 0; k < 4; k++) {
            const cJSON *v = cJSON_GetObjectItemCaseSensitive(t, KEPT[k]);
            if (v) {
                cJSON_AddItemToObject(one, KEPT[k], cJSON_Duplicate(v, true));
            }
        }
    }
    const cJSON *places = cJSON_GetObjectItemCaseSensitive(a, "places");
    cJSON_AddItemToObject(out, "places", places ? cJSON_Duplicate(places, true) : cJSON_CreateObject());
    const cJSON *runs = cJSON_GetObjectItemCaseSensitive(a, "runs");
    cJSON_AddItemToObject(out, "runs", runs ? cJSON_Duplicate(runs, true) : cJSON_CreateArray());
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(ps, "changed");
    if (cJSON_IsObject(c)) {
        cJSON *change = cJSON_AddObjectToObject(out, "change");
        const cJSON *pulled = cJSON_GetObjectItemCaseSensitive(c, "pulled");
        cJSON_AddItemToObject(change, "pulled", pulled ? cJSON_Duplicate(pulled, true) : cJSON_CreateArray());
        cJSON *shots = cJSON_AddArrayToObject(change, "shots");
        const cJSON *s;
        cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(c, "shots")) {
            cJSON *one = cJSON_CreateObject();
            static const char *const KEYS[] = {"target", "rounds"};
            for (int k = 0; k < 2; k++) {
                const cJSON *v = cJSON_GetObjectItemCaseSensitive(s, KEYS[k]);
                if (v) {
                    cJSON_AddItemToObject(one, KEYS[k], cJSON_Duplicate(v, true));
                }
            }
            cJSON_AddItemToArray(shots, one);
        }
        cJSON_AddStringToObject(change, "why", reason_key(str(c, "reason")));
        cJSON_AddStringToObject(change, "note", str(c, "note") ? str(c, "note") : "");
    } else {
        cJSON_AddNullToObject(out, "change");
    }
    const cJSON *p = cJSON_GetObjectItemCaseSensitive(ps, "plan");
    if (cJSON_IsObject(p)) {
        cJSON *how = cJSON_AddObjectToObject(out, "how_to_shoot");
        const char *way = str(p, "way");
        cJSON_AddItemToObject(how, "way", way ? cJSON_CreateString(way) : cJSON_CreateNull());
        cJSON *steps = cJSON_AddArrayToObject(how, "steps");
        const cJSON *d;
        cJSON_ArrayForEach(d, cJSON_GetObjectItemCaseSensitive(p, "dial")) {
            cJSON_AddItemToArray(steps, cJSON_CreateString(cJSON_IsTrue(d) ? "dial" : "hold"));
        }
    } else {
        cJSON_AddNullToObject(out, "how_to_shoot");
    }
    cJSON_AddStringToObject(out, "shooter_notes", str(ps, "shooter_notes") ? str(ps, "shooter_notes") : "");
    return out;
}

static cJSON *record_of(const cJSON *ps) {
    const cJSON *r = cJSON_GetObjectItemCaseSensitive(ps, "record");
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(ps, "changed");
    cJSON *out = cJSON_CreateObject();
    const cJSON *sent = cJSON_GetObjectItemCaseSensitive(r, "sent");
    cJSON_AddItemToObject(out, "sent", sent ? cJSON_Duplicate(sent, true) : cJSON_CreateArray());
    cJSON_AddBoolToObject(out, "on_rifle", cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "on_rifle")));
    if (cJSON_IsObject(c)) {
        cJSON *ch = cJSON_AddObjectToObject(out, "changed_at_match");
        static const char *const KEYS[][2] = {{"at", "at"}, {"why", "reason"}, {"note", "note"}};
        for (int k = 0; k < 3; k++) {
            const char *v = str(c, KEYS[k][1]);
            cJSON_AddItemToObject(ch, KEYS[k][0], v ? cJSON_CreateString(v) : cJSON_CreateNull());
        }
        cJSON_AddBoolToObject(ch, "to_decide", cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(c, "to_decide")));
    } else {
        cJSON_AddNullToObject(out, "changed_at_match");
    }
    /* what was shot there, as the shooter typed it: the squad's (st_squad.h) and where the shots went (st_calls.h) */
    static const char *const SHOT[] = {"squad", "calls"};
    for (int k = 0; k < 2; k++) {
        const cJSON *v = cJSON_GetObjectItemCaseSensitive(ps, SHOT[k]);
        cJSON_AddItemToObject(out, SHOT[k], cJSON_IsObject(v) ? cJSON_Duplicate(v, true) : cJSON_CreateObject());
    }
    return out;
}

static cJSON *plan_of(const char *name) {
    char p[PATH_LEN];
    card_path(p, sizeof p, "matches/%s/plan.json", name);
    cJSON *plan = read_json(p);
    return plan ? plan : cJSON_CreateObject();
}

static bool save_plan(const char *name, const cJSON *plan) {
    char p[PATH_LEN];
    card_path(p, sizeof p, "matches/%s/plan.json", name);
    return write_json(p, plan);
}

static cJSON *stage_view(const char *name, const char *sid, const cJSON *printed) {
    cJSON *v = cJSON_CreateObject();
    cJSON_AddStringToObject(v, "id", sid);
    const char *sn = str(printed, "name");
    cJSON_AddItemToObject(v, "name", sn ? cJSON_CreateString(sn) : cJSON_CreateNull());
    char problem[160];
    cJSON *worked = NULL;
    const char *state = NULL;
    cJSON *r = NULL;
    if (hold(name, problem, sizeof problem)) {
        r = st_reading();
        const cJSON *s;
        cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(r, "stages")) {
            state = str(s, "id") && strcmp(str(s, "id"), sid) == 0 ? str(s, "state") : state;
        }
        const match_t *m = st_data_match();
        for (int i = 0; m && i < m->n_stages; i++) {
            worked = strcmp(m->stages[i].id, sid) == 0 ? st_reading_worked_out(i) : worked;
        }
        give_back();
    }
    cJSON_AddItemToObject(v, "state", state ? cJSON_CreateString(state) : cJSON_CreateNull());
    cJSON_Delete(r);
    cJSON_AddItemToObject(v, "printed", cJSON_Duplicate(printed, true));
    cJSON *plan = plan_of(name);
    const cJSON *ps = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(plan, "stages"), sid);
    cJSON_AddItemToObject(v, "added", added_of(ps));
    cJSON_AddItemToObject(v, "worked_out", worked ? worked : cJSON_CreateNull());
    cJSON_AddItemToObject(v, "record", record_of(ps));
    cJSON_Delete(plan);
    return v;
}

#define SHOTS 64
#define SEE_ADDED "/api/v1/schema?path=/api/v1/matches/NAME/stages/ID/added"

/* The station's rules for a stage's additions, as its screens keep them: false with the error */
/* The plans for a stage shot on the move (35.14): at most three, each its places in order, each place where it is and
 * what is shot from it */
static bool check_runs(const cJSON *runs, const char *const *ids, int n_ids, const char *sid, st_api_reply_t *bad) {
    if (!runs || cJSON_IsNull(runs)) {
        return true;
    }
    if (!cJSON_IsArray(runs) || cJSON_GetArraySize(runs) > 3) {
        *bad = error(400, "bad_value", "runs is a list of at most 3 plans", SEE_ADDED, NULL);
        return false;
    }
    const cJSON *run, *p, *t;
    cJSON_ArrayForEach(run, runs) {
        const cJSON *places = cJSON_GetObjectItemCaseSensitive(run, "places");
        const char *name = cJSON_IsObject(run) ? str(run, "name") : NULL;
        const int n = cJSON_GetArraySize(places);
        if (!name || !name[0] || !cJSON_IsArray(places) || n < 1 || n > ST_RUN_PLACES) {
            *bad = errorf(400, "bad_value", SEE_ADDED, NULL, "each plan in runs has a name and 1 to %d places", ST_RUN_PLACES);
            return false;
        }
        cJSON_ArrayForEach(p, places) {
            const cJSON *at = cJSON_GetObjectItemCaseSensitive(p, "at");
            if (!cJSON_IsNumber(cJSON_GetObjectItemCaseSensitive(at, "x")) ||
                !cJSON_IsNumber(cJSON_GetObjectItemCaseSensitive(at, "y"))) {
                cJSON *more = cJSON_CreateObject();
                cJSON *ex = cJSON_AddObjectToObject(more, "example");
                cJSON_AddNumberToObject(ex, "x", -6.5);
                cJSON_AddNumberToObject(ex, "y", 5.5);
                *bad = errorf(400, "missing_field", SEE_ADDED, more, "plan %s: each place has at: {x, y} in the stage's own "
                              "frame, as its targets have", name);
                return false;
            }
            cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(p, "targets")) {
                if (!cJSON_IsString(t) || !known(t->valuestring, ids, n_ids)) {
                    cJSON *more = cJSON_CreateObject();
                    cJSON_AddItemToObject(more, "choices", strings(ids, n_ids));
                    *bad = errorf(400, "unknown_target", NULL, more, "plan %s: stage %s has no target %s", name, sid,
                                  cJSON_IsString(t) ? t->valuestring : "?");
                    return false;
                }
            }
        }
    }
    return true;
}

static bool check_added(const cJSON *body, const cJSON *printed, st_api_reply_t *bad) {
    const cJSON *fields = cJSON_GetObjectItemCaseSensitive(table(), "added_fields");
    for (const cJSON *f = body->child; f; f = f->next) {
        if (!cJSON_GetObjectItemCaseSensitive(fields, f->string)) {
            cJSON *more = cJSON_CreateObject();
            cJSON *choices = cJSON_AddArrayToObject(more, "choices");
            for (const cJSON *k = fields->child; k; k = k->next) {
                cJSON_AddItemToArray(choices, cJSON_CreateString(k->string));
            }
            *bad = errorf(400, "unknown_field", SEE_ADDED, more, "no field %s in a stage's additions", f->string);
            return false;
        }
    }
    const char *ids[ST_TARGETS_MAX];
    int n_ids = target_ids(printed, ids);
    char sid[24];
    id_of(printed, sid);
    const cJSON *t;
    cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(body, "targets")) {
        if (!known(t->string, ids, n_ids)) {
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "choices", strings(ids, n_ids));
            *bad = errorf(400, "unknown_target", SEE_ADDED, more, "stage %s has no target %s", sid, t->string);
            return false;
        }
        if (!cJSON_IsObject(t)) {
            *bad = errorf(400, "bad_value", NULL, NULL, "targets.%s must be an object", t->string);
            return false;
        }
        for (const cJSON *k = t->child; k; k = k->next) {
            bool ok = false;
            for (int i = 0; i < 5; i++) {
                ok |= strcmp(k->string, TARGET_FIELDS[i]) == 0;
            }
            if (!ok) {
                cJSON *more = cJSON_CreateObject();
                cJSON_AddItemToObject(more, "choices", strings(TARGET_FIELDS, 5));
                cJSON *ex = cJSON_AddObjectToObject(more, "example");
                cJSON_AddNumberToObject(cJSON_AddObjectToObject(ex, "range"), "m", 412);
                cJSON_AddStringToObject(ex, "from", "lasered by a squad mate");
                *bad = errorf(400, "unknown_field", SEE_ADDED, more, "targets.%s has no field %s", t->string, k->string);
                return false;
            }
        }
        const cJSON *r = cJSON_GetObjectItemCaseSensitive(t, "range");
        if (r && !cJSON_IsNull(r)) {
            const cJSON *u = cJSON_IsObject(r) ? r->child : NULL;
            if (!u || u->next || (strcmp(u->string, "m") != 0 && strcmp(u->string, "yd") != 0)) {
                cJSON *more = cJSON_CreateObject();
                cJSON_AddNumberToObject(cJSON_AddObjectToObject(more, "example"), "m", 412);
                *bad = errorf(400, "bad_value", SEE_ADDED, more, "targets.%s.range is {\"m\": n} or {\"yd\": n}, as in the "
                              "match file", t->string);
                return false;
            }
            double m = cJSON_IsNumber(u) ? u->valuedouble * (strcmp(u->string, "yd") == 0 ? 0.9144 : 1) : -1;
            if (!cJSON_IsNumber(u) || m < 1 || m > 3000) {
                cJSON *more = cJSON_CreateObject();
                cJSON_AddNumberToObject(more, "min_m", 1);
                cJSON_AddNumberToObject(more, "max_m", 3000);
                char *v = cJSON_PrintUnformatted(u);
                *bad = errorf(400, "out_of_range", SEE_ADDED, more, "targets.%s.range %s %s is not 1 to 3000 m", t->string,
                              v ? v : "?", u->string);
                cJSON_free(v);
                return false;
            }
        }
    }
    if (!check_runs(cJSON_GetObjectItemCaseSensitive(body, "runs"), ids, n_ids, sid, bad)) {
        return false;
    }
    shot_t printed_list[SHOTS], *shots = printed_list;
    int n_shots = printed_shots(printed, printed_list, SHOTS);
    shot_t given_list[SHOTS];
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(body, "change");
    if (c && !cJSON_IsNull(c)) {
        if (!cJSON_IsObject(c)) {
            *bad = error(400, "bad_value", "change must be null or an object", SEE_ADDED, NULL);
            return false;
        }
        const cJSON *pulled = cJSON_GetObjectItemCaseSensitive(c, "pulled"), *p;
        cJSON_ArrayForEach(p, pulled) {
            if (!cJSON_IsString(p) || !known(p->valuestring, ids, n_ids)) {
                cJSON *more = cJSON_CreateObject();
                cJSON_AddItemToObject(more, "choices", strings(ids, n_ids));
                *bad = errorf(400, "unknown_target", SEE_ADDED, more, "stage %s has no target %s to pull", sid,
                              cJSON_IsString(p) ? p->valuestring : "?");
                return false;
            }
        }
        if (reason_of(str(c, "why")) < 0) {
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "choices", strings(REASON_KEYS, ST_REASONS));
            *bad = errorf(400, "bad_value", SEE_ADDED, more, "change.why '%s' is not one of the choices",
                          str(c, "why") ? str(c, "why") : "None");
            return false;
        }
        const cJSON *new_shots = cJSON_GetObjectItemCaseSensitive(c, "shots");
        bool given = new_shots && !cJSON_IsNull(new_shots);
        if (given) {
            int n = 0;
            const cJSON *s;
            cJSON_ArrayForEach(s, new_shots) {
                const char *tid = cJSON_IsObject(s) ? str(s, "target") : NULL;
                if (!known(tid, ids, n_ids)) {
                    cJSON *more = cJSON_CreateObject();
                    cJSON_AddItemToObject(more, "choices", strings(ids, n_ids));
                    char *v = cJSON_PrintUnformatted(s);
                    *bad = errorf(400, "unknown_target", SEE_ADDED, more, "a shot names %s", tid ? tid : (v ? v : "?"));
                    cJSON_free(v);
                    return false;
                }
                const cJSON *r = cJSON_GetObjectItemCaseSensitive(s, "rounds");
                if (r && !cJSON_IsNull(r) &&
                    (!cJSON_IsNumber(r) || r->valuedouble != (int)r->valuedouble || r->valueint < 1 ||
                     r->valueint > 99)) {
                    cJSON *more = cJSON_CreateObject();
                    cJSON_AddNumberToObject(more, "min", 1);
                    cJSON_AddNumberToObject(more, "max", 99);
                    char *v = cJSON_PrintUnformatted(r);
                    *bad = errorf(400, "out_of_range", SEE_ADDED, more, "a shot's rounds %s is not 1 to 99", v ? v : "?");
                    cJSON_free(v);
                    return false;
                }
                if (n < SHOTS) {
                    st_copy(given_list[n].target, sizeof given_list[n].target, tid);
                    given_list[n].rounds = cJSON_IsNumber(r) ? r->valueint : 0;
                    given_list[n].label[0] = 0;
                    n++;
                }
            }
            shots = given_list;
            n_shots = n;
        }
        /* a pulled target left with shots on it */
        const char *left[ST_TARGETS_MAX];
        int n_left = 0;
        cJSON_ArrayForEach(p, pulled) {
            for (int i = 0; i < n_shots; i++) {
                if (strcmp(shots[i].target, p->valuestring) == 0 && !known(p->valuestring, left, n_left)) {
                    left[n_left++] = p->valuestring;
                    break;
                }
            }
        }
        if (n_left) {
            qsort((void *)left, (size_t)n_left, sizeof left[0], by_text);
            char list[200] = "";
            for (int i = 0; i < n_left; i++) {
                fmt(list + strlen(list), sizeof list - strlen(list), "%s%s", i ? ", " : "", left[i]);
            }
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "targets", strings(left, n_left));
            shot_t po[SHOTS];
            int n_po = printed_shots(printed, po, SHOTS);
            cJSON_AddItemToObject(more, "printed_order", shots_json(po, n_po));
            *bad = errorf(400, "shots_on_pulled_target", SEE_ADDED, more, "shots are still on pulled targets: %s; %s", list,
                          given ? "move them to another target or leave them out"
                                : "change.shots: the shot order with these moved to another target or left out; "
                                  "the printed order is in printed_order");
            return false;
        }
    }
    const cJSON *notes = cJSON_GetObjectItemCaseSensitive(body, "shooter_notes");
    if (notes && (!cJSON_IsString(notes) || strlen(notes->valuestring) >= ST_NOTES_MAX)) {
        cJSON *more = cJSON_CreateObject();
        cJSON_AddNumberToObject(more, "max", ST_NOTES_MAX - 1);
        *bad = cJSON_IsString(notes) ? errorf(400, "out_of_range", SEE_ADDED, more, "shooter_notes is %d bytes long: at most %d",
                                              (int)strlen(notes->valuestring), ST_NOTES_MAX - 1)
                                     : error(400, "bad_value", "shooter_notes must be words; \"\" for none", SEE_ADDED, more);
        return false;
    }
    const cJSON *h = cJSON_GetObjectItemCaseSensitive(body, "how_to_shoot");
    if (h && !cJSON_IsNull(h)) {
        const char *way = cJSON_IsObject(h) ? str(h, "way") : NULL;
        if (!way || (strcmp(way, "each") != 0 && strcmp(way, "once") != 0 && strcmp(way, "hold") != 0)) {
            static const char *const WAYS[] = {"each", "once", "hold"};
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "choices", strings(WAYS, 3));
            *bad = error(400, "bad_value", "how_to_shoot.way must be each, once or hold", SEE_ADDED, more);
            return false;
        }
        const cJSON *steps = cJSON_GetObjectItemCaseSensitive(h, "steps"), *s;
        if (steps && !cJSON_IsNull(steps)) {
            bool ok = cJSON_IsArray(steps) && cJSON_GetArraySize(steps) == n_shots;
            cJSON_ArrayForEach(s, steps) {
                ok &= cJSON_IsString(s) && (strcmp(s->valuestring, "dial") == 0 || strcmp(s->valuestring, "hold") == 0);
            }
            if (!ok) {
                cJSON *more = cJSON_CreateObject();
                cJSON *words = cJSON_AddArrayToObject(more, "shots");
                for (int i = 0; i < n_shots; i++) {
                    char w[32];
                    if (shots[i].rounds) {
                        fmt(w, sizeof w, "%s x%d", shots[i].target, shots[i].rounds);
                    } else {
                        st_copy(w, sizeof w, shots[i].target);
                    }
                    cJSON_AddItemToArray(words, cJSON_CreateString(w));
                }
                *bad = errorf(400, "bad_value", SEE_ADDED, more, "how_to_shoot.steps must say dial or hold for each of the "
                              "stage's %d shots", n_shots);
                return false;
            }
        }
    }
    return true;
}

/* The additions written into the station's record, whole; the `added` before them returned */
static cJSON *write_added(const char *name, const char *sid, const cJSON *body, const cJSON *printed) {
    cJSON *plan = plan_of(name);
    cJSON *stages = obj(plan, "stages");
    cJSON *ps = obj(stages, sid);
    cJSON *before = added_of(ps);
    cJSON *a = obj(ps, "added");
    cJSON_DeleteItemFromObjectCaseSensitive(a, "targets");
    cJSON *targets = cJSON_AddObjectToObject(a, "targets");
    const cJSON *t;
    cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(body, "targets")) {
        cJSON *kept = cJSON_AddObjectToObject(targets, t->string);
        const cJSON *r = cJSON_GetObjectItemCaseSensitive(t, "range");
        if (cJSON_IsObject(r) && r->child) {
            cJSON_AddNumberToObject(kept, strcmp(r->child->string, "yd") == 0 ? "range_yd" : "range_m",
                                    r->child->valuedouble);
        }
        for (const cJSON *k = t->child; k; k = k->next) {
            if (strcmp(k->string, "range") != 0 && !cJSON_IsNull(k)) {
                cJSON_AddItemToObject(kept, k->string, cJSON_Duplicate(k, true));
            }
        }
    }
    const cJSON *places = cJSON_GetObjectItemCaseSensitive(body, "places");
    cJSON_DeleteItemFromObjectCaseSensitive(a, "places");
    cJSON_AddItemToObject(a, "places", cJSON_IsObject(places) ? cJSON_Duplicate(places, true) : cJSON_CreateObject());
    const cJSON *runs = cJSON_GetObjectItemCaseSensitive(body, "runs");
    cJSON_DeleteItemFromObjectCaseSensitive(a, "runs");
    if (cJSON_GetArraySize(runs) > 0) {
        cJSON_AddItemToObject(a, "runs", cJSON_Duplicate(runs, true));
    }

    shot_t po[SHOTS];
    int n_po = printed_shots(printed, po, SHOTS);
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(body, "change");
    int n_shots = n_po;
    if (!c || cJSON_IsNull(c)) {
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
    } else {
        const cJSON *given = cJSON_GetObjectItemCaseSensitive(c, "shots");
        bool has = cJSON_IsArray(given) && cJSON_GetArraySize(given) > 0;
        cJSON *shots = cJSON_CreateArray();
        int i = 0;
        if (has) {
            const cJSON *s;
            cJSON_ArrayForEach(s, given) {
                cJSON *sh = cJSON_CreateObject();
                const shot_t *p = i < n_po ? &po[i] : NULL;
                char label[32];
                if (p) {
                    st_copy(label, sizeof label, p->label);
                } else {
                    fmt(label, sizeof label, "Shot %d", i + 1);
                }
                cJSON_AddStringToObject(sh, "label", label);
                cJSON_AddStringToObject(sh, "target", str(s, "target"));
                const cJSON *r = cJSON_GetObjectItemCaseSensitive(s, "rounds");
                int rounds = cJSON_IsNumber(r) ? r->valueint : (p ? p->rounds : 0);
                if (rounds) {
                    cJSON_AddNumberToObject(sh, "rounds", rounds);
                }
                if (p && strcmp(p->target, str(s, "target")) != 0) {
                    cJSON_AddStringToObject(sh, "was", p->target);
                }
                cJSON_AddItemToArray(shots, sh);
                i++;
            }
        } else {
            for (; i < n_po; i++) {
                cJSON *sh = cJSON_CreateObject();
                cJSON_AddStringToObject(sh, "label", po[i].label);
                cJSON_AddStringToObject(sh, "target", po[i].target);
                if (po[i].rounds) {
                    cJSON_AddNumberToObject(sh, "rounds", po[i].rounds);
                }
                cJSON_AddItemToArray(shots, sh);
            }
        }
        n_shots = i;
        /* the same change keeps its number and time; another is the next number (plan.json "changes"), as the
         * station's own, so the record's sent_change tells whether the rifle has it */
        const cJSON *old = cJSON_GetObjectItemCaseSensitive(ps, "changed");
        const cJSON *old_n = cJSON_GetObjectItemCaseSensitive(old, "n");
        double n;
        char at[20] = "";
        if (cJSON_Compare(cJSON_GetObjectItemCaseSensitive(before, "change"), c, true) && cJSON_IsNumber(old_n)) {
            n = old_n->valuedouble;
            if (str(old, "at")) {
                st_copy(at, sizeof at, str(old, "at"));
            }
        } else {
            const cJSON *count = cJSON_GetObjectItemCaseSensitive(plan, "changes");
            n = (cJSON_IsNumber(count) ? count->valuedouble : 0) + 1;
            cJSON_DeleteItemFromObjectCaseSensitive(plan, "changes");
            cJSON_AddNumberToObject(plan, "changes", n);
            now_iso(at);
        }
        cJSON *ch = cJSON_CreateObject();
        cJSON_AddNumberToObject(ch, "n", n);
        if (at[0]) {
            cJSON_AddStringToObject(ch, "at", at);
        }
        cJSON_AddStringToObject(ch, "reason", st_reasons[reason_of(str(c, "why"))]);
        const cJSON *pulled = cJSON_GetObjectItemCaseSensitive(c, "pulled");
        cJSON_AddItemToObject(ch, "pulled", pulled ? cJSON_Duplicate(pulled, true) : cJSON_CreateArray());
        cJSON_AddItemToObject(ch, "shots", shots);
        cJSON_AddStringToObject(ch, "note", str(c, "note") ? str(c, "note") : "");
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
        cJSON_AddItemToObject(ps, "changed", ch);
    }
    const char *notes = str(body, "shooter_notes");
    if (notes) {                                /* left out: the shooter's stay */
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "shooter_notes");
        if (notes[0]) {
            cJSON_AddStringToObject(ps, "shooter_notes", notes);
        }
    }
    const cJSON *h = cJSON_GetObjectItemCaseSensitive(body, "how_to_shoot");
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "plan");
    if (h && !cJSON_IsNull(h)) {
        const char *way = str(h, "way");
        const cJSON *steps = cJSON_GetObjectItemCaseSensitive(h, "steps");
        cJSON *p = cJSON_AddObjectToObject(ps, "plan");
        cJSON_AddStringToObject(p, "way", way);
        cJSON *dial = cJSON_AddArrayToObject(p, "dial");
        if (cJSON_IsArray(steps)) {
            const cJSON *s;
            cJSON_ArrayForEach(s, steps) {
                cJSON_AddItemToArray(dial, cJSON_CreateBool(strcmp(s->valuestring, "dial") == 0));
            }
        } else {
            for (int i = 0; i < n_shots; i++) {
                bool d = strcmp(way, "each") == 0 || (strcmp(way, "once") == 0 && i == 0);
                cJSON_AddItemToArray(dial, cJSON_CreateBool(d));
            }
        }
    }
    if (!cJSON_GetObjectItemCaseSensitive(a, "targets")->child && !cJSON_GetObjectItemCaseSensitive(a, "places")->child &&
        !cJSON_GetObjectItemCaseSensitive(a, "runs")) {
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "added");
    }
    if (!ps->child) {
        cJSON_DeleteItemFromObjectCaseSensitive(stages, sid);
    }
    save_plan(name, plan);
    cJSON_Delete(plan);
    return before;
}

/* ---- the paths ---------------------------------------------------------------------------------------------------- */

static st_api_reply_t schema(const char *one) {
    cJSON *t = table();
    if (one) {
        const cJSON *e = entry(one);
        if (!e) {
            cJSON *more = cJSON_CreateObject();
            cJSON *choices = cJSON_AddArrayToObject(more, "choices");
            const cJSON *p;
            cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(t, "paths")) {
                cJSON_AddItemToArray(choices, cJSON_CreateString(str(p, "path")));
            }
            return errorf(400, "unknown_path", NULL, more, "no path %s in the index", one);
        }
        cJSON *part = usage(e);
        if (strcmp(one, "/api/v1/matches/NAME") == 0) {
            cJSON *format = cJSON_ParseWithLength(st_text_schema, st_text_schema_len);
            cJSON_AddItemToObject(part, "match_file", format ? format : cJSON_CreateNull());
        }
        if (strncmp(one, "/api/v1/matches/NAME/stages", 27) == 0) {
            cJSON_AddItemToObject(part, "stage", expand(cJSON_GetObjectItemCaseSensitive(t, "stage")));
            cJSON_AddItemToObject(part, "states", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(t, "states"), true));
        }
        return json(200, part);
    }
    /* every byte served costs the reader: the parts, each with where to read it whole */
    cJSON *o = cJSON_CreateObject();
    cJSON *parts = cJSON_AddArrayToObject(o, "parts");
    const cJSON *p;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(t, "paths")) {
        cJSON *part = cJSON_CreateObject();
        char read[PATH_LEN];
        fmt(read, sizeof read, "/api/v1/schema?path=%s", str(p, "path"));
        cJSON_AddStringToObject(part, "path", str(p, "path"));
        cJSON_AddStringToObject(part, "what", str(p, "what"));
        cJSON_AddStringToObject(part, "read", read);
        cJSON_AddItemToArray(parts, part);
    }
    cJSON *mf = cJSON_AddObjectToObject(o, "match_file");
    cJSON_AddStringToObject(mf, "what", "the match file's format: what PUT /api/v1/matches/NAME takes");
    cJSON_AddStringToObject(mf, "read", "/api/v1/schema?path=/api/v1/matches/NAME");
    cJSON *st = cJSON_AddObjectToObject(o, "stage");
    cJSON_AddStringToObject(st, "what", "a stage's four parts, and what you may write in `added`");
    cJSON_AddStringToObject(st, "read", "/api/v1/schema?path=/api/v1/matches/NAME/stages/ID/added");
    cJSON_AddItemToObject(o, "states", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(t, "states"), true));
    return json(200, o);
}

static st_api_reply_t station(const char *host) {
    cJSON *o = cJSON_CreateObject();
    char name[64], ver[40], address[96], use[96];
    st_platform_host(name);
    char *dot = strstr(name, ".local");
    if (dot) {
        *dot = 0;
    }
    cJSON_AddStringToObject(o, "name", name);
    fmt(address, sizeof address, "http://%s", host ? host : "");
    cJSON_AddStringToObject(o, "address", address);
    st_platform_version(ver);
    cJSON_AddStringToObject(o, "version", ver);
    bool resolver = st_holds_resolver();
    cJSON_AddBoolToObject(o, "resolver", resolver);
    cJSON_AddStringToObject(o, "holds", !resolver ? "none: this station is built without the ballistic resolver; it "
                                                    "plans everything but the holds"
                                      : !st_holds_present() ? "none until a rifle is in use: Rifles, on the station"
                                      : !st_holds_air() ? "none until there is a temperature and a pressure: Weather, on "
                                                          "the station"
                                                        : "worked out for the rifle in use");
    double free_gb, total_gb;
    cJSON *card = cJSON_AddObjectToObject(o, "card");
    if (st_platform_card_space(&free_gb, &total_gb)) {
        cJSON_AddNumberToObject(card, "free_mb", (int)(free_gb * 1024));
    } else {
        cJSON_AddNullToObject(card, "free_mb");
    }
    add_now(o, "clock");
    cJSON_AddStringToObject(o, "wifi", "joined");
    in_use(use);
    cJSON_AddItemToObject(o, "match_in_use", use[0] ? cJSON_CreateString(use) : cJSON_CreateNull());
    cJSON *rifle = st_reading_station();
    cJSON *r = cJSON_DetachItemFromObjectCaseSensitive(rifle, "rifle");
    cJSON_AddItemToObject(o, "rifle_in_use", r ? r : cJSON_CreateNull());
    cJSON_Delete(rifle);
    static const char *const LINKS[] = {"off", "quiet", "live"};
    cJSON *links = cJSON_AddObjectToObject(o, "links");
    cJSON_AddStringToObject(links, "rifle", LINKS[st_platform_link(ST_LINK_RIFLE)]);
    cJSON_AddStringToObject(links, "kestrel", LINKS[st_platform_link(ST_LINK_KESTREL)]);
    cJSON_AddItemToObject(o, "agent", s_agent[0] ? cJSON_CreateString(s_agent) : cJSON_CreateNull());
    return json(200, o);
}

static st_api_reply_t hello(const cJSON *body) {
    const cJSON *n = cJSON_GetObjectItemCaseSensitive(body, "name");
    char name[33] = "";
    if (cJSON_IsString(n)) {
        st_copy(name, sizeof name, n->valuestring);
    }
    if (!name[0]) {
        cJSON *more = cJSON_CreateObject();
        cJSON_AddStringToObject(cJSON_AddObjectToObject(more, "example"), "name", "Claude");
        return error(400, "missing_field", "name: who you are", NULL, more);
    }
    st_copy(s_agent, sizeof s_agent, name);
    event("hello", "api", NULL, NULL, NULL);
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "hello", name);
    return json(200, o);
}

static const match_stage_t *stage_named(const match_t *m, const char *sid) {
    for (int i = 0; m && i < m->n_stages; i++) {
        if (strcmp(m->stages[i].id, sid) == 0) {
            return &m->stages[i];
        }
    }
    return NULL;
}

/* What a corrected edition changed in a stage but its shot order, in words: "T3 120 m, was 113 m; T6 added" */
static void edition_note(const match_stage_t *a, const match_stage_t *b, char *out, size_t len) {
    out[0] = 0;
    for (int i = 0; i < b->n_targets; i++) {
        const match_target_t *t = &b->targets[i], *was = match_find_target(a, t->id);
        size_t at = strlen(out);
        const char *sep = at ? "; " : "";
        if (!was) {
            fmt(out + at, len - at, "%s%s added", sep, t->id);
        } else if (t->range.set != was->range.set || match_range_m(t->range) != match_range_m(was->range)) {
            char now_r[24], was_r[24];
            st_data_range_words(t->range, false, now_r, sizeof now_r);
            st_data_range_words(was->range, false, was_r, sizeof was_r);
            fmt(out + at, len - at, "%s%s %s, was %s", sep, t->id, now_r, was_r);
        }
    }
    for (int i = 0; i < a->n_targets; i++) {
        if (!match_find_target(b, a->targets[i].id)) {
            size_t at = strlen(out);
            fmt(out + at, len - at, "%s%s gone", at ? "; " : "", a->targets[i].id);
        }
    }
    if (a->time.has_s && b->time.has_s && a->time.s != b->time.s) {
        size_t at = strlen(out);
        fmt(out + at, len - at, "%s%g s, was %g s", at ? "; " : "", b->time.s, a->time.s);
    }
}

/* Kept with a stage's change for the screen's question (35.22): when the corrected edition came, who put it on, what it
 * changed, and the shot order the change was made on, which stays the first's when a second edition follows */
static void add_edition(cJSON *change, const match_stage_t *old, const match_stage_t *new) {
    cJSON *before = cJSON_DetachItemFromObjectCaseSensitive(change, "edition");
    cJSON *first = cJSON_DetachItemFromObjectCaseSensitive(before, "first");
    cJSON *e = cJSON_AddObjectToObject(change, "edition");
    cJSON_Delete(before);
    add_now(e, "at");
    cJSON_AddStringToObject(e, "by", s_agent[0] ? s_agent : "an agent");
    if (old && new) {
        char note[128];
        edition_note(old, new, note, sizeof note);
        cJSON_AddStringToObject(e, "note", note);
    }
    if (!first && old) {
        st_shot_t *shots = malloc(ST_SHOTS_MAX * sizeof *shots);
        int n = shots ? st_data_shots_of(old, shots, ST_SHOTS_MAX) : 0;
        first = cJSON_CreateArray();
        for (int k = 0; k < n; k++) {
            cJSON *sh = cJSON_CreateObject();
            cJSON_AddStringToObject(sh, "target", shots[k].target);
            cJSON_AddItemToArray(first, sh);
        }
        free(shots);
    }
    if (first) {
        cJSON_AddItemToObject(e, "first", first);
    }
}

static st_api_reply_t put_match(const char *name, const char *body, size_t len) {
    char problem[MATCH_PROBLEM_LEN];
    match_t *check = match_read(body, len, problem);
    if (!check) {
        return json(400, st_reading_refusal(problem));
    }
    char folder[PATH_LEN], file[PATH_LEN], replaced[NAME_SIZE] = "";
    card_path(folder, sizeof folder, "matches/%s", name);
    match_file(file, sizeof file, name);
    cJSON *to_decide = cJSON_CreateArray();
    if (st_card_exists(file)) {
        size_t old_len = 0;
        char *old_text = st_card_read(file, &old_len);
        cJSON *old = old_text ? cJSON_ParseWithLength(old_text, old_len) : NULL, *new = cJSON_ParseWithLength(body, len);
        match_t *old_match = old_text ? match_read(old_text, old_len, problem) : NULL;
        free(old_text);
        cJSON *plan = plan_of(name);
        bool marked = false;
        cJSON *ps;
        cJSON_ArrayForEach(ps, cJSON_GetObjectItemCaseSensitive(plan, "stages")) {
            cJSON *ch = cJSON_GetObjectItemCaseSensitive(ps, "changed");
            if (cJSON_IsObject(ch) && !cJSON_Compare(find_stage(old, ps->string), find_stage(new, ps->string), true)) {
                cJSON_DeleteItemFromObjectCaseSensitive(ch, "to_decide");
                cJSON_AddTrueToObject(ch, "to_decide");          /* the screen's one question, until answered */
                add_edition(ch, stage_named(old_match, ps->string), stage_named(check, ps->string));
                cJSON *d = cJSON_CreateObject();
                char decide[PATH_LEN];
                cJSON_AddStringToObject(d, "stage", ps->string);
                const char *note = str(ch, "note");
                cJSON_AddItemToObject(d, "change", note ? cJSON_CreateString(note) : cJSON_CreateNull());
                fmt(decide, sizeof decide, "POST /api/v1/matches/%s/stages/%s/change", name, ps->string);
                cJSON_AddStringToObject(d, "decide", decide);
                cJSON_AddItemToArray(to_decide, d);
                marked = true;
            }
        }
        if (marked) {
            save_plan(name, plan);
        }
        cJSON_Delete(plan);
        cJSON_Delete(old);
        cJSON_Delete(new);
        match_free(old_match);
        static const char *const ONE[] = {"match.json"};
        if (!put_aside(name, "replaced by a corrected edition", folder, ONE, 1, replaced)) {
            cJSON_Delete(to_decide);
            match_free(check);
            return error(500, "card_error", "the file there now could not be moved to removed", NULL, NULL);
        }
    }
    match_free(check);
    char matches[PATH_LEN];
    card_path(matches, sizeof matches, "matches");
    st_card_mkdir(matches);
    st_card_mkdir(folder);
    if (!st_card_write(file, body, len)) {
        cJSON_Delete(to_decide);
        return error(500, "card_error", "the card did not take the file: is it full?", "/api/v1/station", NULL);
    }
    cJSON *r = reading(name);
    cJSON *more = cJSON_CreateObject();
    cJSON_AddBoolToObject(more, "replaced", replaced[0] != 0);
    event("match_stored", "api", name, NULL, more);
    cJSON *out = cJSON_CreateObject();
    static const char *const FIRST[] = {"ignored", "cant_plan", "checks", "errors"};
    for (int i = 0; i < 4; i++) {
        cJSON *v = cJSON_DetachItemFromObjectCaseSensitive(r, FIRST[i]);
        cJSON_AddItemToObject(out, FIRST[i], v ? v : cJSON_CreateArray());
    }
    char stored[PATH_LEN], was[PATH_LEN], use_how[PATH_LEN], use[96];
    fmt(stored, sizeof stored, "matches/%s/match.json", name);
    cJSON_AddStringToObject(out, "stored", stored);
    fmt(was, sizeof was, "matches/removed/%s/match.json", replaced);
    cJSON_AddItemToObject(out, "replaced", replaced[0] ? cJSON_CreateString(was) : cJSON_CreateNull());
    cJSON *record = cJSON_AddObjectToObject(out, "record");
    cJSON_AddBoolToObject(record, "kept", has_record(folder));
    cJSON_AddItemToObject(record, "to_decide", to_decide);
    cJSON_AddItemToObject(record, "in_removed", replaced[0] ? cJSON_CreateArray() : removed_records(name));
    in_use(use);
    cJSON_AddBoolToObject(out, "in_use", strcmp(use, name) == 0);
    fmt(use_how, sizeof use_how, "POST /api/v1/matches/%s/use", name);
    cJSON_AddStringToObject(out, "use", use_how);
    static const char *const LAST[] = {"match", "holds", "stages"};
    for (int i = 0; i < 3; i++) {
        cJSON *v = cJSON_DetachItemFromObjectCaseSensitive(r, LAST[i]);
        if (v) {
            cJSON_AddItemToObject(out, LAST[i], v);
        }
    }
    cJSON_Delete(r);
    st_api_reply_t reply = json(replaced[0] ? 200 : 201, out);
    reply.screen = reload_if_in_use(name);
    return reply;
}

static st_api_reply_t delete_match(const char *name) {
    char folder[PATH_LEN], dest[NAME_SIZE], use[96];
    card_path(folder, sizeof folder, "matches/%s", name);
    int n;
    char *list = st_card_names(folder, NULL, NAME_SIZE, &n);
    const char **entries = malloc(sizeof(char *) * (size_t)(n ? n : 1));
    for (int i = 0; entries && i < n; i++) {
        entries[i] = list + (size_t)i * NAME_SIZE;
    }
    bool ok = entries && put_aside(name, "removed", folder, entries, n, dest);
    free(entries);
    free(list);
    if (!ok) {
        return error(500, "card_error", "the match could not be moved to removed", NULL, NULL);
    }
    st_card_rmdir(folder);
    st_api_screen_t screen = ST_API_SCREEN_SAME;
    in_use(use);
    if (strcmp(use, name) == 0) {
        st_platform_set_setting("match", "");
        st_data_unload();
        screen = ST_API_SCREEN_RESTART;
        use[0] = 0;
    }
    event("match_removed", "api", name, NULL, NULL);
    cJSON *o = cJSON_CreateObject();
    char removed[PATH_LEN], how[PATH_LEN];
    fmt(removed, sizeof removed, "matches/removed/%s", dest);
    fmt(how, sizeof how, "POST /api/v1/matches/removed/%s/restore", dest);
    cJSON_AddStringToObject(o, "removed", removed);
    cJSON_AddStringToObject(o, "restore", how);
    cJSON_AddItemToObject(o, "in_use", use[0] ? cJSON_CreateString(use) : cJSON_CreateNull());
    st_api_reply_t r = json(200, o);
    r.screen = screen;
    return r;
}

static st_api_reply_t restore(const char *file) {
    char src[PATH_LEN], info_path[PATH_LEN];
    card_path(src, sizeof src, "matches/removed/%s", file);
    if (!st_card_is_folder(src)) {
        return errorf(404, "not_removed", "/api/v1/matches/removed", NULL, "no removed file %s", file);
    }
    fmt(info_path, sizeof info_path, "%s/removed.json", src);
    cJSON *info = read_json(info_path);
    char name[NAME_SIZE];
    st_copy(name, sizeof name, str(info, "name") ? str(info, "name") : "");
    cJSON_Delete(info);
    if (!good_name(name)) {
        return errorf(500, "card_error", NULL, NULL, "%s/removed.json names no match", file);
    }
    char folder[PATH_LEN], aside[NAME_SIZE] = "";
    card_path(folder, sizeof folder, "matches/%s", name);
    int n;
    char *list = st_card_names(src, NULL, NAME_SIZE, &n);
    const char *back[32], *clash[32];
    int n_back = 0, n_clash = 0;
    for (int i = 0; i < n && n_back < 32; i++) {
        const char *e = list + (size_t)i * NAME_SIZE;
        if (strcmp(e, "removed.json") == 0) {
            continue;
        }
        back[n_back++] = e;
        char there[PATH_LEN];
        fmt(there, sizeof there, "%s/%s", folder, e);
        if (st_card_exists(there) || st_card_is_folder(there)) {
            clash[n_clash++] = e;
        }
    }
    if (n_clash) {
        char why[200];
        fmt(why, sizeof why, "put aside by restoring %s", file);
        put_aside(name, why, folder, clash, n_clash, aside);
    }
    char matches[PATH_LEN];
    card_path(matches, sizeof matches, "matches");
    st_card_mkdir(matches);
    st_card_mkdir(folder);
    bool ok = true;
    for (int i = 0; i < n_back; i++) {
        char a[PATH_LEN], b[PATH_LEN];
        fmt(a, sizeof a, "%s/%s", src, back[i]);
        fmt(b, sizeof b, "%s/%s", folder, back[i]);
        ok &= st_card_rename(a, b);
    }
    free(list);
    if (ok) {
        st_card_remove(info_path);
        st_card_rmdir(src);
    }
    cJSON *more = cJSON_CreateObject();
    cJSON_AddStringToObject(more, "file", file);
    event("match_restored", "api", name, NULL, more);
    cJSON *o = cJSON_CreateObject();
    char restored[PATH_LEN], put[PATH_LEN];
    fmt(restored, sizeof restored, "matches/%s", name);
    cJSON_AddStringToObject(o, "restored", restored);
    fmt(put, sizeof put, "matches/removed/%s", aside);
    cJSON_AddItemToObject(o, "put_aside", aside[0] ? cJSON_CreateString(put) : cJSON_CreateNull());
    st_api_reply_t r = json(ok ? 200 : 500, o);
    r.screen = reload_if_in_use(name);
    return r;
}

static const char *picture_type(const char *data, size_t len) {
    if (len >= 2 && (unsigned char)data[0] == 0xff && (unsigned char)data[1] == 0xd8) {
        return "image/jpeg";
    }
    if (len >= 4 && memcmp(data, "\x89PNG", 4) == 0) {
        return "image/png";
    }
    return NULL;
}

static st_api_reply_t picture(const char *method, const char *name, const cJSON *m, const char *file,
                              const char *body, size_t len) {
    const char *named[64];
    int n = 0;
    const cJSON *s, *p;
    cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(m, "stages")) {
        cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(s, "pictures")) {
            if (cJSON_IsString(p) && n < 64) {
                named[n++] = p->valuestring;
            }
        }
    }
    char path[PATH_LEN];
    card_path(path, sizeof path, "matches/%s/pictures/%s", name, file);
    if (strcmp(method, "GET") == 0) {
        size_t got;
        char *data = st_card_read(path, &got);
        if (!data) {
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "choices", strings(named, n));
            return errorf(404, "no_picture", NULL, more, "no picture %s", file);
        }
        st_api_reply_t r = {.status = 200, .type = picture_type(data, got), .body = data, .len = got};
        r.type = r.type ? r.type : "application/octet-stream";
        return r;
    }
    char also[NAME_SIZE + 10];
    fmt(also, sizeof also, "pictures/%s", file);
    if (!known(file, named, n) && !known(also, named, n)) {
        cJSON *more = cJSON_CreateObject();
        cJSON_AddItemToObject(more, "choices", strings(named, n));
        return errorf(400, "not_named", NULL, more, "no stage names %s in its pictures: add it there first", file);
    }
    if (len > PICTURE_MAX) {
        cJSON *more = cJSON_CreateObject();
        cJSON_AddNumberToObject(more, "max_bytes", PICTURE_MAX);
        return errorf(400, "too_big", NULL, more, "%u bytes; at most 1 MB", (unsigned)len);
    }
    if (!picture_type(body, len)) {
        static const char *const TYPES[] = {"image/jpeg", "image/png"};
        cJSON *more = cJSON_CreateObject();
        cJSON_AddItemToObject(more, "choices", strings(TYPES, 2));
        return error(400, "not_a_picture", "a JPEG or a PNG", NULL, more);
    }
    char folder[PATH_LEN];
    card_path(folder, sizeof folder, "matches/%s/pictures", name);
    st_card_mkdir(folder);
    if (!st_card_write(path, body, len)) {
        return error(500, "card_error", "the card did not take the picture: is it full?", "/api/v1/station", NULL);
    }
    cJSON *more = cJSON_CreateObject();
    cJSON_AddStringToObject(more, "file", file);
    event("picture_stored", "api", name, NULL, more);
    cJSON *o = cJSON_CreateObject();
    char stored[PATH_LEN];
    fmt(stored, sizeof stored, "matches/%s/pictures/%s", name, file);
    cJSON_AddStringToObject(o, "stored", stored);
    return json(201, o);
}

static st_api_reply_t rifle_effect_reply(const char *name, const char *sid, const cJSON *ps_before, cJSON *before,
                                         const cJSON *printed) {
    cJSON *plan = plan_of(name);
    const cJSON *ps_after = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(plan, "stages"), sid);
    const char *effect = "none: this stage is not on the rifle";
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(ps_after, "record"),
                                                      "on_rifle"))) {
        effect = cJSON_Compare(ps_before, ps_after, true)
                     ? "none: nothing the rifle holds changed"
                     : "send_again: the stage on the rifle no longer matches; send it again from the station's screen";
    }
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "rifle", effect);
    cJSON_AddItemToObject(o, "before", before);
    cJSON_AddItemToObject(o, "stage", stage_view(name, sid, printed));
    cJSON_Delete(plan);
    return json(200, o);
}

/* The body as JSON: {} when empty; NULL, with the reply, when it is not JSON */
static cJSON *json_body(const char *body, size_t len, st_api_reply_t *bad) {
    size_t i = 0;
    while (i < len && isspace((unsigned char)body[i])) {
        i++;
    }
    if (i == len) {
        return cJSON_CreateObject();
    }
    cJSON *j = cJSON_ParseWithLength(body, len);
    if (!j) {
        *bad = error(400, "bad_json", "the body is not JSON", NULL, NULL);
    }
    return j;
}

/* /api/v1/matches/NAME and below */
static st_api_reply_t match_paths(const char *method, const route_t *r, const char *body, size_t len) {
    const char *name = r->name, *tpl = r->tpl;
    if (!good_name(name)) {
        cJSON *more = cJSON_CreateObject();
        cJSON_AddStringToObject(more, "example", "2027-03-06_prs-rimfire-2");
        return errorf(400, "bad_name", "/api/v1/schema?path=/api/v1/matches/NAME", more,
                      "'%s': a match's name is its date, then lower case, digits and -", name);
    }
    if (strcmp(tpl, "/api/v1/matches/NAME") == 0 && strcmp(method, "PUT") == 0) {
        return put_match(name, body, len);
    }
    char file[PATH_LEN];
    match_file(file, sizeof file, name);
    if (!st_card_exists(file)) {
        return errorf(404, "no_match", "/api/v1/matches", NULL, "no match %s on the card", name);
    }
    if (strcmp(tpl, "/api/v1/matches/NAME") == 0) {
        if (strcmp(method, "GET") == 0) {
            size_t n;
            char *text = st_card_read(file, &n);
            st_api_reply_t reply = {.status = 200, .type = "application/json", .body = text, .len = n};
            return text ? reply : error(500, "card_error", "the file could not be read", NULL, NULL);
        }
        return delete_match(name);
    }
    if (strcmp(tpl, "/api/v1/matches/NAME/use") == 0) {
        char problem[160];
        if (!st_data_load(name, problem, sizeof problem)) {
            return errorf(409, "cant_use", "/api/v1/matches", NULL, "match %s can't be used: %s", name, problem);
        }
        st_platform_set_setting("match", name);
        event("match_in_use", "api", name, NULL, NULL);
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "in_use", name);
        st_api_reply_t reply = json(200, o);
        reply.screen = ST_API_SCREEN_RESTART;
        return reply;
    }
    if (strcmp(tpl, "/api/v1/matches/NAME/stages") == 0) {
        return json(200, reading(name));
    }
    cJSON *m = read_json(file);
    if (!m) {
        return errorf(500, "card_error", NULL, NULL, "match %s is not JSON on the card", name);
    }
    st_api_reply_t reply = {0};
    if (strcmp(tpl, "/api/v1/matches/NAME/pictures/FILE") == 0) {
        reply = picture(method, name, m, r->file, body, len);
        cJSON_Delete(m);
        return reply;
    }
    const cJSON *printed = find_stage(m, r->id);
    if (!printed) {
        cJSON *more = cJSON_CreateObject();
        cJSON *choices = cJSON_AddArrayToObject(more, "choices");
        const cJSON *s;
        cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(m, "stages")) {
            char id[24];
            id_of(s, id);
            cJSON_AddItemToArray(choices, cJSON_CreateString(id));
        }
        cJSON_Delete(m);
        return errorf(404, "no_stage", NULL, more, "match %s has no stage %s", name, r->id);
    }
    if (strcmp(tpl, "/api/v1/matches/NAME/stages/ID") == 0) {
        reply = json(200, stage_view(name, r->id, printed));
    } else if (strcmp(tpl, "/api/v1/matches/NAME/stages/ID/added") == 0) {
        cJSON *b = json_body(body, len, &reply);
        if (b && check_added(b, printed, &reply)) {
            cJSON *plan = plan_of(name);
            cJSON *ps_before = cJSON_Duplicate(
                cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(plan, "stages"), r->id), true);
            cJSON_Delete(plan);
            cJSON *before = write_added(name, r->id, b, printed);
            event("stage_added", "api", name, r->id, NULL);
            reply = rifle_effect_reply(name, r->id, ps_before, before, printed);
            cJSON_Delete(ps_before);
            reply.screen = reload_if_in_use(name) == ST_API_SCREEN_SAME ? ST_API_SCREEN_SAME : ST_API_SCREEN_REFRESH;
        }
        cJSON_Delete(b);
    } else {                    /* /change */
        cJSON *b = json_body(body, len, &reply);
        const cJSON *keep = cJSON_GetObjectItemCaseSensitive(b, "keep");
        if (b && !cJSON_IsBool(keep)) {
            cJSON *more = cJSON_CreateObject();
            cJSON_AddTrueToObject(cJSON_AddObjectToObject(more, "example"), "keep");
            reply = error(400, "missing_field", "keep: true or false", NULL, more);
        } else if (b) {
            cJSON *plan = plan_of(name);
            cJSON *ps = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(plan, "stages"), r->id);
            cJSON *ch = cJSON_GetObjectItemCaseSensitive(ps, "changed");
            if (!cJSON_IsObject(ch)) {
                reply = errorf(409, "no_change", NULL, NULL, "stage %s has no change made at the match", r->id);
            } else {
                cJSON *before = added_of(ps);
                bool kept = cJSON_IsTrue(keep);
                if (kept) {
                    cJSON_DeleteItemFromObjectCaseSensitive(ch, "to_decide");
                    cJSON_DeleteItemFromObjectCaseSensitive(ch, "edition");
                } else {
                    cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
                }
                save_plan(name, plan);
                event(kept ? "change_kept" : "change_dropped", "api", name, r->id, NULL);
                cJSON *o = cJSON_CreateObject();
                cJSON_AddBoolToObject(o, "kept", kept);
                cJSON_AddItemToObject(o, "before", before);
                cJSON_AddItemToObject(o, "stage", stage_view(name, r->id, printed));
                reply = json(200, o);
                reply.screen =
                    reload_if_in_use(name) == ST_API_SCREEN_SAME ? ST_API_SCREEN_SAME : ST_API_SCREEN_REFRESH;
            }
            cJSON_Delete(plan);
        }
        cJSON_Delete(b);
    }
    cJSON_Delete(m);
    return reply;
}

static st_api_reply_t weather(const char *date) {
    char folder[PATH_LEN];
    card_path(folder, sizeof folder, "weather");
    if (date) {
        char f[PATH_LEN];
        fmt(f, sizeof f, "%s/%s.csv", folder, date);
        size_t n;
        char *text = st_card_read(f, &n);
        if (!text) {
            return errorf(404, "no_day", "/api/v1/weather", NULL, "no weather kept for %s", date);
        }
        st_api_reply_t r = {.status = 200, .type = "text/csv", .body = text, .len = n};
        return r;
    }
    int n;
    char *list = names(folder, ".csv", false, &n);
    cJSON *o = cJSON_CreateObject();
    cJSON *days = cJSON_AddArrayToObject(o, "days");
    for (int i = 0; i < n; i++) {
        const char *d = list + (size_t)i * NAME_SIZE;
        cJSON *day = cJSON_CreateObject();
        char path[PATH_LEN];
        fmt(path, sizeof path, "/api/v1/weather/%s", d);
        cJSON_AddStringToObject(day, "date", d);
        cJSON_AddStringToObject(day, "path", path);
        cJSON_AddItemToArray(days, day);
    }
    free(list);
    return json(200, o);
}

static st_api_reply_t dispatch(const char *method, const route_t *r, const char *query_path, const char *after,
                               const char *wait, const char *host, const char *body, size_t len) {
    const char *tpl = r->tpl;
    if (strcmp(tpl, "/api/v1/agent") == 0) {
        return raw(200, "text/markdown", st_text_guide, st_text_guide_len);
    }
    if (strcmp(tpl, "/api/v1/agent/hello") == 0) {
        st_api_reply_t bad;
        cJSON *b = json_body(body, len, &bad);
        if (!b) {
            return bad;
        }
        st_api_reply_t reply = hello(b);
        cJSON_Delete(b);
        return reply;
    }
    if (strcmp(tpl, "/api/v1") == 0) {
        cJSON *o = cJSON_CreateObject();
        cJSON *paths = cJSON_AddArrayToObject(o, "paths");
        const cJSON *p;
        cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(table(), "paths")) {
            cJSON *one = cJSON_CreateObject();
            cJSON_AddStringToObject(one, "path", str(p, "path"));
            cJSON_AddItemToObject(one, "methods", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(p, "methods"), true));
            cJSON_AddStringToObject(one, "what", str(p, "what"));
            cJSON_AddItemToArray(paths, one);
        }
        cJSON_AddItemToObject(o, "words", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(table(), "words"), true));
        return json(200, o);
    }
    if (strcmp(tpl, "/api/v1/schema") == 0) {
        return schema(query_path);
    }
    if (strcmp(tpl, "/api/v1/station") == 0) {
        return station(host);
    }
    if (strcmp(tpl, "/api/v1/matches") == 0) {
        return list_matches();
    }
    if (strcmp(tpl, "/api/v1/matches/removed") == 0) {
        return list_removed();
    }
    if (strcmp(tpl, "/api/v1/matches/removed/FILE/restore") == 0) {
        return restore(r->file);
    }
    if (strncmp(tpl, "/api/v1/matches/NAME", 20) == 0) {
        return match_paths(method, r, body, len);
    }
    if (strcmp(tpl, "/api/v1/weather") == 0) {
        return weather(NULL);
    }
    if (strcmp(tpl, "/api/v1/weather/DATE") == 0) {
        return weather(r->date);
    }
    if (strcmp(tpl, "/api/v1/log/DATE") == 0) {
        char f[PATH_LEN];
        card_path(f, sizeof f, "log/%s.txt", r->date);
        size_t n;
        char *text = st_card_read(f, &n);
        if (!text) {
            return errorf(404, "no_day", NULL, NULL, "no log for %s", r->date);
        }
        st_api_reply_t reply = {.status = 200, .type = "text/plain", .body = text, .len = n};
        return reply;
    }
    if (strcmp(tpl, "/api/v1/events") == 0) {
        return events(after, wait);
    }
    return errorf(404, "not_found", NULL, NULL, "no path %s", tpl);
}

const char *st_api_agent(void) {
    return s_agent;
}

unsigned st_api_requests(void) {
    return s_requests;
}

st_api_reply_t st_api_handle(const char *method, const char *target, const char *host, const char *body, size_t len) {
    if (!st_platform_agents()) {        /* its owner's switch: said, as an agent that finds no answer at all looks elsewhere */
        return errorf(403, "agents_off", "/", NULL,
                      "agents are switched off on this station: its owner switches them on there, in Settings, This station, "
                      "Agents on the network");
    }
    s_requests++;
    char path[PATH_LEN], query[PATH_LEN] = "";
    st_copy(path, sizeof path, target);
    char *q = strchr(path, '?');
    if (q) {
        st_copy(query, sizeof query, q + 1);
        *q = 0;
    }
    size_t pl = strlen(path);
    while (pl > 1 && path[pl - 1] == '/') {
        path[--pl] = 0;
    }
    if (strcmp(path, "/") == 0) {
        char name[64], text[400];
        st_platform_host(name);
        fmt(text, sizeof text,
                 "OWMC planning station %s: an API for an AI agent.\nRead the guide first: GET /api/v1/agent\n"
                 "The index of every path: GET /api/v1\nEvery field and the match file's format: GET /api/v1/schema\n"
                 "The same guide as /llms.txt\n", name);
        return raw(200, "text/plain", text, strlen(text));
    }
    if (strcmp(path, "/llms.txt") == 0) {
        return raw(200, "text/markdown", st_text_guide, st_text_guide_len);
    }
    route_t r;
    if (!table() || !route(path, &r)) {
        return errorf(404, "not_found", "/api/v1", NULL, "no path %s", path);
    }
    /* the query: only what the path takes */
    const cJSON *allowed = cJSON_GetObjectItemCaseSensitive(
        cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(r.e, "usage"), method), "query");
    char *query_path = NULL, *after = NULL, *wait = NULL, see[PATH_LEN];
    fmt(see, sizeof see, "/api/v1/schema?path=%s", r.tpl);
    for (char *kv = strtok(query, "&"); kv; kv = strtok(NULL, "&")) {
        char *v = strchr(kv, '=');
        if (v) {
            *v++ = 0;
        } else {
            v = kv + strlen(kv);
        }
        decode(kv);
        decode(v);
        if (!cJSON_GetObjectItemCaseSensitive(allowed, kv)) {
            cJSON *more = cJSON_CreateObject();
            cJSON *choices = cJSON_AddArrayToObject(more, "choices");
            for (const cJSON *a = allowed ? allowed->child : NULL; a; a = a->next) {
                cJSON_AddItemToArray(choices, cJSON_CreateString(a->string));
            }
            return errorf(400, "unknown_parameter", see, more, "%s takes no parameter %s", r.tpl, kv);
        }
        query_path = strcmp(kv, "path") == 0 ? v : query_path;
        after = strcmp(kv, "after") == 0 ? v : after;
        wait = strcmp(kv, "wait") == 0 ? v : wait;
    }
    if (!takes(r.e, method)) {
        if (strcmp(method, "GET") == 0) {           /* a GET of a write-only path: how to use it */
            cJSON *o = cJSON_CreateObject();
            cJSON_AddItemToObject(o, "usage", usage(r.e));
            return json(200, o);
        }
        cJSON *more = cJSON_CreateObject();
        cJSON_AddItemToObject(more, "choices", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(r.e, "methods"), true));
        char words[64] = "";
        const cJSON *m;
        cJSON_ArrayForEach(m, cJSON_GetObjectItemCaseSensitive(r.e, "methods")) {
            fmt(words + strlen(words), sizeof words - strlen(words), "%s%s", words[0] ? ", " : "", m->valuestring);
        }
        return errorf(405, "method_not_allowed", see, more, "%s takes %s", r.tpl, words);
    }
    return dispatch(method, &r, query_path, after, wait, host, body, len);
}

void st_api_start(void) {
    char n[16];
    s_boot = st_platform_setting("api_boot", n, sizeof n) ? atoi(n) + 1 : 1;
    fmt(n, sizeof n, "%d", s_boot);
    st_platform_set_setting("api_boot", n);
    /* the card's root carries the guide and the format, as the station writes them when they differ */
    static const struct {
        const char *file;
        const char *text;
        const size_t *len;
    } ROOT[] = {{"agent.md", st_text_guide, &st_text_guide_len}, {"match.schema.json", st_text_schema, &st_text_schema_len}};
    for (int i = 0; i < 2; i++) {
        char p[PATH_LEN];
        card_path(p, sizeof p, "%s", ROOT[i].file);
        size_t len;
        char *now = st_card_read(p, &len);
        if (!now || len != *ROOT[i].len || memcmp(now, ROOT[i].text, len) != 0) {
            st_card_write(p, ROOT[i].text, *ROOT[i].len);
        }
        free(now);
    }
}
