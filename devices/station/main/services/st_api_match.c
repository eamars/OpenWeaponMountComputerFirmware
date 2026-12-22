/*
 * The agent's interface: the matches on the card, stored, replaced by a corrected edition, removed and put back, and what
 * the station reads in them.
 */
#include "st_api_parts.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "match_model.h"
#include "st_card.h"
#include "st_data.h"
#include "st_plan.h"
#include "st_platform.h"
#include "st_reading.h"

#define NAME_MAX_LEN 64
#define PICTURE_MAX (1024 * 1024)

static bool s_borrowed;          /* a match read in the place of the one in use (api_hold) */
static uint32_t s_news;          /* st_api_match_news */

uint32_t st_api_match_news(void) {
    return s_news;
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
    api_card_path(out, size, "matches/%s/match.json", name);
}

static bool has_record(const char *folder) {
    char p[API_PATH_LEN];
    api_fmt(p, sizeof p, "%s/plan.json", folder);
    return st_card_exists(p);
}

static cJSON *summary(const char *name) {
    char use[96], folder[API_PATH_LEN], file[API_PATH_LEN];
    api_in_use(use);
    api_card_path(folder, sizeof folder, "matches/%s", name);
    match_file(file, sizeof file, name);
    cJSON *item = cJSON_CreateObject();
    cJSON_AddStringToObject(item, "name", name);
    char path[API_PATH_LEN];
    api_fmt(path, sizeof path, "/api/v1/matches/%s", name);
    cJSON_AddStringToObject(item, "path", path);
    cJSON_AddBoolToObject(item, "in_use", strcmp(use, name) == 0);
    cJSON_AddBoolToObject(item, "has_record", has_record(folder));
    cJSON *m = api_read_json(file);
    if (m) {
        const cJSON *head = cJSON_GetObjectItemCaseSensitive(m, "match");
        const char *mn = api_str(head, "name"), *md = api_str(head, "date");
        cJSON_AddItemToObject(item, "match", mn ? cJSON_CreateString(mn) : cJSON_CreateNull());
        cJSON_AddItemToObject(item, "date", md ? cJSON_CreateString(md) : cJSON_CreateNull());
        cJSON_AddNumberToObject(item, "stages", cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(m, "stages")));
        cJSON_Delete(m);
    } else {
        cJSON_AddFalseToObject(item, "can_use");
    }
    return item;
}

st_api_reply_t api_list_matches(void) {
    char folder[API_PATH_LEN];
    api_card_path(folder, sizeof folder, "matches");
    int n;
    char *list = api_names(folder, NULL, true, &n);
    cJSON *o = cJSON_CreateObject();
    cJSON *a = cJSON_AddArrayToObject(o, "matches");
    for (int i = 0; i < n; i++) {
        const char *name = list + (size_t)i * NAME_SIZE;
        char file[API_PATH_LEN];
        match_file(file, sizeof file, name);
        if (strcmp(name, "removed") != 0 && st_card_exists(file)) {
            cJSON_AddItemToArray(a, summary(name));
        }
    }
    free(list);
    return api_json(200, o);
}

