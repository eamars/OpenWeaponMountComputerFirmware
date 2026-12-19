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
        st_copy(problem, len, why);
        return false;
    }
    match_free(s_match);
    s_match = m;
    st_copy(s_name, sizeof s_name, name);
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

    const cJSON *change = cJSON_GetObjectItemCaseSensitive(ps, "changed");
    if (change) {
        out->changed = true;
        const cJSON *at = cJSON_GetObjectItemCaseSensitive(change, "at");
        const cJSON *note = cJSON_GetObjectItemCaseSensitive(change, "note");
        st_copy(out->changed_at, sizeof out->changed_at, cJSON_IsString(at) ? at->valuestring : "");
        st_copy(out->change_note, sizeof out->change_note, cJSON_IsString(note) ? note->valuestring : "");
        const cJSON *p;
        cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(change, "pulled")) {
            for (int k = 0; k < out->n && cJSON_IsString(p); k++) {
                out->t[k].pulled |= strcmp(out->t[k].t->id, p->valuestring) == 0;
            }
        }
    }
    missing = false;
    for (int k = 0; k < out->n; k++) {
        missing |= !out->t[k].range.set && !out->t[k].pulled;
    }

    const cJSON *sent = cJSON_GetObjectItemCaseSensitive(record, "sent");
    const cJSON *last = cJSON_IsArray(sent) ? cJSON_GetArrayItem(sent, cJSON_GetArraySize(sent) - 1) : NULL;
    if (last) {
        const cJSON *at = cJSON_GetObjectItemCaseSensitive(last, "at");
        st_copy(out->sent_at, sizeof out->sent_at, cJSON_IsString(at) ? at->valuestring : "");
        const cJSON *w = cJSON_GetObjectItemCaseSensitive(last, "wind");
        out->sent_wind_ms = num(w, "speed_ms", 0);
        out->sent_gust_ms = num(w, "gust_ms", 0);
        out->sent_from_deg = num(w, "from_deg", 0);
    }
    bool on_rifle = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(record, "on_rifle"));
    const cJSON *sent_change = cJSON_GetObjectItemCaseSensitive(record, "sent_change");
    bool change_unsent = out->changed && !(cJSON_IsString(sent_change) &&
                                           strcmp(sent_change->valuestring, out->changed_at) == 0);
    out->change_unsent = change_unsent && out->sent_at[0];

    if (out->n == 0) {
        out->state = ST_STATE_TARGETS;
    } else if (!st_holds_present()) {
        out->state = missing ? ST_STATE_FIND : ST_STATE_PLAN;
    } else if (on_rifle) {
        /* Send again when the wind now gives the rifle other holds than it was sent */
        st_wind_t w = st_platform_wind();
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
    } else if (out->sent_at[0] && change_unsent) {
        out->state = ST_STATE_AGAIN;                    /* changed at the match since it was sent */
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

static void summarise(const match_t *m, st_summary_t *o) {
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
        snprintf(c->detail, sizeof c->detail, "%s %s: find them at the stage", list,
                 gives_none ? (n_no_range == 1 ? "gives none" : "give none") : "lack some");
    }
    c++;
    /* the courses of fire */
    if (n_no_steps == 0) {
        snprintf(c->words, sizeof c->words, "Every course of fire spelled out");
        c->ok = true;
        c->detail[0] = 0;
        if (n_partial == 1) {
            const match_stage_t *st = NULL;
            for (int i = 0; i < m->n_stages; i++) {
                st = strcmp(m->stages[i].id, partial[0]) == 0 ? &m->stages[i] : st;
            }
            const char *why = st && st->n_steps > 0 && st->steps[st->n_steps - 1].text ? st->steps[st->n_steps - 1].text
                                                                                   : "not every step is written";
            snprintf(c->detail, sizeof c->detail, "but stage %s: %s", partial[0], why);
        } else if (n_partial > 1) {
            stage_list(list, sizeof list, partial, n_partial);
            snprintf(c->detail, sizeof c->detail, "but %s: not every step is written", list);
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
        snprintf(c->words, sizeof c->words, "Plate sizes for %d of %d targets", with_size, o->targets);
        snprintf(c->detail, sizeof c->detail, "the others have no size in mil");
    }
    c++;
    /* times and round counts */
    if (with_time == m->n_stages && with_rounds == m->n_stages) {
        snprintf(c->words, sizeof c->words, "Times and round counts");
        c->ok = true;
        if (one_time && same_time >= 0) {
            snprintf(c->detail, sizeof c->detail, "%g s each, %d rounds in all", same_time, o->rounds);
        } else {
            snprintf(c->detail, sizeof c->detail, "%d rounds in all", o->rounds);
        }
    } else {
        snprintf(c->words, sizeof c->words, "Times for %d, round counts for %d of %d stages", with_time, with_rounds,
                 m->n_stages);
        snprintf(c->detail, sizeof c->detail, "as the matchbook gives them");
    }
    o->n_checks = 4;
}

static int newest(const void *a, const void *b) {
    const st_summary_t *x = a, *y = b;
    int c = strcmp(y->date, x->date);
    return c ? c : strcmp(x->name, y->name);
}

int st_data_matches(st_summary_t *out, int max) {
    static char names[64][64];
    char folder[256];
    snprintf(folder, sizeof folder, "%s/matches", st_platform_card());
    int n = st_platform_list(folder, names, 64), kept = 0;
    for (int i = 0; i < n && kept < max; i++) {
        char path[400];
        size_t len;
        if (snprintf(path, sizeof path, "%s/%s/match.json", folder, names[i]) >= (int)sizeof path) {
            continue;                   /* a path too long to open */
        }
        char *text = read_file(path, &len);
        if (!text) {
            continue;
        }
        char why[MATCH_PROBLEM_LEN];
        match_t *m = match_read(text, len, why);
        free(text);
        if (!m) {
            continue;                   /* a file that can't be used is said so when chosen (35.9) */
        }
        st_summary_t *o = &out[kept++];
        memset(o, 0, sizeof *o);
        st_copy(o->name, sizeof o->name, m->name ? m->name : names[i]);
        st_copy(o->folder, sizeof o->folder, names[i]);
        st_copy(o->date, sizeof o->date, m->date ? m->date : "");
        summarise(m, o);
        match_free(m);
    }
    qsort(out, (size_t)kept, sizeof *out, newest);
    return kept;
}

/* ---- a stage changed at the match (35.7) ------------------------------------------------------------------------- */

const char *const st_reasons[ST_REASONS] = {"Target damaged", "Shortened for time", "Match director's call",
                                            "Other: type it"};

int st_data_printed_shots(int stage, st_shot_t *out, int max) {
    if (!s_match || stage < 0 || stage >= s_match->n_stages) {
        return 0;
    }
    const match_stage_t *s = &s_match->stages[stage];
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
    char now[8], note[128];
    st_platform_clock(now);
    cJSON_AddStringToObject(c, "at", now);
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

/* ---- how to shoot (35.10) ----------------------------------------------------------------------------------------- */

const char *const st_way_names[ST_WAYS] = {"Dial each target", "Dial once, then hold", "Hold everything"};
static const char *const WAY_KEYS[ST_WAYS] = {"each", "once", "hold"};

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
