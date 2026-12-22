#include "st_run.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"

static const match_stage_t *stage_of(int stage) {
    return st_data_has_stage(stage) ? &st_data_match()->stages[stage] : NULL;
}

static bool shot_at(const match_target_t *t) {
    return t->role != MATCH_ROLE_NO_SHOOT;
}

static int index_of(const match_stage_t *s, const char *id) {
    for (int i = 0; id && i < s->n_targets && i < 64; i++) {
        if (strcmp(s->targets[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static const char *words_of(const cJSON *o, const char *key) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) ? v->valuestring : "";
}

/* A plan as plan.json has it, an agent's or the shooter's own: {name, why, time_s, places: [{name, at: {x, y}, targets,
 * reload}]} */
static bool read_plan(const match_stage_t *s, const cJSON *o, st_run_t *r) {
    memset(r, 0, sizeof *r);
    st_copy(r->why, sizeof r->why, words_of(o, "why"));
    const cJSON *time = cJSON_GetObjectItemCaseSensitive(o, "time_s"), *p;
    r->time_s = cJSON_IsNumber(time) ? time->valuedouble : 0;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(o, "places")) {
        if (r->n >= ST_RUN_PLACES) {
            break;
        }
        st_run_place_t *to = &r->p[r->n++];
        const cJSON *at = cJSON_GetObjectItemCaseSensitive(p, "at"), *t;
        const cJSON *x = cJSON_GetObjectItemCaseSensitive(at, "x"), *y = cJSON_GetObjectItemCaseSensitive(at, "y");
        st_copy(to->name, sizeof to->name, words_of(p, "name"));
        if (cJSON_IsNumber(x) && cJSON_IsNumber(y)) {
            to->at = (match_point_t){.set = true, .x = x->valuedouble, .y = y->valuedouble};
        }
        to->reload = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(p, "reload"));
        cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(p, "targets")) {
            const int i = index_of(s, cJSON_IsString(t) ? t->valuestring : NULL);
            if (i >= 0 && to->n < ST_TARGETS_MAX) {
                to->t[to->n++] = (uint8_t)i;
            }
        }
        if (!to->name[0]) {
            snprintf(to->name, sizeof to->name, "Place %d", r->n);
        }
    }
    return r->n > 0;
}

/* The matchbook's course of fire, where each of its steps is shot from a place it names */
static bool read_printed(const match_stage_t *s, st_run_t *r) {
    memset(r, 0, sizeof *r);
    r->from = ST_RUN_PRINTED;
    st_copy(r->title, sizeof r->title, "As printed");
    const match_place_t *last = NULL;
    for (int i = 0; i < s->n_steps; i++) {
        const match_place_t *p = s->steps[i].place ? match_find_place(s, s->steps[i].place) : NULL;
        if (!p || (p != last && r->n >= ST_RUN_PLACES)) {
            return false;
        }
        if (p != last) {
            st_run_place_t *to = &r->p[r->n++];
            st_copy(to->name, sizeof to->name, p->label && p->label[0] ? p->label : p->id);
            to->at = p->at;
            last = p;
        }
        st_run_place_t *to = &r->p[r->n - 1];
        for (int k = 0; k < s->steps[i].n_engage && to->n < ST_TARGETS_MAX; k++) {
            const int t = index_of(s, s->steps[i].engage[k].target);
            if (t >= 0) {
                to->t[to->n++] = (uint8_t)t;
            }
        }
    }
    return r->n > 1;                            /* one place is no way to plan */
}

bool st_run_stage(int stage) {
    const match_stage_t *s = stage_of(stage);
    if (!s || st_data_own()) {
        return false;
    }
    if (cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(st_data_beside(stage, "added", false), "runs")) > 0 ||
        cJSON_GetObjectItemCaseSensitive(st_data_beside(stage, "run", false), "own")) {
        return true;
    }
    bool ranges = false, moves = false;
    st_stage_t st;
    st_data_stage(stage, &st);
    for (int i = 0; i < st.n; i++) {
        ranges |= st.t[i].range.set;
        moves |= st.t[i].t->look == MATCH_TARGET_FIGURE || st.t[i].t->look == MATCH_TARGET_POPPER;
    }
    for (int i = 0; i < s->n_places; i++) {
        moves |= s->places[i].n_outline >= 3;
    }
    const match_picture_t kind = match_view_picture_kind(s);
    return !ranges && moves && (kind == MATCH_PICTURE_MAP || kind == MATCH_PICTURE_DRAWING);
}

/* A plan's name in the record: "0" to "2" the agent's, "own", "printed" */
static void key_of(const st_run_t *r, int i, char out[8]) {
    if (r->from == ST_RUN_AGENT) {
        snprintf(out, 8, "%d", i % 10);
    } else {
        st_copy(out, 8, r->from == ST_RUN_OWN ? "own" : "printed");
    }
}

int st_run_list(int stage, st_run_t *out, int max, int *used) {
    const match_stage_t *s = stage_of(stage);
    int n = 0;
    *used = -1;
    if (!s) {
        return 0;
    }
    const cJSON *o, *run = st_data_beside(stage, "run", false);
    cJSON_ArrayForEach(o, cJSON_GetObjectItemCaseSensitive(st_data_beside(stage, "added", false), "runs")) {
        if (n < max && n < 3 && read_plan(s, o, &out[n])) {
            out[n].from = ST_RUN_AGENT;
            snprintf(out[n].title, sizeof out[n].title, "%c  %s", 'A' + n, words_of(o, "name"));
            n++;
        }
    }
    int own = -1;
    if (n < max && read_plan(s, cJSON_GetObjectItemCaseSensitive(run, "own"), &out[n])) {
        out[n].from = ST_RUN_OWN;
        st_copy(out[n].title, sizeof out[n].title, "My own");
        own = n++;
    }
    n += n < max && read_printed(s, &out[n]);
    char key[8];
    for (int i = 0; i < n; i++) {
        key_of(&out[i], i, key);
        *used = strcmp(key, words_of(run, "use")) == 0 ? i : *used;
    }
    if (*used < 0 && n > 0) {
        *used = own >= 0 ? own : 0;
    }
    return n;
}