/* Move a match's files (`from`'s entries) to removed/<name>.<when>/, with when and why; its folder's name in `dest` */
static bool put_aside(const char *name, const char *why, const char *from, const char *const *entries, int n,
                      char dest[NAME_SIZE]) {
    char date[11], clock[8], stamp[24], removed[API_PATH_LEN], to[API_PATH_LEN];
    st_platform_date(date);
    st_platform_clock(clock);
    if (date[0] && clock[0]) {
        api_fmt(stamp, sizeof stamp, "%s_%.2s%.2s", date, clock, clock + 3);
    } else {
        st_copy(stamp, sizeof stamp, "undated");
    }
    api_card_path(removed, sizeof removed, "matches/removed");
    st_card_mkdir(removed);
    api_fmt(dest, NAME_SIZE, "%s.%s", name, stamp);
    api_fmt(to, sizeof to, "%s/%s", removed, dest);
    for (int k = 2; st_card_is_folder(to); k++) {
        api_fmt(dest, NAME_SIZE, "%s.%s-%d", name, stamp, k);
        api_fmt(to, sizeof to, "%s/%s", removed, dest);
    }
    if (!st_card_mkdir(to)) {
        return false;
    }
    bool ok = true;
    for (int i = 0; i < n; i++) {
        char a[API_PATH_LEN], b[API_PATH_LEN];
        api_fmt(a, sizeof a, "%s/%s", from, entries[i]);
        api_fmt(b, sizeof b, "%s/%s", to, entries[i]);
        ok &= st_card_rename(a, b);
    }
    cJSON *info = cJSON_CreateObject();
    cJSON_AddStringToObject(info, "name", name);
    api_add_now(info, "when");
    cJSON_AddStringToObject(info, "why", why);
    char f[API_PATH_LEN];
    api_fmt(f, sizeof f, "%s/removed.json", to);
    ok &= api_write_json(f, info);
    cJSON_Delete(info);
    return ok;
}

/* Removed copies of this name that hold the shooter's record, newest first, with how to put one back */
static cJSON *removed_records(const char *name) {
    char removed[API_PATH_LEN];
    api_card_path(removed, sizeof removed, "matches/removed");
    int n;
    char *list = api_names(removed, NULL, true, &n);
    cJSON *out = cJSON_CreateArray();
    size_t len = strlen(name);
    for (int i = 0; i < n; i++) {
        const char *d = list + (size_t)i * NAME_SIZE;
        char folder[API_PATH_LEN], info_path[API_PATH_LEN];
        api_fmt(folder, sizeof folder, "%s/%s", removed, d);
        if (strncmp(d, name, len) != 0 || d[len] != '.' || !has_record(folder)) {
            continue;
        }
        api_fmt(info_path, sizeof info_path, "%s/removed.json", folder);
        cJSON *info = api_read_json(info_path);
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "file", d);
        const char *when = api_str(info, "when");
        cJSON_AddItemToObject(item, "removed", when ? cJSON_CreateString(when) : cJSON_CreateNull());
        char how[400];
        api_fmt(how, sizeof how, "POST /api/v1/matches/removed/%s/restore: the shooter's record comes back with it; "
                 "then PUT this file again", d);
        cJSON_AddStringToObject(item, "restore", how);
        cJSON_AddItemToArray(out, item);
        cJSON_Delete(info);
    }
    free(list);
    return out;
}

st_api_reply_t api_list_removed(void) {
    char removed[API_PATH_LEN];
    api_card_path(removed, sizeof removed, "matches/removed");
    int n;
    char *list = api_names(removed, NULL, true, &n);
    cJSON *o = cJSON_CreateObject();
    cJSON *a = cJSON_AddArrayToObject(o, "removed");
    for (int i = 0; i < n; i++) {
        const char *d = list + (size_t)i * NAME_SIZE;
        char info_path[API_PATH_LEN], how[200];
        api_fmt(info_path, sizeof info_path, "%s/%s/removed.json", removed, d);
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "file", d);
        cJSON *info = api_read_json(info_path);
        for (cJSON *c = info ? info->child : NULL; c; c = c->next) {
            cJSON_AddItemToObject(item, c->string, cJSON_Duplicate(c, true));
        }
        cJSON_Delete(info);
        api_fmt(how, sizeof how, "POST /api/v1/matches/removed/%s/restore", d);
        cJSON_AddStringToObject(item, "restore", how);
        cJSON_AddItemToArray(a, item);
    }
    free(list);
    return api_json(200, o);
}

/* ---- the station's reading, of the match in use or of another borrowed for it ---------------------------------- */

