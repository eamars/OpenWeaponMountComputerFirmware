#include "st_data.h"

#include <math.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "st_api.h"
#include "st_card.h"
#include "st_holds.h"
#include "st_platform.h"

static match_t *s_match;
static char s_name[96];             /* its folder under the card's matches/ */
static int s_waiting = -1, s_landed = -1;  /* the stage offered to the rifle (plan.json "offered"); the one that
                                             * just landed */
static bool s_borrowing;            /* a match read for the agent, not put in use (st_data_borrow) */
static cJSON *s_plan;               /* the station's record of it: plan.json, {} when there is none yet */

static bool own(const char *name) {
    return strncmp(name, "own/", 4) == 0;
}

static void file_of(char *path, size_t len, const char *name, const char *file) {
    snprintf(path, len, "%s/%s%s/%s", st_platform_card(), own(name) ? "" : "matches/", name, file);
}

bool st_data_own(void) {
    return s_match && own(s_name);
}

st_wind_t st_data_wind(void) {
    const cJSON *card = st_data_own() ? cJSON_GetObjectItemCaseSensitive(s_match->json, "card") : NULL;
    if (!card) {
        return st_platform_wind();
    }
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(card, "wind_ms");
    const double ms = cJSON_IsNumber(v) ? v->valuedouble : 0;
    return (st_wind_t){.known = true, .speed_ms = ms, .gust_ms = ms, .from_deg = 90, .has_line = true};
}

/* The rifle holds one stage of one match, kept by the match's name: in every other none is on it. Kept from before this
 * was, nothing is known, and the record stands */
static void on_rifle_checked(void) {
    char has[96];
    if (!st_platform_setting("rifle_has", has, sizeof has) || strcmp(has, s_name) == 0) {
        return;
    }
    cJSON *ps;
    cJSON_ArrayForEach(ps, cJSON_GetObjectItemCaseSensitive(s_plan, "stages")) {
        cJSON *r = cJSON_GetObjectItemCaseSensitive(ps, "record");
        if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "on_rifle"))) {
            cJSON_ReplaceItemInObjectCaseSensitive(r, "on_rifle", cJSON_CreateFalse());
        }
    }
    cJSON_DeleteItemFromObjectCaseSensitive(s_plan, "left_rifle");
}

