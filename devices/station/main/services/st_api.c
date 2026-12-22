/*
 * The station's interface for an agent (st_api.h): the router and each path's answer, as the stand-in rehearsed them
 * (ADR-035 step 4b). The card holds the match files and the station's record beside each (plan.json); what the station
 * keeps of its own (the match in use, how many times it started) is in its settings, off the card.
 */
#include "st_api_parts.h"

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

/* Compiled in by devices/station/cmake/st_texts.cmake */
extern const char st_text_guide[], st_text_schema[], st_text_paths[];
extern const size_t st_text_guide_len, st_text_schema_len, st_text_paths_len;

#define EVENTS 64               /* the events kept: an agent that falls further behind reads `first` */
#define NAME_MAX_LEN 64
#define PICTURE_MAX (1024 * 1024)

static const char *const WORDS[] = {"NAME", "ID", "FILE", "DATE"};

static cJSON *s_table;          /* st_api_paths.json */
static cJSON *s_events;         /* the last EVENTS */
static int s_seq, s_boot;
static char s_agent[33];
static unsigned s_requests;

/* ---- small helpers ---------------------------------------------------------------------------------------------- */

bool PRINTF_LIKE(3, 4) api_fmt(char *out, size_t size, const char *f, ...) {
    va_list ap;
    va_start(ap, f);
    int n = vsnprintf(out, size, f, ap);
    va_end(ap);
    return n >= 0 && (size_t)n < size;
}

void PRINTF_LIKE(3, 4) api_card_path(char *out, size_t size, const char *f, ...) {
    size_t n = strlen(st_platform_card());
    api_fmt(out, size, "%s/", st_platform_card());
    va_list ap;
    va_start(ap, f);
    if (n + 1 < size) {
        vsnprintf(out + n + 1, size - n - 1, f, ap);
    }
    va_end(ap);
}

void api_now_iso(char out[20]) {
    char d[11], c[8];
    st_platform_date(d);
    st_platform_clock(c);
    if (d[0] && c[0]) {
        api_fmt(out, 20, "%sT%s", d, c);
    } else {
        out[0] = 0;
    }
}

void api_add_now(cJSON *o, const char *key) {
    char at[20];
    api_now_iso(at);
    if (at[0]) {
        cJSON_AddStringToObject(o, key, at);
    } else {
        cJSON_AddNullToObject(o, key);
    }
}

void api_in_use(char out[96]) {
    if (!st_platform_setting("match", out, 96)) {
        out[0] = 0;
    }
}

cJSON *api_read_json(const char *path) {
    size_t n;
    char *text = st_card_read(path, &n);
    cJSON *j = text ? cJSON_ParseWithLength(text, n) : NULL;
    free(text);
    return j;
}

bool api_write_json(const char *path, const cJSON *j) {
    char *text = cJSON_Print(j);
    bool ok = text && st_card_write(path, text, strlen(text));
    cJSON_free(text);
    return ok;
}

cJSON *api_obj(cJSON *o, const char *key) {
    cJSON *c = cJSON_GetObjectItemCaseSensitive(o, key);
    if (!cJSON_IsObject(c)) {
        cJSON_DeleteItemFromObjectCaseSensitive(o, key);
        c = cJSON_AddObjectToObject(o, key);
    }
    return c;
}

const char *api_str(const cJSON *o, const char *key) {
    const cJSON *s = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(s) ? s->valuestring : NULL;
}

void api_id_of(const cJSON *stage, char out[24]) {
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(stage, "id");
    if (cJSON_IsString(id)) {
        st_copy(out, 24, id->valuestring);
    } else if (cJSON_IsNumber(id)) {
        api_fmt(out, 24, "%g", id->valuedouble);
    } else {
        out[0] = 0;
    }
}

cJSON *api_find_stage(const cJSON *match, const char *sid) {
    const cJSON *s;
    cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(match, "stages")) {
        char id[24];
        api_id_of(s, id);
        if (strcmp(id, sid) == 0) {
            return (cJSON *)s;
        }
    }
    return NULL;
}