bool api_hold(const char *name, char *problem, int len) {
    const char *now = st_data_in_use();
    if (st_data_match() && strcmp(now, name) == 0) {
        return true;
    }
    s_borrowed = st_data_borrow(name, problem, len);
    return s_borrowed;
}

void api_give_back(void) {
    if (s_borrowed) {
        st_data_give_back();
        s_borrowed = false;
    }
}

static cJSON *reading(const char *name) {
    char problem[160];
    if (!api_hold(name, problem, sizeof problem)) {
        return st_reading_refusal(problem);
    }
    cJSON *r = st_reading();
    api_give_back();
    return r;
}

/* The match in use read again after a write to its files: the screen catches up */
static st_api_screen_t reload_if_in_use(const char *name) {
    char use[96], problem[160];
    api_in_use(use);
    if (strcmp(use, name) != 0 || st_data_dope()) {    /* the dope card open: the match is read again after */
        return ST_API_SCREEN_SAME;
    }
    if (!st_data_load(name, problem, sizeof problem)) {
        st_data_unload();
    }
    return ST_API_SCREEN_RESTART;
}

/* After a stage's record changed: the pages drawn again where they stand, and a stage waiting for the rifle's Pull told
 * to it anew */
static st_api_screen_t reload_changed(const char *name, const char *sid) {
    if (reload_if_in_use(name) == ST_API_SCREEN_SAME) {
        return ST_API_SCREEN_SAME;
    }
    const match_t *m = st_data_match();
    const int waiting = st_data_waiting();
    if (m && waiting >= 0 && strcmp(m->stages[waiting].id, sid) == 0) {
        st_data_touched(waiting);
    }
    return ST_API_SCREEN_REFRESH;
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
            api_fmt(out + at, len - at, "%s%s added", sep, t->id);
        } else if (t->range.set != was->range.set || match_range_m(t->range) != match_range_m(was->range)) {
            char now_r[24], was_r[24];
            st_data_range_words(t->range, false, now_r, sizeof now_r);
            st_data_range_words(was->range, false, was_r, sizeof was_r);
            api_fmt(out + at, len - at, "%s%s %s, was %s", sep, t->id, now_r, was_r);
        }
    }
    for (int i = 0; i < a->n_targets; i++) {
        if (!match_find_target(b, a->targets[i].id)) {
            size_t at = strlen(out);
            api_fmt(out + at, len - at, "%s%s gone", at ? "; " : "", a->targets[i].id);
        }
    }
    if (a->time.has_s && b->time.has_s && a->time.s != b->time.s) {
        size_t at = strlen(out);
        api_fmt(out + at, len - at, "%s%g s, was %g s", at ? "; " : "", b->time.s, a->time.s);
    }
}

/* Kept with a stage's change for the screen's question (35.22): when the corrected edition came, who put it on, what it
 * changed, and the shot order the change was made on, which stays the first's when a second edition follows */