bool st_data_load(const char *name, char *problem, int len) {
    char path[256];
    size_t n;
    file_of(path, sizeof path, name, "match.json");
    char *text = st_card_read(path, &n);
    if (!text) {
        snprintf(problem, len, "no file %s", path);
        return false;
    }
    char why[MATCH_PROBLEM_LEN];
    match_t *m = match_read(text, n, why);
    free(text);
    if (!m) {
        st_copy(problem, len, why);
        return false;
    }
    if (!s_borrowing && s_name[0] && strcmp(s_name, name) != 0) {
        st_platform_rifle_offer(NULL);          /* another match in use: the last one's stage is not the rifle's to pull */
    }
    match_free(s_match);
    s_match = m;
    st_copy(s_name, sizeof s_name, name);
    cJSON_Delete(s_plan);
    file_of(path, sizeof path, name, "plan.json");
    text = st_card_read(path, &n);
    s_plan = text ? cJSON_Parse(text) : NULL;
    free(text);
    if (!s_plan) {
        s_plan = cJSON_CreateObject();
    }
    on_rifle_checked();
    /* a stage sent waits on the station until the rifle's Pull, across a restart (ADR-035 step 6) */
    s_waiting = s_landed = -1;
    const cJSON *offered = cJSON_GetObjectItemCaseSensitive(s_plan, "offered");
    for (int i = 0; i < m->n_stages && cJSON_IsString(offered); i++) {
        s_waiting = strcmp(m->stages[i].id, offered->valuestring) == 0 ? i : s_waiting;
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

/* Now as the record keeps it, "2027-03-06T08:42"; "" while the clock is not set, and the record then has no time */
static void stamp(char out[20]) {
    char date[11], clock[8];
    st_platform_date(date);
    st_platform_clock(clock);
    if (date[0] && clock[0]) {
        snprintf(out, 20, "%sT%s", date, clock);
    } else {
        out[0] = 0;
    }
}

/* A record's time as the screens show it, "08:42"; "" when it has none */
static void time_of(const cJSON *at, char *out, size_t len) {
    const char *t = cJSON_IsString(at) ? strchr(at->valuestring, 'T') : NULL;
    st_copy(out, len, t ? t + 1 : "");
}

double st_data_line(const st_stage_t *st, int i, bool *known) {
    st_wind_t w = st_data_wind();
    bool k = true;
    double line = 0;
    if (i >= 0 && i < st->n && st->t[i].has_bearing) {
        line = st->t[i].bearing_deg;
    } else if (st->n > 0 && st->t[0].has_bearing) {
        line = st->t[0].bearing_deg;
    } else if (w.has_line) {
        line = w.line_deg;
    } else {
        k = false;          /* no line: the wind is taken from north, and the stage says the wind as a bearing */
    }
    if (known) {
        *known = k;
    }
    return line;
}

/* The holds' words as shown, to tell whether two winds give different holds on the rifle */
static void holds_key(const st_stage_t *st, int i, double wind, double gust, double from, char *out, size_t n) {
    st_hold_t h;
    double line = st_data_line(st, i, NULL);
    if (!st->t[i].range.set || st->t[i].bad_range ||
        !st_holds_for(match_range_m(st->t[i].range), st->t[i].inclination_deg, wind, gust, from - line, &h)) {
        snprintf(out, n, "-");
        return;
    }
    char side[8], second[8];
    st_data_hold_words(h.right, h.wind, side, sizeof side);
    st_data_gust_words(&h, second, sizeof second);
    snprintf(out, n, "%.1f %s %s", h.drop, side, second);
}

bool st_data_has_stage(int i) {
    return s_match && i >= 0 && i < s_match->n_stages;
}

void st_data_stage(int i, st_stage_t *out) {
    memset(out, 0, sizeof *out);
    if (!st_data_has_stage(i)) {
        return;
    }
    const match_stage_t *s = &s_match->stages[i];
    out->s = s;
    const cJSON *ps = plan_stage(s->id);
    const cJSON *added = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(ps, "added"), "targets");
    const cJSON *record = cJSON_GetObjectItemCaseSensitive(ps, "record");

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
                o->inclination_deg = o->aimed ? num(a, "inclination_deg", 0) : 0;
            }
        }
        if (o->range.set) {
            double m = match_range_m(o->range);
            o->bad_range = m < 1 || m > 3000;
        }
    }
    /* what makes it impossible to plan */
    if (s->no_id) {
        st_copy(out->cant, sizeof out->cant, "It has no number.");
    }
    int shot = 0;
    for (int k = 0; k < s->n_steps && !out->cant[0]; k++) {
        for (int e = 0; e < s->steps[k].n_engage && !out->cant[0]; e++) {
            const char *id = s->steps[k].engage[e].target;
            shot++;
            if (id && !match_find_target(s, id)) {
                snprintf(out->cant, sizeof out->cant, "Shot %d names %.12s, which this stage does not have.", shot, id);
            }
        }
    }

    const cJSON *change = cJSON_GetObjectItemCaseSensitive(ps, "changed");
    if (change) {
        out->changed = true;
        const cJSON *note = cJSON_GetObjectItemCaseSensitive(change, "note");
        time_of(cJSON_GetObjectItemCaseSensitive(change, "at"), out->changed_at, sizeof out->changed_at);
        st_copy(out->change_note, sizeof out->change_note, cJSON_IsString(note) ? note->valuestring : "");
        const cJSON *p;
        cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(change, "pulled")) {
            for (int k = 0; k < out->n && cJSON_IsString(p); k++) {
                out->t[k].pulled |= strcmp(out->t[k].t->id, p->valuestring) == 0;
            }
        }
    }
    bool missing = false;
    for (int k = 0; k < out->n; k++) {
        missing |= !out->t[k].range.set && !out->t[k].pulled;
    }

    const cJSON *sent = cJSON_GetObjectItemCaseSensitive(record, "sent");
    const cJSON *last = cJSON_IsArray(sent) ? cJSON_GetArrayItem(sent, cJSON_GetArraySize(sent) - 1) : NULL;
    if (last) {
        out->sent = true;
        time_of(cJSON_GetObjectItemCaseSensitive(last, "at"), out->sent_at, sizeof out->sent_at);
        const cJSON *w = cJSON_GetObjectItemCaseSensitive(last, "wind");
        out->sent_wind_ms = num(w, "speed_ms", 0);
        out->sent_gust_ms = num(w, "gust_ms", 0);
        out->sent_from_deg = num(w, "from_deg", 0);
    }
    bool on_rifle = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(record, "on_rifle"));
    /* a change is known by its number (plan.json "changes" counts them), never by its time: the rifle has it when the
     * Pull took that number */
    double change_n = num(change, "n", -1), sent_change = num(record, "sent_change", -2);
    bool change_unsent = (out->changed && change_n != sent_change) ||
                         cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(record, "touched"));
    out->change_unsent = change_unsent && out->sent;

    bool bad = false, reach = false;
    const bool air = st_holds_air();                    /* without it nothing says what is out of reach */
    for (int k = 0; k < out->n; k++) {
        bad |= out->t[k].bad_range;
        st_hold_t h;
        reach |= !air || (out->t[k].range.set && !out->t[k].bad_range &&
                          st_holds_for(match_range_m(out->t[k].range), out->t[k].inclination_deg, 0, 0, 0, &h));
    }
    if (out->cant[0]) {
        out->state = ST_STATE_CANT;
    } else if (bad) {
        out->state = ST_STATE_CHECK;
    } else if (out->n == 0) {
        out->state = ST_STATE_TARGETS;
    } else if (!st_holds_present()) {
        out->state = missing ? ST_STATE_FIND : ST_STATE_PLAN;
    } else if (on_rifle) {
        /* Send again when the wind now gives the rifle other holds than it was sent */
        st_wind_t w = st_data_wind();
        out->state = change_unsent ? ST_STATE_AGAIN : ST_STATE_ON;
        for (int k = 0; k < out->n && w.known && !change_unsent; k++) {
            char then[32], now[32];
            holds_key(out, k, out->sent_wind_ms, out->sent_gust_ms, out->sent_from_deg, then, sizeof then);
            holds_key(out, k, w.speed_ms, w.gust_ms, w.from_deg, now, sizeof now);
            if (!out->t[k].pulled && strcmp(then, now) != 0) {
                out->state = ST_STATE_AGAIN;
                break;
            }
        }
    } else if (out->sent && change_unsent && !st_data_own()) {
        out->state = ST_STATE_AGAIN;                    /* changed at the match since it was sent */
    } else if (out->sent && !st_data_own()) {           /* one of the station's own is never done: it is sent anew */
        out->state = ST_STATE_SENT;
    } else if (missing) {
        out->state = ST_STATE_FIND;
    } else if (!reach) {
        out->state = ST_STATE_BEYOND;
    } else if (!air) {
        out->state = ST_STATE_PLAN;                     /* no drops until there is a temperature and a pressure */
    } else {
        bool aimed = true;
        for (int k = 0; k < out->n; k++) {
            aimed &= out->t[k].aimed;
        }
        out->state = aimed ? ST_STATE_READY : ST_STATE_DROPS;
    }
}

/* A stage's number for ordering: its id read as a number, a stage with none after every other */
static double stage_number(const match_stage_t *st) {
    if (st->no_id) {
        return 1e18;
    }
    char *end;
    double v = strtod(st->id, &end);
    return end != st->id ? v : 1e17;            /* an id that is no number: after the numbered ones */
}

static const match_t *s_sorting;

static int by_number(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    double nx = stage_number(&s_sorting->stages[x]), ny = stage_number(&s_sorting->stages[y]);
    return nx < ny ? -1 : nx > ny ? 1 : x - y;  /* two with one number: in the file's order */
}

static int order_of(const match_t *m, int *out, int max) {
    int n = m->n_stages < max ? m->n_stages : max;
    for (int i = 0; i < n; i++) {
        out[i] = i;
    }
    s_sorting = m;
    qsort(out, (size_t)n, sizeof *out, by_number);
    return n;
}

int st_data_order(int *out, int max) {
    return s_match ? order_of(s_match, out, max) : 0;
}

