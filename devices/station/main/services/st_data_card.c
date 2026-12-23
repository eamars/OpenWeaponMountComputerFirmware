/*
 * The matches on the card, for the list of them (35.1), and what the station finds in a match's file.
 */
#include "st_data_parts.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_card.h"
#include "st_mistakes.h"
#include "st_plan.h"
#include "st_platform.h"

/* ---- the matches on the card ------------------------------------------------------------------------------------- */

const char *st_data_in_use(void) {
    return data_match ? data_name : "";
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
                 gives_none ? (n_no_range == 1 ? "gives none" : "give none") :
                 n_no_range == 1 ? "lacks some" : "lack some");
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
    int order[256], n = data_order_of(m, order, 256), last = 0;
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
        double v = data_stage_number(&m->stages[order[k]]);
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
    if (data_match) {
        file_checks(data_match, out);
    }
}

/* A folder's name starts with its date */
static int newest_folder(const void *a, const void *b) {
    return strcmp(b, a);
}

static int newest(const void *a, const void *b) {
    const st_summary_t *x = a, *y = b;
    int c = strcmp(y->date, x->date);
    return c ? c : strcmp(y->folder, x->folder);
}

int st_data_matches(st_summary_t *out, int max) {
    char folder[256];
    snprintf(folder, sizeof folder, "%s/matches", st_platform_card());
    int n, kept = 0;
    char (*names)[64] = (char (*)[64])st_card_names(folder, NULL, 64, &n);
    if (names) {
        qsort(names, (size_t)n, sizeof *names, newest_folder);
    }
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
        o->by_hand = m->by_hand;
        summarise(m, o);
        st_mistakes_left(m, NULL, &o->mistakes);
        if (o->mistakes > 0) {
            cJSON *plan = st_plan_read(names[i]);
            o->unsettled = st_mistakes_left(m, plan, &o->mistakes);
            cJSON_Delete(plan);
        }
        match_free(m);
    }
    free(names);
    qsort(out, (size_t)kept, sizeof *out, newest);
    return kept;
}
