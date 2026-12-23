#include "st_reading.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_data.h"
#include "st_holds.h"
#include "st_platform.h"

const char *st_reading_state(int state) {
    switch ((st_state_t)state) {
    case ST_STATE_TARGETS:
        return "needs_targets";
    case ST_STATE_FIND:
        return "needs_ranges";
    case ST_STATE_DROPS:
        return "drops_ready";
    case ST_STATE_READY:
        return "ready";
    case ST_STATE_ON:
        return "on_rifle";
    case ST_STATE_AGAIN:
        return "send_again";
    case ST_STATE_SENT:
        return "sent";
    case ST_STATE_PLAN:
        return "as_printed";
    case ST_STATE_CANT:
        return "cant_plan";
    case ST_STATE_CHECK:
        return "check_range";
    case ST_STATE_BEYOND:
        return "beyond_reach";
    }
    return "unknown";
}

/* Its sizes in millimetres, the largest first ("100/50 mm"), "?" with none: only the numbers the station uses */
static void size_words(const match_target_t *t, char *out, size_t len) {
    out[0] = 0;
    if (t->n_parts > 0) {
        for (int i = 0; i < t->n_parts; i++) {
            size_t at = strlen(out);
            if (t->parts[i].w_mm > 0) {
                snprintf(out + at, len - at, "%s%g", at ? "/" : "", t->parts[i].w_mm);
            } else {
                snprintf(out + at, len - at, "%s?", at ? "/" : "");
            }
        }
        size_t at = strlen(out);
        snprintf(out + at, len - at, " mm");
    } else if (t->w_mm > 0) {
        snprintf(out, len, "%g mm", t->w_mm);
    } else {
        snprintf(out, len, "?");
    }
}

/* time: seconds or null, always; its words beside it when there are no seconds to give */
static void add_time(cJSON *o, const match_stage_t *s) {
    if (s->time.has_s) {
        cJSON_AddNumberToObject(o, "time", s->time.s);
    } else {
        cJSON_AddNullToObject(o, "time");
        if (s->time.text) {
            cJSON_AddStringToObject(o, "time_text", s->time.text);
        }
    }
}

/* "stage 3, rounds: printed 8 on the stage page, 10 in the summary table; the file: left out", however long */
static void add_errors(cJSON *list, const char *where, const match_error_t *e, int n) {
    static const char FMT[] = "%s, %s: printed %s; the file: %s";
    for (int i = 0; i < n; i++) {
        const char *what = e[i].what ? e[i].what : "?", *printed = e[i].printed ? e[i].printed : "?";
        const char *did = e[i].did ? e[i].did : "?";
        const size_t len = sizeof FMT + strlen(where) + strlen(what) + strlen(printed) + strlen(did);
        char *w = malloc(len);
        if (w) {
            snprintf(w, len, FMT, where, what, printed, did);
            cJSON_AddItemToArray(list, cJSON_CreateString(w));
            free(w);
        }
    }
}

static void of(cJSON *o, const char *key, int n, int of_n) {
    char w[24];
    snprintf(w, sizeof w, "%d of %d", n, of_n);
    cJSON_AddStringToObject(o, key, w);
}