int st_data_next(void) {
    if (!s_match) {
        return -1;
    }
    int order[256], n = order_of(s_match, order, 256), cant = -1;
    for (int k = 0; k < n; k++) {
        int i = order[k];
        st_stage_t st;
        st_data_stage(i, &st);
        if (st.state == ST_STATE_CANT) {
            cant = cant < 0 ? i : cant;
        } else if (st.state != ST_STATE_SENT && st.state != ST_STATE_ON && st.state != ST_STATE_AGAIN) {
            return i;
        }
    }
    return cant >= 0 ? cant : n > 0 ? order[0] : 0;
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

static void (*s_on_change)(bool replaced);
static bool save(void);
static const char *s_by = "screen";     /* who changed the record, for the agent's events */

void st_data_on_change(void (*cb)(bool replaced)) {
    s_on_change = cb;
}

void st_data_tell(bool replaced) {
    if (s_on_change) {
        s_on_change(replaced);
    }
}

/* The match in use, kept aside while another is borrowed */
static struct {
    bool held;
    match_t *match;
    char name[96];
    int waiting, landed;
    cJSON *plan;
} s_aside;

bool st_data_borrow(const char *name, char *problem, int len) {
    if (s_aside.held) {
        st_copy(problem, len, "a match is borrowed already");
        return false;
    }
    s_aside.match = s_match;
    st_copy(s_aside.name, sizeof s_aside.name, s_name);
    s_aside.waiting = s_waiting;
    s_aside.landed = s_landed;
    s_aside.plan = s_plan;
    s_match = NULL;                     /* so the load below lets go of nothing */
    s_plan = NULL;
    s_borrowing = true;
    const bool read = st_data_load(name, problem, len);
    s_borrowing = false;
    if (!read) {
        s_match = s_aside.match;
        s_plan = s_aside.plan;
        return false;
    }
    s_aside.held = true;
    return true;
}

void st_data_give_back(void) {
    if (!s_aside.held) {
        return;
    }
    match_free(s_match);
    cJSON_Delete(s_plan);
    s_match = s_aside.match;
    st_copy(s_name, sizeof s_name, s_aside.name);
    s_waiting = s_aside.waiting;
    s_landed = s_aside.landed;
    s_plan = s_aside.plan;
    s_aside.held = false;
}

void st_data_unload(void) {
    st_platform_rifle_offer(NULL);
    match_free(s_match);
    s_match = NULL;
    s_name[0] = 0;
    cJSON_Delete(s_plan);
    s_plan = NULL;
    s_waiting = s_landed = -1;
}

static bool offer_of(int stage, st_offer_t *o);

bool st_data_send(int stage) {
    st_offer_t o;
    if (!s_match || stage < 0 || stage >= s_match->n_stages || !offer_of(stage, &o) || !st_platform_rifle_offer(&o)) {
        return false;
    }
    s_waiting = stage;                  /* the rifle holds one stage: a new offer replaces the last */
    const st_wind_t w = st_data_wind();
    cJSON *wind = cJSON_CreateObject();                     /* the wind its holds are for: it may move before the Pull */
    cJSON_AddNumberToObject(wind, "speed_ms", w.speed_ms);
    cJSON_AddNumberToObject(wind, "gust_ms", w.gust_ms);
    cJSON_AddNumberToObject(wind, "from_deg", w.from_deg);
    cJSON_DeleteItemFromObjectCaseSensitive(s_plan, "offered_wind");
    cJSON_AddItemToObject(s_plan, "offered_wind", wind);
    cJSON_DeleteItemFromObjectCaseSensitive(s_plan, "offered");
    cJSON_AddStringToObject(s_plan, "offered", s_match->stages[stage].id);
    return save();
}

int st_data_waiting(void) {
    return s_waiting;
}

int st_data_landed(void) {
    int l = s_landed;
    s_landed = -1;
    return l;
}

void st_data_pulled(void) {
    if (!s_match || s_waiting < 0) {
        st_platform_set_setting("rifle_has", "");           /* another match's, offered before a restart */
        return;
    }
    char at[20];
    stamp(at);
    st_platform_set_setting("rifle_has", s_name);
    cJSON *stages = child(s_plan, "stages");
    for (int i = 0; i < s_match->n_stages; i++) {           /* the rifle holds one stage */
        cJSON *r = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(stages, s_match->stages[i].id),
                                                    "record");
        if (r) {
            cJSON_DeleteItemFromObjectCaseSensitive(r, "on_rifle");
            cJSON_AddFalseToObject(r, "on_rifle");
        }
    }
    cJSON *ps = child(stages, s_match->stages[s_waiting].id);
    cJSON *record = child(ps, "record");
    cJSON *sent = cJSON_GetObjectItemCaseSensitive(record, "sent");
    if (!cJSON_IsArray(sent)) {
        cJSON_DeleteItemFromObjectCaseSensitive(record, "sent");
        sent = cJSON_AddArrayToObject(record, "sent");
    }
    cJSON *one = cJSON_CreateObject();
    if (at[0]) {
        cJSON_AddStringToObject(one, "at", at);
    }
    cJSON *wind = cJSON_DetachItemFromObjectCaseSensitive(s_plan, "offered_wind");
    if (!wind) {                                            /* offered by a version that did not keep it */
        const st_wind_t w = st_data_wind();
        wind = cJSON_CreateObject();
        cJSON_AddNumberToObject(wind, "speed_ms", w.speed_ms);
        cJSON_AddNumberToObject(wind, "gust_ms", w.gust_ms);
        cJSON_AddNumberToObject(wind, "from_deg", w.from_deg);
    }
    cJSON_AddItemToObject(one, "wind", wind);
    cJSON_AddItemToArray(sent, one);
    cJSON_DeleteItemFromObjectCaseSensitive(record, "touched");
    cJSON_DeleteItemFromObjectCaseSensitive(record, "on_rifle");
    cJSON_AddTrueToObject(record, "on_rifle");
    const cJSON *change = cJSON_GetObjectItemCaseSensitive(ps, "changed");
    double change_n = num(change, "n", -1);
    if (change_n >= 0) {                                    /* the change goes with it */
        set_num(record, "sent_change", change_n);
    }
    cJSON_DeleteItemFromObjectCaseSensitive(s_plan, "offered");
    s_by = "station";                   /* the rifle's Pull */
    save();
    s_by = "screen";
    s_landed = s_waiting;
    s_waiting = -1;
    st_data_tell(false);
}

void st_data_on_rifle(bool on) {
    char has[96];
    if (st_platform_setting("rifle_has", has, sizeof has) && (!s_match || strcmp(has, s_name) != 0)) {
        if (!on) {                              /* another match's stage left the rifle's card */
            st_platform_set_setting("rifle_has", "");
        }
        return;
    }
    if (!s_match) {
        return;
    }
    const cJSON *left = cJSON_GetObjectItemCaseSensitive(s_plan, "left_rifle");
    bool changed = false;
    for (int i = 0; i < s_match->n_stages; i++) {
        const char *id = s_match->stages[i].id;
        cJSON *r = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(
            cJSON_GetObjectItemCaseSensitive(s_plan, "stages"), id), "record");
        const bool is = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "on_rifle"));
        const bool now = on ? is || (cJSON_IsString(left) && strcmp(left->valuestring, id) == 0) : false;
        if (!r || is == now) {
            continue;
        }
        cJSON_DeleteItemFromObjectCaseSensitive(r, "on_rifle");
        cJSON_AddBoolToObject(r, "on_rifle", now);
        cJSON_DeleteItemFromObjectCaseSensitive(s_plan, "left_rifle");
        left = NULL;
        if (!now) {
            cJSON_AddStringToObject(s_plan, "left_rifle", id);
        }
        changed = true;
        break;                                  /* the rifle holds one stage */
    }
    if (changed) {
        s_by = "station";
        save();
        s_by = "screen";
        st_data_tell(false);
    }
}