static void add_edition(cJSON *change, const match_stage_t *old, const match_stage_t *new) {
    cJSON *before = cJSON_DetachItemFromObjectCaseSensitive(change, "edition");
    cJSON *first = cJSON_DetachItemFromObjectCaseSensitive(before, "first");
    cJSON *e = cJSON_AddObjectToObject(change, "edition");
    cJSON_Delete(before);
    api_add_now(e, "at");
    cJSON_AddStringToObject(e, "by", st_api_agent()[0] ? st_api_agent() : "an agent");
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
        return api_json(400, st_reading_refusal(problem));
    }
    char folder[API_PATH_LEN], file[API_PATH_LEN], replaced[NAME_SIZE] = "";
    api_card_path(folder, sizeof folder, "matches/%s", name);
    match_file(file, sizeof file, name);
    cJSON *to_decide = cJSON_CreateArray();
    if (st_card_exists(file)) {
        size_t old_len = 0;
        char *old_text = st_card_read(file, &old_len);
        cJSON *old = old_text ? cJSON_ParseWithLength(old_text, old_len) : NULL, *new = cJSON_ParseWithLength(body, len);
        match_t *old_match = old_text ? match_read(old_text, old_len, problem) : NULL;
        free(old_text);
        if (!st_card_prepare(file, body, len)) {
            cJSON_Delete(old);
            cJSON_Delete(new);
            match_free(old_match);
            cJSON_Delete(to_decide);
            match_free(check);
            return api_error(500, "card_error", "the card did not take the file: is it full? The one there stays",
                         "/api/v1/station", NULL);
        }
        cJSON *plan = api_plan_of(name);
        bool marked = false;
        cJSON *ps;
        cJSON_ArrayForEach(ps, cJSON_GetObjectItemCaseSensitive(plan, "stages")) {
            cJSON *ch = cJSON_GetObjectItemCaseSensitive(ps, "changed");
            if (cJSON_IsObject(ch) && !cJSON_Compare(api_find_stage(old, ps->string), api_find_stage(new, ps->string), true)) {
                cJSON_DeleteItemFromObjectCaseSensitive(ch, "to_decide");
                cJSON_AddTrueToObject(ch, "to_decide");          /* the screen's one question, until answered */
                add_edition(ch, stage_named(old_match, ps->string), stage_named(check, ps->string));
                cJSON *d = cJSON_CreateObject();
                char decide[API_PATH_LEN];
                cJSON_AddStringToObject(d, "stage", ps->string);
                const char *note = api_str(ch, "note");
                cJSON_AddItemToObject(d, "change", note ? cJSON_CreateString(note) : cJSON_CreateNull());
                api_fmt(decide, sizeof decide, "POST /api/v1/matches/%s/stages/%s/change", name, ps->string);
                cJSON_AddStringToObject(d, "decide", decide);
                cJSON_AddItemToArray(to_decide, d);
                marked = true;
            }
        }
        const bool kept = !marked || st_plan_write(name, plan);
        cJSON_Delete(plan);
        cJSON_Delete(old);
        cJSON_Delete(new);
        match_free(old_match);
        static const char *const ONE[] = {"match.json"};
        const bool aside = kept && put_aside(name, "replaced by a corrected edition", folder, ONE, 1, replaced);
        if (!aside && st_card_forget(file)) {
            cJSON_Delete(to_decide);
            match_free(check);
            return api_error(500, "card_error", "the file there now could not be moved to removed", NULL, NULL);
        }
    }
    match_free(check);
    char matches[API_PATH_LEN];
    api_card_path(matches, sizeof matches, "matches");
    st_card_mkdir(matches);
    st_card_mkdir(folder);
    if (replaced[0] ? !st_card_finish(file) : !st_card_write(file, body, len)) {
        cJSON_Delete(to_decide);
        return api_error(500, "card_error", "the card did not take the file: is it full?", "/api/v1/station", NULL);
    }
    cJSON *r = reading(name);
    cJSON *more = cJSON_CreateObject();
    cJSON_AddBoolToObject(more, "replaced", replaced[0] != 0);
    api_event("match_stored", "api", name, NULL, more);
    s_news++;
    cJSON *out = cJSON_CreateObject();
    static const char *const FIRST[] = {"ignored", "cant_plan", "checks", "errors"};
    for (int i = 0; i < 4; i++) {
        cJSON *v = cJSON_DetachItemFromObjectCaseSensitive(r, FIRST[i]);
        cJSON_AddItemToObject(out, FIRST[i], v ? v : cJSON_CreateArray());
    }
    char stored[API_PATH_LEN], was[API_PATH_LEN], use_how[API_PATH_LEN], use[96];
    api_fmt(stored, sizeof stored, "matches/%s/match.json", name);
    cJSON_AddStringToObject(out, "stored", stored);
    api_fmt(was, sizeof was, "matches/removed/%s/match.json", replaced);
    cJSON_AddItemToObject(out, "replaced", replaced[0] ? cJSON_CreateString(was) : cJSON_CreateNull());
    cJSON *record = cJSON_AddObjectToObject(out, "record");
    cJSON_AddBoolToObject(record, "kept", has_record(folder));
    cJSON_AddItemToObject(record, "to_decide", to_decide);
    cJSON_AddItemToObject(record, "in_removed", replaced[0] ? cJSON_CreateArray() : removed_records(name));
    api_in_use(use);
    cJSON_AddBoolToObject(out, "in_use", strcmp(use, name) == 0);
    api_fmt(use_how, sizeof use_how, "POST /api/v1/matches/%s/use", name);
    cJSON_AddStringToObject(out, "use", use_how);
    static const char *const LAST[] = {"match", "holds", "stages"};
    for (int i = 0; i < 3; i++) {
        cJSON *v = cJSON_DetachItemFromObjectCaseSensitive(r, LAST[i]);
        if (v) {
            cJSON_AddItemToObject(out, LAST[i], v);
        }
    }
    cJSON_Delete(r);
    st_api_reply_t reply = api_json(replaced[0] ? 200 : 201, out);
    reply.screen = reload_if_in_use(name);
    return reply;
}

