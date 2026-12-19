#include "st_data.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "st_holds.h"
#include "st_platform.h"

static match_t *s_match;
static char s_name[96];             /* its folder under the card's matches/ */
static cJSON *s_plan;               /* the station's record of it: plan.json, {} when there is none yet */

static char *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    *len = fread(buf, 1, (size_t)n, f);
    buf[*len] = 0;
    fclose(f);
    return buf;
}

bool st_data_load(const char *name, char *problem, int len) {
    char path[256];
    size_t n;
    snprintf(path, sizeof path, "%s/matches/%s/match.json", st_platform_card(), name);
    char *text = read_file(path, &n);
    if (!text) {
        snprintf(problem, len, "no file %s", path);
        return false;
    }
    char why[MATCH_PROBLEM_LEN];
    match_t *m = match_read(text, n, why);
    free(text);
    if (!m) {
        snprintf(problem, len, "%s", why);
        return false;
    }
    match_free(s_match);
    s_match = m;
    snprintf(s_name, sizeof s_name, "%s", name);
    cJSON_Delete(s_plan);
    snprintf(path, sizeof path, "%s/matches/%s/plan.json", st_platform_card(), name);
    text = read_file(path, &n);
    s_plan = text ? cJSON_Parse(text) : NULL;
    free(text);
    if (!s_plan) {
        s_plan = cJSON_CreateObject();
    }
    return true;
}

const match_t *st_data_match(void) {
    return s_match;
}

static const cJSON *plan_stage(const char *id) {
    return cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(s_plan, "stages"), id);
}

static double num(const cJSON *o, const char *key, double fallback) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? v->valuedouble : fallback;
}

/* The holds' words as shown, to tell whether two winds give different holds on the rifle */
static void holds_key(const st_stage_t *st, int i, double wind, double gust, double from, char *out, size_t n) {
    st_hold_t h;
    double ref = st->t[0].has_bearing ? st->t[0].bearing_deg : 0;
    double line = st->t[i].has_bearing ? st->t[i].bearing_deg : ref;
    if (!st->t[i].range.set || !st_holds_for(match_range_m(st->t[i].range), wind, gust, from - line, &h)) {
        snprintf(out, n, "-");
        return;
    }
    snprintf(out, n, "%.1f %c%.1f %.1f", h.drop, h.right ? 'R' : 'L', h.wind, h.gust);
}

void st_data_stage(int i, st_stage_t *out) {
    memset(out, 0, sizeof *out);
    if (!s_match || i < 0 || i >= s_match->n_stages) {
        return;
    }
    const match_stage_t *s = &s_match->stages[i];
    out->s = s;
    const cJSON *ps = plan_stage(s->id);
    const cJSON *added = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(ps, "added"), "targets");
    const cJSON *record = cJSON_GetObjectItemCaseSensitive(ps, "record");

    bool missing = false;
    for (int k = 0; k < s->n_targets && out->n < ST_TARGETS_MAX; k++) {
        const match_target_t *t = &s->targets[k];
        if (t->role == MATCH_ROLE_NO_SHOOT) {
            continue;
        }
        st_target_t *o = &out->t[out->n++];
        o->t = t;
        o->range = t->range;
        const cJSON *a = cJSON_GetObjectItemCaseSensitive(added, t->id);
        if (a) {
            double m = num(a, "range_m", -1), yd = num(a, "range_yd", -1);
            if (m > 0 || yd > 0) {
                o->range = (match_range_t){.set = true, .value = m > 0 ? m : yd, .yards = m <= 0};
                o->found = true;
            }
            double b = num(a, "bearing_deg", -1);
            if (b >= 0) {
                o->has_bearing = true;
                o->bearing_deg = b;
                o->aimed = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(a, "aimed"));
            }
        }
        missing |= !o->range.set;
    }

    const cJSON *sent = cJSON_GetObjectItemCaseSensitive(record, "sent");
    const cJSON *last = cJSON_IsArray(sent) ? cJSON_GetArrayItem(sent, cJSON_GetArraySize(sent) - 1) : NULL;
    if (last) {
        const cJSON *at = cJSON_GetObjectItemCaseSensitive(last, "at");
        snprintf(out->sent_at, sizeof out->sent_at, "%s", cJSON_IsString(at) ? at->valuestring : "");
        const cJSON *w = cJSON_GetObjectItemCaseSensitive(last, "wind");
        out->sent_wind_ms = num(w, "speed_ms", 0);
        out->sent_gust_ms = num(w, "gust_ms", 0);
        out->sent_from_deg = num(w, "from_deg", 0);
    }
    bool on_rifle = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(record, "on_rifle"));

    if (out->n == 0) {
        out->state = ST_STATE_TARGETS;
    } else if (!st_holds_present()) {
        out->state = missing ? ST_STATE_FIND : ST_STATE_PLAN;
    } else if (on_rifle) {
        /* Send again when the wind now gives the rifle other holds than it was sent */
        st_wind_t w = st_platform_wind();
        out->state = ST_STATE_ON;
        for (int k = 0; k < out->n && w.known; k++) {
            char then[32], now[32];
            holds_key(out, k, out->sent_wind_ms, out->sent_gust_ms, out->sent_from_deg, then, sizeof then);
            holds_key(out, k, w.speed_ms, w.gust_ms, w.from_deg, now, sizeof now);
            if (strcmp(then, now) != 0) {
                out->state = ST_STATE_AGAIN;
                break;
            }
        }
    } else if (out->sent_at[0]) {
        out->state = ST_STATE_SENT;
    } else if (missing) {
        out->state = ST_STATE_FIND;
    } else {
        bool aimed = true;
        for (int k = 0; k < out->n; k++) {
            aimed &= out->t[k].aimed;
        }
        out->state = aimed ? ST_STATE_READY : ST_STATE_DROPS;
    }
}

