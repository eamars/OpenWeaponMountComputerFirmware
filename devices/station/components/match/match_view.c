/*
 * The match's first page and a stage's page, made from the match file's elements by the rules of ADR-035 ("The
 * screens are made from the match file"):
 *   - a part is shown only when the stage holds its data: no empty column, no blank box, no made-up value;
 *   - what is missing and matters is said where it would be, with a tag;
 *   - the main action is the next thing the stage needs, and a button that cannot act is not drawn;
 *   - room follows the amount: what does not fit goes to its own page, as a button, never smaller than 24 px.
 * Whether a stage needs ranges follows from the shooter's rifle for the match, never from the file: with no rifle
 * (a pistol, a shotgun) there are no holds to work out, so nothing asks for a range.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "match_view_internal.h"

#define BODY_Y 192                      /* the page's body, between the header's lines and the keys' line */
#define BODY_H 448
#define KEYS_Y 656

/* ---- small parts ------------------------------------------------------------------------------------------------- */

lv_obj_t *mv_box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, int radius) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_scrollable(o, false);
    return o;
}

lv_obj_t *mv_text(lv_obj_t *parent, int x, int y, int w, int h, const char *text, const lv_font_t *font,
                  lv_color_t colour, bool wrap) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_label_set_text(l, text ? text : "");
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, colour, 0);
    lv_obj_set_pos(l, x, y);
    lv_label_set_long_mode(l, wrap ? LV_LABEL_LONG_MODE_WRAP : LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(l, w, wrap ? h : lv_font_get_line_height(font));
    return l;
}

