#include "st_data_parts.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_aim.h"
#include "st_api.h"
#include "st_card.h"
#include "st_holds.h"
#include "st_plan.h"
#include "st_platform.h"

match_t *data_match;
char data_name[96];
cJSON *data_plan;
static int s_waiting = -1, s_landed = -1;  /* the stage offered to the rifle (plan.json "offered"); the one that
                                             * just landed */
static bool s_borrowing;            /* a match read for the agent, not put in use (st_data_borrow) */
static bool s_unread;                   /* its record is on the card and could not be read: nothing is written over it */
static bool s_unsaved;                  /* a change the card did not take, until the shooter is told */

bool st_data_dope(void) {
    return data_match && strcmp(data_name, ST_OWN_DOPE) == 0;
}

bool st_data_own(void) {
    return data_match && (data_match->by_hand || st_data_dope());
}

st_wind_t st_data_wind(void) {
    const cJSON *card = st_data_dope() ? cJSON_GetObjectItemCaseSensitive(data_match->json, "card") : NULL;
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
    if (!st_platform_setting("rifle_has", has, sizeof has) || strcmp(has, data_name) == 0) {
        return;
    }
    cJSON *ps;
    cJSON_ArrayForEach(ps, cJSON_GetObjectItemCaseSensitive(data_plan, "stages")) {
        cJSON *r = cJSON_GetObjectItemCaseSensitive(ps, "record");
        if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "on_rifle"))) {
            cJSON_ReplaceItemInObjectCaseSensitive(r, "on_rifle", cJSON_CreateFalse());
        }
    }
    cJSON_DeleteItemFromObjectCaseSensitive(data_plan, "left_rifle");
}

bool st_data_load(const char *name, char *problem, int len) {
    char path[256];
    size_t n;
    st_plan_path(path, sizeof path, name, "match.json");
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
    if (!s_borrowing && data_name[0] && strcmp(data_name, name) != 0) {
        st_platform_rifle_offer(NULL);          /* another match in use: the last one's stage is not the rifle's to pull */
    }
    match_free(data_match);
    data_match = m;
    st_copy(data_name, sizeof data_name, name);
    cJSON_Delete(data_plan);
    data_plan = st_plan_read(name);
    s_unread = !data_plan;
    if (s_unread) {
        data_plan = cJSON_CreateObject();
    }
    on_rifle_checked();
    /* a stage sent waits on the station until the rifle's Pull, across a restart (ADR-035 step 6) */
    s_waiting = s_landed = -1;
    const cJSON *offered = cJSON_GetObjectItemCaseSensitive(data_plan, "offered");
    for (int i = 0; i < m->n_stages && cJSON_IsString(offered); i++) {
        s_waiting = strcmp(m->stages[i].id, offered->valuestring) == 0 ? i : s_waiting;
    }
    return true;
}

bool st_data_use(const char *name, char *problem, int len) {
    if (!st_data_load(name, problem, len)) {
        return false;
    }
    st_platform_set_setting("match", name);
    st_api_event("match_in_use", "screen", name, NULL);
    return true;
}

const match_t *st_data_match(void) {
    return data_match;
}

const cJSON *data_plan_stage(const char *id) {
    return cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(data_plan, "stages"), id);
}

double data_num(const cJSON *o, const char *key, double fallback) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? v->valuedouble : fallback;
}

void data_stamp(char out[20]) {
    char date[11], clock[8];
    st_platform_date(date);
    st_platform_clock(clock);
    if (date[0] && clock[0]) {
        snprintf(out, 20, "%sT%s", date, clock);
    } else {
        out[0] = 0;
    }
}

void data_time_of(const cJSON *at, char *out, size_t len) {
    const char *t = cJSON_IsString(at) ? strchr(at->valuestring, 'T') : NULL;
    st_copy(out, len, t ? t + 1 : "");
}

