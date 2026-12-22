#include "st_calls.h"

#include <math.h>
#include <string.h>

#include "cJSON.h"

static const char *const CALL_KEYS[] = {"", "hit", "low", "high"};
static const char *const AIR_KEYS[ST_W_N] = {"temperature_c", "pressure_hpa", "humidity_pc", "latitude_deg"};

static double number(const cJSON *o, const char *key, double otherwise) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? v->valuedouble : otherwise;
}

st_call_t st_call(int stage, const char *target) {
    const cJSON *o = cJSON_GetObjectItemCaseSensitive(st_data_beside(stage, "calls", false), target);
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(o, "call");
    st_call_t out = {.call = ST_CALL_NONE, .by = number(o, "by", 0)};
    for (int i = ST_CALL_HIT; i <= ST_CALL_HIGH && cJSON_IsString(c); i++) {
        out.call = strcmp(c->valuestring, CALL_KEYS[i]) == 0 ? (st_called_t)i : out.call;
    }
    return out;
}

static void air_now(double air[ST_W_N]) {
    static const double UNKNOWN[ST_W_N] = {15, 1013.25, 50, 0};         /* as the holds take what is not known */
    const st_weather_t w = st_platform_weather();
    for (int i = 0; i < ST_W_N; i++) {
        air[i] = w.known[i] ? w.value[i] : UNKNOWN[i];
    }
}

bool st_call_set(int stage, const char *target, st_call_t c) {
    st_stage_t st;
    st_rifle_t r;
    cJSON *calls = st_data_beside(stage, "calls", true);
    st_data_stage(stage, &st);
    if (!calls) {
        return false;
    }
    /* a call told again keeps the drop it was shot with: only what was seen changes */
    cJSON *o = cJSON_GetObjectItemCaseSensitive(calls, target);
    if (c.call == ST_CALL_NONE) {
        cJSON_DeleteItemFromObjectCaseSensitive(calls, target);
        return st_data_keep();
    }
    if (!o) {
        const st_target_t *t = NULL;
        for (int i = 0; i < st.n; i++) {
            t = strcmp(st.t[i].t->id, target) == 0 ? &st.t[i] : t;
        }
        st_hold_t h;
        if (!t || !t->range.set || !st_rifles_in_use(&r) ||
            !st_holds_for(match_range_m(t->range), t->inclination_deg, 0, 0, 0, &h)) {
            return false;
        }
        double air[ST_W_N];
        air_now(air);
        o = cJSON_AddObjectToObject(calls, target);
        cJSON_AddStringToObject(o, "rifle", r.name);
        cJSON_AddNumberToObject(o, "drop_mil", h.drop);
        cJSON_AddNumberToObject(o, "range_m", match_range_m(t->range));
        cJSON_AddNumberToObject(o, "inclination_deg", t->inclination_deg);
        if (t->t->w_mm > 0) {
            cJSON_AddNumberToObject(o, "plate_mil", t->t->w_mm / match_range_m(t->range));
        }
        cJSON *a = cJSON_AddObjectToObject(o, "air");
        for (int i = 0; i < ST_W_N; i++) {
            cJSON_AddNumberToObject(a, AIR_KEYS[i], air[i]);
        }
    }
    cJSON_DeleteItemFromObjectCaseSensitive(o, "call");
    cJSON_DeleteItemFromObjectCaseSensitive(o, "by");
    cJSON_AddStringToObject(o, "call", CALL_KEYS[c.call]);
    if (c.call != ST_CALL_HIT) {
        cJSON_AddNumberToObject(o, "by", c.by);
    }
    return st_data_keep();
}

/* ---- what they say ------------------------------------------------------------------------------------------------ */

/* A call to fit: the drop that would have hit, and how sure it is */
typedef struct {
    double range_m, inclination_deg, air[ST_W_N];
    double drop, off, var;
} seen_t;

#define READ_VAR (0.1 * 0.1)                    /* a miss is called to about 0.1 mil */
#define PLATE_MIL 0.5                           /* a hit's plate when its width is not known */

static int gather(seen_t *out, int max, int *stages) {
    const match_t *m = st_data_match();
    st_rifle_t r;
    int n = 0;
    *stages = 0;
    if (!m || !st_rifles_in_use(&r)) {
        return 0;
    }
    for (int i = 0; i < m->n_stages; i++) {
        const cJSON *o;
        const int before = n;
        cJSON_ArrayForEach(o, st_data_beside(i, "calls", false)) {
            const cJSON *name = cJSON_GetObjectItemCaseSensitive(o, "rifle"), *air = cJSON_GetObjectItemCaseSensitive(o, "air");
            const st_call_t c = st_call(i, o->string);
            if (n >= max || c.call == ST_CALL_NONE || !cJSON_IsString(name) || strcmp(name->valuestring, r.name) != 0) {
                continue;
            }
            seen_t *s = &out[n++];
            s->range_m = number(o, "range_m", 0);
            s->inclination_deg = number(o, "inclination_deg", 0);
            air_now(s->air);
            for (int k = 0; k < ST_W_N; k++) {
                s->air[k] = number(air, AIR_KEYS[k], s->air[k]);
            }
            const double plate = number(o, "plate_mil", PLATE_MIL);
            s->off = c.call == ST_CALL_LOW ? -c.by : c.call == ST_CALL_HIGH ? c.by : 0;
            s->drop = number(o, "drop_mil", 0) - s->off;        /* low: it wanted more up */
            /* a hit says only that it was within the plate: anywhere on it */
            s->var = c.call == ST_CALL_HIT ? fmax(plate * plate / 12, READ_VAR) : READ_VAR;
        }
        *stages += n > before;
    }
    return n;
}