/* Moved to removed/ whole, its record with it; no longer in use where it was. Its folder's name there in `dest` */
static bool removed_now(const char *name, const char *by, char dest[NAME_SIZE]) {
    char folder[API_PATH_LEN], use[96];
    api_card_path(folder, sizeof folder, "matches/%s", name);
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
        return false;
    }
    st_card_rmdir(folder);
    api_in_use(use);
    if (strcmp(use, name) == 0) {
        st_platform_set_setting("match", "");
        if (!st_data_dope()) {
            st_data_unload();
        }
    }
    api_event("match_removed", by, name, NULL, NULL);
    s_news++;
    return true;
}

bool st_api_remove_match(const char *name) {
    char dest[NAME_SIZE];
    return good_name(name) && removed_now(name, "screen", dest);
}

static st_api_reply_t delete_match(const char *name) {
    char dest[NAME_SIZE], was[96], use[96];
    api_in_use(was);
    if (!removed_now(name, "api", dest)) {
        return api_error(500, "card_error", "the match could not be moved to removed", NULL, NULL);
    }
    api_in_use(use);
    const st_api_screen_t screen = strcmp(was, use) != 0 ? ST_API_SCREEN_RESTART : ST_API_SCREEN_SAME;
    cJSON *o = cJSON_CreateObject();
    char removed[API_PATH_LEN], how[API_PATH_LEN];
    api_fmt(removed, sizeof removed, "matches/removed/%s", dest);
    api_fmt(how, sizeof how, "POST /api/v1/matches/removed/%s/restore", dest);
    cJSON_AddStringToObject(o, "removed", removed);
    cJSON_AddStringToObject(o, "restore", how);
    cJSON_AddItemToObject(o, "in_use", use[0] ? cJSON_CreateString(use) : cJSON_CreateNull());
    st_api_reply_t r = api_json(200, o);
    r.screen = screen;
    return r;
}