int st_data_next(void) {
    if (!s_match) {
        return -1;
    }
    for (int i = 0; i < s_match->n_stages; i++) {
        st_stage_t st;
        st_data_stage(i, &st);
        if (st.state != ST_STATE_SENT && st.state != ST_STATE_ON && st.state != ST_STATE_AGAIN) {
            return i;
        }
    }
    return 0;
}

/* ---- what the shooter adds, kept beside the match file ----------------------------------------------------------- */

static cJSON *child(cJSON *o, const char *key) {
    cJSON *c = cJSON_GetObjectItemCaseSensitive(o, key);
    return c ? c : cJSON_AddObjectToObject(o, key);
}

static void set_num(cJSON *o, const char *key, double v) {
    cJSON_DeleteItemFromObjectCaseSensitive(o, key);
    cJSON_AddNumberToObject(o, key, v);
}

static cJSON *added_target(int stage, const char *target) {
    cJSON *ps = child(child(s_plan, "stages"), s_match->stages[stage].id);
    return child(child(child(ps, "added"), "targets"), target);
}

static bool save(void) {
    char path[256];
    snprintf(path, sizeof path, "%s/matches/%s/plan.json", st_platform_card(), s_name);
    char *text = cJSON_Print(s_plan);
    FILE *f = text ? fopen(path, "wb") : NULL;
    bool ok = f && fwrite(text, 1, strlen(text), f) == strlen(text);
    if (f) {
        ok &= fclose(f) == 0;
    }
    cJSON_free(text);
    return ok;
}

bool st_data_set_range(int stage, const char *target, double value, bool yards) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return false;
    }
    cJSON *a = added_target(stage, target);
    cJSON_DeleteItemFromObjectCaseSensitive(a, yards ? "range_m" : "range_yd");
    set_num(a, yards ? "range_yd" : "range_m", value);
    return save();
}

bool st_data_set_bearing(int stage, const char *target, double bearing_deg, bool aimed, double inclination_deg) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return false;
    }
    cJSON *a = added_target(stage, target);
    set_num(a, "bearing_deg", fmod(fmod(bearing_deg, 360) + 360, 360));
    cJSON_DeleteItemFromObjectCaseSensitive(a, "aimed");
    cJSON_AddBoolToObject(a, "aimed", aimed);
    cJSON_DeleteItemFromObjectCaseSensitive(a, "inclination_deg");
    if (aimed) {
        set_num(a, "inclination_deg", inclination_deg);
    }
    return save();
}
