/*
 * The agent's interface: a stage's four parts, what the match printed, what the shooter added, how it is shot and what was
 * recorded, read together and the added part checked and written.
 */
#include "st_api_parts.h"

#include <stdlib.h>
#include <string.h>

#include "match_model.h"
#include "st_data.h"
#include "st_plan.h"
#include "st_platform.h"
#include "st_reading.h"
#include "st_run.h"

/* The words for why a stage changed, as the interface names them, beside the screen's (st_reasons) */
static const char *const REASON_KEYS[ST_REASONS] = {"damaged", "time", "match_director", "other"};
static const char *const TARGET_FIELDS[] = {"range", "from", "bearing_deg", "inclination_deg", "aimed"};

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
        const char *pid = api_str(step, "place");
        const cJSON *place = NULL, *p;
        cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(stage, "places")) {
            place = pid && api_str(p, "id") && strcmp(api_str(p, "id"), pid) == 0 ? p : place;
        }
        const cJSON *e;
        cJSON_ArrayForEach(e, cJSON_GetObjectItemCaseSensitive(step, "engage")) {
            if (n == max) {
                return n;
            }
            shot_t *s = &out[n];
            const char *label = place ? api_str(place, "label") : NULL;
            if (label && label[0]) {
                st_copy(s->label, sizeof s->label, label);
            } else {
                api_fmt(s->label, sizeof s->label, "Shot %d", n + 1);
            }
            st_copy(s->target, sizeof s->target, api_str(e, "target") ? api_str(e, "target") : "");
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
        if (n < ST_TARGETS_MAX && api_str(t, "id")) {
            ids[n++] = api_str(t, "id");
        }
    }
    return n;
}

bool api_known(const char *id, const char *const *ids, int n) {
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

cJSON *api_added_of(const cJSON *ps) {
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
        cJSON_AddStringToObject(change, "why", reason_key(api_str(c, "reason")));
        cJSON_AddStringToObject(change, "note", api_str(c, "note") ? api_str(c, "note") : "");
    } else {
        cJSON_AddNullToObject(out, "change");
    }
    const cJSON *p = cJSON_GetObjectItemCaseSensitive(ps, "plan");
    if (cJSON_IsObject(p)) {
        cJSON *how = cJSON_AddObjectToObject(out, "how_to_shoot");
        const char *way = api_str(p, "way");
        cJSON_AddItemToObject(how, "way", way ? cJSON_CreateString(way) : cJSON_CreateNull());
        cJSON *steps = cJSON_AddArrayToObject(how, "steps");
        const cJSON *d;
        cJSON_ArrayForEach(d, cJSON_GetObjectItemCaseSensitive(p, "dial")) {
            cJSON_AddItemToArray(steps, cJSON_CreateString(cJSON_IsTrue(d) ? "dial" : "hold"));
        }
    } else {
        cJSON_AddNullToObject(out, "how_to_shoot");
    }
    cJSON_AddStringToObject(out, "shooter_notes", api_str(ps, "shooter_notes") ? api_str(ps, "shooter_notes") : "");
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
            const char *v = api_str(c, KEYS[k][1]);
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

cJSON *api_plan_of(const char *name) {
    cJSON *plan = st_plan_read(name);
    return plan ? plan : cJSON_CreateObject();
}

st_api_reply_t api_record_refused(void) {
    return api_error(500, "card_error", "the card did not take the change, or its record could not be read: nothing was "
                 "changed. Is the card full?", "/api/v1/station", NULL);
}

cJSON *api_stage_view(const char *name, const char *sid, const cJSON *printed) {
    cJSON *v = cJSON_CreateObject();
    cJSON_AddStringToObject(v, "id", sid);
    const char *sn = api_str(printed, "name");
    cJSON_AddItemToObject(v, "name", sn ? cJSON_CreateString(sn) : cJSON_CreateNull());
    char problem[160];
    cJSON *worked = NULL;
    const char *state = NULL;
    cJSON *r = NULL;
    if (api_hold(name, problem, sizeof problem)) {
        r = st_reading();
        const cJSON *s;
        cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(r, "stages")) {
            state = api_str(s, "id") && strcmp(api_str(s, "id"), sid) == 0 ? api_str(s, "state") : state;
        }
        const match_t *m = st_data_match();
        for (int i = 0; m && i < m->n_stages; i++) {
            worked = strcmp(m->stages[i].id, sid) == 0 ? st_reading_worked_out(i) : worked;
        }
        api_give_back();
    }
    cJSON_AddItemToObject(v, "state", state ? cJSON_CreateString(state) : cJSON_CreateNull());
    cJSON_Delete(r);
    cJSON_AddItemToObject(v, "printed", cJSON_Duplicate(printed, true));
    cJSON *plan = api_plan_of(name);
    const cJSON *ps = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(plan, "stages"), sid);
    cJSON_AddItemToObject(v, "added", api_added_of(ps));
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
        *bad = api_error(400, "bad_value", "runs is a list of at most 3 plans", SEE_ADDED, NULL);
        return false;
    }
    const cJSON *run, *p, *t;
    cJSON_ArrayForEach(run, runs) {
        const cJSON *places = cJSON_GetObjectItemCaseSensitive(run, "places");
        const char *name = cJSON_IsObject(run) ? api_str(run, "name") : NULL;
        const int n = cJSON_GetArraySize(places);
        if (!name || !name[0] || !cJSON_IsArray(places) || n < 1 || n > ST_RUN_PLACES) {
            *bad = api_errorf(400, "bad_value", SEE_ADDED, NULL, "each plan in runs has a name and 1 to %d places", ST_RUN_PLACES);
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
                *bad = api_errorf(400, "missing_field", SEE_ADDED, more, "plan %s: each place has at: {x, y} in the stage's own "
                              "frame, as its targets have", name);
                return false;
            }
            cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(p, "targets")) {
                if (!cJSON_IsString(t) || !api_known(t->valuestring, ids, n_ids)) {
                    cJSON *more = cJSON_CreateObject();
                    cJSON_AddItemToObject(more, "choices", api_strings(ids, n_ids));
                    *bad = api_errorf(400, "unknown_target", NULL, more, "plan %s: stage %s has no target %s", name, sid,
                                  cJSON_IsString(t) ? t->valuestring : "?");
                    return false;
                }
            }
        }
    }
    return true;
}