double st_data_line(const st_stage_t *st, int i, bool *known) {
    const int ref = st_aim_reference(st);
    bool k = true;
    double line = 0;
    if (i >= 0 && i < st->n && st->t[i].has_bearing) {
        line = st->t[i].bearing_deg;
    } else if (ref >= 0) {
        line = st->t[ref].bearing_deg;
    } else if (st->wind.has_line) {
        line = st->wind.line_deg;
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
    return data_match && i >= 0 && i < data_match->n_stages;
}

void st_data_stage(int i, st_stage_t *out) {
    memset(out, 0, sizeof *out);
    if (!st_data_has_stage(i)) {
        return;
    }
    const match_stage_t *s = &data_match->stages[i];
    out->s = s;
    const cJSON *ps = data_plan_stage(s->id);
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
            double m = data_num(a, "range_m", -1), yd = data_num(a, "range_yd", -1);
            if (m > 0 || yd > 0) {
                o->range = (match_range_t){.set = true, .value = m > 0 ? m : yd, .yards = m <= 0};
                o->found = true;
            }
            double b = data_num(a, "bearing_deg", -1);
            if (b >= 0) {
                o->has_bearing = true;
                o->bearing_deg = b;
                o->aimed = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(a, "aimed"));
                o->inclination_deg = o->aimed ? data_num(a, "inclination_deg", 0) : 0;
            }
        }
        if (o->range.set) {
            double m = match_range_m(o->range);
            o->bad_range = m < 1 || m > 3000;
        }
    }
    const cJSON *north = cJSON_GetObjectItemCaseSensitive(ps, "north");
    if (st_aim_reference(out) >= 0) {
        out->north = cJSON_IsString(north);
        st_copy(out->north_how, sizeof out->north_how, out->north ? north->valuestring : "");
    } else {
        const st_north_t n = st_platform_north();
        out->north = n.set;
        st_copy(out->north_how, sizeof out->north_how, n.set ? n.how : "");
    }
    out->wind = st_aim_wind_for(out, st_data_wind());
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
        data_time_of(cJSON_GetObjectItemCaseSensitive(change, "at"), out->changed_at, sizeof out->changed_at);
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
        data_time_of(cJSON_GetObjectItemCaseSensitive(last, "at"), out->sent_at, sizeof out->sent_at);
        const cJSON *w = cJSON_GetObjectItemCaseSensitive(last, "wind");
        out->sent_wind_ms = data_num(w, "speed_ms", 0);
        out->sent_gust_ms = data_num(w, "gust_ms", 0);
        out->sent_from_deg = data_num(w, "from_deg", 0);
        const cJSON *line = cJSON_GetObjectItemCaseSensitive(w, "line_deg");
        if (cJSON_IsNumber(line)) {         /* the same side of the reference's line, wherever that is counted from now */
            out->sent_from_deg += st_data_line(out, -1, NULL) - line->valuedouble;
        }
    }
    bool on_rifle = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(record, "on_rifle"));
    /* a change is known by its number (plan.json "changes" counts them), never by its time: the rifle has it when the
     * Pull took that number */
    double change_n = data_num(change, "n", -1), sent_change = data_num(record, "sent_change", -2);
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
        const st_wind_t w = out->wind;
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

double data_stage_number(const match_stage_t *st) {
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
    double nx = data_stage_number(&s_sorting->stages[x]), ny = data_stage_number(&s_sorting->stages[y]);
    return nx < ny ? -1 : nx > ny ? 1 : x - y;  /* two with one number: in the file's order */
}

int data_order_of(const match_t *m, int *out, int max) {
    int n = m->n_stages < max ? m->n_stages : max;
    for (int i = 0; i < n; i++) {
        out[i] = i;
    }
    s_sorting = m;
    qsort(out, (size_t)n, sizeof *out, by_number);
    return n;
}

int st_data_order(int *out, int max) {
    return data_match ? data_order_of(data_match, out, max) : 0;
}

int st_data_next(void) {
    if (!data_match) {
        return -1;
    }
    int order[256], n = data_order_of(data_match, order, 256), cant = -1;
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

cJSON *data_child(cJSON *o, const char *key) {
    cJSON *c = cJSON_GetObjectItemCaseSensitive(o, key);
    return c ? c : cJSON_AddObjectToObject(o, key);
}

void data_set_num(cJSON *o, const char *key, double v) {
    cJSON_DeleteItemFromObjectCaseSensitive(o, key);
    cJSON_AddNumberToObject(o, key, v);
}

static cJSON *added_target(int stage, const char *target) {
    cJSON *ps = data_child(data_child(data_plan, "stages"), data_match->stages[stage].id);
    return data_child(data_child(data_child(ps, "added"), "targets"), target);
}

static void (*s_on_change)(bool replaced);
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
    bool unread;
} s_aside;

bool st_data_borrow(const char *name, char *problem, int len) {
    if (s_aside.held) {
        st_copy(problem, len, "a match is borrowed already");
        return false;
    }
    s_aside.match = data_match;
    st_copy(s_aside.name, sizeof s_aside.name, data_name);
    s_aside.waiting = s_waiting;
    s_aside.landed = s_landed;
    s_aside.plan = data_plan;
    s_aside.unread = s_unread;
    data_match = NULL;                     /* so the load below lets go of nothing */
    data_plan = NULL;
    s_borrowing = true;
    const bool read = st_data_load(name, problem, len);
    s_borrowing = false;
    if (!read) {
        data_match = s_aside.match;
        data_plan = s_aside.plan;
        return false;
    }
    s_aside.held = true;
    return true;
}