bool st_run_use(int stage, const st_run_t *plan) {
    st_run_t list[ST_RUNS_MAX];
    int used;
    const int n = st_run_list(stage, list, ST_RUNS_MAX, &used);
    cJSON *run = st_data_beside(stage, "run", true);
    for (int i = 0; i < n; i++) {
        if (list[i].from == plan->from && strcmp(list[i].title, plan->title) == 0) {
            char key[8];
            key_of(plan, i, key);
            cJSON_DeleteItemFromObjectCaseSensitive(run, "use");
            cJSON_AddStringToObject(run, "use", key);
            return st_data_keep();
        }
    }
    return false;
}

bool st_run_own(int stage, const st_run_t *plan) {
    const match_stage_t *s = stage_of(stage);
    cJSON *run = st_data_beside(stage, "run", true);
    if (!s || !run) {
        return false;
    }
    cJSON_DeleteItemFromObjectCaseSensitive(run, "own");
    cJSON_DeleteItemFromObjectCaseSensitive(run, "use");
    if (plan->n > 0) {
        cJSON *places = cJSON_AddArrayToObject(cJSON_AddObjectToObject(run, "own"), "places");
        cJSON_AddStringToObject(run, "use", "own");
        for (int i = 0; i < plan->n; i++) {
            const st_run_place_t *p = &plan->p[i];
            cJSON *o = cJSON_CreateObject();
            cJSON_AddItemToArray(places, o);
            cJSON_AddStringToObject(o, "name", p->name);
            if (p->at.set) {
                cJSON *at = cJSON_AddObjectToObject(o, "at");
                cJSON_AddNumberToObject(at, "x", p->at.x);
                cJSON_AddNumberToObject(at, "y", p->at.y);
            }
            cJSON *targets = cJSON_AddArrayToObject(o, "targets");
            for (int k = 0; k < p->n; k++) {
                cJSON_AddItemToArray(targets, cJSON_CreateString(s->targets[p->t[k]].id));
            }
            if (p->reload) {
                cJSON_AddTrueToObject(o, "reload");
            }
        }
    }
    return st_data_keep();
}

int st_run_rounds(const match_stage_t *s, int target) {
    const match_target_t *t = &s->targets[target];
    int said = 0;
    for (int i = 0; i < s->n_steps; i++) {
        for (int k = 0; k < s->steps[i].n_engage; k++) {
            const match_engage_t *e = &s->steps[i].engage[k];
            if (e->target && strcmp(e->target, t->id) == 0 && e->rounds > 0) {
                said += e->rounds;
            }
        }
    }
    if (said > 0) {
        return said;
    }
    switch (t->look) {
    case MATCH_TARGET_FIGURE:
    case MATCH_TARGET_RINGS:
        return 2;
    case MATCH_TARGET_RACK:
    case MATCH_TARGET_STAR:
        return t->n_parts > 0 ? t->n_parts : 5;
    default:
        return 1;
    }
}

int st_run_magazine(void) {
    char v[8];
    const int n = st_platform_setting("magazine", v, sizeof v) ? atoi(v) : 0;
    return n > 0 && n < 1000 ? n : 0;
}

void st_run_set_magazine(int rounds) {
    char v[8];
    snprintf(v, sizeof v, "%d", rounds % 1000);
    st_platform_set_setting("magazine", v);
}

st_run_load_t st_run_load(const match_stage_t *s, const st_run_t *plan, int magazine) {
    st_run_load_t l = {0};
    int left = magazine;
    for (int i = 0; i < plan->n; i++) {
        const st_run_place_t *p = &plan->p[i];
        for (int k = 0; k < p->n; k++) {
            l.rounds[i] += st_run_rounds(s, p->t[k]);
        }
        l.total += l.rounds[i];
        if (magazine <= 0) {
            continue;
        }
        if (i > 0 && (p->reload || l.rounds[i] > left)) {   /* on the way to it, not in front of its targets */
            l.reload[i] = true;
            l.reloads++;
            left = magazine;
        }
        while (l.rounds[i] > left) {                        /* more than a magazine from one place */
            left += magazine;
            l.reloads++;
        }
        left -= l.rounds[i];
        l.left[i] = left;
    }
    return l;
}

uint64_t st_run_missing(const match_stage_t *s, const st_run_t *plan) {
    uint64_t m = 0;
    for (int i = 0; i < s->n_targets && i < 64; i++) {
        m |= shot_at(&s->targets[i]) ? 1ull << i : 0;
    }
    for (int i = 0; i < plan->n; i++) {
        for (int k = 0; k < plan->p[i].n; k++) {
            m &= ~(1ull << plan->p[i].t[k]);
        }
    }
    return m;
}

match_route_t st_run_route(const match_stage_t *s, const st_run_t *plan, int here, bool missing) {
    match_route_t r = {.n = plan->n, .here = here, .missing = missing ? st_run_missing(s, plan) : 0};
    for (int i = 0; i < plan->n; i++) {
        r.at[i] = plan->p[i].at;
    }
    return r;
}