st_api_reply_t api_restore(const char *file) {
    char src[API_PATH_LEN], info_path[API_PATH_LEN];
    api_card_path(src, sizeof src, "matches/removed/%s", file);
    if (!st_card_is_folder(src)) {
        return api_errorf(404, "not_removed", "/api/v1/matches/removed", NULL, "no removed file %s", file);
    }
    api_fmt(info_path, sizeof info_path, "%s/removed.json", src);
    cJSON *info = api_read_json(info_path);
    char name[NAME_SIZE];
    st_copy(name, sizeof name, api_str(info, "name") ? api_str(info, "name") : "");
    cJSON_Delete(info);
    if (!good_name(name)) {
        return api_errorf(500, "card_error", NULL, NULL, "%s/removed.json names no match", file);
    }
    char folder[API_PATH_LEN], aside[NAME_SIZE] = "";
    api_card_path(folder, sizeof folder, "matches/%s", name);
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
        char there[API_PATH_LEN];
        api_fmt(there, sizeof there, "%s/%s", folder, e);
        if (st_card_exists(there) || st_card_is_folder(there)) {
            clash[n_clash++] = e;
        }
    }
    if (n_clash) {
        char why[200];
        api_fmt(why, sizeof why, "put aside by restoring %s", file);
        put_aside(name, why, folder, clash, n_clash, aside);
    }
    char matches[API_PATH_LEN];
    api_card_path(matches, sizeof matches, "matches");
    st_card_mkdir(matches);
    st_card_mkdir(folder);
    bool ok = true;
    for (int i = 0; i < n_back; i++) {
        char a[API_PATH_LEN], b[API_PATH_LEN];
        api_fmt(a, sizeof a, "%s/%s", src, back[i]);
        api_fmt(b, sizeof b, "%s/%s", folder, back[i]);
        ok &= st_card_rename(a, b);
    }
    free(list);
    if (ok) {
        st_card_remove(info_path);
        st_card_rmdir(src);
    }
    cJSON *more = cJSON_CreateObject();
    cJSON_AddStringToObject(more, "file", file);
    api_event("match_restored", "api", name, NULL, more);
    cJSON *o = cJSON_CreateObject();
    char restored[API_PATH_LEN], put[API_PATH_LEN];
    api_fmt(restored, sizeof restored, "matches/%s", name);
    cJSON_AddStringToObject(o, "restored", restored);
    api_fmt(put, sizeof put, "matches/removed/%s", aside);
    cJSON_AddItemToObject(o, "put_aside", aside[0] ? cJSON_CreateString(put) : cJSON_CreateNull());
    st_api_reply_t r = api_json(ok ? 200 : 500, o);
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
    char path[API_PATH_LEN];
    api_card_path(path, sizeof path, "matches/%s/pictures/%s", name, file);
    if (strcmp(method, "GET") == 0) {
        size_t got;
        char *data = st_card_read(path, &got);
        if (!data) {
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "choices", api_strings(named, n));
            return api_errorf(404, "no_picture", NULL, more, "no picture %s", file);
        }
        st_api_reply_t r = {.status = 200, .type = picture_type(data, got), .body = data, .len = got};
        r.type = r.type ? r.type : "application/octet-stream";
        return r;
    }
    char also[NAME_SIZE + 10];
    api_fmt(also, sizeof also, "pictures/%s", file);
    if (!api_known(file, named, n) && !api_known(also, named, n)) {
        cJSON *more = cJSON_CreateObject();
        cJSON_AddItemToObject(more, "choices", api_strings(named, n));
        return api_errorf(400, "not_named", NULL, more, "no stage names %s in its pictures: add it there first", file);
    }
    if (len > PICTURE_MAX) {
        cJSON *more = cJSON_CreateObject();
        cJSON_AddNumberToObject(more, "max_bytes", PICTURE_MAX);
        return api_errorf(400, "too_big", NULL, more, "%u bytes; at most 1 MB", (unsigned)len);
    }
    if (!picture_type(body, len)) {
        static const char *const TYPES[] = {"image/jpeg", "image/png"};
        cJSON *more = cJSON_CreateObject();
        cJSON_AddItemToObject(more, "choices", api_strings(TYPES, 2));
        return api_error(400, "not_a_picture", "a JPEG or a PNG", NULL, more);
    }
    char folder[API_PATH_LEN];
    api_card_path(folder, sizeof folder, "matches/%s/pictures", name);
    st_card_mkdir(folder);
    if (!st_card_write(path, body, len)) {
        return api_error(500, "card_error", "the card did not take the picture: is it full?", "/api/v1/station", NULL);
    }
    cJSON *more = cJSON_CreateObject();
    cJSON_AddStringToObject(more, "file", file);
    api_event("picture_stored", "api", name, NULL, more);
    cJSON *o = cJSON_CreateObject();
    char stored[API_PATH_LEN];
    api_fmt(stored, sizeof stored, "matches/%s/pictures/%s", name, file);
    cJSON_AddStringToObject(o, "stored", stored);
    return api_json(201, o);
}

