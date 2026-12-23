/*
 * The match file (owmc-match/2) read into match_model.h's structures. Lenient: what is not known, and what is not of
 * its kind (a word for a number, a list's item of the wrong shape), is skipped and named in `ignored`; only a file that
 * is not a match file is refused.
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
    int more;                       /* ignored past IGNORED_MAX: counted in the last line */
} reader_t;

static void note_ignored(reader_t *r, const char *fmt, ...) {
    if (!r) {
        return;                     /* looked at only, and named where it is read */
    }
    match_t *m = r->m;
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
    for (int i = 0; i < m->n_ignored; i++) {
        if (strcmp(m->ignored[i], line) == 0) {
            free(line);             /* a field read twice is named once */
            return;
        }
    }
    if (m->n_ignored >= IGNORED_MAX) {
        r->more++;
        free(line);
        return;
    }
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

/* A field's value; NULL when it is left out or null, and, named, when it is not of its kind */
static const cJSON *get_field(reader_t *r, const cJSON *obj, const char *key, cJSON_bool (*is)(const cJSON *),
                              const char *kind) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!v || cJSON_IsNull(v)) {
        return NULL;
    }
    if (!is(v)) {
        note_ignored(r, "%s: not %s", key, kind);
        return NULL;
    }
    return v;
}

static const char *get_text(reader_t *r, const cJSON *obj, const char *key) {
    const cJSON *v = get_field(r, obj, key, cJSON_IsString, "text");
    return v && v->valuestring[0] ? v->valuestring : NULL;
}

static bool get_number(reader_t *r, const cJSON *obj, const char *key, double *out) {
    const cJSON *v = get_field(r, obj, key, cJSON_IsNumber, "a number");
    if (!v) {
        return false;
    }
    *out = v->valuedouble;
    return true;
}

static int get_count(reader_t *r, const cJSON *obj, const char *key) {
    double d;
    if (!get_number(r, obj, key, &d)) {
        return -1;
    }
    if (d < 0 || d > 100000 || d != floor(d)) {
        note_ignored(r, "%s: not a whole number", key);
        return -1;
    }
    return (int)d;
}

static bool get_bool(reader_t *r, const cJSON *obj, const char *key, bool fallback) {
    const cJSON *v = get_field(r, obj, key, cJSON_IsBool, "true or false");
    return v ? cJSON_IsTrue(v) : fallback;
}