struct cJSON *st_data_beside(int stage, const char *key, bool make) {
    if (!st_data_has_stage(stage)) {
        return NULL;
    }
    const char *id = s_match->stages[stage].id;
    return make ? child(child(child(s_plan, "stages"), id), key)
                : cJSON_GetObjectItemCaseSensitive(plan_stage(id), key);
}

struct cJSON *st_data_record(void) {
    return s_match ? s_plan : NULL;
}

bool st_data_keep(void) {
    return s_match && save();
}

static bool save(void) {
    char path[256];
    file_of(path, sizeof path, s_name, "plan.json");
    char *text = cJSON_Print(s_plan);
    bool ok = text && st_card_write(path, text, strlen(text));
    cJSON_free(text);
    if (ok) {
        st_api_event("record_changed", s_by, s_name, NULL);
    }
    return ok;
}

bool st_data_set_range(int stage, const char *target, double value, bool yards) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return false;
    }
    cJSON *a = added_target(stage, target);
    cJSON_DeleteItemFromObjectCaseSensitive(a, yards ? "range_m" : "range_yd");
    set_num(a, yards ? "range_yd" : "range_m", value);
    st_data_touched(stage);
    return save();
}

void st_data_forget_target(int stage, const char *target) {
    cJSON *ps = child(child(s_plan, "stages"), s_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(child(child(ps, "added"), "targets"), target);
    save();
}

void st_data_touched(int stage) {
    cJSON *record = cJSON_GetObjectItemCaseSensitive(
        cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(s_plan, "stages"), s_match->stages[stage].id),
        "record");
    if (cJSON_GetObjectItemCaseSensitive(record, "sent") && !cJSON_GetObjectItemCaseSensitive(record, "touched")) {
        cJSON_AddTrueToObject(record, "touched");
    }
    if (s_waiting == stage && !st_data_send(stage)) {
        st_platform_rifle_offer(NULL);          /* it can't be told now: not the old one either */
        s_waiting = -1;
        cJSON_DeleteItemFromObjectCaseSensitive(s_plan, "offered");
    }
    save();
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
    st_data_touched(stage);
    return save();
}

/* ---- the matches on the card ------------------------------------------------------------------------------------- */

const char *st_data_in_use(void) {
    return s_match ? s_name : "";
}

/* "stage 9", "stages 9 and 12", "stages 3, 9 and 12" */
static void stage_list(char *out, size_t len, const char *const *ids, int n) {
    snprintf(out, len, "%s ", n == 1 ? "stage" : "stages");
    for (int i = 0; i < n; i++) {
        size_t at = strlen(out);
        snprintf(out + at, len - at, "%s%s", i == 0 ? "" : i == n - 1 ? " and " : ", ", ids[i]);
    }
}

static void content_checks(const match_t *m, st_summary_t *o);
static void file_checks(const match_t *m, st_summary_t *o);

static void summarise(const match_t *m, st_summary_t *o) {
    file_checks(m, o);
    if (o->problems > 0) {
        /* still count what it holds, for its line on the list */
        st_summary_t holds;
        memset(&holds, 0, sizeof holds);
        content_checks(m, &holds);
        o->stages = holds.stages;
        o->rounds = holds.rounds;
        o->targets = holds.targets;
        o->with_range = holds.with_range;
        return;
    }
    content_checks(m, o);
}

static void content_checks(const match_t *m, st_summary_t *o) {
    const char *no_range[64], *no_steps[64], *partial[64];
    int n_no_range = 0, n_no_steps = 0, n_partial = 0, with_size = 0, with_time = 0, with_rounds = 0;
    bool gives_none = true;             /* every stage lacking ranges lacks them all */
    double same_time = -1;
    bool one_time = true;
    o->stages = m->n_stages;
    for (int i = 0; i < m->n_stages; i++) {
        const match_stage_t *st = &m->stages[i];
        bool lacks = false, has = false;
        for (int k = 0; k < st->n_targets; k++) {
            const match_target_t *t = &st->targets[k];
            if (t->role == MATCH_ROLE_NO_SHOOT) {
                continue;
            }
            o->targets++;
            o->with_range += t->range.set;
            lacks |= !t->range.set;
            has |= t->range.set;
            bool sized = t->w_mm > 0;
            for (int q = 0; q < t->n_parts; q++) {
                sized |= t->parts[q].w_mm > 0;
            }
            with_size += sized;
        }
        if (lacks && n_no_range < 64) {
            no_range[n_no_range++] = st->id;
            gives_none &= !has;
        }
        if (st->n_steps == 0 && n_no_steps < 64) {
            no_steps[n_no_steps++] = st->id;
        } else if (!st->steps_complete && n_partial < 64) {
            partial[n_partial++] = st->id;
        }
        if (st->rounds >= 0) {
            o->rounds += st->rounds;
            with_rounds++;
        }
        if (st->time.has_s) {
            with_time++;
            one_time &= same_time < 0 || same_time == st->time.s;
            same_time = st->time.s;
        }
    }
    char list[64];
    st_check_t *c = o->checks;
    /* ranges: a target with none has no dope */
    if (o->with_range == o->targets) {
        snprintf(c->words, sizeof c->words, "Ranges for all %d targets", o->targets);
        c->ok = true;
        c->detail[0] = 0;
    } else {
        snprintf(c->words, sizeof c->words, "Ranges for %d of %d targets", o->with_range, o->targets);
        stage_list(list, sizeof list, no_range, n_no_range);
        snprintf(c->detail, sizeof c->detail, "%s %s", list,
                 gives_none ? (n_no_range == 1 ? "gives none" : "give none") : "lack some");
    }
    c++;
    /* the courses of fire */
    if (n_no_steps == 0) {
        snprintf(c->words, sizeof c->words, "Every course of fire");
        c->ok = true;
        c->detail[0] = 0;
        if (n_partial > 0) {
            stage_list(list, sizeof list, partial, n_partial);
            snprintf(c->detail, sizeof c->detail, "but %s in part", list);
        }
    } else {
        snprintf(c->words, sizeof c->words, "Courses of fire for %d of %d stages", m->n_stages - n_no_steps,
                 m->n_stages);
        stage_list(list, sizeof list, no_steps, n_no_steps);
        snprintf(c->detail, sizeof c->detail, "%s: only the brief", list);
    }
    c++;
    /* plate sizes: a plate with none has no width in mil */
    if (with_size == o->targets) {
        snprintf(c->words, sizeof c->words, "Plate sizes for every target");
        c->ok = true;
        c->detail[0] = 0;
    } else {
        snprintf(c->words, sizeof c->words, "Plate sizes for %d of %d", with_size, o->targets);
        snprintf(c->detail, sizeof c->detail, "the others have no size");
    }
    c++;
    /* times and round counts */
    if (with_time == m->n_stages && with_rounds == m->n_stages) {
        snprintf(c->words, sizeof c->words, "Times and round counts");
        c->ok = true;
        if (one_time && same_time >= 0) {
            snprintf(c->detail, sizeof c->detail, "%g s each, %d rounds", same_time, o->rounds);
        } else {
            snprintf(c->detail, sizeof c->detail, "%d rounds", o->rounds);
        }
    } else {
        snprintf(c->words, sizeof c->words, "Times for %d, round counts for %d of %d stages", with_time, with_rounds,
                 m->n_stages);
        snprintf(c->detail, sizeof c->detail, "as the matchbook gives them");
    }
    o->n_checks = 4;
    o->problems = 0;
}