cJSON *st_reading(void) {
    const match_t *m = st_data_match();
    if (!m) {
        return NULL;
    }
    cJSON *r = cJSON_CreateObject();
    /* what must not be missed first: what was not read, what can't be planned, what is wrong with the whole */
    cJSON *ignored = cJSON_AddArrayToObject(r, "ignored");
    for (int i = 0; i < m->n_ignored; i++) {
        cJSON_AddItemToArray(ignored, cJSON_CreateString(m->ignored[i]));
    }
    cJSON *cant = cJSON_AddArrayToObject(r, "cant_plan");
    cJSON *checks = cJSON_AddArrayToObject(r, "checks");
    static ST_LARGE st_summary_t sum;
    st_data_checks(&sum);
    for (int i = 0; i < sum.n_checks; i++) {
        char w[200];
        snprintf(w, sizeof w, "%s: %s", sum.checks[i].words, sum.checks[i].detail);
        cJSON_AddItemToArray(checks, cJSON_CreateString(w));
    }
    /* what the writer found wrong with the paper, every one: the agent tells the shooter each, to check on the paper */
    cJSON *errors = cJSON_AddArrayToObject(r, "errors");
    add_errors(errors, "the match", m->errors, m->n_errors);

    cJSON *match = cJSON_AddObjectToObject(r, "match");
    cJSON *holds = cJSON_AddObjectToObject(r, "holds");
    cJSON_AddStringToObject(r, "targets_read_as",
                            "id, range in use, plate sizes in mm; ? where the station has none; ~ approximate");
    cJSON *stages = cJSON_AddArrayToObject(r, "stages");
    int targets = 0, ranged = 0, sized = 0, rounds = 0, whole = 0, timed = 0;
    int order[256], n = st_data_order(order, 256);
    static ST_LARGE st_stage_t st;
    for (int k = 0; k < n; k++) {
        int i = order[k];
        st_data_stage(i, &st);
        const match_stage_t *s = st.s;
        char where[48];
        snprintf(where, sizeof where, "%s %s", match_word(m), s->id);
        where[0] = (char)tolower((unsigned char)where[0]);     /* "stage 3", "serial B" */
        add_errors(errors, where, s->errors, s->n_errors);
        if (st.cant[0]) {
            cJSON *c = cJSON_CreateObject();
            cJSON_AddStringToObject(c, "stage", s->id);
            cJSON_AddStringToObject(c, "why", st.cant);
            cJSON_AddItemToArray(cant, c);
        }
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", s->id);
        cJSON_AddStringToObject(o, "name", s->name ? s->name : "");
        add_time(o, s);
        if (s->rounds >= 0) {
            cJSON_AddNumberToObject(o, "rounds", s->rounds);
            rounds += s->rounds;
        } else {
            cJSON_AddNullToObject(o, "rounds");
        }
        cJSON_AddStringToObject(o, "state", st_reading_state(st.state));
        cJSON_AddNumberToObject(o, "notes", s->n_notes);
        cJSON_AddNumberToObject(o, "errors", s->n_errors);
        if (st_data_to_decide(i)) {
            char w[200];
            snprintf(w, sizeof w, "keep or drop the change made at the match: POST /api/v1/matches/%s/stages/%s/change",
                     st_data_in_use(), s->id);
            cJSON_AddStringToObject(o, "to_decide", w);
        }
        cJSON *ts = cJSON_AddArrayToObject(o, "targets");
        static const char LACKING[] = "ranges for ";
        static ST_LARGE char lacking[sizeof LACKING + ST_TARGETS_MAX * 20];
        strcpy(lacking, LACKING);
        for (int q = 0; q < st.n; q++) {
            const st_target_t *t = &st.t[q];
            char rw[24], sw[160], line[256];
            st_data_range_words(t->range, true, rw, sizeof rw);     /* "~": plain for an agent */
            size_words(t->t, sw, sizeof sw);
            snprintf(line, sizeof line, "%s %s%s %s%s", t->t->id, rw, t->found ? " (added)" : "", sw,
                     t->pulled ? " (pulled at the match)" : "");
            cJSON_AddItemToArray(ts, cJSON_CreateString(line));
            targets++;
            ranged += t->range.set;
            sized += strcmp(sw, "?") != 0;
            if (!t->range.set && !t->pulled) {
                size_t at = strlen(lacking);
                snprintf(lacking + at, sizeof lacking - at, "%s%s", at >= sizeof LACKING ? ", " : "", t->t->id);
            }
        }
        cJSON *lacks = cJSON_AddArrayToObject(o, "lacks");
        if (st.n == 0) {
            cJSON_AddItemToArray(lacks, cJSON_CreateString("targets: the matchbook names none"));
        }
        if (strlen(lacking) >= sizeof LACKING) {
            cJSON_AddItemToArray(lacks, cJSON_CreateString(lacking));
        }
        if (s->n_steps == 0) {
            cJSON_AddItemToArray(lacks, cJSON_CreateString("the course of fire: no steps, only the brief"));
        }
        whole += s->n_steps > 0 && s->steps_complete;
        timed += s->time.has_s || s->time.text;
        cJSON_AddItemToArray(stages, o);
    }
    cJSON_AddStringToObject(match, "name", m->name ? m->name : "");
    if (m->date) {
        cJSON_AddStringToObject(match, "date", m->date);
    }
    cJSON_AddNumberToObject(match, "stages", m->n_stages);
    cJSON_AddNumberToObject(match, "targets", targets);
    cJSON_AddNumberToObject(match, "rounds", rounds);
    of(holds, "ranges", ranged, targets);
    of(holds, "plate_sizes", sized, targets);
    of(holds, "whole_courses", whole, m->n_stages);
    of(holds, "times", timed, m->n_stages);
    cJSON_AddBoolToObject(holds, "worked_out", st_holds_present() && st_holds_air());
    if (!st_holds_resolver()) {
        cJSON_AddStringToObject(holds, "why_no_holds", "this station is built without the ballistic resolver");
    } else if (!st_holds_present()) {
        cJSON_AddStringToObject(holds, "why_no_holds", "no rifle chosen on the station");
    } else if (!st_holds_air()) {
        cJSON_AddStringToObject(holds, "why_no_holds", "no temperature or no pressure on the station (its Weather page)");
    }
    return r;
}