lv_obj_t *mv_tag(lv_obj_t *parent, int x, int y, const char *text, const lv_font_t *font) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, MV_INK, 0);
    lv_obj_set_style_bg_color(l, MV_TAG_BG, 0);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(l, 10, 0);
    lv_obj_set_style_pad_hor(l, 12, 0);
    lv_obj_set_style_pad_ver(l, 2, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

/* A button: a grey card with its words centred, a second line under them. */
static lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, const char *label, const char *sub,
                        const match_view_opts_t *o, bool main) {
    lv_obj_t *b = mv_box(parent, x, y, w, h, main ? MV_MAIN : MV_CARD, MV_RADIUS);
    const lv_font_t *f = o->fonts.body, *c = o->fonts.caption;
    int lh = lv_font_get_line_height(f), ch = sub ? lv_font_get_line_height(c) : 0;
    int top = (h - lh - ch) / 2;
    lv_obj_t *l = mv_text(b, 12, top, w - 24, lh, label, f, main ? MV_ON : MV_INK, false);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (sub) {
        l = mv_text(b, 12, top + lh, w - 24, ch, sub, c, main ? MV_ON_SOFT : MV_CAPTION, false);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
    return b;
}

static void back_button(lv_obj_t *parent, int x, int y) {
    lv_obj_t *b = mv_box(parent, x, y, MV_BUTTON, MV_BUTTON, MV_CARD, MV_RADIUS);
    static const lv_point_precise_t chevron[] = {{58, 28}, {38, 48}, {58, 68}};
    lv_obj_t *l = lv_line_create(b);
    lv_obj_remove_style_all(l);
    lv_line_set_points(l, chevron, 3);
    lv_obj_set_style_line_width(l, 6, 0);
    lv_obj_set_style_line_color(l, MV_INK, 0);
    lv_obj_set_style_line_rounded(l, true, 0);
}

static void rail(lv_obj_t *scr, const match_view_opts_t *o) {
    static const char *const PARTS[] = {"Match", "Weather", "Rifles", "Settings"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *c = mv_box(scr, MV_EDGE, MV_EDGE + i * (122 + MV_GAP), MV_RAIL_W, 122, i ? MV_CARD : MV_CURRENT,
                             MV_RADIUS);
        lv_obj_t *l = mv_text(c, 0, (122 - lv_font_get_line_height(o->fonts.body)) / 2, MV_RAIL_W,
                              lv_font_get_line_height(o->fonts.body), PARTS[i], o->fonts.body, MV_INK, false);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
}

static void key_strip(lv_obj_t *scr, const match_view_opts_t *o, const char *const *keys, int n) {
    int x = MV_X0;
    for (int i = 0; i + 1 < n; i += 2) {
        lv_obj_t *k = lv_label_create(scr);
        lv_obj_remove_style_all(k);
        lv_label_set_text(k, keys[i]);
        lv_obj_set_style_text_font(k, o->fonts.caption, 0);
        lv_obj_set_style_text_color(k, MV_INK, 0);
        lv_obj_set_style_border_color(k, MV_CAPTION, 0);
        lv_obj_set_style_border_width(k, 2, 0);
        lv_obj_set_style_radius(k, 8, 0);
        lv_obj_set_style_pad_hor(k, 8, 0);
        lv_obj_set_pos(k, x, KEYS_Y + 6);
        lv_obj_update_layout(k);
        x += lv_obj_get_width(k) + 8;
        lv_obj_t *w = mv_text(scr, x, KEYS_Y + 8, 300, 0, keys[i + 1], o->fonts.caption, MV_CAPTION, false);
        lv_label_set_long_mode(w, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_width(w, LV_SIZE_CONTENT);
        lv_obj_update_layout(w);
        x += lv_obj_get_width(w) + 24;
    }
}

static lv_obj_t *new_screen(lv_obj_t *parent) {
    lv_obj_t *scr = mv_box(parent, 0, 0, MV_W, MV_H, MV_PAGE, 0);
    return scr;
}

/* "%g" with at most two decimals, without trailing zeros. */
static void number(char *out, size_t n, double v) {
    snprintf(out, n, "%.2f", v);
    char *p = out + strlen(out) - 1;
    while (p > out && *p == '0') {
        *p-- = 0;
    }
    if (*p == '.') {
        *p = 0;
    }
}

static void range_words(char *out, size_t n, match_range_t r) {
    char v[16];
    number(v, sizeof v, r.value);
    snprintf(out, n, "%s%s %s", r.approx ? "≈" : "", v, r.yards ? "yd" : "m");
}

static void time_words(char *out, size_t n, match_time_t t) {
    if (t.has_s) {
        char v[16];
        number(v, sizeof v, t.s);
        snprintf(out, n, "%s s", v);
    } else {
        snprintf(out, n, "%s", t.text ? t.text : "");
    }
}

/* ---- what a stage holds ------------------------------------------------------------------------------------------ */

typedef struct {
    const match_target_t *t;
    match_range_t range;
} row_t;

#define ROWS_MAX 64

/* The dope's rows: each target at each range it is shot from (a firing point's range counts for its targets), in the
 * order of the course of fire, then the targets the course does not name. No-shoots are not shot at: no row. */
static int table_rows(const match_stage_t *s, row_t *rows) {
    int n = 0;
    for (int i = 0; i < s->n_steps; i++) {
        const match_place_t *place = match_find_place(s, s->steps[i].place);
        for (int j = 0; j < s->steps[i].n_engage; j++) {
            const match_target_t *t = match_find_target(s, s->steps[i].engage[j].target);
            if (!t || t->role == MATCH_ROLE_NO_SHOOT) {
                continue;
            }
            match_range_t r = match_range_from(s, place, t);
            bool dup = false;
            for (int k = 0; k < n; k++) {
                dup |= rows[k].t == t && rows[k].range.set == r.set && rows[k].range.value == r.value;
            }
            if (!dup && n < ROWS_MAX) {
                rows[n++] = (row_t){t, r};
            }
        }
    }
    for (int i = 0; i < s->n_targets; i++) {
        const match_target_t *t = &s->targets[i];
        bool named = false;
        for (int k = 0; k < n; k++) {
            named |= rows[k].t == t;
        }
        if (!named && t->role != MATCH_ROLE_NO_SHOOT && n < ROWS_MAX) {
            rows[n++] = (row_t){t, t->range};
        }
    }
    return n;
}

/* A target's size in mil at a range: one plate, its plates largest to smallest, or its centre zone. */
static bool size_mil(const match_target_t *t, match_range_t r, char *out, size_t n) {
    if (!r.set) {
        return false;
    }
    double m = match_range_m(r);
    if (m <= 0) {
        return false;
    }
    char a[12], b[12];                  /* a size in mil: a few digits */
    if (t->w_mm > 0) {
        number(a, sizeof a, t->w_mm / m);
        snprintf(out, n, "%s", a);
        return true;
    }
    double big = 0, small = 1e9;
    for (int i = 0; i < t->n_parts; i++) {
        if (t->parts[i].w_mm > 0) {
            big = fmax(big, t->parts[i].w_mm);
            small = fmin(small, t->parts[i].w_mm);
        }
    }
    if (big > 0) {
        number(a, sizeof a, big / m);
        number(b, sizeof b, small / m);
        if (big == small) {
            snprintf(out, n, "%s", a);
        } else {
            snprintf(out, n, "%s–%s", a, b);
        }
        return true;
    }
    for (int i = 0; i < t->n_zones; i++) {
        if (t->zones[i].w_mm > 0) {
            number(a, sizeof a, t->zones[i].w_mm / m);
            snprintf(out, n, "%s %s", t->zones[i].name ? t->zones[i].name : "", a);
            return true;
        }
    }
    return false;
}

static void target_words(const match_target_t *t, char *out, size_t n) {
    out[0] = 0;
    const char *parts[5] = {
        t->role == MATCH_ROLE_STOP ? "stop plate" : NULL,
        t->moves ? (t->motion_text ? t->motion_text : "moves") : NULL,
        t->label, t->colour, t->size_text,
    };
    for (int i = 0; i < 5; i++) {
        if (parts[i] && parts[i][0]) {
            size_t len = strlen(out);
            snprintf(out + len, n - len, "%s%s", len ? " • " : "", parts[i]);
        }
    }
}

typedef struct {
    bool any_range, any_size, any_angle, any_missing;
} columns_t;

static columns_t table_columns(const row_t *rows, int n) {
    columns_t c = {0};
    char tmp[32];
    for (int i = 0; i < n; i++) {
        c.any_range |= rows[i].range.set;
        c.any_missing |= !rows[i].range.set;
        c.any_size |= size_mil(rows[i].t, rows[i].range, tmp, sizeof tmp);
        c.any_angle |= rows[i].t->has_angle;
    }
    return c;
}

/* ---- the stage's parts ----------------------------------------------------------------------------------------- */

#define COL_TARGET 300
#define COL_RANGE 160
#define COL_SIZE 190
#define COL_ANGLE 100
#define TABLE_HEAD 40

static int table_height(int n, const match_view_opts_t *o) {
    return TABLE_HEAD + n * (80 + 8) + (o->rifle && !o->resolver ? 40 : 0);
}

static int table_width(columns_t c, bool rifle) {
    return COL_TARGET + ((c.any_range || rifle) ? COL_RANGE : 0) + (c.any_size ? COL_SIZE : 0) +
           (c.any_angle ? COL_ANGLE : 0);
}

/* The dope as the matchbook's target table, filled: each row a card read, not pressed. Returns rows shown. */
static int draw_table(lv_obj_t *scr, int x, int y, int w, int h, const row_t *rows, int n, columns_t c,
                      const match_view_opts_t *o) {
    const lv_font_t *cap = o->fonts.caption, *body = o->fonts.body;
    int cx = x + 16;
    mv_text(scr, cx, y, COL_TARGET - 16, 0, "Target", cap, MV_CAPTION, false);
    cx = x + COL_TARGET;
    bool range_col = c.any_range || o->rifle;
    if (range_col) {
        mv_text(scr, cx, y, COL_RANGE, 0, "Range", cap, MV_CAPTION, false);
        cx += COL_RANGE;
    }
    if (c.any_size) {
        mv_text(scr, cx, y, COL_SIZE, 0, "Size, mil", cap, MV_CAPTION, false);
        cx += COL_SIZE;
    }
    if (c.any_angle) {
        mv_text(scr, cx, y, COL_ANGLE, 0, "Angle", cap, MV_CAPTION, false);
    }
    int note_h = o->rifle && !o->resolver ? 40 : 0;
    int room = h - TABLE_HEAD - note_h;
    int row_h = 80;
    if (n * (row_h + 8) > room) {
        row_h = 64;
    }
    int fit = (room + 8) / (row_h + 8);
    int shown = n <= fit ? n : fit - 1;
    int ry = y + TABLE_HEAD;
    for (int i = 0; i < shown; i++, ry += row_h + 8) {
        const row_t *r = &rows[i];
        lv_obj_t *card = mv_box(scr, x, ry, w, row_h, MV_CARD, 16);
        int line2 = row_h >= 80;
        int ty = line2 ? 6 : (row_h - lv_font_get_line_height(body)) / 2;
        mv_text(card, 16, ty, COL_TARGET - 24, 0, r->t->id, body, MV_INK, false);
        if (line2) {
            char words[160];
            target_words(r->t, words, sizeof words);
            mv_text(card, 16, ty + lv_font_get_line_height(body), COL_TARGET - 24, 0, words, cap, MV_CAPTION, false);
        }
        int vx = COL_TARGET, vy = (row_h - lv_font_get_line_height(body)) / 2;
        if (range_col) {
            if (r->range.set) {
                char t[24];
                range_words(t, sizeof t, r->range);
                mv_text(card, vx, vy, COL_RANGE - 8, 0, t, body, MV_INK, false);
            } else if (o->rifle) {
                mv_tag(card, vx, vy, "Range?", body);
            }
            vx += COL_RANGE;
        }
        if (c.any_size) {
            char t[32];
            if (size_mil(r->t, r->range, t, sizeof t)) {
                mv_text(card, vx, vy, COL_SIZE - 8, 0, t, body, MV_INK, false);
            }
            vx += COL_SIZE;
        }
        if (c.any_angle && r->t->has_angle) {
            char t[16];
            number(t, sizeof t, r->t->angle_deg);
            strcat(t, "°");
            mv_text(card, vx, vy, COL_ANGLE - 8, 0, t, body, MV_INK, false);
        }
    }
    if (shown < n) {
        char t[48];
        snprintf(t, sizeof t, "%d more targets", n - shown);
        button(scr, x, ry, w, row_h, t, NULL, o, false);
        ry += row_h + 8;
    }
    if (note_h) {
        mv_text(scr, x + 16, y + h - note_h + 6, w - 16, 0, "Holds need the ballistic resolver", cap, MV_CAPTION,
                false);
    }
    return shown;
}

static void step_words(const match_stage_t *s, const match_step_t *st, char *what, size_t wn, char *how, size_t hn) {
    what[0] = how[0] = 0;
    /* every target, in any order and with no count: the brief's "engage the targets", said as such */
    int shoot = 0;
    bool counted = false;
    for (int i = 0; i < s->n_targets; i++) {
        shoot += s->targets[i].role != MATCH_ROLE_NO_SHOOT;
    }
    for (int j = 0; j < st->n_engage; j++) {
        counted |= st->engage[j].rounds > 0 || st->engage[j].hits > 0;
    }
    if (st->any_order && !counted && shoot > 2 && st->n_engage == shoot) {
        snprintf(what, wn, "All %d targets", shoot);
    }
    for (int j = 0; j < st->n_engage && !what[0]; j++) {
        const match_engage_t *e = &st->engage[j];
        size_t len = strlen(what);
        char count[32] = "";
        if (e->until_hit) {
            snprintf(count, sizeof count, e->hits > 1 ? " %d hits" : " until hit", e->hits);
        } else if (e->rounds > 0) {
            snprintf(count, sizeof count, " ×%d", e->rounds);
        } else if (e->hits > 0) {
            snprintf(count, sizeof count, " %d hits", e->hits);
        }
        snprintf(what + len, wn - len, "%s%s%s%s%s", j ? " · " : "", e->target ? e->target : "?",
                 e->part ? " " : "", e->part ? e->part : "", count);
    }
    char t[48], exp[32], rep[24], sec[16];
    const char *flags[8] = {0};
    int nf = 0;
    if (st->any_order) {
        flags[nf++] = "any order";
    }
    if (st->exposures > 0) {
        number(sec, sizeof sec, st->exposure_s);
        snprintf(exp, sizeof exp, "%d × %s s", st->exposures, sec);
        flags[nf++] = exp;
    }
    if (st->time.has_s || st->time.text) {
        time_words(t, sizeof t, st->time);
        flags[nf++] = t;
    }
    if (st->repeat > 1) {
        snprintf(rep, sizeof rep, "%d strings", st->repeat);
        flags[nf++] = rep;
    }
    if (!st->counts) {
        flags[nf++] = "sighters";
    }
    if (st->shooter) {
        flags[nf++] = st->shooter;
    }
    if (st->firearm) {
        flags[nf++] = st->firearm;
    }
    for (int i = 0; i < nf; i++) {
        size_t len = strlen(how);
        snprintf(how + len, hn - len, "%s%s", i ? " • " : "", flags[i]);
    }
}

#define STEP_H 48                       /* a step's line */
#define STEP_HOW_H 76                   /* with a line of how under it */
#define COURSE_HEAD 40

static int step_height(const match_stage_t *s, const match_step_t *st) {
    char what[200], how[160];
    step_words(s, st, what, sizeof what, how, sizeof how);
    return how[0] ? STEP_HOW_H : STEP_H;
}

/* The height the whole course of fire takes. */
static int course_height(const match_stage_t *s) {
    int h = COURSE_HEAD + (s->n_variants ? 32 * s->n_variants + 8 : 0);
    for (int i = 0; i < s->n_steps; i++) {
        h += step_height(s, &s->steps[i]);
    }
    return h;
}

/* The course of fire, a step a line: where from, what, and how. Returns rows shown. */
static int draw_course(lv_obj_t *scr, int x, int y, int w, int h, const match_stage_t *s, const match_view_opts_t *o) {
    const lv_font_t *cap = o->fonts.caption, *body = o->fonts.body;
    char t[64];
    mv_text(scr, x, y, w / 2, 0, "Course of fire", cap, MV_CAPTION, false);
    if (!s->steps_complete) {
        lv_obj_t *tag = mv_tag(scr, x, y - 2, "Open: see the brief", cap);
        lv_obj_update_layout(tag);
        lv_obj_set_x(tag, x + w - lv_obj_get_width(tag));
    } else {
        snprintf(t, sizeof t, "%d step%s", s->n_steps, s->n_steps == 1 ? "" : "s");
        lv_obj_t *l = mv_text(scr, x + w / 2, y, w / 2, 0, t, cap, MV_CAPTION, false);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
    }
    int variants_h = s->n_variants ? 32 * s->n_variants + 8 : 0;
    int bottom = y + h - variants_h, vy = y + COURSE_HEAD, shown = 0;
    for (int i = 0; i < s->n_steps; i++) {
        const match_step_t *st = &s->steps[i];
        int sh = step_height(s, st);
        bool last = i == s->n_steps - 1;
        if (vy + sh > bottom - (last ? 0 : STEP_H)) {
            break;                      /* keep a line for "N more steps" */
        }
        char what[200], how[160];
        step_words(s, st, what, sizeof what, how, sizeof how);
        int pw = 96;
        mv_text(scr, x, vy + 6, pw - 8, 0, st->place ? st->place : "—", cap, MV_CAPTION, false);
        mv_text(scr, x + pw, vy, w - pw, 0, what, body, MV_INK, false);
        if (how[0]) {
            mv_text(scr, x + pw, vy + 38, w - pw, 0, how, cap, MV_CAPTION, false);
        }
        vy += sh;
        shown++;
    }
    if (shown < s->n_steps) {
        snprintf(t, sizeof t, "%d more step%s", s->n_steps - shown, s->n_steps - shown == 1 ? "" : "s");
        mv_text(scr, x + 96, vy, w - 96, 0, t, body, MV_INK, false);
    }
    for (int i = 0; i < s->n_variants; i++) {
        const match_variant_t *v = &s->variants[i];
        char tw[48] = "", line[200];
        time_words(tw, sizeof tw, v->time);
        snprintf(line, sizeof line, "%s:", v->who ? v->who : "?");
        if (tw[0]) {
            size_t len = strlen(line);
            snprintf(line + len, sizeof line - len, " %s", tw);
        }
        if (v->rounds >= 0) {
            size_t len = strlen(line);
            snprintf(line + len, sizeof line - len, "%s %d rounds", tw[0] ? " •" : "", v->rounds);
        }
        if (!tw[0] && v->rounds < 0 && v->text) {
            size_t len = strlen(line);
            snprintf(line + len, sizeof line - len, " %s", v->text);
        }
        mv_text(scr, x, y + h - variants_h + 8 + i * 32, w, 0, line, cap, MV_CAPTION, false);
    }
    return shown;
}

static void draw_brief(lv_obj_t *scr, int x, int y, int w, int h, const match_stage_t *s, const match_view_opts_t *o) {
    lv_obj_t *card = mv_box(scr, x, y, w, h, MV_CARD, MV_RADIUS);
    const lv_font_t *cap = o->fonts.caption;
    int lh = lv_font_get_line_height(cap);
    mv_text(card, 20, 12, w - 40, 0, "The brief, as printed", cap, MV_CAPTION, false);
    int body_h = ((h - 12 - lh - 56) / lh) * lh;
    if (body_h >= lh) {
        mv_text(card, 20, 12 + lh, w - 40, body_h, s->brief, cap, MV_INK, true);
    }
    lv_obj_t *l = mv_text(card, 20, h - 12 - lh, w - 40, 0, "Read it whole", cap, MV_INK, false);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
}

static void draw_picture(lv_obj_t *scr, int x, int y, int w, int h, const match_stage_t *s, const match_view_opts_t *o,
                         match_picture_t kind) {
    lv_obj_t *panel = mv_box(scr, x, y, w, h, MV_PANEL, 16);
    lv_obj_set_style_border_color(panel, MV_EDGE_LINE, 0);
    lv_obj_set_style_border_width(panel, 2, 0);
    static const char *const TITLES[] = {"", "From above", "As drawn, no scale", "Along the range"};
    mv_text(panel, 20, 10, w - 40, 0, TITLES[kind], o->fonts.caption, MV_CAPTION, false);
    mv_picture(panel, s, o);
}

/* ---- the stage's page ---------------------------------------------------------------------------------------------- */

/* The next thing the stage needs, when the shooter has a rifle for the match: targets, then ranges, then Send. */
static const char *main_action(const match_stage_t *s, const row_t *rows, int n, const match_view_opts_t *o,
                               const char **sub) {
    *sub = NULL;
    if (!o->rifle) {
        return NULL;
    }
    if (n == 0) {
        *sub = "the matchbook names none";
        return "Add targets";
    }
    int missing = 0;
    for (int i = 0; i < n; i++) {
        missing += !rows[i].range.set;
    }
    if (missing) {
        static char t[48];
        snprintf(t, sizeof t, "%d of %d have none", missing, n);
        *sub = t;
        return "Find ranges";
    }
    if (!o->resolver) {
        return NULL;
    }
    *sub = "then Pull on the rifle";
    (void)s;
    return "Send to the rifle";
}

static void stage_header(lv_obj_t *scr, const match_t *m, const match_stage_t *s, const match_view_opts_t *o,
                         const char *action, const char *action_sub) {
    back_button(scr, MV_X0, MV_EDGE);
    int aw = action ? 300 : 0;
    int tx = MV_X0 + MV_BUTTON + MV_GAP, tw = MV_CW - MV_BUTTON - MV_GAP - (aw ? aw + MV_GAP : 0);
    char title[160], sub[160] = "", t[48];
    snprintf(title, sizeof title, "%s %s", match_word(m), s->id ? s->id : "?");
    if (s->name && strcmp(s->name, title) != 0) {     /* a name that only repeats the number says nothing */
        size_t len = strlen(title);
        snprintf(title + len, sizeof title - len, " • %s", s->name);
    }
    if (s->rounds >= 0) {
        snprintf(sub, sizeof sub, "%d rounds", s->rounds);
    }
    time_words(t, sizeof t, s->time);
    if (t[0]) {
        size_t len = strlen(sub);
        snprintf(sub + len, sizeof sub - len, "%s%s", len ? " • " : "", t);
    }
    if (s->has_points) {
        size_t len = strlen(sub);
        number(t, sizeof t, s->points);
        snprintf(sub + len, sizeof sub - len, "%s%s points", len ? " • " : "", t);
    }
    if (s->group) {
        size_t len = strlen(sub);
        snprintf(sub + len, sizeof sub - len, "%s%s", len ? " • " : "", s->group);
    }
    mv_text(scr, tx, MV_EDGE + 12, tw, 0, title, o->fonts.body, MV_INK, false);
    mv_text(scr, tx, MV_EDGE + 52, tw, 0, sub, o->fonts.caption, MV_CAPTION, false);
    if (action) {
        button(scr, MV_X0 + MV_CW - aw, MV_EDGE, aw, MV_BUTTON, action, action_sub, o, true);
    }
}

/* One line of what the matchbook says about the start and the gear; the shooter reads it before the walk. */
static void stage_facts(lv_obj_t *scr, const match_stage_t *s, const match_view_opts_t *o) {
    const char *labels[] = {"Start: ", "Ready: ", "Equipment: ", "Positions: "};
    const char *values[] = {s->start, s->ready, s->equipment, s->places_text};
    char line[400] = "";
    for (int i = 0; i < 4; i++) {
        if (values[i]) {
            size_t len = strlen(line);
            snprintf(line + len, sizeof line - len, "%s%s%s", len ? "  •  " : "", labels[i], values[i]);
        }
    }
    if (!line[0] && o->rifle) {
        snprintf(line, sizeof line, "%s", o->rifle);
    }
    mv_text(scr, MV_X0, 136, MV_CW, 0, line, o->fonts.caption, MV_CAPTION, false);
}

lv_obj_t *match_view_stage_page(lv_obj_t *parent, const match_t *m, int stage, const match_view_opts_t *o,
                                match_view_layout_t *layout) {
    const match_stage_t *s = &m->stages[stage];
    match_view_layout_t lay = {0};
    lv_obj_t *scr = new_screen(parent);
    rail(scr, o);

    row_t rows[ROWS_MAX];
    int n = table_rows(s, rows);
    columns_t c = table_columns(rows, n);
    const char *sub;
    const char *action = main_action(s, rows, n, o, &sub);
    stage_header(scr, m, s, o, action, sub);
    stage_facts(scr, s, o);
    lay.main_action = action;

    bool table = n && (c.any_range || c.any_size || (o->rifle != NULL));
    match_picture_t pic = mv_picture_kind(s);
    bool course = s->n_steps > 0;
    lay.picture_kind = pic;
    lay.table_rows = n;
    lay.course_rows = s->n_steps;

    /* The left column takes the part the stage is planned from: the dope when there is one, else its picture, else
     * the course of fire. The right column stacks what is left, the brief always last, taking the rest. */
    int lw, rx, rw;
    int y = BODY_Y, h = BODY_H;
    enum { LEFT_TABLE, LEFT_PICTURE, LEFT_COURSE, LEFT_NONE } left;
    if (table) {
        left = LEFT_TABLE;
        lw = table_width(c, o->rifle != NULL);
        if (lw < 560) {
            lw = 560;
        }
    } else if (pic == MATCH_PICTURE_MAP || pic == MATCH_PICTURE_DRAWING) {
        left = LEFT_PICTURE;
        lw = 600;
    } else if (course) {
        left = LEFT_COURSE;
        lw = 600;
    } else {
        left = LEFT_NONE;
        lw = 0;
    }
    rx = MV_X0 + (lw ? lw + MV_GAP : 0);
    rw = MV_X0 + MV_CW - rx;

    bool course_left = false;
    switch (left) {
    case LEFT_TABLE: {
        /* a short table leaves the course of fire room under it, in the same column */
        int th = table_height(n, o);
        int under = h - th - MV_GAP;
        course_left = course && under >= COURSE_HEAD + 2 * STEP_HOW_H;
        lay.table = MATCH_PART_SHOWN;
        lay.table_rows_shown = draw_table(scr, MV_X0, y, lw, course_left ? th : h, rows, n, c, o);
        if (course_left) {
            lay.course = MATCH_PART_SHOWN;
            lay.course_rows_shown = draw_course(scr, MV_X0, y + th + MV_GAP, lw, under, s, o);
        }
        break;
    }
    case LEFT_PICTURE:
        lay.picture = MATCH_PART_SHOWN;
        draw_picture(scr, MV_X0, y, lw, h, s, o, pic);
        break;
    case LEFT_COURSE:
        lay.course = MATCH_PART_SHOWN;
        lay.course_rows_shown = draw_course(scr, MV_X0, y, lw, h, s, o);
        break;
    default:
        break;
    }

    /* the right column: the picture (when not on the left), the course (when not on the left), the brief */
    const int brief_min = 176;
    int ry = y, room = h;
    /* along the range says what the table's Range column says: each fact once, so it shows only without a table */
    bool want_picture = pic != MATCH_PICTURE_NONE && left != LEFT_PICTURE && !(pic == MATCH_PICTURE_ALONG && table);
    bool want_course = course && left != LEFT_COURSE && !course_left;
    int picture_h = !want_picture ? 0 : pic == MATCH_PICTURE_ALONG ? 168 : 300;
    int course_h = !want_course ? 0 : course_height(s);
    int buttons = 0;
    if (picture_h && picture_h + MV_GAP + brief_min > room) {
        picture_h = 0;
        buttons++;
        lay.picture = MATCH_PART_OWN_PAGE;
    }
    if (course_h) {
        int left_room = room - brief_min - MV_GAP - (picture_h ? picture_h + MV_GAP : 0);
        if (course_h > left_room) {
            course_h = left_room >= COURSE_HEAD + 2 * STEP_HOW_H ? left_room : 0;
        }
        if (!course_h) {
            buttons++;
            lay.course = MATCH_PART_OWN_PAGE;
        }
    }
    if (picture_h) {
        lay.picture = MATCH_PART_SHOWN;
        draw_picture(scr, rx, ry, rw, picture_h, s, o, pic);
        ry += picture_h + MV_GAP;
    }
    if (course_h) {
        lay.course = MATCH_PART_SHOWN;
        lay.course_rows_shown = draw_course(scr, rx, ry, rw, course_h, s, o);
        ry += course_h + MV_GAP;
    }
    int brief_h = y + h - ry - (buttons ? MV_BUTTON + MV_GAP : 0);
    if (s->brief && brief_h >= 120) {
        lay.brief = MATCH_PART_SHOWN;
        draw_brief(scr, rx, ry, rw, brief_h, s, o);
    } else if (s->brief) {
        lay.brief = MATCH_PART_OWN_PAGE;
        buttons++;
    }
    if (buttons) {
        int bx = rx, bw = (rw - (buttons - 1) * MV_GAP) / buttons, by = y + h - MV_BUTTON;
        if (lay.picture == MATCH_PART_OWN_PAGE) {
            button(scr, bx, by, bw, MV_BUTTON, pic == MATCH_PICTURE_ALONG ? "Along the range" : "The stage", NULL, o,
                   false);
            bx += bw + MV_GAP;
        }
        if (lay.course == MATCH_PART_OWN_PAGE) {
            char t[32];
            snprintf(t, sizeof t, "%d steps", s->n_steps);
            button(scr, bx, by, bw, MV_BUTTON, "Course of fire", t, o, false);
            bx += bw + MV_GAP;
        }
        if (lay.brief == MATCH_PART_OWN_PAGE) {
            button(scr, bx, by, bw, MV_BUTTON, "The brief", NULL, o, false);
        }
    }

    static const char *const KEYS[] = {"Esc", "the match", "Tab", "the next part", "↑ ↓", "rows"};
    key_strip(scr, o, KEYS, 6);
    if (layout) {
        *layout = lay;
    }
    return scr;
}

/* ---- the match's first page ------------------------------------------------------------------------------------- */

lv_obj_t *match_view_match_page(lv_obj_t *parent, const match_t *m, const match_view_opts_t *o) {
    lv_obj_t *scr = new_screen(parent);
    rail(scr, o);
    int rounds = 0;
    double far = 0;
    for (int i = 0; i < m->n_stages; i++) {
        rounds += m->stages[i].rounds > 0 ? m->stages[i].rounds : 0;
        for (int j = 0; j < m->stages[i].n_targets; j++) {
            if (m->stages[i].targets[j].range.set) {
                far = fmax(far, match_range_m(m->stages[i].targets[j].range));
            }
        }
        for (int j = 0; j < m->stages[i].n_places; j++) {
            if (m->stages[i].places[j].range.set) {
                far = fmax(far, match_range_m(m->stages[i].places[j].range));
            }
        }
    }
    char sub[160];
    char word[24];
    snprintf(word, sizeof word, "%s", match_word(m));
    word[0] = (char)(word[0] | 0x20);
    snprintf(sub, sizeof sub, "%d %ss%s%s%s%d rounds", m->n_stages, word, m->date ? " • " : "", m->date ? m->date : "",
             " • ", rounds);
    mv_text(scr, MV_X0, MV_EDGE + 8, MV_CW, 0, m->name, o->fonts.body, MV_INK, false);
    mv_text(scr, MV_X0, MV_EDGE + 52, MV_CW, 0, sub, o->fonts.caption, MV_CAPTION, false);
    mv_text(scr, MV_X0, 136, MV_CW, 0, o->rifle ? o->rifle : "No rifle for this match: no holds", o->fonts.caption,
            MV_CAPTION, false);

    int n = m->n_stages, cols = 5;
    int rows = n <= 10 ? 2 : n <= 15 ? 3 : 4;
    int shown = n <= rows * cols ? n : rows * cols - 1;
    int cw = (MV_CW - (cols - 1) * MV_GAP) / cols, ch = (BODY_Y + BODY_H - 176 - (rows - 1) * MV_GAP) / rows;
    for (int i = 0; i < shown; i++) {
        const match_stage_t *s = &m->stages[i];
        int x = MV_X0 + (i % cols) * (cw + MV_GAP), y = 176 + (i / cols) * (ch + MV_GAP);
        lv_obj_t *card = mv_box(scr, x, y, cw, ch, MV_CARD, MV_RADIUS);
        char head[64];
        snprintf(head, sizeof head, "%s", s->id ? s->id : "?");
        mv_text(card, 16, 8, cw - 32, 0, head, o->fonts.body, MV_INK, false);
        int name_y = 8 + lv_font_get_line_height(o->fonts.body), name_lines = ch >= 180 ? 2 : 1;
        mv_text(card, 16, name_y, cw - 32, name_lines * lv_font_get_line_height(o->fonts.caption),
                s->name ? s->name : "", o->fonts.caption, MV_INK, name_lines > 1);
        /* where its targets are, on the match's line from 0 to the farthest */
        row_t r[ROWS_MAX];
        int nr = table_rows(s, r), missing = 0;
        int ly = ch - 44;
        if (far > 0 && ch >= 150) {
            mv_box(card, 16, ly - 10, cw - 32, 2, MV_CAPTION, 0);
            for (int j = 0; j < nr; j++) {
                if (!r[j].range.set) {
                    missing++;
                    continue;
                }
                int tx = 16 + (int)((cw - 36) * match_range_m(r[j].range) / far);
                mv_box(card, tx, ly - 20, 4, 22, MV_INK, 0);
            }
        } else {
            for (int j = 0; j < nr; j++) {
                missing += !r[j].range.set;
            }
        }
        char words[48];
        if (o->rifle && nr == 0) {
            mv_tag(card, 16, ly, "Targets?", o->fonts.caption);
        } else if (o->rifle && missing) {
            mv_tag(card, 16, ly, "Ranges?", o->fonts.caption);
        } else {
            int shooting = 0;
            for (int j = 0; j < s->n_targets; j++) {
                shooting += s->targets[j].role != MATCH_ROLE_NO_SHOOT;
            }
            snprintf(words, sizeof words, "%d target%s", shooting, shooting == 1 ? "" : "s");
            mv_text(card, 16, ly + 4, cw - 32, 0, words, o->fonts.caption, MV_CAPTION, false);
        }
    }
    if (shown < n) {
        int i = shown;
        int x = MV_X0 + (i % cols) * (cw + MV_GAP), y = 176 + (i / cols) * (ch + MV_GAP);
        char t[32];
        snprintf(t, sizeof t, "%d more", n - shown);
        button(scr, x, y, cw, ch, "Later", t, o, false);
    }
    static const char *const KEYS[] = {"Enter", "open the stage", "← → ↑ ↓", "stages", "Esc", "the matches"};
    key_strip(scr, o, KEYS, 6);
    return scr;
}

match_picture_t match_view_picture_kind(const match_stage_t *s) {
    return mv_picture_kind(s);
}

void match_view_picture(lv_obj_t *panel, const match_stage_t *s, const match_view_opts_t *o) {
    static const char *const TITLES[] = {"", "From above", "As drawn, no scale", "Along the range"};
    match_picture_t kind = mv_picture_kind(s);
    if (kind == MATCH_PICTURE_NONE) {
        return;
    }
    mv_text(panel, 20, 10, lv_obj_get_width(panel) - 40, 0, TITLES[kind], o->fonts.caption, MV_CAPTION, false);
    mv_picture(panel, s, o);
}