static st_api_reply_t rifle_effect_reply(const char *name, const char *sid, const cJSON *ps_before, cJSON *before,
                                         const cJSON *printed) {
    cJSON *plan = api_plan_of(name);
    const cJSON *ps_after = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(plan, "stages"), sid);
    const char *effect = "none: this stage is not on the rifle";
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(ps_after, "record"),
                                                      "on_rifle"))) {
        effect = !st_plan_rifle_differs(ps_before, ps_after)
                     ? "none: nothing the rifle holds changed"
                     : "send_again: the stage on the rifle no longer matches; send it again from the station's screen";
    }
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "rifle", effect);
    cJSON_AddItemToObject(o, "before", before);
    cJSON_AddItemToObject(o, "stage", api_stage_view(name, sid, printed));
    cJSON_Delete(plan);
    return api_json(200, o);
}

cJSON *api_json_body(const char *body, size_t len, st_api_reply_t *bad) {
    size_t i = 0;
    while (i < len && isspace((unsigned char)body[i])) {
        i++;
    }
    if (i == len) {
        return cJSON_CreateObject();
    }
    cJSON *j = cJSON_ParseWithLength(body, len);
    if (!j) {
        *bad = api_error(400, "bad_json", "the body is not JSON", NULL, NULL);
    }
    return j;
}