cJSON *st_reading_station(void) {
    cJSON *r = cJSON_CreateObject();
    char rifle[40], line[64];
    if (st_holds_rifle(rifle, sizeof rifle, line, sizeof line)) {
        cJSON_AddStringToObject(r, "rifle", rifle);
    } else {
        cJSON_AddNullToObject(r, "rifle");
    }
    return r;
}

cJSON *st_reading_refusal(const char *problem) {
    cJSON *r = cJSON_CreateObject();
    cJSON *e = cJSON_AddObjectToObject(r, "error");
    int line;
    const char *code = "not_a_match_file";
    if (strncmp(problem, "format", 6) == 0) {
        code = "unknown_format";
    }
    cJSON_AddStringToObject(e, "code", code);
    if (sscanf(problem, "line %d", &line) == 1) {
        cJSON_AddNumberToObject(e, "line", line);
    }
    char words[240];
    st_data_refusal_words(problem, words, sizeof words);
    cJSON_AddStringToObject(e, "message", words);
    cJSON_AddStringToObject(e, "see", "/api/v1/schema?path=/api/v1/matches/NAME");
    return r;
}

cJSON *st_reading_worked_out(int stage) {
    const match_t *m = st_data_match();
    if (!m || stage < 0 || stage >= m->n_stages) {
        return NULL;
    }
    static ST_LARGE st_stage_t st;
    static ST_LARGE st_row_t rows[ST_TARGETS_MAX];
    st_data_stage(stage, &st);
    int used = st_data_rows(&st, rows);
    cJSON *w = cJSON_CreateObject();
    char rifle[40] = "", line[64];
    if (st_holds_rifle(rifle, sizeof rifle, line, sizeof line)) {
        cJSON_AddStringToObject(w, "rifle", rifle);
    } else {
        cJSON_AddNullToObject(w, "rifle");
    }
    if (!st_holds_resolver()) {
        cJSON_AddStringToObject(w, "holds", "none: this station is built without the ballistic resolver");
    } else if (!st_holds_present()) {
        cJSON_AddStringToObject(w, "holds", "none: no rifle chosen on the station");
    } else if (!st_holds_air()) {
        cJSON_AddStringToObject(w, "holds", "none: no temperature or no pressure on the station (its Weather page)");
    }
    st_wind_t wind = st_platform_wind();
    if (wind.known) {
        cJSON *o = cJSON_AddObjectToObject(w, "wind_now");
        cJSON_AddNumberToObject(o, "speed_ms", wind.speed_ms);
        cJSON_AddNumberToObject(o, "gust_ms", wind.gust_ms);
        cJSON_AddNumberToObject(o, "from_deg", wind.from_deg);
    } else {
        cJSON_AddNullToObject(w, "wind_now");
    }
    cJSON_AddNumberToObject(w, "rows_on_card", used);
    cJSON *ts = cJSON_AddArrayToObject(w, "targets");
    for (int i = 0; i < st.n; i++) {
        const st_target_t *t = &st.t[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", t->t->id);
        if (t->range.set) {                     /* as the match file writes a range */
            cJSON *rg = cJSON_AddObjectToObject(o, "range");
            cJSON_AddNumberToObject(rg, t->range.yards ? "yd" : "m", t->range.value);
            if (t->range.approx) {
                cJSON_AddBoolToObject(rg, "approx", true);
            }
            cJSON_AddStringToObject(o, "range_from", t->found ? "added" : "printed");
        } else {
            cJSON_AddNullToObject(o, "range");
        }
        if (t->pulled) {
            cJSON_AddBoolToObject(o, "pulled", true);
        }
        if (rows[i].has) {
            char c[4], h[16];
            st_data_row_name(rows[i].letter, c);
            if (c[0]) {                         /* none for a target the plan does not shoot */
                cJSON_AddStringToObject(o, "row", c);
            }
            cJSON_AddNumberToObject(o, "drop", rows[i].h.drop);
            st_data_hold_words(rows[i].h.right, rows[i].h.wind, h, sizeof h);
            cJSON_AddStringToObject(o, "wind", h);
            st_data_hold_words(rows[i].h.gust_right, rows[i].h.gust, h, sizeof h);
            cJSON_AddStringToObject(o, "gust", h);
        }
        cJSON_AddItemToArray(ts, o);
    }
    return w;
}