void st_data_give_back(void) {
    if (!s_aside.held) {
        return;
    }
    match_free(data_match);
    cJSON_Delete(data_plan);
    data_match = s_aside.match;
    st_copy(data_name, sizeof data_name, s_aside.name);
    s_waiting = s_aside.waiting;
    s_landed = s_aside.landed;
    data_plan = s_aside.plan;
    s_unread = s_aside.unread;
    s_aside.held = false;
}

void st_data_unload(void) {
    st_platform_rifle_offer(NULL);
    match_free(data_match);
    data_match = NULL;
    data_name[0] = 0;
    cJSON_Delete(data_plan);
    data_plan = NULL;
    s_waiting = s_landed = -1;
}

/* The wind a stage goes to the rifle with, and its line then: what tells its side when the directions turn after */
static cJSON *sent_wind(int stage) {
    static ST_LARGE st_stage_t st;              /* the screens' task */
    st_data_stage(stage, &st);
    cJSON *wind = cJSON_CreateObject();
    cJSON_AddNumberToObject(wind, "speed_ms", st.wind.speed_ms);
    cJSON_AddNumberToObject(wind, "gust_ms", st.wind.gust_ms);
    cJSON_AddNumberToObject(wind, "from_deg", st.wind.from_deg);
    cJSON_AddNumberToObject(wind, "line_deg", st_data_line(&st, -1, NULL));
    return wind;
}

bool st_data_send(int stage) {
    st_offer_t o;
    if (!data_match || stage < 0 || stage >= data_match->n_stages || !data_offer_of(stage, &o) || !st_platform_rifle_offer(&o)) {
        return false;
    }
    s_waiting = stage;                  /* the rifle holds one stage: a new offer replaces the last */
    cJSON_DeleteItemFromObjectCaseSensitive(data_plan, "offered_wind");    /* what its holds are for: it may move before the Pull */
    cJSON_AddItemToObject(data_plan, "offered_wind", sent_wind(stage));
    cJSON_DeleteItemFromObjectCaseSensitive(data_plan, "offered");
    cJSON_AddStringToObject(data_plan, "offered", data_match->stages[stage].id);
    return data_save();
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
    if (!data_match || s_waiting < 0) {
        st_platform_set_setting("rifle_has", "");           /* another match's, offered before a restart */
        return;
    }
    char at[20];
    data_stamp(at);
    st_platform_set_setting("rifle_has", data_name);
    cJSON *stages = data_child(data_plan, "stages");
    for (int i = 0; i < data_match->n_stages; i++) {           /* the rifle holds one stage */
        cJSON *r = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(stages, data_match->stages[i].id),
                                                    "record");
        if (r) {
            cJSON_DeleteItemFromObjectCaseSensitive(r, "on_rifle");
            cJSON_AddFalseToObject(r, "on_rifle");
        }
    }
    cJSON *ps = data_child(stages, data_match->stages[s_waiting].id);
    cJSON *record = data_child(ps, "record");
    cJSON *sent = cJSON_GetObjectItemCaseSensitive(record, "sent");
    if (!cJSON_IsArray(sent)) {
        cJSON_DeleteItemFromObjectCaseSensitive(record, "sent");
        sent = cJSON_AddArrayToObject(record, "sent");
    }
    cJSON *one = cJSON_CreateObject();
    if (at[0]) {
        cJSON_AddStringToObject(one, "at", at);
    }
    cJSON *wind = cJSON_DetachItemFromObjectCaseSensitive(data_plan, "offered_wind");
    if (!wind) {                                            /* offered by a version that did not keep it */
        wind = sent_wind(s_waiting);
    }
    cJSON_AddItemToObject(one, "wind", wind);
    cJSON_AddItemToArray(sent, one);
    cJSON_DeleteItemFromObjectCaseSensitive(record, "touched");
    cJSON_DeleteItemFromObjectCaseSensitive(record, "on_rifle");
    cJSON_AddTrueToObject(record, "on_rifle");
    const cJSON *change = cJSON_GetObjectItemCaseSensitive(ps, "changed");
    double change_n = data_num(change, "n", -1);
    if (change_n >= 0) {                                    /* the change goes with it */
        data_set_num(record, "sent_change", change_n);
    }
    cJSON_DeleteItemFromObjectCaseSensitive(data_plan, "offered");
    s_by = "station";                   /* the rifle's Pull */
    data_save();
    s_by = "screen";
    s_landed = s_waiting;
    s_waiting = -1;
    st_data_tell(false);
}

