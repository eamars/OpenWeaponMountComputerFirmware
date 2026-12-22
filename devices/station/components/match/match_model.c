/*
 * The match file (owmc-match/2) read into match_model.h's structures. Lenient: what is not known, and a list's item of
 * the wrong shape, is skipped and named in `ignored`; only a file that is not a match file is refused.
 */
#include "match_model.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"

#define FORMAT "owmc-match/2"
#define IGNORED_MAX 64

typedef struct {
    match_t *m;
    char path[96];
} reader_t;

static void note_ignored(reader_t *r, const char *fmt, ...) {
    match_t *m = r->m;
    if (m->n_ignored >= IGNORED_MAX) {
        return;
    }
    char tail[96];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(tail, sizeof tail, fmt, ap);
    va_end(ap);
    char *line = malloc(strlen(r->path) + strlen(tail) + 3);
    if (!line) {
        return;
    }
    sprintf(line, "%s%s%s", r->path, r->path[0] ? "." : "", tail);
    m->ignored[m->n_ignored++] = line;
}

/* Every key of an object that is not in the list is named, so nothing passes in silence. */
static void check_keys(reader_t *r, const cJSON *obj, const char *const *known) {
    if (!cJSON_IsObject(obj)) {
        return;                     /* only an object's items have keys */
    }
    const cJSON *item;
    cJSON_ArrayForEach(item, obj) {
        bool found = false;
        for (const char *const *k = known; *k; k++) {
            if (strcmp(item->string, *k) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            note_ignored(r, "%s", item->string);
        }
    }
}

static const char *get_text(const cJSON *obj, const char *key) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsString(v) && v->valuestring[0] ? v->valuestring : NULL;
}

static bool get_number(const cJSON *obj, const char *key, double *out) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsNumber(v)) {
        return false;
    }
    *out = v->valuedouble;
    return true;
}

static int get_count(const cJSON *obj, const char *key) {
    double d;
    return get_number(obj, key, &d) && d >= 0 ? (int)d : -1;
}

static bool get_bool(const cJSON *obj, const char *key, bool fallback) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsBool(v) ? cJSON_IsTrue(v) : fallback;
}

/* An enum from its name; an unknown name is noted and gives `fallback`. */
static int get_enum(reader_t *r, const cJSON *obj, const char *key, const char *const *names, int fallback) {
    const char *s = get_text(obj, key);
    if (!s) {
        return fallback;
    }
    for (int i = 0; names[i]; i++) {
        if (strcmp(s, names[i]) == 0) {
            return i;
        }
    }
    note_ignored(r, "%s: %s", key, s);
    return fallback;
}

/* A list of objects, room for those it holds: an item that is not an object, or (with `need`) has no text at that
 * key, is named and left out, as is a value that is not a list. Read it with next_object(), which skips the same. */
static void *objects_of(reader_t *r, const cJSON *arr, const char *key, const char *need, size_t size, int *n) {
    *n = 0;
    if (arr && !cJSON_IsArray(arr)) {
        note_ignored(r, "%s: not a list", key);
    }
    if (!cJSON_IsArray(arr)) {
        return NULL;
    }
    int i = 0;
    const cJSON *item;
    cJSON_ArrayForEach(item, arr) {
        if (!cJSON_IsObject(item)) {
            note_ignored(r, "%s[%d]: not an object", key, i);
        } else if (need && !get_text(item, need)) {
            note_ignored(r, "%s[%d]: no %s", key, i, need);
        } else {
            (*n)++;
        }
        i++;
    }
    return *n ? calloc((size_t)*n, size) : NULL;
}

/* The next item objects_of() kept, from `*item` on (the list's first item to begin); its place in the list in `*i` */
static const cJSON *next_object(const cJSON **item, int *i, const char *need) {
    while (*item) {
        const cJSON *v = *item;
        *item = v->next;
        (*i)++;
        if (cJSON_IsObject(v) && (!need || get_text(v, need))) {
            return v;
        }
    }
    return NULL;
}