static int by_text(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

bool api_check_added(const cJSON *body, const cJSON *printed, st_api_reply_t *bad) {
    const cJSON *fields = cJSON_GetObjectItemCaseSensitive(api_table(), "added_fields");
    for (const cJSON *f = body->child; f; f = f->next) {
        if (!cJSON_GetObjectItemCaseSensitive(fields, f->string)) {
            cJSON *more = cJSON_CreateObject();
            cJSON *choices = cJSON_AddArrayToObject(more, "choices");
            for (const cJSON *k = fields->child; k; k = k->next) {
                cJSON_AddItemToArray(choices, cJSON_CreateString(k->string));
            }
            *bad = api_errorf(400, "unknown_field", SEE_ADDED, more, "no field %s in a stage's additions", f->string);
            return false;
        }
    }
    const char *ids[ST_TARGETS_MAX];
    int n_ids = target_ids(printed, ids);
    char sid[24];
    api_id_of(printed, sid);
    const cJSON *t;
    cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(body, "targets")) {
        if (!api_known(t->string, ids, n_ids)) {
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "choices", api_strings(ids, n_ids));
            *bad = api_errorf(400, "unknown_target", SEE_ADDED, more, "stage %s has no target %s", sid, t->string);
            return false;
        }
        if (!cJSON_IsObject(t)) {
            *bad = api_errorf(400, "bad_value", NULL, NULL, "targets.%s must be an object", t->string);
            return false;
        }
        for (const cJSON *k = t->child; k; k = k->next) {
            bool ok = false;
            for (int i = 0; i < 5; i++) {
                ok |= strcmp(k->string, TARGET_FIELDS[i]) == 0;
            }
            if (!ok) {
                cJSON *more = cJSON_CreateObject();
                cJSON_AddItemToObject(more, "choices", api_strings(TARGET_FIELDS, 5));
                cJSON *ex = cJSON_AddObjectToObject(more, "example");
                cJSON_AddNumberToObject(cJSON_AddObjectToObject(ex, "range"), "m", 412);
                cJSON_AddStringToObject(ex, "from", "lasered by a squad mate");
                *bad = api_errorf(400, "unknown_field", SEE_ADDED, more, "targets.%s has no field %s", t->string, k->string);
                return false;
            }
        }
        const cJSON *r = cJSON_GetObjectItemCaseSensitive(t, "range");
        if (r && !cJSON_IsNull(r)) {
            const cJSON *u = cJSON_IsObject(r) ? r->child : NULL;
            if (!u || u->next || (strcmp(u->string, "m") != 0 && strcmp(u->string, "yd") != 0)) {
                cJSON *more = cJSON_CreateObject();
                cJSON_AddNumberToObject(cJSON_AddObjectToObject(more, "example"), "m", 412);
                *bad = api_errorf(400, "bad_value", SEE_ADDED, more, "targets.%s.range is {\"m\": n} or {\"yd\": n}, as in the "
                              "match file", t->string);
                return false;
            }
            double m = cJSON_IsNumber(u) ? u->valuedouble * (strcmp(u->string, "yd") == 0 ? 0.9144 : 1) : -1;
            if (!cJSON_IsNumber(u) || m < 1 || m > 3000) {
                cJSON *more = cJSON_CreateObject();
                cJSON_AddNumberToObject(more, "min_m", 1);
                cJSON_AddNumberToObject(more, "max_m", 3000);
                char *v = cJSON_PrintUnformatted(u);
                *bad = api_errorf(400, "out_of_range", SEE_ADDED, more, "targets.%s.range %s %s is not 1 to 3000 m", t->string,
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
            *bad = api_error(400, "bad_value", "change must be null or an object", SEE_ADDED, NULL);
            return false;
        }
        const cJSON *pulled = cJSON_GetObjectItemCaseSensitive(c, "pulled"), *p;
        cJSON_ArrayForEach(p, pulled) {
            if (!cJSON_IsString(p) || !api_known(p->valuestring, ids, n_ids)) {
                cJSON *more = cJSON_CreateObject();
                cJSON_AddItemToObject(more, "choices", api_strings(ids, n_ids));
                *bad = api_errorf(400, "unknown_target", SEE_ADDED, more, "stage %s has no target %s to pull", sid,
                              cJSON_IsString(p) ? p->valuestring : "?");
                return false;
            }
        }
        if (reason_of(api_str(c, "why")) < 0) {
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "choices", api_strings(REASON_KEYS, ST_REASONS));
            *bad = api_errorf(400, "bad_value", SEE_ADDED, more, "change.why '%s' is not one of the choices",
                          api_str(c, "why") ? api_str(c, "why") : "None");
            return false;
        }
        const cJSON *new_shots = cJSON_GetObjectItemCaseSensitive(c, "shots");
        bool given = new_shots && !cJSON_IsNull(new_shots);
        if (given) {
            int n = 0;
            const cJSON *s;
            cJSON_ArrayForEach(s, new_shots) {
                const char *tid = cJSON_IsObject(s) ? api_str(s, "target") : NULL;
                if (!api_known(tid, ids, n_ids)) {
                    cJSON *more = cJSON_CreateObject();
                    cJSON_AddItemToObject(more, "choices", api_strings(ids, n_ids));
                    char *v = cJSON_PrintUnformatted(s);
                    *bad = api_errorf(400, "unknown_target", SEE_ADDED, more, "a shot names %s", tid ? tid : (v ? v : "?"));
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
                    *bad = api_errorf(400, "out_of_range", SEE_ADDED, more, "a shot's rounds %s is not 1 to 99", v ? v : "?");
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
                if (strcmp(shots[i].target, p->valuestring) == 0 && !api_known(p->valuestring, left, n_left)) {
                    left[n_left++] = p->valuestring;
                    break;
                }
            }
        }
        if (n_left) {
            qsort((void *)left, (size_t)n_left, sizeof left[0], by_text);
            char list[200] = "";
            for (int i = 0; i < n_left; i++) {
                api_fmt(list + strlen(list), sizeof list - strlen(list), "%s%s", i ? ", " : "", left[i]);
            }
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "targets", api_strings(left, n_left));
            shot_t po[SHOTS];
            int n_po = printed_shots(printed, po, SHOTS);
            cJSON_AddItemToObject(more, "printed_order", shots_json(po, n_po));
            *bad = api_errorf(400, "shots_on_pulled_target", SEE_ADDED, more, "shots are still on pulled targets: %s; %s", list,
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
        *bad = cJSON_IsString(notes) ? api_errorf(400, "out_of_range", SEE_ADDED, more, "shooter_notes is %d bytes long: at most %d",
                                              (int)strlen(notes->valuestring), ST_NOTES_MAX - 1)
                                     : api_error(400, "bad_value", "shooter_notes must be words; \"\" for none", SEE_ADDED, more);
        return false;
    }
    const cJSON *h = cJSON_GetObjectItemCaseSensitive(body, "how_to_shoot");
    if (h && !cJSON_IsNull(h)) {
        const char *way = cJSON_IsObject(h) ? api_str(h, "way") : NULL;
        if (!way || (strcmp(way, "each") != 0 && strcmp(way, "once") != 0 && strcmp(way, "hold") != 0)) {
            static const char *const WAYS[] = {"each", "once", "hold"};
            cJSON *more = cJSON_CreateObject();
            cJSON_AddItemToObject(more, "choices", api_strings(WAYS, 3));
            *bad = api_error(400, "bad_value", "how_to_shoot.way must be each, once or hold", SEE_ADDED, more);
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
                        api_fmt(w, sizeof w, "%s x%d", shots[i].target, shots[i].rounds);
                    } else {
                        st_copy(w, sizeof w, shots[i].target);
                    }
                    cJSON_AddItemToArray(words, cJSON_CreateString(w));
                }
                *bad = api_errorf(400, "bad_value", SEE_ADDED, more, "how_to_shoot.steps must say dial or hold for each of the "
                              "stage's %d shots", n_shots);
                return false;
            }
        }
    }
    return true;
}