cJSON *api_strings(const char *const *list, int n) {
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

/* The names in a folder that pass `keep`, sorted (newest first when `desc`); free() the block */
char *api_names(const char *folder, const char *suffix, bool desc, int *n) {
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

st_api_reply_t api_json(int status, cJSON *o) {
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

st_api_reply_t api_error(int status, const char *code, const char *message, const char *see, cJSON *more) {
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
    return api_json(status, o);
}

st_api_reply_t api_errorf(int status, const char *code, const char *see, cJSON *more, const char *fmt, ...) {
    char m[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(m, sizeof m, fmt, ap);
    va_end(ap);
    return api_error(status, code, m, see, more);
}

/* ---- the table: st_api_paths.json --------------------------------------------------------------------------------- */

cJSON *api_table(void) {
    if (!s_table) {
        s_table = cJSON_ParseWithLength(st_text_paths, st_text_paths_len);
    }
    return s_table;
}

/* A copy of a usage with "@added" put back as the fields it stands for */
static cJSON *expand(const cJSON *j) {
    if (cJSON_IsString(j) && strcmp(j->valuestring, "@added") == 0) {
        return cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(api_table(), "added_fields"), true);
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
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(api_table(), "paths")) {
        if (strcmp(api_str(p, "path"), tpl) == 0) {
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
    cJSON_AddStringToObject(u, "path", api_str(e, "path"));
    cJSON_AddItemToObject(u, "methods", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(e, "methods"), true));
    cJSON_AddStringToObject(u, "what", api_str(e, "what"));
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
    char want[API_PATH_LEN];
    st_copy(want, sizeof want, path);
    char *ws[SEGMENTS];
    int wn = split(want, ws);
    int best = -1;
    const cJSON *p;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(api_table(), "paths")) {
        char tpl[API_PATH_LEN];
        st_copy(tpl, sizeof tpl, api_str(p, "path"));
        char *ts[SEGMENTS];
        if (split(tpl, ts) != wn) {
            continue;
        }
        route_t r = {.e = p, .tpl = api_str(p, "path")};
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
        api_fmt(who, sizeof who, "by %s", s_agent[0] ? s_agent : "an agent");
    } else {
        api_fmt(who, sizeof who, "%s", strcmp(by, "screen") == 0 ? "on the screen" : "by the rifle's Pull");
    }
    api_fmt(line, sizeof line, "%s %s%s%s%s%s", words, who, match ? ", " : "", match ? match : "", stage ? ", stage " : "",
        stage ? stage : "");
    st_record_log(line);
}

void api_event(const char *kind, const char *by, const char *match, const char *stage, cJSON *more) {
    log_event(kind, by, match, stage);
    if (!s_events) {
        s_events = cJSON_CreateArray();
    }
    cJSON *e = cJSON_CreateObject();
    cJSON_AddNumberToObject(e, "seq", ++s_seq);
    api_add_now(e, "at");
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
    api_event(kind, by, match, stage, NULL);
}

static st_api_reply_t events(const char *after_q, const char *wait_q) {
    char *end = NULL;
    long after = after_q ? strtol(after_q, &end, 10) : 0;
    bool bad = after_q && (*end || !*after_q);
    long wait = wait_q ? strtol(wait_q, &end, 10) : 0;
    bad |= wait_q && (*end || !*wait_q);
    if (bad) {
        return api_error(400, "bad_value", "after and wait are whole numbers", NULL, NULL);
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
    st_api_reply_t r = api_json(200, o);
    r.wait_s = none ? (int)wait : 0;
    return r;
}

/* ---- the paths ---------------------------------------------------------------------------------------------------- */

static st_api_reply_t schema(const char *one) {
    cJSON *t = api_table();
    if (one) {
        const cJSON *e = entry(one);
        if (!e) {
            cJSON *more = cJSON_CreateObject();
            cJSON *choices = cJSON_AddArrayToObject(more, "choices");
            const cJSON *p;
            cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(t, "paths")) {
                cJSON_AddItemToArray(choices, cJSON_CreateString(api_str(p, "path")));
            }
            return api_errorf(400, "unknown_path", NULL, more, "no path %s in the index", one);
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
        return api_json(200, part);
    }
    /* every byte served costs the reader: the parts, each with where to read it whole */
    cJSON *o = cJSON_CreateObject();
    cJSON *parts = cJSON_AddArrayToObject(o, "parts");
    const cJSON *p;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(t, "paths")) {
        cJSON *part = cJSON_CreateObject();
        char read[API_PATH_LEN];
        api_fmt(read, sizeof read, "/api/v1/schema?path=%s", api_str(p, "path"));
        cJSON_AddStringToObject(part, "path", api_str(p, "path"));
        cJSON_AddStringToObject(part, "what", api_str(p, "what"));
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
    return api_json(200, o);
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
    api_fmt(address, sizeof address, "http://%s", host ? host : "");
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
    api_add_now(o, "clock");
    cJSON_AddStringToObject(o, "wifi", "joined");
    api_in_use(use);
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
    return api_json(200, o);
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
        return api_error(400, "missing_field", "name: who you are", NULL, more);
    }
    st_copy(s_agent, sizeof s_agent, name);
    api_event("hello", "api", NULL, NULL, NULL);
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "hello", name);
    return api_json(200, o);
}

static st_api_reply_t weather(const char *date) {
    char folder[API_PATH_LEN];
    api_card_path(folder, sizeof folder, "weather");
    if (date) {
        char f[API_PATH_LEN];
        api_fmt(f, sizeof f, "%s/%s.csv", folder, date);
        size_t n;
        char *text = st_card_read(f, &n);
        if (!text) {
            return api_errorf(404, "no_day", "/api/v1/weather", NULL, "no weather kept for %s", date);
        }
        st_api_reply_t r = {.status = 200, .type = "text/csv", .body = text, .len = n};
        return r;
    }
    int n;
    char *list = api_names(folder, ".csv", false, &n);
    cJSON *o = cJSON_CreateObject();
    cJSON *days = cJSON_AddArrayToObject(o, "days");
    for (int i = 0; i < n; i++) {
        const char *d = list + (size_t)i * NAME_SIZE;
        cJSON *day = cJSON_CreateObject();
        char path[API_PATH_LEN];
        api_fmt(path, sizeof path, "/api/v1/weather/%s", d);
        cJSON_AddStringToObject(day, "date", d);
        cJSON_AddStringToObject(day, "path", path);
        cJSON_AddItemToArray(days, day);
    }
    free(list);
    return api_json(200, o);
}

static st_api_reply_t dispatch(const char *method, const route_t *r, const char *query_path, const char *after,
                               const char *wait, const char *host, const char *body, size_t len) {
    const char *tpl = r->tpl;
    if (strcmp(tpl, "/api/v1/agent") == 0) {
        return raw(200, "text/markdown", st_text_guide, st_text_guide_len);
    }
    if (strcmp(tpl, "/api/v1/agent/hello") == 0) {
        st_api_reply_t bad;
        cJSON *b = api_json_body(body, len, &bad);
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
        cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(api_table(), "paths")) {
            cJSON *one = cJSON_CreateObject();
            cJSON_AddStringToObject(one, "path", api_str(p, "path"));
            cJSON_AddItemToObject(one, "methods", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(p, "methods"), true));
            cJSON_AddStringToObject(one, "what", api_str(p, "what"));
            cJSON_AddItemToArray(paths, one);
        }
        cJSON_AddItemToObject(o, "words", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(api_table(), "words"), true));
        return api_json(200, o);
    }
    if (strcmp(tpl, "/api/v1/schema") == 0) {
        return schema(query_path);
    }
    if (strcmp(tpl, "/api/v1/station") == 0) {
        return station(host);
    }
    if (strcmp(tpl, "/api/v1/matches") == 0) {
        return api_list_matches();
    }
    if (strcmp(tpl, "/api/v1/matches/removed") == 0) {
        return api_list_removed();
    }
    if (strcmp(tpl, "/api/v1/matches/removed/FILE/restore") == 0) {
        return api_restore(r->file);
    }
    if (strncmp(tpl, "/api/v1/matches/NAME", 20) == 0) {
        return api_match_paths(method, r, body, len);
    }
    if (strcmp(tpl, "/api/v1/weather") == 0) {
        return weather(NULL);
    }
    if (strcmp(tpl, "/api/v1/weather/DATE") == 0) {
        return weather(r->date);
    }
    if (strcmp(tpl, "/api/v1/log/DATE") == 0) {
        char f[API_PATH_LEN];
        api_card_path(f, sizeof f, "log/%s.txt", r->date);
        size_t n;
        char *text = st_card_read(f, &n);
        if (!text) {
            return api_errorf(404, "no_day", NULL, NULL, "no log for %s", r->date);
        }
        st_api_reply_t reply = {.status = 200, .type = "text/plain", .body = text, .len = n};
        return reply;
    }
    if (strcmp(tpl, "/api/v1/events") == 0) {
        return events(after, wait);
    }
    return api_errorf(404, "not_found", NULL, NULL, "no path %s", tpl);
}