void st_data_on_rifle(bool on) {
    char has[96];
    if (st_platform_setting("rifle_has", has, sizeof has) && (!data_match || strcmp(has, data_name) != 0)) {
        if (!on) {                              /* another match's stage left the rifle's card */
            st_platform_set_setting("rifle_has", "");
        }
        return;
    }
    if (!data_match) {
        return;
    }
    const cJSON *left = cJSON_GetObjectItemCaseSensitive(data_plan, "left_rifle");
    bool changed = false;
    for (int i = 0; i < data_match->n_stages; i++) {
        const char *id = data_match->stages[i].id;
        cJSON *r = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(
            cJSON_GetObjectItemCaseSensitive(data_plan, "stages"), id), "record");
        const bool is = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "on_rifle"));
        const bool now = on ? is || (cJSON_IsString(left) && strcmp(left->valuestring, id) == 0) : false;
        if (!r || is == now) {
            continue;
        }
        cJSON_DeleteItemFromObjectCaseSensitive(r, "on_rifle");
        cJSON_AddBoolToObject(r, "on_rifle", now);
        cJSON_DeleteItemFromObjectCaseSensitive(data_plan, "left_rifle");
        left = NULL;
        if (!now) {
            cJSON_AddStringToObject(data_plan, "left_rifle", id);
        }
        changed = true;
        break;                                  /* the rifle holds one stage */
    }
    if (changed) {
        s_by = "station";
        data_save();
        s_by = "screen";
        st_data_tell(false);
    }
}

struct cJSON *st_data_beside(int stage, const char *key, bool make) {
    if (!st_data_has_stage(stage)) {
        return NULL;
    }
    const char *id = data_match->stages[stage].id;
    return make ? data_child(data_child(data_child(data_plan, "stages"), id), key)
                : cJSON_GetObjectItemCaseSensitive(data_plan_stage(id), key);
}

struct cJSON *st_data_record(void) {
    return data_match ? data_plan : NULL;
}

bool st_data_keep(void) {
    return data_match && data_save();
}

bool st_data_unsaved(void) {
    const bool u = s_unsaved;
    s_unsaved = false;
    return u;
}

bool data_save(void) {
    const bool ok = !s_unread && st_plan_write(data_name, data_plan);
    if (ok) {
        st_api_event("record_changed", s_by, data_name, NULL);
    }
    s_unsaved |= !ok;
    return ok;
}

bool st_data_set_range(int stage, const char *target, double value, bool yards) {
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return false;
    }
    cJSON *a = added_target(stage, target);
    cJSON_DeleteItemFromObjectCaseSensitive(a, yards ? "range_m" : "range_yd");
    data_set_num(a, yards ? "range_yd" : "range_m", value);
    st_data_touched(stage);
    return data_save();
}

void st_data_forget_target(int stage, const char *target) {
    cJSON *ps = data_child(data_child(data_plan, "stages"), data_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(data_child(data_child(ps, "added"), "targets"), target);
    data_save();
}

bool st_data_touched(int stage) {
    st_plan_touch(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(data_plan, "stages"),
                                                   data_match->stages[stage].id));
    if (s_waiting == stage && !st_data_send(stage)) {
        st_platform_rifle_offer(NULL);          /* it can't be told now: not the old one either */
        s_waiting = -1;
        cJSON_DeleteItemFromObjectCaseSensitive(data_plan, "offered");
    }
    return data_save();
}

bool st_data_set_bearing(int stage, const char *target, double bearing_deg, bool aimed, double inclination_deg) {
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return false;
    }
    cJSON *a = added_target(stage, target);
    data_set_num(a, "bearing_deg", fmod(fmod(bearing_deg, 360) + 360, 360));
    cJSON_DeleteItemFromObjectCaseSensitive(a, "aimed");
    cJSON_AddBoolToObject(a, "aimed", aimed);
    cJSON_DeleteItemFromObjectCaseSensitive(a, "inclination_deg");
    if (aimed) {
        data_set_num(a, "inclination_deg", inclination_deg);
    }
    return st_data_touched(stage);
}

bool st_data_turn(int stage, double by_deg, const char *how) {
    if (!st_data_has_stage(stage)) {
        return false;
    }
    cJSON *ps = data_child(data_child(data_plan, "stages"), data_match->stages[stage].id);
    cJSON *t;
    cJSON_ArrayForEach(t, cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(ps, "added"), "targets")) {
        const double b = data_num(t, "bearing_deg", -1);
        if (b >= 0) {
            data_set_num(t, "bearing_deg", fmod(fmod(b + by_deg, 360) + 360, 360));
        }
    }
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "north");
    if (how) {
        cJSON_AddStringToObject(ps, "north", how);
    }
    return data_save();
}

void st_data_elevation_words(double up, char *out, size_t len) {
    const double tenths = round(up * 10);
    snprintf(out, len, "%s%.1f", tenths > 0 ? "U" : tenths < 0 ? "D" : "", fabs(tenths) / 10);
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
