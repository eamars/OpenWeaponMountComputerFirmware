/*
 * A stage changed at the match (35.7), how it is shot (35.10), and the rows and the stage the rifle is given.
 */
#include "st_data_parts.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_api.h"
#include "st_holds.h"
#include "st_platform.h"

/* ---- a stage changed at the match (35.7) ------------------------------------------------------------------------- */

const char *const st_reasons[ST_REASONS] = {"Target damaged", "Shortened for time", "Match director's call",
                                            "Other"};

int st_data_printed_shots(int stage, st_shot_t *out, int max) {
    return data_match && stage >= 0 && stage < data_match->n_stages ? st_data_shots_of(&data_match->stages[stage], out, max) : 0;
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
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return 0;
    }
    const cJSON *change = cJSON_GetObjectItemCaseSensitive(data_plan_stage(data_match->stages[stage].id), "changed");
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
        o->rounds = (int)data_num(sh, "rounds", 1);
    }
    return n;
}

/* The change in words: "T5 damaged: pulled, its two rounds on T4." */
int st_data_change_reason(int stage) {
    const cJSON *ps = st_data_has_stage(stage) ? data_plan_stage(data_match->stages[stage].id) : NULL;
    const cJSON *r = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(ps, "changed"), "reason");
    for (int i = 0; cJSON_IsString(r) && i < ST_REASONS; i++) {
        if (strcmp(r->valuestring, st_reasons[i]) == 0) {
            return i;
        }
    }
    return -1;
}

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
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return false;
    }
    cJSON *ps = data_child(data_child(data_plan, "stages"), data_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
    cJSON *c = cJSON_AddObjectToObject(ps, "changed");
    char now[20], note[128];
    data_stamp(now);
    double n = data_num(data_plan, "changes", 0) + 1;              /* each change its own number, for the record's Pull */
    data_set_num(data_plan, "changes", n);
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
    return st_data_touched(stage);
}

bool st_data_clear_change(int stage) {
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return false;
    }
    cJSON *ps = data_child(data_child(data_plan, "stages"), data_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
    return st_data_touched(stage);
}

bool st_data_to_decide(int stage) {
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return false;
    }
    const cJSON *change = cJSON_GetObjectItemCaseSensitive(data_plan_stage(data_match->stages[stage].id), "changed");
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
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(data_plan_stage(data_match->stages[stage].id), "changed");
    const cJSON *e = cJSON_GetObjectItemCaseSensitive(c, "edition");       /* st_api.c's, as the new file came */
    char at[8], by[64] = "", what[176];
    data_time_of(cJSON_GetObjectItemCaseSensitive(c, "at"), at, sizeof at);
    joined(mine, mine_len, at, words_of(c, "note"));
    data_time_of(cJSON_GetObjectItemCaseSensitive(e, "at"), at, sizeof at);
    if (words_of(e, "by")[0]) {
        snprintf(by, sizeof by, "put on by %s", words_of(e, "by"));
    }
    joined(what, sizeof what, by, words_of(e, "note"));
    joined(new_file, new_len, at, what);
}

int st_data_new_shots(int stage, st_shot_t *out, int max) {
    int n = st_data_printed_shots(stage, out, max);
    const cJSON *first = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(
        cJSON_GetObjectItemCaseSensitive(data_plan_stage(data_match->stages[stage].id), "changed"), "edition"), "first");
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
    const char *id = data_match->stages[stage].id;
    cJSON *ps = data_child(data_child(data_plan, "stages"), id);
    if (keep) {
        cJSON *c = cJSON_GetObjectItemCaseSensitive(ps, "changed");
        cJSON_DeleteItemFromObjectCaseSensitive(c, "to_decide");
        cJSON_DeleteItemFromObjectCaseSensitive(c, "edition");
    } else {
        cJSON_DeleteItemFromObjectCaseSensitive(ps, "changed");
    }
    bool ok = keep ? data_save() : st_data_touched(stage);
    st_api_event(keep ? "change_kept" : "change_dropped", "screen", data_name, id);
    return ok;
}

/* ---- how to shoot (35.10) ----------------------------------------------------------------------------------------- */

const char *const st_way_names[ST_WAYS] = {"Dial each target", "Dial once, then hold", "Hold everything"};
static const char *const WAY_KEYS[ST_WAYS] = {"each", "once", "hold"};

const char *st_data_notes(int stage) {
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return "";
    }
    const cJSON *notes = cJSON_GetObjectItemCaseSensitive(data_plan_stage(data_match->stages[stage].id), "shooter_notes");
    return cJSON_IsString(notes) ? notes->valuestring : "";
}

bool st_data_set_notes(int stage, const char *words) {
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return false;
    }
    if (strcmp(words, st_data_notes(stage)) == 0) {
        return true;
    }
    cJSON *ps = data_child(data_child(data_plan, "stages"), data_match->stages[stage].id);
    cJSON_DeleteItemFromObjectCaseSensitive(ps, "shooter_notes");
    if (words[0]) {
        cJSON_AddStringToObject(ps, "shooter_notes", words);
    }
    return data_save();
}

st_way_t st_data_plan(int stage, bool *dial, int max) {
    if (!data_match || stage < 0 || stage >= data_match->n_stages) {
        return ST_WAY_NONE;
    }
    const cJSON *plan = cJSON_GetObjectItemCaseSensitive(data_plan_stage(data_match->stages[stage].id), "plan");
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
    if (!data_match || stage < 0 || stage >= data_match->n_stages || way < 0 || way >= ST_WAYS) {
        return false;
    }
    cJSON *ps = data_child(data_child(data_plan, "stages"), data_match->stages[stage].id);
    cJSON *was = cJSON_DetachItemFromObjectCaseSensitive(ps, "plan");
    cJSON *plan = cJSON_AddObjectToObject(ps, "plan");
    cJSON_AddStringToObject(plan, "way", WAY_KEYS[way]);
    cJSON *d = cJSON_AddArrayToObject(plan, "dial");
    for (int i = 0; i < n; i++) {
        cJSON_AddItemToArray(d, cJSON_CreateBool(dial[i]));
    }
    const bool same = cJSON_Compare(was, plan, true);
    cJSON_Delete(was);
    return same || st_data_touched(stage);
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
    const bool each = strcmp(data_name, ST_OWN_DOPE) == 0;     /* the dope card: a row a range, also where two hold the same */
    int used = 0, in_plan = 0;
    const int n = planned((int)(st->s - data_match->stages), steps, &in_plan);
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

bool data_offer_of(int stage, st_offer_t *o) {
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
    st_copy(o->match, sizeof o->match, data_match->name ? data_match->name : "");
    if (st_data_own()) {                        /* "Practice": its name, and no stage's number */
        o->number = -1;
        o->match[0] = 0;
        st_copy(o->name, sizeof o->name, data_match->name);
    } else if (o->number < 0 && !s->no_id) {           /* "3A": the rifle has no number for it, so it is in the name */
        snprintf(o->name, sizeof o->name, "Stage %.12s%s%.32s", s->id, s->name && s->name[0] ? ", " : "", s->name ? s->name : "");
    } else {
        st_copy(o->name, sizeof o->name, s->name ? s->name : "");
    }
    o->time_s = s->time.has_s && s->time.s >= 1 ? (int)lround(s->time.s) : -1;
    return true;
}