const char *st_api_agent(void) {
    return s_agent;
}

unsigned st_api_requests(void) {
    return s_requests;
}

st_api_reply_t st_api_handle(const char *method, const char *target, const char *host, const char *body, size_t len) {
    if (!st_platform_agents()) {        /* its owner's switch: said, as an agent that finds no answer at all looks elsewhere */
        return api_errorf(403, "agents_off", "/", NULL,
                      "agents are switched off on this station: its owner switches them on there, in Settings, This station, "
                      "Agents on the network");
    }
    s_requests++;
    char path[API_PATH_LEN], query[API_PATH_LEN] = "";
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
        api_fmt(text, sizeof text,
                 "OWMC planning station %s: an API for an AI agent.\nRead the guide first: GET /api/v1/agent\n"
                 "The index of every path: GET /api/v1\nEvery field and the match file's format: GET /api/v1/schema\n"
                 "The same guide as /llms.txt\n", name);
        return raw(200, "text/plain", text, strlen(text));
    }
    if (strcmp(path, "/llms.txt") == 0) {
        return raw(200, "text/markdown", st_text_guide, st_text_guide_len);
    }
    route_t r;
    if (!api_table() || !route(path, &r)) {
        return api_errorf(404, "not_found", "/api/v1", NULL, "no path %s", path);
    }
    /* the query: only what the path takes */
    const cJSON *allowed = cJSON_GetObjectItemCaseSensitive(
        cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(r.e, "usage"), method), "query");
    char *query_path = NULL, *after = NULL, *wait = NULL, see[API_PATH_LEN];
    api_fmt(see, sizeof see, "/api/v1/schema?path=%s", r.tpl);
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
            return api_errorf(400, "unknown_parameter", see, more, "%s takes no parameter %s", r.tpl, kv);
        }
        query_path = strcmp(kv, "path") == 0 ? v : query_path;
        after = strcmp(kv, "after") == 0 ? v : after;
        wait = strcmp(kv, "wait") == 0 ? v : wait;
    }
    if (!takes(r.e, method)) {
        if (strcmp(method, "GET") == 0) {           /* a GET of a write-only path: how to use it */
            cJSON *o = cJSON_CreateObject();
            cJSON_AddItemToObject(o, "usage", usage(r.e));
            return api_json(200, o);
        }
        cJSON *more = cJSON_CreateObject();
        cJSON_AddItemToObject(more, "choices", cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(r.e, "methods"), true));
        char words[64] = "";
        const cJSON *m;
        cJSON_ArrayForEach(m, cJSON_GetObjectItemCaseSensitive(r.e, "methods")) {
            api_fmt(words + strlen(words), sizeof words - strlen(words), "%s%s", words[0] ? ", " : "", m->valuestring);
        }
        return api_errorf(405, "method_not_allowed", see, more, "%s takes %s", r.tpl, words);
    }
    return dispatch(method, &r, query_path, after, wait, host, body, len);
}

void st_api_start(void) {
    char n[16];
    s_boot = st_platform_setting("api_boot", n, sizeof n) ? atoi(n) + 1 : 1;
    api_fmt(n, sizeof n, "%d", s_boot);
    st_platform_set_setting("api_boot", n);
    /* the card's root carries the guide and the format, as the station writes them when they differ */
    static const struct {
        const char *file;
        const char *text;
        const size_t *len;
    } ROOT[] = {{"agent.md", st_text_guide, &st_text_guide_len}, {"match.schema.json", st_text_schema, &st_text_schema_len}};
    for (int i = 0; i < 2; i++) {
        char p[API_PATH_LEN];
        api_card_path(p, sizeof p, "%s", ROOT[i].file);
        size_t len;
        char *now = st_card_read(p, &len);
        if (!now || len != *ROOT[i].len || memcmp(now, ROOT[i].text, len) != 0) {
            st_card_write(p, ROOT[i].text, *ROOT[i].len);
        }
        free(now);
    }
}