st_api_reply_t api_match_paths(const char *method, const route_t *r, const char *body, size_t len) {
    const char *name = r->name, *tpl = r->tpl;
    if (!good_name(name)) {
        cJSON *more = cJSON_CreateObject();
        cJSON_AddStringToObject(more, "example", "2027-03-06_prs-rimfire-2");
        return api_errorf(400, "bad_name", "/api/v1/schema?path=/api/v1/matches/NAME", more,
                      "'%s': a match's name is its date, then lower case, digits and -", name);
    }
    if (strcmp(tpl, "/api/v1/matches/NAME") == 0 && strcmp(method, "PUT") == 0) {
        return put_match(name, body, len);
    }
    char file[API_PATH_LEN];
    match_file(file, sizeof file, name);
    if (!st_card_exists(file)) {
        return api_errorf(404, "no_match", "/api/v1/matches", NULL, "no match %s on the card", name);
    }
    if (strcmp(tpl, "/api/v1/matches/NAME") == 0) {
        if (strcmp(method, "GET") == 0) {
            size_t n;
            char *text = st_card_read(file, &n);
            st_api_reply_t reply = {.status = 200, .type = "application/json", .body = text, .len = n};
            return text ? reply : api_error(500, "card_error", "the file could not be read", NULL, NULL);
        }
        return delete_match(name);
    }
    if (strcmp(tpl, "/api/v1/matches/NAME/use") == 0) {
        char problem[160];
        if (!st_data_load(name, problem, sizeof problem)) {
            return api_errorf(409, "cant_use", "/api/v1/matches", NULL, "match %s can't be used: %s", name, problem);
        }
        st_platform_set_setting("match", name);
        api_event("match_in_use", "api", name, NULL, NULL);
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "in_use", name);
        st_api_reply_t reply = api_json(200, o);
        reply.screen = ST_API_SCREEN_RESTART;
        return reply;
    }
    if (strcmp(tpl, "/api/v1/matches/NAME/stages") == 0) {
        return api_json(200, reading(name));
    }
    cJSON *m = api_read_json(file);
    if (!m) {
        return api_errorf(500, "card_error", NULL, NULL, "match %s is not JSON on the card", name);
    }
    st_api_reply_t reply = {0};
    if (strcmp(tpl, "/api/v1/matches/NAME/pictures/FILE") == 0) {
        reply = picture(method, name, m, r->file, body, len);
        cJSON_Delete(m);
        return reply;
    }
    const cJSON *printed = api_find_stage(m, r->id);
    if (!printed) {
        cJSON *more = cJSON_CreateObject();
        cJSON *choices = cJSON_AddArrayToObject(more, "choices");
        const cJSON *s;
        cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(m, "stages")) {
            char id[24];
            api_id_of(s, id);
            cJSON_AddItemToArray(choices, cJSON_CreateString(id));
        }
        cJSON_Delete(m);
        return api_errorf(404, "no_stage", NULL, more, "match %s has no stage %s", name, r->id);
    }
    if (strcmp(tpl, "/api/v1/matches/NAME/stages/ID") == 0) {
        reply = api_json(200, api_stage_view(name, r->id, printed));
    } else if (strcmp(tpl, "/api/v1/matches/NAME/stages/ID/added") == 0) {
        cJSON *b = api_json_body(body, len, &reply);
        if (b && api_check_added(b, printed, &reply)) {
            cJSON *plan = api_plan_of(name);
            cJSON *ps_before = cJSON_Duplicate(
                cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(plan, "stages"), r->id), true);
            cJSON_Delete(plan);
            cJSON *before = api_write_added(name, r->id, b, printed);
            if (before) {
                api_event("stage_added", "api", name, r->id, NULL);
                reply = rifle_effect_reply(name, r->id, ps_before, before, printed);
                reply.screen = reload_changed(name, r->id);
            } else {
                reply = api_record_refused();
            }
            cJSON_Delete(ps_before);
        }
        cJSON_Delete(b);
    } else {                    /* /change */
        cJSON *b = api_json_body(body, len, &reply);
        const cJSON *keep = cJSON_GetObjectItemCaseSensitive(b, "keep");
        if (b && !cJSON_IsBool(keep)) {
            cJSON *more = cJSON_CreateObject();
            cJSON_AddTrueToObject(cJSON_AddObjectToObject(more, "example"), "keep");
            reply = api_error(400, "missing_field", "keep: true or false", NULL, more);
        } else if (b) {
            cJSON *plan = api_plan_of(name);
            cJSON *ps = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(plan, "stages"), r->id);
            cJSON *ch = cJSON_GetObjectItemCaseSensitive(ps, "changed"), *was = cJSON_Duplicate(ps, true);
            if (!cJSON_IsObject(ch)) {
                reply = api_errorf(409, "no_change", NULL, NULL, "stage %s has no change made at the match", r->id);
            } else {
                cJSON *before = api_added_of(ps);
                bool kept = cJSON_IsTrue(keep);
                if (kept) {
                    cJSON_DeleteItemFromObjectCaseSensitive(ch, "to_decide");
                    cJSON_DeleteItemFromObjectCaseSensitive(ch, "edition");
                } else {
                    cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
                    if (st_plan_rifle_differs(was, ps)) {
                        st_plan_touch(ps);
                    }
                }
                if (st_plan_write(name, plan)) {
                    api_event(kept ? "change_kept" : "change_dropped", "api", name, r->id, NULL);
                    cJSON *o = cJSON_CreateObject();
                    cJSON_AddBoolToObject(o, "kept", kept);
                    cJSON_AddItemToObject(o, "before", before);
                    cJSON_AddItemToObject(o, "stage", api_stage_view(name, r->id, printed));
                    reply = api_json(200, o);
                    reply.screen = reload_changed(name, r->id);
                } else {
                    cJSON_Delete(before);
                    reply = api_record_refused();
                }
            }
            cJSON_Delete(was);
            cJSON_Delete(plan);
        }
        cJSON_Delete(b);
    }
    cJSON_Delete(m);
    return reply;
}