static void push_path(reader_t *r, char *saved, const char *fmt, ...) {
    strcpy(saved, r->path);
    size_t len = strlen(r->path);
    if (len && len < sizeof r->path - 1) {
        r->path[len++] = '.';
        r->path[len] = 0;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(r->path + len, sizeof r->path - len, fmt, ap);
    va_end(ap);
}

/* ---- the small shapes ---------------------------------------------------------------------------------------- */

static const char *const SHAPES[] = {"", "round", "rect", "other", NULL};

static match_point_t read_point(const cJSON *v) {
    match_point_t p = {0};
    double x, y;
    if (cJSON_IsObject(v) && get_number(v, "x", &x) && get_number(v, "y", &y)) {
        p = (match_point_t){.set = true, .x = x, .y = y};
    }
    return p;
}

static match_point_t *read_line(reader_t *r, const cJSON *v, const char *key, int *n) {
    match_point_t *pts = objects_of(r, v, key, NULL, sizeof *pts, n);
    const cJSON *item = cJSON_IsArray(v) ? v->child : NULL;
    int i = -1;
    for (int k = 0; k < *n; k++) {
        pts[k] = read_point(next_object(&item, &i, NULL));
    }
    return pts;
}

static match_range_t read_range(reader_t *r, const cJSON *v) {
    static const char *const KNOWN[] = {"m", "yd", "approx", NULL};
    match_range_t out = {0};
    if (!cJSON_IsObject(v)) {
        return out;
    }
    check_keys(r, v, KNOWN);
    double d;
    if (get_number(v, "m", &d)) {
        out = (match_range_t){.set = true, .value = d};
    } else if (get_number(v, "yd", &d)) {
        out = (match_range_t){.set = true, .value = d, .yards = true};
    }
    out.approx = out.set && get_bool(v, "approx", false);
    return out;
}

static match_time_t read_time(const cJSON *v) {
    match_time_t t = {0};
    if (cJSON_IsObject(v)) {
        t.has_s = get_number(v, "s", &t.s);
        t.text = get_text(v, "text");
    }
    return t;
}

static match_part_t *read_parts(reader_t *r, const cJSON *arr, const char *key, int *n) {
    static const char *const KNOWN[] = {"name", "shape", "w_mm", "h_mm", "colour", "points", NULL};
    match_part_t *parts = objects_of(r, arr, key, NULL, sizeof *parts, n);
    const cJSON *item = cJSON_IsArray(arr) ? arr->child : NULL;
    int j = -1;
    for (int i = 0; i < *n; i++) {
        const cJSON *p = next_object(&item, &j, NULL);
        check_keys(r, p, KNOWN);
        parts[i].name = get_text(p, "name");
        parts[i].shape = get_enum(r, p, "shape", SHAPES, MATCH_SHAPE_NONE);
        get_number(p, "w_mm", &parts[i].w_mm);
        get_number(p, "h_mm", &parts[i].h_mm);
        parts[i].colour = get_text(p, "colour");
    }
    return parts;
}

/* ---- targets, places, props, steps ---------------------------------------------------------------------------- */

static const char *const TARGET_LOOKS[] = {"other", "plate", "rack", "spinner", "star", "popper", "rings", "figure",
                                           "clay", NULL};

/* A target's own fields over its kind's (defs): called for the def first, then for the target. */
static void read_target_body(reader_t *r, const cJSON *v, match_target_t *t) {
    const char *s;
    if ((s = get_text(v, "label"))) {
        t->label = s;
    }
    if ((s = get_text(v, "look"))) {
        t->look_name = s;
        t->look = get_enum(r, v, "look", TARGET_LOOKS, MATCH_TARGET_OTHER);
    }
    if (get_text(v, "shape")) {
        t->shape = get_enum(r, v, "shape", SHAPES, MATCH_SHAPE_NONE);
    }
    get_number(v, "w_mm", &t->w_mm);
    get_number(v, "h_mm", &t->h_mm);
    if (cJSON_GetObjectItemCaseSensitive(v, "parts")) {
        free(t->parts);
        t->parts = read_parts(r, cJSON_GetObjectItemCaseSensitive(v, "parts"), "parts", &t->n_parts);
    }
    if (cJSON_GetObjectItemCaseSensitive(v, "zones")) {
        free(t->zones);
        t->zones = read_parts(r, cJSON_GetObjectItemCaseSensitive(v, "zones"), "zones", &t->n_zones);
    }
    if ((s = get_text(v, "size_text"))) {
        t->size_text = s;
    }
    if ((s = get_text(v, "colour"))) {
        t->colour = s;
    }
}

static void read_target(reader_t *r, const cJSON *v, const cJSON *defs, match_target_t *t) {
    static const char *const KNOWN[] = {"id", "use", "label", "look", "shape", "w_mm", "h_mm", "parts", "zones",
                                        "size_text", "colour", "points", "role", "range", "at", "side", "angle_deg",
                                        "motion", NULL};
    static const char *const DEF_KNOWN[] = {"label", "look", "shape", "w_mm", "h_mm", "parts", "zones", "size_text",
                                            "colour", "points", NULL};
    static const char *const ROLES[] = {"shoot", "no_shoot", "stop", NULL};
    static const char *const SIDES[] = {"", "left", "right", "centre", NULL};
    check_keys(r, v, KNOWN);
    t->id = get_text(v, "id");
    const char *use = get_text(v, "use");
    const cJSON *def = use && cJSON_IsObject(defs) ? cJSON_GetObjectItemCaseSensitive(defs, use) : NULL;
    if (use && !cJSON_IsObject(def)) {
        note_ignored(r, "use: %s (no such def)", use);
        def = NULL;
    }
    if (def) {
        check_keys(r, def, DEF_KNOWN);
        read_target_body(r, def, t);
    }
    read_target_body(r, v, t);
    t->role = get_enum(r, v, "role", ROLES, MATCH_ROLE_SHOOT);
    t->range = read_range(r, cJSON_GetObjectItemCaseSensitive(v, "range"));
    t->at = read_point(cJSON_GetObjectItemCaseSensitive(v, "at"));
    t->side = get_enum(r, v, "side", SIDES, MATCH_SIDE_NONE);
    t->has_angle = get_number(v, "angle_deg", &t->angle_deg);
    const cJSON *motion = cJSON_GetObjectItemCaseSensitive(v, "motion");
    if (cJSON_IsObject(motion)) {
        t->moves = true;
        t->motion_text = get_text(motion, "text");
        t->activated_by = get_text(motion, "activated_by");
    }
}

static void read_place(reader_t *r, const cJSON *v, const cJSON *defs, match_place_t *p) {
    (void)defs;
    static const char *const KNOWN[] = {"id", "label", "look", "on", "at", "outline", "range", "text", NULL};
    static const char *const LOOKS[] = {"other", "area", "point", NULL};
    check_keys(r, v, KNOWN);
    p->id = get_text(v, "id");
    p->label = get_text(v, "label");
    p->look = get_enum(r, v, "look", LOOKS, MATCH_PLACE_OTHER);
    p->on = get_text(v, "on");
    p->text = get_text(v, "text");
    p->at = read_point(cJSON_GetObjectItemCaseSensitive(v, "at"));
    p->outline = read_line(r, cJSON_GetObjectItemCaseSensitive(v, "outline"), "outline", &p->n_outline);
    p->range = read_range(r, cJSON_GetObjectItemCaseSensitive(v, "range"));
}

static void read_prop(reader_t *r, const cJSON *v, const cJSON *defs, match_prop_t *p) {
    (void)defs;
    static const char *const KNOWN[] = {"id", "label", "look", "at", "line", "outline", "text", NULL};
    static const char *const LOOKS[] = {"other", "wall", "fault_line", "barricade", "port", "barrel", "tyre", "table",
                                        "vehicle", "start", NULL};
    check_keys(r, v, KNOWN);
    p->id = get_text(v, "id");
    p->label = get_text(v, "label");
    p->look = get_enum(r, v, "look", LOOKS, MATCH_PROP_OTHER);
    p->text = get_text(v, "text");
    p->at = read_point(cJSON_GetObjectItemCaseSensitive(v, "at"));
    p->line = read_line(r, cJSON_GetObjectItemCaseSensitive(v, "line"), "line", &p->n_line);
    p->outline = read_line(r, cJSON_GetObjectItemCaseSensitive(v, "outline"), "outline", &p->n_outline);
}

static void read_step(reader_t *r, const cJSON *v, const cJSON *defs, match_step_t *st) {
    (void)defs;
    static const char *const KNOWN[] = {"place", "engage", "order", "time", "exposures", "repeat", "counts", "shooter",
                                        "firearm", "text", NULL};
    static const char *const ENGAGE_KNOWN[] = {"target", "part", "rounds", "hits", "until_hit", NULL};
    static const char *const ORDERS[] = {"fixed", "any", NULL};
    check_keys(r, v, KNOWN);
    st->place = get_text(v, "place");
    const cJSON *engage = cJSON_GetObjectItemCaseSensitive(v, "engage");
    st->engage = objects_of(r, engage, "engage", NULL, sizeof *st->engage, &st->n_engage);
    const cJSON *item = cJSON_IsArray(engage) ? engage->child : NULL;
    int j = -1;
    for (int i = 0; i < st->n_engage; i++) {
        const cJSON *e = next_object(&item, &j, NULL);
        check_keys(r, e, ENGAGE_KNOWN);
        st->engage[i].target = get_text(e, "target");
        st->engage[i].part = get_text(e, "part");
        st->engage[i].rounds = get_count(e, "rounds");
        st->engage[i].hits = get_count(e, "hits");
        st->engage[i].until_hit = get_bool(e, "until_hit", false);
    }
    st->any_order = get_enum(r, v, "order", ORDERS, 0) == 1;
    st->time = read_time(cJSON_GetObjectItemCaseSensitive(v, "time"));
    const cJSON *exp = cJSON_GetObjectItemCaseSensitive(v, "exposures");
    st->exposures = cJSON_IsObject(exp) ? get_count(exp, "count") : -1;
    if (cJSON_IsObject(exp)) {
        get_number(exp, "s", &st->exposure_s);
    }
    st->repeat = get_count(v, "repeat");
    st->counts = get_bool(v, "counts", true);
    st->shooter = get_text(v, "shooter");
    st->firearm = get_text(v, "firearm");
    st->text = get_text(v, "text");
}

/* ---- a stage, the match ---------------------------------------------------------------------------------------- */

static void read_errors(reader_t *r, const cJSON *v, match_error_t **out, int *n) {
    static const char *const KNOWN[] = {"what", "printed", "did", NULL};
    const cJSON *arr = cJSON_GetObjectItemCaseSensitive(v, "errors");
    *out = objects_of(r, arr, "errors", NULL, sizeof **out, n);
    const cJSON *item = cJSON_IsArray(arr) ? arr->child : NULL;
    int j = -1;
    for (int i = 0; i < *n; i++) {
        const cJSON *e = next_object(&item, &j, NULL);
        char saved[sizeof r->path];
        push_path(r, saved, "errors[%d]", j);
        check_keys(r, e, KNOWN);
        strcpy(r->path, saved);
        (*out)[i] = (match_error_t){.what = get_text(e, "what"), .printed = get_text(e, "printed"),
                                    .did = get_text(e, "did")};
    }
}

/* Each object of the list at arr_key, read by `reader`; `need`: a key without which an item is left out (named) */
#define EACH(arr_key, need, field, n_field, type, reader)                                        \
    do {                                                                                          \
        const cJSON *arr_ = cJSON_GetObjectItemCaseSensitive(v, arr_key);                         \
        s->field = objects_of(r, arr_, arr_key, need, sizeof(type), &s->n_field);                 \
        const cJSON *item_ = cJSON_IsArray(arr_) ? arr_->child : NULL;                            \
        int j_ = -1;                                                                              \
        for (int i_ = 0; i_ < s->n_field; i_++) {                                                 \
            const cJSON *o_ = next_object(&item_, &j_, need);                                     \
            char saved_[96];                                                                      \
            push_path(r, saved_, "%s[%d]", arr_key, j_);                                          \
            reader(r, o_, defs, &s->field[i_]);                                                   \
            strcpy(r->path, saved_);                                                              \
        }                                                                                         \
    } while (0)

static void read_stage(reader_t *r, const cJSON *v, const cJSON *defs, match_stage_t *s) {
    static const char *const KNOWN[] = {"id", "name", "group", "time", "rounds", "points", "start", "ready",
                                        "equipment", "places_text", "frame", "places", "targets", "props", "steps",
                                        "steps_complete", "variants", "pictures", "brief", "notes", "errors", NULL};
    static const char *const FRAMES[] = {"", "m", "yd", "drawing", NULL};
    check_keys(r, v, KNOWN);
    s->id = get_text(v, "id");
    s->name = get_text(v, "name");
    s->group = get_text(v, "group");
    s->start = get_text(v, "start");
    s->ready = get_text(v, "ready");
    s->equipment = get_text(v, "equipment");
    s->places_text = get_text(v, "places_text");
    s->brief = get_text(v, "brief");
    s->time = read_time(cJSON_GetObjectItemCaseSensitive(v, "time"));
    s->rounds = get_count(v, "rounds");
    s->has_points = get_number(v, "points", &s->points);
    const cJSON *frame = cJSON_GetObjectItemCaseSensitive(v, "frame");
    s->frame = cJSON_IsObject(frame) ? get_enum(r, frame, "unit", FRAMES, MATCH_FRAME_NONE) : MATCH_FRAME_NONE;
    EACH("places", NULL, places, n_places, match_place_t, read_place);
    EACH("targets", "id", targets, n_targets, match_target_t, read_target);  /* a target is known by its id */
    EACH("props", NULL, props, n_props, match_prop_t, read_prop);
    EACH("steps", NULL, steps, n_steps, match_step_t, read_step);
    s->steps_complete = get_bool(v, "steps_complete", false);
    const cJSON *vars = cJSON_GetObjectItemCaseSensitive(v, "variants");
    s->variants = objects_of(r, vars, "variants", NULL, sizeof *s->variants, &s->n_variants);
    const cJSON *item = cJSON_IsArray(vars) ? vars->child : NULL;
    int j = -1;
    for (int i = 0; i < s->n_variants; i++) {
        const cJSON *va = next_object(&item, &j, NULL);
        s->variants[i].who = get_text(va, "for");
        s->variants[i].time = read_time(cJSON_GetObjectItemCaseSensitive(va, "time"));
        s->variants[i].rounds = get_count(va, "rounds");
        s->variants[i].text = get_text(va, "text");
    }
    const cJSON *pics = cJSON_GetObjectItemCaseSensitive(v, "pictures");
    s->pictures = objects_of(r, pics, "pictures", "file", sizeof *s->pictures, &s->n_pictures);
    item = cJSON_IsArray(pics) ? pics->child : NULL;
    j = -1;
    for (int i = 0; i < s->n_pictures; i++) {
        s->pictures[i] = get_text(next_object(&item, &j, "file"), "file");
    }
    const cJSON *notes = cJSON_GetObjectItemCaseSensitive(v, "notes");
    s->n_notes = cJSON_IsArray(notes) ? cJSON_GetArraySize(notes) : 0;
    read_errors(r, v, &s->errors, &s->n_errors);
}

static void set_problem(char problem[MATCH_PROBLEM_LEN], const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(problem, MATCH_PROBLEM_LEN, fmt, ap);
    va_end(ap);
}

match_t *match_read(const char *json_text, size_t len, char problem[MATCH_PROBLEM_LEN]) {
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(json_text, len, &end, false);
    if (!root) {
        int line = 1;
        for (const char *p = json_text; end && p < end; p++) {
            line += *p == '\n';
        }
        set_problem(problem, "line %d: not JSON", line);
        return NULL;
    }
    const char *format = get_text(root, "format");
    if (!format || strncmp(format, "owmc-match/", 11) != 0) {
        set_problem(problem, "not a match file: no \"format\": \"%s\"", FORMAT);
        cJSON_Delete(root);
        return NULL;
    }
    if (strcmp(format, FORMAT) != 0) {
        set_problem(problem, "format %s: this station reads %s", format, FORMAT);
        cJSON_Delete(root);
        return NULL;
    }
    const cJSON *match = cJSON_GetObjectItemCaseSensitive(root, "match");
    const cJSON *stages = cJSON_GetObjectItemCaseSensitive(root, "stages");
    if (!cJSON_IsObject(match) || !get_text(match, "name") || !cJSON_IsArray(stages) || !cJSON_GetArraySize(stages)) {
        set_problem(problem, "a match file needs a match with a name, and stages");
        cJSON_Delete(root);
        return NULL;
    }

    match_t *m = calloc(1, sizeof *m);
    m->json = root;
    m->ignored = calloc(IGNORED_MAX, sizeof *m->ignored);
    reader_t r = {.m = m};
    static const char *const KNOWN[] = {"format", "match", "defs", "stages", NULL};
    static const char *const MATCH_KNOWN[] = {"name", "date", "word", "classes", "rules", "notes", "errors", "by_hand", NULL};
    check_keys(&r, root, KNOWN);
    strcpy(r.path, "match");
    check_keys(&r, match, MATCH_KNOWN);
    read_errors(&r, match, &m->errors, &m->n_errors);
    r.path[0] = 0;
    m->name = get_text(match, "name");
    m->date = get_text(match, "date");
    m->word = get_text(match, "word");
    const cJSON *defs = cJSON_GetObjectItemCaseSensitive(root, "defs");
    m->stages = objects_of(&r, stages, "stages", NULL, sizeof *m->stages, &m->n_stages);
    m->by_hand = m->n_stages == 1 && cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(match, "by_hand"));
    if (m->n_stages == 0) {
        set_problem(problem, "a match file needs a match with a name, and stages");
        match_free(m);
        return NULL;
    }
    const cJSON *item = stages->child;
    int j = -1;
    for (int i = 0; i < m->n_stages; i++) {
        const cJSON *st = next_object(&item, &j, NULL);
        snprintf(r.path, sizeof r.path, "stages[%d]", j);
        read_stage(&r, st, defs, &m->stages[i]);
        if (!m->stages[i].id) {             /* kept, named "?", and said (it can't be planned) */
            m->stages[i].id = "?";
            m->stages[i].no_id = true;
        }
    }
    return m;
}