static st_check_t *add_check(st_summary_t *o, bool ok, const char *words, const char *detail) {
    if (o->n_checks >= ST_CHECKS_MAX) {
        return NULL;
    }
    st_check_t *c = &o->checks[o->n_checks++];
    c->ok = ok;
    st_copy(c->words, sizeof c->words, words);
    st_copy(c->detail, sizeof c->detail, detail);
    return c;
}

/* What is wrong in the file itself, each kept where it is and said once (35.9): checks a stage at a time in the
 * file's order, then the numbering, then what this station does not know */
static void file_checks(const match_t *m, st_summary_t *o) {
    char words[96], detail[128];
    for (int i = 0; i < m->n_stages; i++) {
        const match_stage_t *st = &m->stages[i];
        /* more than the station takes (ST_TARGETS_MAX, ST_SHOTS_MAX): the rest is not shown, so it is counted */
        int targets = 0, shots = 0;
        for (int k = 0; k < st->n_targets; k++) {
            targets += st->targets[k].role != MATCH_ROLE_NO_SHOOT;
        }
        for (int k = 0; k < st->n_steps; k++) {
            shots += st->steps[k].n_engage;
        }
        if (targets > ST_TARGETS_MAX) {
            snprintf(words, sizeof words, "Stage %.8s: %d targets", st->id, targets);
            snprintf(detail, sizeof detail, "the station shows the first %d", ST_TARGETS_MAX);
            add_check(o, false, words, detail);
        }
        if (shots > ST_SHOTS_MAX) {
            snprintf(words, sizeof words, "Stage %.8s: %d shots", st->id, shots);
            snprintf(detail, sizeof detail, "the station shows the first %d", ST_SHOTS_MAX);
            add_check(o, false, words, detail);
        }
        if (st->no_id) {
            snprintf(detail, sizeof detail, "\"%.60s\": kept last", st->name ? st->name : "no name");
            add_check(o, false, "A stage with no number", detail);
            continue;
        }
        int shot = 0;
        bool said = false;
        for (int k = 0; k < st->n_steps && !said; k++) {
            for (int e = 0; e < st->steps[k].n_engage && !said; e++) {
                const char *id = st->steps[k].engage[e].target;
                shot++;
                if (id && !match_find_target(st, id)) {
                    snprintf(words, sizeof words, "Stage %.8s can't be planned", st->id);
                    snprintf(detail, sizeof detail, "shot %d names %.12s", shot, id);
                    add_check(o, false, words, detail);
                    said = true;
                }
            }
        }
        for (int k = 0; k < st->n_targets; k++) {
            const match_target_t *t = &st->targets[k];
            double r = t->range.set ? match_range_m(t->range) : 1;
            if (r < 1 || r > 3000) {
                snprintf(words, sizeof words, "Stage %.8s: %.12s at %g %s", st->id, t->id, t->range.value,
                         t->range.yards ? "yd" : "m");
                add_check(o, false, words, "kept as written, no holds");
            }
        }
    }
    /* the numbering */
    int order[256], n = order_of(m, order, 256), last = 0;
    bool in_order = true;
    for (int k = 0; k < n; k++) {
        in_order &= order[k] == k;
    }
    for (int k = 0; k + 1 < n; k++) {
        const match_stage_t *a = &m->stages[order[k]], *b = &m->stages[order[k + 1]];
        if (!a->no_id && !b->no_id && strcmp(a->id, b->id) == 0 && (k == 0 || strcmp(m->stages[order[k - 1]].id, a->id))) {
            int same = 2;
            while (k + same < n && strcmp(m->stages[order[k + same]].id, a->id) == 0) {
                same++;
            }
            snprintf(words, sizeof words, "%d stages numbered %.8s", same, a->id);
            add_check(o, false, words, same == 2 ? "both kept, in the file's order" : "all kept, in the file's order");
        }
    }
    char gaps[64] = "";
    for (int k = 0; k < n; k++) {
        double v = stage_number(&m->stages[order[k]]);
        if (v >= 1e17) {
            break;
        }
        for (int g = last + 1; g < (int)v && strlen(gaps) < sizeof gaps - 8; g++) {
            size_t at = strlen(gaps);
            snprintf(gaps + at, sizeof gaps - at, "%s%d", at ? ", " : "", g);
        }
        last = (int)v > last ? (int)v : last;
    }
    if (gaps[0]) {
        snprintf(words, sizeof words, "No stage %s", gaps);
        add_check(o, false, words, "the others kept as numbered");
    }
    if (!in_order) {
        add_check(o, true, "Stages put in order", "the file lists them out of order");
    }
    if (m->n_ignored > 0) {
        char list[128] = "";
        for (int k = 0; k < m->n_ignored && strlen(list) < 80; k++) {
            size_t at = strlen(list);
            snprintf(list + at, sizeof list - at, "%s%.60s", k ? ", " : "", m->ignored[k]);
        }
        snprintf(detail, sizeof detail, "%.90s: shown without them", list);
        add_check(o, false, "Things this station does not know", detail);
    }
    o->problems = o->n_checks;
}

/* Why a file can't be used, in plain words: what the reader found, and that nothing changed */
void st_data_refusal_words(const char *problem, char *out, size_t len) {
    int line;
    if (sscanf(problem, "line %d", &line) == 1) {
        snprintf(out, len, "Line %d: the file stops making sense there, so it can't be read. It may have been cut "
                 "short. Nothing on the station changed.", line);
    } else if (strncmp(problem, "not a match file", 16) == 0) {
        snprintf(out, len, "It is not a match file: it does not start with the match file's format. Nothing on the "
                 "station changed.");
    } else if (strncmp(problem, "format", 6) == 0) {
        snprintf(out, len, "It is written for another station (%.60s). Update the station, or write the file "
                 "again for this one. Nothing on the station changed.", problem + 7);
    } else {
        snprintf(out, len, "%.120s. Nothing on the station changed.", problem);
        out[0] = (char)toupper((unsigned char)out[0]);
    }
}

