#include "st_mistakes.h"

#include <string.h>

#include "st_data_parts.h"

#define KEY "matchbook_checked"

static const char *words(const char *s) {
    return s ? s : "";
}

static bool says(const cJSON *o, const char *key, const char *value) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return strcmp(cJSON_IsString(v) ? v->valuestring : "", value) == 0;
}

static const char *stage_id(const match_t *m, int stage) {
    return stage < 0 ? "" : m->stages[stage].id;
}

static bool is_ticked(const match_t *m, const cJSON *plan, int stage, const match_error_t *e) {
    const cJSON *t;
    cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(plan, KEY)) {
        if (says(t, "stage", stage_id(m, stage)) && says(t, "what", words(e->what)) &&
            says(t, "printed", words(e->printed))) {
            return true;
        }
    }
    return false;
}

static int listed(const match_t *m, const cJSON *plan, st_mistake_t *out, int max) {
    int order[256], n = 0;
    const int stages = m ? data_order_of(m, order, 256) : 0;
    for (int k = -1; k < stages; k++) {
        const int stage = k < 0 ? -1 : order[k];
        const match_error_t *e = k < 0 ? (m ? m->errors : NULL) : m->stages[stage].errors;
        const int count = k < 0 ? (m ? m->n_errors : 0) : m->stages[stage].n_errors;
        for (int i = 0; i < count; i++, n++) {
            if (n < max) {
                out[n] = (st_mistake_t){.stage = stage, .e = &e[i], .ticked = is_ticked(m, plan, stage, &e[i])};
            }
        }
    }
    return n;
}

int st_mistakes(st_mistake_t *out, int max) {
    return listed(data_match, data_plan, out, max);
}

int st_mistakes_left(const match_t *m, const cJSON *plan, int *all) {
    static ST_LARGE st_mistake_t s[ST_MISTAKES_MAX];
    int left = 0;
    *all = listed(m, plan, s, ST_MISTAKES_MAX);
    for (int i = 0; i < *all && i < ST_MISTAKES_MAX; i++) {
        left += !s[i].ticked;
    }
    return left;
}

/* The ticks written anew from the match as it is: one whose words the match file no longer has goes with it */
bool st_mistakes_tick(int at, bool ticked) {
    static ST_LARGE st_mistake_t s[ST_MISTAKES_MAX];
    int n = st_mistakes(s, ST_MISTAKES_MAX);
    n = n > ST_MISTAKES_MAX ? ST_MISTAKES_MAX : n;
    if (at < 0 || at >= n) {
        return false;
    }
    s[at].ticked = ticked;
    cJSON *list = cJSON_CreateArray();
    for (int i = 0; i < n; i++) {
        if (!s[i].ticked) {
            continue;
        }
        cJSON *t = cJSON_CreateObject();
        if (s[i].stage >= 0) {
            cJSON_AddStringToObject(t, "stage", stage_id(data_match, s[i].stage));
        }
        cJSON_AddStringToObject(t, "what", words(s[i].e->what));
        cJSON_AddStringToObject(t, "printed", words(s[i].e->printed));
        cJSON_AddItemToArray(list, t);
    }
    cJSON_DeleteItemFromObjectCaseSensitive(data_plan, KEY);
    if (cJSON_GetArraySize(list) > 0) {
        cJSON_AddItemToObject(data_plan, KEY, list);
    } else {
        cJSON_Delete(list);
    }
    return st_data_keep();
}