void match_free(match_t *m) {
    if (!m) {
        return;
    }
    for (int i = 0; i < m->n_stages; i++) {
        match_stage_t *s = &m->stages[i];
        for (int j = 0; j < s->n_targets; j++) {
            free(s->targets[j].parts);
            free(s->targets[j].zones);
        }
        for (int j = 0; j < s->n_places; j++) {
            free(s->places[j].outline);
        }
        for (int j = 0; j < s->n_props; j++) {
            free(s->props[j].line);
            free(s->props[j].outline);
        }
        for (int j = 0; j < s->n_steps; j++) {
            free(s->steps[j].engage);
        }
        free(s->places);
        free(s->targets);
        free(s->props);
        free(s->steps);
        free(s->variants);
        free(s->pictures);
        free(s->errors);
    }
    free(m->errors);
    for (int i = 0; i < m->n_ignored; i++) {
        free(m->ignored[i]);
    }
    free(m->ignored);
    free(m->stages);
    cJSON_Delete(m->json);
    free(m);
}

const char *match_word(const match_t *m) {
    return m->word ? m->word : "Stage";
}

const match_target_t *match_find_target(const match_stage_t *s, const char *id) {
    for (int i = 0; id && i < s->n_targets; i++) {
        if (s->targets[i].id && strcmp(s->targets[i].id, id) == 0) {
            return &s->targets[i];
        }
    }
    return NULL;
}

const match_place_t *match_find_place(const match_stage_t *s, const char *id) {
    for (int i = 0; id && i < s->n_places; i++) {
        if (s->places[i].id && strcmp(s->places[i].id, id) == 0) {
            return &s->places[i];
        }
    }
    return NULL;
}

match_range_t match_range_from(const match_stage_t *s, const match_place_t *place, const match_target_t *t) {
    (void)s;
    if (place && place->range.set) {
        return place->range;
    }
    return t ? t->range : (match_range_t){0};
}

double match_range_m(match_range_t r) {
    return r.yards ? r.value * 0.9144 : r.value;
}