void st_data_checks(st_summary_t *out) {
    memset(out, 0, sizeof *out);
    if (s_match) {
        file_checks(s_match, out);
    }
}

static int newest(const void *a, const void *b) {
    const st_summary_t *x = a, *y = b;
    int c = strcmp(y->date, x->date);
    return c ? c : strcmp(x->name, y->name);
}

int st_data_matches(st_summary_t *out, int max) {
    char folder[256];
    snprintf(folder, sizeof folder, "%s/matches", st_platform_card());
    int n, kept = 0;
    char (*names)[64] = (char (*)[64])st_card_names(folder, NULL, 64, &n);
    for (int i = 0; i < n && kept < max; i++) {
        char path[400];
        size_t len;
        if (snprintf(path, sizeof path, "%s/%s/match.json", folder, names[i]) >= (int)sizeof path) {
            continue;                   /* a path too long to open */
        }
        char *text = st_card_read(path, &len);
        if (!text) {
            continue;
        }
        char why[MATCH_PROBLEM_LEN];
        match_t *m = match_read(text, len, why);
        free(text);
        st_summary_t *o = &out[kept++];
        memset(o, 0, sizeof *o);
        if (!m) {                       /* listed, and said why it can't be used (35.9) */
            o->refused = true;
            st_data_refusal_words(why, o->refusal, sizeof o->refusal);
            st_copy(o->name, sizeof o->name, names[i]);
            st_copy(o->folder, sizeof o->folder, names[i]);
            continue;
        }
        st_copy(o->name, sizeof o->name, m->name ? m->name : names[i]);
        st_copy(o->folder, sizeof o->folder, names[i]);
        st_copy(o->date, sizeof o->date, m->date ? m->date : "");
        summarise(m, o);
        match_free(m);
    }
    free(names);
    qsort(out, (size_t)kept, sizeof *out, newest);
    return kept;
}

/* ---- a stage changed at the match (35.7) ------------------------------------------------------------------------- */

const char *const st_reasons[ST_REASONS] = {"Target damaged", "Shortened for time", "Match director's call",
                                            "Other"};

int st_data_printed_shots(int stage, st_shot_t *out, int max) {
    return s_match && stage >= 0 && stage < s_match->n_stages ? st_data_shots_of(&s_match->stages[stage], out, max) : 0;
}

int st_data_shots_of(const match_stage_t *s, st_shot_t *out, int max) {
    int n = 0;
    for (int i = 0; i < s->n_steps; i++) {
        const match_step_t *step = &s->steps[i];
        const match_place_t *place = step->place ? match_find_place(s, step->place) : NULL;
        for (int k = 0; k < step->n_engage && n < max; k++) {
            st_shot_t *o = &out[n++];
            memset(o, 0, sizeof *o);
            if (place && place->label) {
                st_copy(o->label, sizeof o->label, place->label);
            } else {
                snprintf(o->label, sizeof o->label, "Shot %d", n);
            }
            st_copy(o->target, sizeof o->target, step->engage[k].target);
            o->rounds = step->engage[k].rounds > 0 ? step->engage[k].rounds : 1;
        }
    }
    return n;
}

int st_data_shots(int stage, st_shot_t *out, int max) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return 0;
    }
    const cJSON *change = cJSON_GetObjectItemCaseSensitive(plan_stage(s_match->stages[stage].id), "changed");
    const cJSON *shots = cJSON_GetObjectItemCaseSensitive(change, "shots");
    if (!cJSON_IsArray(shots)) {
        return st_data_printed_shots(stage, out, max);
    }
    int n = 0;
    const cJSON *sh;
    cJSON_ArrayForEach(sh, shots) {
        if (n >= max) {
            break;
        }
        st_shot_t *o = &out[n++];
        memset(o, 0, sizeof *o);
        const cJSON *v;
        if (cJSON_IsString(v = cJSON_GetObjectItemCaseSensitive(sh, "label"))) {
            st_copy(o->label, sizeof o->label, v->valuestring);
        }
        if (cJSON_IsString(v = cJSON_GetObjectItemCaseSensitive(sh, "target"))) {
            st_copy(o->target, sizeof o->target, v->valuestring);
        }
        if (cJSON_IsString(v = cJSON_GetObjectItemCaseSensitive(sh, "was"))) {
            st_copy(o->was, sizeof o->was, v->valuestring);
        }
        o->rounds = (int)num(sh, "rounds", 1);
    }
    return n;
}

/* The change in words: "T5 damaged: pulled, its two rounds on T4." */
static void change_words(char *out, size_t len, const char *const *pulled, int n_pulled, const st_shot_t *shots,
                         int n_shots, int reason) {
    static const char *const COUNT[] = {"no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine"};
    out[0] = 0;
    for (int i = 0; i < n_pulled; i++) {
        int rounds = 0;
        const char *on = NULL;
        for (int k = 0; k < n_shots; k++) {
            if (strcmp(shots[k].was, pulled[i]) == 0) {
                rounds += shots[k].rounds;
                on = shots[k].target;
            }
        }
        size_t at = strlen(out);
        char moved[48] = "";
        if (on) {
            snprintf(moved, sizeof moved, ", its %s round%s on %s", rounds < 10 ? COUNT[rounds] : "the",
                     rounds == 1 ? "" : "s", on);
        }
        snprintf(out + at, len - at, "%s%s %s: pulled%s.", at ? " " : "", pulled[i],
                 reason == 0 ? "damaged" : "out", moved);
    }
    if (!out[0]) {
        snprintf(out, len, "%s: the shot order changed.", st_reasons[reason]);
    }
}

bool st_data_set_change(int stage, const char *const *pulled, int n_pulled, const st_shot_t *shots, int n_shots,
                        int reason) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return false;
    }
    cJSON *ps = child(child(s_plan, "stages"), s_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
    cJSON *c = cJSON_AddObjectToObject(ps, "changed");
    char now[20], note[128];
    stamp(now);
    double n = num(s_plan, "changes", 0) + 1;              /* each change its own number, for the record's Pull */
    set_num(s_plan, "changes", n);
    cJSON_AddNumberToObject(c, "n", n);
    if (now[0]) {
        cJSON_AddStringToObject(c, "at", now);
    }
    cJSON_AddStringToObject(c, "reason", st_reasons[reason]);
    cJSON *p = cJSON_AddArrayToObject(c, "pulled");
    for (int i = 0; i < n_pulled; i++) {
        cJSON_AddItemToArray(p, cJSON_CreateString(pulled[i]));
    }
    cJSON *list = cJSON_AddArrayToObject(c, "shots");
    for (int i = 0; i < n_shots; i++) {
        cJSON *sh = cJSON_CreateObject();
        cJSON_AddStringToObject(sh, "label", shots[i].label);
        cJSON_AddStringToObject(sh, "target", shots[i].target);
        cJSON_AddNumberToObject(sh, "rounds", shots[i].rounds);
        if (shots[i].was[0]) {
            cJSON_AddStringToObject(sh, "was", shots[i].was);
        }
        cJSON_AddItemToArray(list, sh);
    }
    change_words(note, sizeof note, pulled, n_pulled, shots, n_shots, reason);
    cJSON_AddStringToObject(c, "note", note);
    return save();
}