int st_calls_count(int *stages) {
    static ST_LARGE seen_t seen[ST_CALLS_MAX];           /* the screens' task */
    return gather(seen, ST_CALLS_MAX, stages);
}

/* The drops of n shots at a velocity; false when one is out of reach */
static bool drops_at(double v, const seen_t *s, int n, double *drop) {
    bool ok = st_holds_try(v);
    for (int i = 0; i < n && ok; i++) {
        ok = st_holds_tried(s[i].range_m, s[i].inclination_deg, s[i].air, &drop[i]);
    }
    return ok;
}

static bool fit(const seen_t *s, int n, st_truing_t *t) {
    static double at[ST_CALLS_MAX], up[ST_CALLS_MAX];
    st_rifle_t r;
    if (n < 1 || !st_rifles_in_use(&r)) {
        return false;
    }
    t->was_ms = r.trued_ms > 0 ? r.trued_ms : r.velocity_ms;
    double v = t->was_ms, weight = 0;
    bool ok = true;
    for (int turn = 0; turn < 2 && ok; turn++) {            /* the drop bends little over so small a change: two are enough */
        double over = 0;
        weight = 0;
        ok = drops_at(v, s, n, at) && drops_at(v * 1.01, s, n, up);
        for (int i = 0; i < n && ok; i++) {
            const double slope = (up[i] - at[i]) / (0.01 * v);
            over += slope * (s[i].drop - at[i]) / s[i].var;
            weight += slope * slope / s[i].var;
        }
        ok = ok && weight > 0;
        const double most = 0.08 * v, step = ok ? over / weight : 0;
        v += step > most ? most : step < -most ? -most : step;
    }
    t->fits_ms = v;
    t->sure_ms = ok ? 1 / sqrt(weight) : 0;
    /* where shots go at that velocity, held as now: over the calls' ranges */
    double far = 0;
    seen_t c[ST_CURVE];
    for (int i = 0; i < n; i++) {
        far = fmax(far, s[i].range_m);
    }
    for (int i = 0; i < ST_CURVE; i++) {
        c[i] = s[0];
        c[i].inclination_deg = 0;
        t->curve_m[i] = c[i].range_m = fmax(far * (i + 1) / ST_CURVE, 10);
    }
    static double was[ST_CURVE], fits[ST_CURVE];
    ok = ok && drops_at(t->was_ms, c, ST_CURVE, was) && drops_at(v, c, ST_CURVE, fits);
    for (int i = 0; i < ST_CURVE && ok; i++) {
        t->curve[i] = was[i] - fits[i];
    }
    st_holds_try_end();
    return ok;
}

bool st_calls_fit(st_truing_t *t) {
    static ST_LARGE seen_t seen[ST_CALLS_MAX];
    memset(t, 0, sizeof *t);
    t->n = gather(seen, ST_CALLS_MAX, &t->stages);
    for (int i = 0; i < t->n; i++) {
        t->range_m[i] = seen[i].range_m;
        t->off[i] = seen[i].off;
    }
    return fit(seen, t->n, t);
}

bool st_calls_fit_one(double range_m, double off_mil, st_truing_t *t) {
    seen_t s = {.range_m = range_m, .off = off_mil, .var = READ_VAR};
    st_hold_t h;
    memset(t, 0, sizeof *t);
    if (!st_holds_for(range_m, 0, 0, 0, 0, &h)) {
        return false;
    }
    air_now(s.air);
    s.drop = h.drop - off_mil;
    t->n = t->stages = 1;
    t->range_m[0] = range_m;
    t->off[0] = off_mil;
    return fit(&s, 1, t);
}

double st_calls_far_enough(void) {
    st_rifle_t r;
    if (!st_rifles_in_use(&r)) {
        return 0;
    }
    const double v = r.trued_ms > 0 ? r.trued_ms : r.velocity_ms;
    enum { N = 30 };
    seen_t s;
    static double at[N], up[N];
    static bool has[N];
    memset(&s, 0, sizeof s);
    air_now(s.air);
    for (int pass = 0; pass < 2; pass++) {
        const bool ok = st_holds_try(pass ? v * 1.01 : v);
        for (int i = 0; i < N; i++) {
            has[i] = ok && (pass == 0 || has[i]) &&
                     st_holds_tried((i + 1) * (v < 400 ? 10 : 40), 0, s.air, pass ? &up[i] : &at[i]);
        }
    }
    st_holds_try_end();
    for (int i = 0; i < N; i++) {
        if (has[i] && fabs(up[i] - at[i]) >= 0.1) {
            return (i + 1) * (v < 400 ? 10 : 40);
        }
    }
    return 0;
}