cJSON *api_write_added(const char *name, const char *sid, const cJSON *body, const cJSON *printed) {
    cJSON *plan = st_plan_read(name);
    if (!plan) {
        return NULL;
    }
    cJSON *stages = api_obj(plan, "stages");
    cJSON *ps = api_obj(stages, sid), *was = cJSON_Duplicate(ps, true);
    cJSON *before = api_added_of(ps);
    cJSON *a = api_obj(ps, "added");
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
    if (cJSON_IsObject(places) && places->child) {
        cJSON_AddItemToObject(a, "places", cJSON_Duplicate(places, true));
    }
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
                    api_fmt(label, sizeof label, "Shot %d", i + 1);
                }
                cJSON_AddStringToObject(sh, "label", label);
                cJSON_AddStringToObject(sh, "target", api_str(s, "target"));
                const cJSON *r = cJSON_GetObjectItemCaseSensitive(s, "rounds");
                int rounds = cJSON_IsNumber(r) ? r->valueint : (p ? p->rounds : 0);
                if (rounds) {
                    cJSON_AddNumberToObject(sh, "rounds", rounds);
                }
                if (p && strcmp(p->target, api_str(s, "target")) != 0) {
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
            if (api_str(old, "at")) {
                st_copy(at, sizeof at, api_str(old, "at"));
            }
        } else {
            const cJSON *count = cJSON_GetObjectItemCaseSensitive(plan, "changes");
            n = (cJSON_IsNumber(count) ? count->valuedouble : 0) + 1;
            cJSON_DeleteItemFromObjectCaseSensitive(plan, "changes");
            cJSON_AddNumberToObject(plan, "changes", n);
            api_now_iso(at);
        }
        cJSON *ch = cJSON_CreateObject();
        cJSON_AddNumberToObject(ch, "n", n);
        if (at[0]) {
            cJSON_AddStringToObject(ch, "at", at);
        }
        cJSON_AddStringToObject(ch, "reason", st_reasons[reason_of(api_str(c, "why"))]);
        const cJSON *pulled = cJSON_GetObjectItemCaseSensitive(c, "pulled");
        cJSON_AddItemToObject(ch, "pulled", pulled ? cJSON_Duplicate(pulled, true) : cJSON_CreateArray());
        cJSON_AddItemToObject(ch, "shots", shots);
        cJSON_AddStringToObject(ch, "note", api_str(c, "note") ? api_str(c, "note") : "");
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
        cJSON_AddItemToObject(ps, "changed", ch);
    }
    const char *notes = api_str(body, "shooter_notes");
    if (notes) {                                /* left out: the shooter's stay */
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "shooter_notes");
        if (notes[0]) {
            cJSON_AddStringToObject(ps, "shooter_notes", notes);
        }
    }
    const cJSON *h = cJSON_GetObjectItemCaseSensitive(body, "how_to_shoot");
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "plan");
    if (h && !cJSON_IsNull(h)) {
        const char *way = api_str(h, "way");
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
    if (!cJSON_GetObjectItemCaseSensitive(a, "targets")->child && !cJSON_GetObjectItemCaseSensitive(a, "places") &&
        !cJSON_GetObjectItemCaseSensitive(a, "runs")) {
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "added");
    }
    if (!ps->child) {
        cJSON_DeleteItemFromObjectCaseSensitive(stages, sid);
    }
    if (st_plan_rifle_differs(was, ps)) {
        st_plan_touch(ps);
    }
    cJSON_Delete(was);
    if (!st_plan_write(name, plan)) {
        cJSON_Delete(before);
        before = NULL;
    }
    cJSON_Delete(plan);
    return before;
}