bool st_data_clear_change(int stage) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return false;
    }
    cJSON *ps = child(child(s_plan, "stages"), s_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
    return save();
}

bool st_data_to_decide(int stage) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return false;
    }
    const cJSON *change = cJSON_GetObjectItemCaseSensitive(plan_stage(s_match->stages[stage].id), "changed");
    return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(change, "to_decide"));
}

/* "a • b", or the one there is */
static void joined(char *out, size_t len, const char *a, const char *b) {
    snprintf(out, len, "%s%s%s", a, a[0] && b[0] ? " \xe2\x80\xa2 " : "", b);
}

static const char *words_of(const cJSON *o, const char *key) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) ? v->valuestring : "";
}

void st_data_decide_words(int stage, char *mine, size_t mine_len, char *new_file, size_t new_len) {
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(plan_stage(s_match->stages[stage].id), "changed");
    const cJSON *e = cJSON_GetObjectItemCaseSensitive(c, "edition");       /* st_api.c's, as the new file came */
    char at[8], by[64] = "", what[176];
    time_of(cJSON_GetObjectItemCaseSensitive(c, "at"), at, sizeof at);
    joined(mine, mine_len, at, words_of(c, "note"));
    time_of(cJSON_GetObjectItemCaseSensitive(e, "at"), at, sizeof at);
    if (words_of(e, "by")[0]) {
        snprintf(by, sizeof by, "put on by %s", words_of(e, "by"));
    }
    joined(what, sizeof what, by, words_of(e, "note"));
    joined(new_file, new_len, at, what);
}

int st_data_new_shots(int stage, st_shot_t *out, int max) {
    int n = st_data_printed_shots(stage, out, max);
    const cJSON *first = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(
        cJSON_GetObjectItemCaseSensitive(plan_stage(s_match->stages[stage].id), "changed"), "edition"), "first");
    for (int k = 0; k < n; k++) {
        const char *was = words_of(cJSON_GetArrayItem(first, k), "target");
        if (was[0] && strcmp(was, out[k].target) != 0) {
            st_copy(out[k].was, sizeof out[k].was, was);
        }
    }
    return n;
}

bool st_data_decide(int stage, bool keep) {
    if (!st_data_to_decide(stage)) {
        return false;
    }
    const char *id = s_match->stages[stage].id;
    cJSON *ps = child(child(s_plan, "stages"), id);
    if (keep) {
        cJSON *c = cJSON_GetObjectItemCaseSensitive(ps, "changed");
        cJSON_DeleteItemFromObjectCaseSensitive(c, "to_decide");
        cJSON_DeleteItemFromObjectCaseSensitive(c, "edition");
    } else {
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
    }
    bool ok = save();
    st_api_event(keep ? "change_kept" : "change_dropped", "screen", s_name, id);
    return ok;
}

/* ---- how to shoot (35.10) ----------------------------------------------------------------------------------------- */

const char *const st_way_names[ST_WAYS] = {"Dial each target", "Dial once, then hold", "Hold everything"};
static const char *const WAY_KEYS[ST_WAYS] = {"each", "once", "hold"};

const char *st_data_notes(int stage) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return "";
    }
    const cJSON *notes = cJSON_GetObjectItemCaseSensitive(plan_stage(s_match->stages[stage].id), "shooter_notes");
    return cJSON_IsString(notes) ? notes->valuestring : "";
}

bool st_data_set_notes(int stage, const char *words) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return false;
    }
    if (strcmp(words, st_data_notes(stage)) == 0) {
        return true;
    }
    cJSON *ps = child(child(s_plan, "stages"), s_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "shooter_notes");
    if (words[0]) {
        cJSON_AddStringToObject(ps, "shooter_notes", words);
    }
    return save();
}

st_way_t st_data_plan(int stage, bool *dial, int max) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return ST_WAY_NONE;
    }
    const cJSON *plan = cJSON_GetObjectItemCaseSensitive(plan_stage(s_match->stages[stage].id), "plan");
    const cJSON *way = cJSON_GetObjectItemCaseSensitive(plan, "way");
    st_way_t w = ST_WAY_NONE;
    for (int i = 0; i < ST_WAYS && cJSON_IsString(way); i++) {
        w = strcmp(way->valuestring, WAY_KEYS[i]) == 0 ? (st_way_t)i : w;
    }
    const cJSON *d = cJSON_GetObjectItemCaseSensitive(plan, "dial");
    for (int i = 0; i < max; i++) {
        dial[i] = cJSON_IsTrue(cJSON_GetArrayItem(d, i));
    }
    return w;
}

bool st_data_set_plan(int stage, st_way_t way, const bool *dial, int n) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages || way < 0 || way >= ST_WAYS) {
        return false;
    }
    cJSON *ps = child(child(s_plan, "stages"), s_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "plan");
    cJSON *plan = cJSON_AddObjectToObject(ps, "plan");
    cJSON_AddStringToObject(plan, "way", WAY_KEYS[way]);
    cJSON *d = cJSON_AddArrayToObject(plan, "dial");
    for (int i = 0; i < n; i++) {
        cJSON_AddItemToArray(d, cJSON_CreateBool(dial[i]));
    }
    return save();
}

/* The row of the rifle's card a hold takes: the one of the same hold before it, else the next. As shown, to a tenth */
static int row_for(char keys[][24], int *used, int max, double drop, const st_hold_t *h, char key[24]) {
    char wind[8], gust[8];
    st_data_hold_words(h->right, h->wind, wind, sizeof wind);
    st_data_gust_words(h, gust, sizeof gust);
    snprintf(key, 24, "%.1f %s %s", drop, wind, gust);
    for (int k = 0; k < *used; k++) {
        if (strcmp(keys[k], key) == 0) {
            return k;
        }
    }
    if (*used >= max) {
        return -1;
    }
    memcpy(keys[*used], key, 24);
    return (*used)++;
}

static bool dope_of(const st_stage_t *st, int i, const st_wind_t *w, st_hold_t *out) {
    const st_target_t *t = &st->t[i];
    return w->known && t->range.set && !t->pulled && !t->bad_range &&
           st_holds_for(match_range_m(t->range), t->inclination_deg, w->speed_ms, w->gust_ms,
                        w->from_deg - st_data_line(st, i, NULL), out);
}