/* An enum from its name; an unknown name is noted and gives `fallback`. */
static int get_enum(reader_t *r, const cJSON *obj, const char *key, const char *const *names, int fallback) {
    const char *s = get_text(r, obj, key);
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
        } else if (need && !get_text(NULL, item, need)) {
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
        if (cJSON_IsObject(v) && (!need || get_text(NULL, v, need))) {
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

/* An object inside another (its time, its range), its keys looked at and its place added to the path until close_object();
 * NULL, with nothing to close, when there is none */
static const cJSON *open_object(reader_t *r, const cJSON *obj, const char *key, const char *const *known, char *saved) {
    const cJSON *v = get_field(r, obj, key, cJSON_IsObject, "an object");
    if (v) {
        push_path(r, saved, "%s", key);
        check_keys(r, v, known);
    }
    return v;
}

static void close_object(reader_t *r, const char *saved) {
    strcpy(r->path, saved);
}

/* ---- the small shapes ---------------------------------------------------------------------------------------- */

static const char *const SHAPES[] = {"", "round", "rect", "other", NULL};

static match_point_t point_of(reader_t *r, const cJSON *v) {
    static const char *const KNOWN[] = {"x", "y", NULL};
    match_point_t p = {0};
    check_keys(r, v, KNOWN);
    const bool x = get_number(r, v, "x", &p.x), y = get_number(r, v, "y", &p.y);
    p.set = x && y;
    for (int i = 0; i < 2; i++) {
        if (!cJSON_GetObjectItemCaseSensitive(v, KNOWN[i])) {
            note_ignored(r, "%s: missing", KNOWN[i]);
        }
    }
    return p;
}

static match_point_t read_point(reader_t *r, const cJSON *obj, const char *key) {
    char saved[sizeof r->path];
    match_point_t p = {0};
    const cJSON *v = get_field(r, obj, key, cJSON_IsObject, "an object");
    if (v) {
        push_path(r, saved, "%s", key);
        p = point_of(r, v);
        close_object(r, saved);
    }
    return p;
}

static match_point_t *read_line(reader_t *r, const cJSON *obj, const char *key, int *n) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    match_point_t *pts = objects_of(r, v, key, NULL, sizeof *pts, n);
    const cJSON *item = cJSON_IsArray(v) ? v->child : NULL;
    int i = -1;
    for (int k = 0; k < *n; k++) {
        const cJSON *at = next_object(&item, &i, NULL);
        char saved[sizeof r->path];
        push_path(r, saved, "%s[%d]", key, i);
        pts[k] = point_of(r, at);
        close_object(r, saved);
    }
    return pts;
}

static match_range_t read_range(reader_t *r, const cJSON *obj) {
    static const char *const KNOWN[] = {"m", "yd", "approx", NULL};
    char saved[sizeof r->path];
    match_range_t out = {0};
    const cJSON *v = open_object(r, obj, "range", KNOWN, saved);
    if (!v) {
        return out;
    }
    double m, yd;
    const bool has_m = get_number(r, v, "m", &m), has_yd = get_number(r, v, "yd", &yd);
    if (has_m) {
        out = (match_range_t){.set = true, .value = m};
        if (has_yd) {
            note_ignored(r, "yd: m is used");
        }
    } else if (has_yd) {
        out = (match_range_t){.set = true, .value = yd, .yards = true};
    }
    out.approx = get_bool(r, v, "approx", false) && out.set;
    close_object(r, saved);
    return out;
}

static match_time_t read_time(reader_t *r, const cJSON *obj) {
    static const char *const KNOWN[] = {"s", "text", NULL};
    char saved[sizeof r->path];
    match_time_t t = {0};
    const cJSON *v = open_object(r, obj, "time", KNOWN, saved);
    if (v) {
        t.has_s = get_number(r, v, "s", &t.s);
        t.text = get_text(r, v, "text");
        close_object(r, saved);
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
        char saved[sizeof r->path];
        push_path(r, saved, "%s[%d]", key, j);
        check_keys(r, p, KNOWN);
        parts[i].name = get_text(r, p, "name");
        parts[i].shape = get_enum(r, p, "shape", SHAPES, MATCH_SHAPE_NONE);
        get_number(r, p, "w_mm", &parts[i].w_mm);
        get_number(r, p, "h_mm", &parts[i].h_mm);
        parts[i].colour = get_text(r, p, "colour");
        close_object(r, saved);
    }
    return parts;
}

/* ---- targets, places, props, steps ---------------------------------------------------------------------------- */

static const char *const TARGET_LOOKS[] = {"other", "plate", "rack", "spinner", "star", "popper", "rings", "figure",
                                           "clay", NULL};

/* A target's own fields over its kind's (defs): called for the def first, then for the target. */
static void read_target_body(reader_t *r, const cJSON *v, match_target_t *t) {
    const char *s;
    if ((s = get_text(r, v, "label"))) {
        t->label = s;
    }
    if ((s = get_text(r, v, "look"))) {
        t->look_name = s;
        t->look = get_enum(r, v, "look", TARGET_LOOKS, MATCH_TARGET_OTHER);
    }
    if (get_text(r, v, "shape")) {
        t->shape = get_enum(r, v, "shape", SHAPES, MATCH_SHAPE_NONE);
    }
    get_number(r, v, "w_mm", &t->w_mm);
    get_number(r, v, "h_mm", &t->h_mm);
    if (cJSON_GetObjectItemCaseSensitive(v, "parts")) {
        free(t->parts);
        t->parts = read_parts(r, cJSON_GetObjectItemCaseSensitive(v, "parts"), "parts", &t->n_parts);
    }
    if (cJSON_GetObjectItemCaseSensitive(v, "zones")) {
        free(t->zones);
        t->zones = read_parts(r, cJSON_GetObjectItemCaseSensitive(v, "zones"), "zones", &t->n_zones);
    }
    if ((s = get_text(r, v, "size_text"))) {
        t->size_text = s;
    }
    if ((s = get_text(r, v, "colour"))) {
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
    static const char *const MOTION_KNOWN[] = {"look", "activated_by", "text", NULL};
    check_keys(r, v, KNOWN);
    t->id = get_text(r, v, "id");
    const char *use = get_text(r, v, "use");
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
    t->range = read_range(r, v);
    t->at = read_point(r, v, "at");
    t->side = get_enum(r, v, "side", SIDES, MATCH_SIDE_NONE);
    t->has_angle = get_number(r, v, "angle_deg", &t->angle_deg);
    char saved[sizeof r->path];
    const cJSON *motion = open_object(r, v, "motion", MOTION_KNOWN, saved);
    if (motion) {
        t->moves = true;
        t->motion_text = get_text(r, motion, "text");
        t->activated_by = get_text(r, motion, "activated_by");
        close_object(r, saved);
    }
}

static void read_place(reader_t *r, const cJSON *v, const cJSON *defs, match_place_t *p) {
    (void)defs;
    static const char *const KNOWN[] = {"id", "label", "look", "on", "at", "outline", "range", "text", NULL};
    static const char *const LOOKS[] = {"other", "area", "point", NULL};
    check_keys(r, v, KNOWN);
    p->id = get_text(r, v, "id");
    p->label = get_text(r, v, "label");
    p->look = get_enum(r, v, "look", LOOKS, MATCH_PLACE_OTHER);
    p->on = get_text(r, v, "on");
    p->text = get_text(r, v, "text");
    p->at = read_point(r, v, "at");
    p->outline = read_line(r, v, "outline", &p->n_outline);
    p->range = read_range(r, v);
}

static void read_prop(reader_t *r, const cJSON *v, const cJSON *defs, match_prop_t *p) {
    (void)defs;
    static const char *const KNOWN[] = {"id", "label", "look", "at", "line", "outline", "text", NULL};
    static const char *const LOOKS[] = {"other", "wall", "fault_line", "barricade", "port", "barrel", "tyre", "table",
                                        "vehicle", "start", NULL};
    check_keys(r, v, KNOWN);
    p->id = get_text(r, v, "id");
    p->label = get_text(r, v, "label");
    p->look = get_enum(r, v, "look", LOOKS, MATCH_PROP_OTHER);
    p->text = get_text(r, v, "text");
    p->at = read_point(r, v, "at");
    p->line = read_line(r, v, "line", &p->n_line);
    p->outline = read_line(r, v, "outline", &p->n_outline);
}

static void read_step(reader_t *r, const cJSON *v, const cJSON *defs, match_step_t *st) {
    (void)defs;
    static const char *const KNOWN[] = {"place", "engage", "order", "time", "exposures", "repeat", "counts", "shooter",
                                        "firearm", "text", NULL};
    static const char *const ENGAGE_KNOWN[] = {"target", "part", "rounds", "hits", "until_hit", NULL};
    static const char *const ORDERS[] = {"fixed", "any", NULL};
    static const char *const EXPOSURES_KNOWN[] = {"count", "s", NULL};
    char saved[sizeof r->path];
    check_keys(r, v, KNOWN);
    st->place = get_text(r, v, "place");
    const cJSON *engage = cJSON_GetObjectItemCaseSensitive(v, "engage");
    st->engage = objects_of(r, engage, "engage", NULL, sizeof *st->engage, &st->n_engage);
    const cJSON *item = cJSON_IsArray(engage) ? engage->child : NULL;
    int j = -1;
    for (int i = 0; i < st->n_engage; i++) {
        const cJSON *e = next_object(&item, &j, NULL);
        push_path(r, saved, "engage[%d]", j);
        check_keys(r, e, ENGAGE_KNOWN);
        st->engage[i].target = get_text(r, e, "target");
        st->engage[i].part = get_text(r, e, "part");
        st->engage[i].rounds = get_count(r, e, "rounds");
        st->engage[i].hits = get_count(r, e, "hits");
        st->engage[i].until_hit = get_bool(r, e, "until_hit", false);
        close_object(r, saved);
    }
    st->any_order = get_enum(r, v, "order", ORDERS, 0) == 1;
    st->time = read_time(r, v);
    const cJSON *exp = open_object(r, v, "exposures", EXPOSURES_KNOWN, saved);
    st->exposures = exp ? get_count(r, exp, "count") : -1;
    if (exp) {
        get_number(r, exp, "s", &st->exposure_s);
        close_object(r, saved);
    }
    st->repeat = get_count(r, v, "repeat");
    st->counts = get_bool(r, v, "counts", true);
    st->shooter = get_text(r, v, "shooter");
    st->firearm = get_text(r, v, "firearm");
    st->text = get_text(r, v, "text");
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
        (*out)[i] = (match_error_t){.what = get_text(r, e, "what"), .printed = get_text(r, e, "printed"),
                                    .did = get_text(r, e, "did")};
        close_object(r, saved);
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
    static const char *const FRAME_KNOWN[] = {"unit", "text", NULL};
    static const char *const VARIANT_KNOWN[] = {"for", "time", "rounds", "steps", "steps_complete", "text", NULL};
    static const char *const PICTURE_KNOWN[] = {"file", "text", NULL};
    check_keys(r, v, KNOWN);
    s->id = get_text(r, v, "id");
    s->name = get_text(r, v, "name");
    s->group = get_text(r, v, "group");
    s->start = get_text(r, v, "start");
    s->ready = get_text(r, v, "ready");
    s->equipment = get_text(r, v, "equipment");
    s->places_text = get_text(r, v, "places_text");
    s->brief = get_text(r, v, "brief");
    s->time = read_time(r, v);
    s->rounds = get_count(r, v, "rounds");
    s->has_points = get_number(r, v, "points", &s->points);
    char saved[sizeof r->path];
    const cJSON *frame = open_object(r, v, "frame", FRAME_KNOWN, saved);
    s->frame = MATCH_FRAME_NONE;
    if (frame) {
        s->frame = get_enum(r, frame, "unit", FRAMES, MATCH_FRAME_NONE);
        close_object(r, saved);
    }
    EACH("places", NULL, places, n_places, match_place_t, read_place);
    EACH("targets", "id", targets, n_targets, match_target_t, read_target);  /* a target is known by its id */
    EACH("props", NULL, props, n_props, match_prop_t, read_prop);
    EACH("steps", NULL, steps, n_steps, match_step_t, read_step);
    s->steps_complete = get_bool(r, v, "steps_complete", false);
    const cJSON *vars = cJSON_GetObjectItemCaseSensitive(v, "variants");
    s->variants = objects_of(r, vars, "variants", NULL, sizeof *s->variants, &s->n_variants);
    const cJSON *item = cJSON_IsArray(vars) ? vars->child : NULL;
    int j = -1;
    for (int i = 0; i < s->n_variants; i++) {
        const cJSON *va = next_object(&item, &j, NULL);
        push_path(r, saved, "variants[%d]", j);
        check_keys(r, va, VARIANT_KNOWN);
        s->variants[i].who = get_text(r, va, "for");
        s->variants[i].time = read_time(r, va);
        s->variants[i].rounds = get_count(r, va, "rounds");
        s->variants[i].text = get_text(r, va, "text");
        close_object(r, saved);
    }
    const cJSON *pics = cJSON_GetObjectItemCaseSensitive(v, "pictures");
    s->pictures = objects_of(r, pics, "pictures", "file", sizeof *s->pictures, &s->n_pictures);
    item = cJSON_IsArray(pics) ? pics->child : NULL;
    j = -1;
    for (int i = 0; i < s->n_pictures; i++) {
        const cJSON *pic = next_object(&item, &j, "file");
        push_path(r, saved, "pictures[%d]", j);
        check_keys(r, pic, PICTURE_KNOWN);
        s->pictures[i] = get_text(r, pic, "file");
        close_object(r, saved);
    }
    const cJSON *notes = cJSON_GetObjectItemCaseSensitive(v, "notes");
    if (notes && !cJSON_IsArray(notes)) {
        note_ignored(r, "notes: not a list");
    }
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
    const char *format = get_text(NULL, root, "format");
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
    if (!cJSON_IsObject(match) || !get_text(NULL, match, "name") || !cJSON_IsArray(stages) || !cJSON_GetArraySize(stages)) {
        set_problem(problem, "a match file needs a match with a name, and stages");
        cJSON_Delete(root);
        return NULL;
    }

    match_t *m = calloc(1, sizeof *m);
    m->json = root;
    m->ignored = calloc(IGNORED_MAX + 1, sizeof *m->ignored);
    reader_t r = {.m = m};
    static const char *const KNOWN[] = {"format", "match", "defs", "stages", NULL};
    static const char *const MATCH_KNOWN[] = {"name", "date", "word", "classes", "rules", "notes", "errors", "by_hand", NULL};
    check_keys(&r, root, KNOWN);
    strcpy(r.path, "match");
    check_keys(&r, match, MATCH_KNOWN);
    read_errors(&r, match, &m->errors, &m->n_errors);
    m->name = get_text(&r, match, "name");
    m->date = get_text(&r, match, "date");
    m->word = get_text(&r, match, "word");
    m->by_hand = get_bool(&r, match, "by_hand", false);
    r.path[0] = 0;
    const cJSON *defs = get_field(&r, root, "defs", cJSON_IsObject, "an object");
    m->stages = objects_of(&r, stages, "stages", NULL, sizeof *m->stages, &m->n_stages);
    m->by_hand = m->by_hand && m->n_stages == 1;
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
    if (r.more > 0) {
        char *line = malloc(40);
        if (line) {
            snprintf(line, 40, "and %d more", r.more);
            m->ignored[m->n_ignored++] = line;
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