int st_data_steps(int stage, const bool *dial, st_step_t *out, int max, int *rows) {
    st_shot_t shots[ST_SHOTS_MAX];
    char keys[ST_SHOTS_MAX][24];
    st_stage_t st;
    int used = 0, n = st_data_shots(stage, shots, max < ST_SHOTS_MAX ? max : ST_SHOTS_MAX);
    st_data_stage(stage, &st);
    const st_wind_t w = st_data_wind();
    double turret = 0;                          /* it stays where it was last dialled */
    for (int i = 0; i < n; i++) {
        st_step_t *s = &out[i];
        memset(s, 0, sizeof *s);
        s->shot = shots[i];
        s->row = -1;
        for (int k = 0; k < st.n; k++) {
            if (strcmp(st.t[k].t->id, shots[i].target) == 0 && st.t[k].range.set) {
                s->range_m = match_range_m(st.t[k].range);
                s->known = dope_of(&st, k, &w, &s->dope);
            }
        }
        const double drop = s->known ? round(s->dope.drop * 10) / 10 : 0;
        turret = dial[i] ? drop : turret;
        s->turret = turret;
        s->hold = round((drop - turret) * 10) / 10 + 0.0;      /* never "-0.0" */
        if (s->known) {
            char key[24];
            s->row = row_for(keys, &used, ST_SHOTS_MAX, s->hold, &s->dope, key);
        }
    }
    if (rows) {
        *rows = used;
    }
    return n;
}

/* The stage's steps as its plan has them; 0 without a plan */
static int planned(int stage, st_step_t *steps, int *rows) {
    bool dial[ST_SHOTS_MAX];
    return st_data_plan(stage, dial, ST_SHOTS_MAX) == ST_WAY_NONE ? 0 : st_data_steps(stage, dial, steps, ST_SHOTS_MAX, rows);
}

int st_data_rows(const st_stage_t *st, st_row_t *rows) {
    static ST_LARGE st_step_t steps[ST_SHOTS_MAX];       /* the screens' task */
    char keys[ST_TARGETS_MAX][24];
    const st_wind_t w = st_data_wind();
    const bool each = strcmp(s_name, ST_OWN_DOPE) == 0;     /* the dope card: a row a range, also where two hold the same */
    int used = 0, in_plan = 0;
    const int n = planned((int)(st->s - s_match->stages), steps, &in_plan);
    for (int i = 0; i < st->n; i++) {
        st_row_t *r = &rows[i];
        memset(r, 0, sizeof *r);
        r->has = dope_of(st, i, &w, &r->h);
        if (!r->has) {
            continue;
        }
        int row = row_for(keys, &used, ST_TARGETS_MAX, r->h.drop, &r->h, r->key);
        if (each) {
            row = used = i + 1;
            row--;
        }
        if (n > 0) {                            /* with a plan, the row its first shot reads; none when it has no shot */
            row = -1;
            for (int k = 0; k < n && row < 0; k++) {
                row = strcmp(steps[k].shot.target, st->t[i].t->id) == 0 ? steps[k].row : -1;
            }
        }
        r->letter = row < 0 ? 0 : (char)('A' + row);
    }
    return n > 0 ? in_plan : used;
}

void st_data_row_name(char letter, char out[4]) {
    if (!letter) {
        out[0] = 0;
    } else if (st_platform_rifle_card().letters) {
        out[0] = letter;
        out[1] = 0;
    } else {
        snprintf(out, 4, "%d", (letter - 'A' + 1) % 100);
    }
}

/* What Send gives the rifle: each row of its card once, in their order; with a plan the plan's numbers (the owner,
 * 2026-12-17), else the dope. False when they don't fit, or there are none */
static bool offer_of(int stage, st_offer_t *o) {
    static ST_LARGE st_stage_t st;
    static ST_LARGE st_row_t rows[ST_TARGETS_MAX];
    static ST_LARGE st_step_t steps[ST_SHOTS_MAX];
    st_data_stage(stage, &st);
    int count = st_data_rows(&st, rows);
    const int n = planned(stage, steps, NULL);
    memset(o, 0, sizeof *o);
    if (count < 1 || count > ST_OFFER_ROWS_MAX) {
        return false;
    }
    for (int i = (n > 0 ? n : st.n) - 1; i >= 0; i--) {     /* from the last, so a shared row has its first's range */
        const int row = n > 0 ? steps[i].row : rows[i].letter - 'A';
        const st_hold_t *h = n > 0 ? &steps[i].dope : &rows[i].h;
        if (row < 0 || row >= count) {
            continue;
        }
        o->rows[row] = (st_offer_row_t){
            .range_m = n > 0 ? steps[i].range_m : match_range_m(st.t[i].range), .up_mil = n > 0 ? steps[i].hold : h->drop,
            .right_mil = h->right ? h->wind : -h->wind, .gust_right_mil = h->gust_right ? h->gust : -h->gust};
    }
    o->n_rows = count;
    const match_stage_t *s = st.s;
    char *end;
    const long number = strtol(s->id, &end, 10);
    o->number = !s->no_id && end != s->id && *end == 0 && number >= 0 && number < 1000 ? (int)number : -1;
    st_copy(o->match, sizeof o->match, s_match->name ? s_match->name : "");
    if (st_data_own()) {                        /* "Practice": its name, and no stage's number */
        o->number = -1;
        o->match[0] = 0;
        st_copy(o->name, sizeof o->name, s_match->name);
    } else if (o->number < 0 && !s->no_id) {           /* "3A": the rifle has no number for it, so it is in the name */
        snprintf(o->name, sizeof o->name, "Stage %.12s%s%.32s", s->id, s->name && s->name[0] ? ", " : "", s->name ? s->name : "");
    } else {
        st_copy(o->name, sizeof o->name, s->name ? s->name : "");
    }
    o->time_s = s->time.has_s && s->time.s >= 1 ? (int)lround(s->time.s) : -1;
    return true;
}

void st_data_hold_words(bool right, double mil, char *out, size_t len) {
    snprintf(out, len, "%c%.1f", right ? 'R' : 'L', mil);
}

void st_data_gust_words(const st_hold_t *h, char *out, size_t len) {
    if (h->gust_right != h->right) {
        st_data_hold_words(h->gust_right, h->gust, out, len);
    } else {
        snprintf(out, len, "%.1f", h->gust);
    }
}

void st_data_range_words(match_range_t r, bool plain, char *out, size_t len) {
    if (!r.set) {
        snprintf(out, len, "?");
    } else {
        snprintf(out, len, "%s%g %s", !r.approx ? "" : plain ? "~" : "\xe2\x89\x88", r.value, r.yards ? "yd" : "m");
    }
}
