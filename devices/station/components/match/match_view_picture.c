/*
 * The stage's picture, drawn from where its elements stand. Three kinds, by what the stage holds:
 *   from above:  positions measured (frame m or yd), drawn to scale;
 *   as drawn:    positions read off the matchbook's drawing (frame drawing), drawn to its proportions, no scale;
 *   along the range: no positions, but ranges: each target at its distance on a line.
 * Each element by its look; a look this station does not know is drawn plain with its name.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "match_view_internal.h"

typedef struct {
    const match_stage_t *s;
    match_view_opts_t o;        /* a copy: the caller's options may be gone when the picture is drawn */
    match_route_t route;        /* and its route */
} picture_t;

/* What is already drawn, so a name goes where it covers nothing: beside its mark, else above, left or below. */
#define TAKEN_MAX 320
typedef struct {
    lv_area_t a[TAKEN_MAX];
    int n;
    lv_area_t bounds;
} taken_t;

static void take(taken_t *t, int x1, int y1, int x2, int y2) {
    if (t->n < TAKEN_MAX) {
        t->a[t->n++] = (lv_area_t){x1, y1, x2, y2};
    }
}

static bool is_free(const taken_t *t, const lv_area_t *a) {
    if (a->x1 < t->bounds.x1 || a->x2 > t->bounds.x2 || a->y1 < t->bounds.y1 || a->y2 > t->bounds.y2) {
        return false;
    }
    for (int i = 0; i < t->n; i++) {
        const lv_area_t *b = &t->a[i];
        if (a->x1 <= b->x2 && b->x1 <= a->x2 && a->y1 <= b->y2 && b->y1 <= a->y2) {
            return false;
        }
    }
    return true;
}

static bool stage_has_positions(const match_stage_t *s) {
    for (int i = 0; i < s->n_targets; i++) {
        if (s->targets[i].at.set) {
            return true;
        }
    }
    return false;
}

static int distinct_ranges(const match_stage_t *s) {
    double seen[32];
    int n = 0;
    for (int i = 0; i < s->n_targets && n < 32; i++) {
        if (!s->targets[i].range.set) {
            continue;
        }
        double r = match_range_m(s->targets[i].range);
        bool dup = false;
        for (int j = 0; j < n; j++) {
            dup |= fabs(seen[j] - r) < 0.5;
        }
        if (!dup) {
            seen[n++] = r;
        }
    }
    for (int i = 0; i < s->n_places && n < 32; i++) {
        if (s->places[i].range.set) {
            seen[n++] = match_range_m(s->places[i].range);
        }
    }
    return n;
}

match_picture_t mv_picture_kind(const match_stage_t *s) {
    if (s->frame != MATCH_FRAME_NONE && stage_has_positions(s)) {
        return s->frame == MATCH_FRAME_DRAWING ? MATCH_PICTURE_DRAWING : MATCH_PICTURE_MAP;
    }
    return distinct_ranges(s) >= 2 ? MATCH_PICTURE_ALONG : MATCH_PICTURE_NONE;
}

/* ---- drawing helpers, in the layer's pixels ------------------------------------------------------------------- */

static void line(lv_layer_t *layer, float x1, float y1, float x2, float y2, lv_color_t c, int w, int dash) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = x1;
    d.p1.y = y1;
    d.p2.x = x2;
    d.p2.y = y2;
    d.color = c;
    d.width = w;
    d.round_start = d.round_end = !dash;
    d.dash_width = dash;
    d.dash_gap = dash;
    lv_draw_line(layer, &d);
}

static void rect(lv_layer_t *layer, int x, int y, int w, int h, lv_color_t fill, bool filled, lv_color_t edge,
                 int edge_w, int radius) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = fill;
    d.bg_opa = filled ? LV_OPA_COVER : LV_OPA_TRANSP;
    d.border_color = edge;
    d.border_width = edge_w;
    d.border_opa = edge_w ? LV_OPA_COVER : LV_OPA_TRANSP;
    d.radius = radius;
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(layer, &d, &a);
}

static void circle(lv_layer_t *layer, int cx, int cy, int r, lv_color_t fill, bool filled, lv_color_t edge, int edge_w) {
    rect(layer, cx - r, cy - r, 2 * r, 2 * r, fill, filled, edge, edge_w, LV_RADIUS_CIRCLE);
}

static void words(lv_layer_t *layer, int x, int y, int w, const char *text, const lv_font_t *font, lv_color_t c,
                  lv_text_align_t align) {
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = text;
    d.font = font;
    d.color = c;
    d.align = align;
    lv_area_t a = {x, y, x + w - 1, y + lv_font_get_line_height(font)};
    lv_draw_label(layer, &d, &a);
}

static void name_beside(lv_layer_t *layer, taken_t *t, int cx, int cy, int r, const char *text, const lv_font_t *font,
                        lv_color_t c) {
    if (!text || !text[0]) {
        return;
    }
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int w = size.x, h = size.y;
    const lv_point_t at[] = {
        {cx + r + 4, cy - h / 2}, {cx - w / 2, cy - r - h - 2}, {cx - r - 4 - w, cy - h / 2}, {cx - w / 2, cy + r + 2},
        {cx + r + 4, cy - h - 2}, {cx + r + 4, cy + 2}, {cx - r - 4 - w, cy - h - 2}, {cx - r - 4 - w, cy + 2},
    };
    int pick = 0;
    for (int i = 0; i < (int)(sizeof at / sizeof at[0]); i++) {
        lv_area_t a = {at[i].x, at[i].y, at[i].x + w - 1, at[i].y + h - 1};
        if (is_free(t, &a)) {
            pick = i;
            break;
        }
    }
    take(t, at[pick].x, at[pick].y, at[pick].x + w - 1, at[pick].y + h - 1);
    words(layer, at[pick].x, at[pick].y, w + 2, text, font, c, LV_TEXT_ALIGN_LEFT);
}

/* ---- from above, or as drawn -------------------------------------------------------------------------------- */

typedef struct {
    double min_x, max_x, min_y, max_y;
    float scale, ox, oy;                /* screen = o + (p - min) * scale, y flipped: downrange is up */
} fit_t;

static void grow(fit_t *f, match_point_t p) {
    if (!p.set) {
        return;
    }
    f->min_x = fmin(f->min_x, p.x);
    f->max_x = fmax(f->max_x, p.x);
    f->min_y = fmin(f->min_y, p.y);
    f->max_y = fmax(f->max_y, p.y);
}

static void to_screen(const fit_t *f, match_point_t p, float *x, float *y) {
    *x = f->ox + (float)(p.x - f->min_x) * f->scale;
    *y = f->oy - (float)(p.y - f->min_y) * f->scale;
}

static void draw_target(lv_layer_t *layer, const match_target_t *t, float x, float y, const lv_font_t *font) {
    int cx = (int)x, cy = (int)y;
    bool paper = t->look == MATCH_TARGET_FIGURE || t->look == MATCH_TARGET_RINGS;
    lv_color_t fill = t->role == MATCH_ROLE_NO_SHOOT ? MV_PANEL : paper ? MV_PAPER : MV_STEEL;
    switch (t->look) {
    case MATCH_TARGET_FIGURE:
        rect(layer, cx - 12, cy - 17, 24, 34, fill, true, MV_INK, 2, 8);
        break;
    case MATCH_TARGET_RINGS:
        circle(layer, cx, cy, 16, fill, true, MV_INK, 2);
        circle(layer, cx, cy, 9, fill, false, MV_INK, 2);
        circle(layer, cx, cy, 3, MV_INK, true, MV_INK, 0);
        break;
    case MATCH_TARGET_POPPER:
        line(layer, cx, cy, cx, cy + 16, fill, 6, 0);
        circle(layer, cx, cy - 2, 9, fill, true, MV_INK, 2);
        break;
    case MATCH_TARGET_RACK: {
        int n = t->n_parts > 0 ? (t->n_parts > 7 ? 7 : t->n_parts) : 4;
        for (int i = 0; i < n; i++) {
            circle(layer, cx - (n - 1) * 8 + i * 16, cy, 7 - i * 4 / n, fill, true, MV_INK, 1);
        }
        break;
    }
    case MATCH_TARGET_STAR:
        circle(layer, cx, cy, 15, fill, false, MV_INK, 2);
        for (int i = 0; i < 5; i++) {
            float a = (float)i * 6.2832f / 5;
            circle(layer, cx + (int)(15 * cosf(a)), cy + (int)(15 * sinf(a)), 5, fill, true, MV_INK, 1);
        }
        break;
    case MATCH_TARGET_SPINNER:
        line(layer, cx - 16, cy, cx + 16, cy, MV_INK, 3, 0);
        circle(layer, cx, cy, 10, fill, true, MV_INK, 2);
        break;
    case MATCH_TARGET_CLAY:
        rect(layer, cx - 12, cy - 6, 24, 12, lv_color_hex(0x8f5600), true, MV_INK, 1, LV_RADIUS_CIRCLE);
        break;
    case MATCH_TARGET_PLATE:
        if (t->shape == MATCH_SHAPE_RECT) {
            rect(layer, cx - 11, cy - 11, 22, 22, fill, true, MV_INK, 2, 2);
        } else {
            circle(layer, cx, cy, 11, fill, true, MV_INK, 2);
        }
        break;
    default:
        rect(layer, cx - 11, cy - 11, 22, 22, fill, true, MV_INK, 2, 4);
        break;
    }
    if (t->role == MATCH_ROLE_NO_SHOOT) {
        line(layer, cx - 9, cy - 9, cx + 9, cy + 9, MV_INK, 2, 0);
    }
    (void)font;
}

/* A line's own room, so no name crosses it: small squares along it */
static void take_line(taken_t *t, float x1, float y1, float x2, float y2) {
    const float dx = x2 - x1, dy = y2 - y1, len = sqrtf(dx * dx + dy * dy);
    for (float d = 0; d <= len; d += 14) {
        const int x = (int)(x1 + (len > 0 ? dx * d / len : 0)), y = (int)(y1 + (len > 0 ? dy * d / len : 0));
        take(t, x - 5, y - 7, x + 5, y + 7);
    }
}

static void draw_prop(lv_layer_t *layer, const fit_t *f, const match_prop_t *p, taken_t *t) {
    float x1, y1, x2, y2;
    const match_point_t *pts = p->n_line ? p->line : p->outline;
    int n = p->n_line ? p->n_line : p->n_outline;
    if (n >= 2) {
        bool fault = p->look == MATCH_PROP_FAULT_LINE;
        for (int i = 0; i + 1 < n + (p->n_line ? 0 : 1); i++) {
            to_screen(f, pts[i], &x1, &y1);
            to_screen(f, pts[(i + 1) % n], &x2, &y2);
            line(layer, x1, y1, x2, y2, fault ? MV_INK : MV_PROP, fault ? 4 : 8, fault ? 10 : 0);
            take_line(t, x1, y1, x2, y2);
        }
        return;
    }
    if (!p->at.set) {
        return;
    }
    to_screen(f, p->at, &x1, &y1);
    int cx = (int)x1, cy = (int)y1;
    switch (p->look) {
    case MATCH_PROP_BARREL:
        circle(layer, cx, cy, 12, MV_PROP, true, MV_INK, 1);
        break;
    case MATCH_PROP_TYRE:
        circle(layer, cx, cy, 13, MV_PROP, false, MV_PROP, 6);
        break;
    case MATCH_PROP_START: {
        lv_draw_triangle_dsc_t d;
        lv_draw_triangle_dsc_init(&d);
        d.p[0].x = cx;
        d.p[0].y = cy - 12;
        d.p[1].x = cx - 11;
        d.p[1].y = cy + 8;
        d.p[2].x = cx + 11;
        d.p[2].y = cy + 8;
        d.color = MV_INK;
        lv_draw_triangle(layer, &d);
        break;
    }
    case MATCH_PROP_WALL:
        rect(layer, cx - 20, cy - 4, 40, 8, MV_PROP, true, MV_PROP, 0, 0);
        break;
    default:
        rect(layer, cx - 16, cy - 10, 32, 20, MV_PROP, false, MV_PROP, 4, 4);
        break;
    }
}

static void draw_place(lv_layer_t *layer, const fit_t *f, const match_place_t *p, const lv_font_t *font, taken_t *t) {
    float x, y;
    if (p->n_outline >= 3) {
        for (int i = 0; i < p->n_outline; i++) {
            float x2, y2;
            to_screen(f, p->outline[i], &x, &y);
            to_screen(f, p->outline[(i + 1) % p->n_outline], &x2, &y2);
            line(layer, x, y, x2, y2, MV_CAPTION, 3, 8);
        }
        match_point_t c = {.set = true};
        for (int i = 0; i < p->n_outline; i++) {
            c.x += p->outline[i].x / p->n_outline;
            c.y += p->outline[i].y / p->n_outline;
        }
        to_screen(f, c, &x, &y);
        name_beside(layer, t, (int)x, (int)y, 0, p->id, font, MV_CAPTION);
    } else if (p->at.set) {
        to_screen(f, p->at, &x, &y);
        circle(layer, (int)x, (int)y, 10, MV_PANEL, true, MV_INK, 3);
        name_beside(layer, t, (int)x, (int)y, 12, p->id, font, MV_CAPTION);
    }
}

static void draw_moves(lv_layer_t *layer, const fit_t *f, const match_stage_t *s) {
    const match_place_t *last = NULL;
    for (int i = 0; i < s->n_steps; i++) {
        const match_place_t *p = match_find_place(s, s->steps[i].place);
        if (!p || !p->at.set) {
            continue;
        }
        if (last && last != p) {
            float x1, y1, x2, y2;
            to_screen(f, last->at, &x1, &y1);
            to_screen(f, p->at, &x2, &y2);
            line(layer, x1, y1, x2, y2, MV_CAPTION, 3, 6);
        }
        last = p;
    }
}

/* How the stage's frame lies in the picture's area */
static fit_t fit_of(const lv_area_t *area, const match_stage_t *s) {
    fit_t f = {.min_x = 1e9, .max_x = -1e9, .min_y = 1e9, .max_y = -1e9};
    for (int i = 0; i < s->n_targets; i++) {
        grow(&f, s->targets[i].at);
    }
    for (int i = 0; i < s->n_places; i++) {
        grow(&f, s->places[i].at);
        for (int j = 0; j < s->places[i].n_outline; j++) {
            grow(&f, s->places[i].outline[j]);
        }
    }
    for (int i = 0; i < s->n_props; i++) {
        grow(&f, s->props[i].at);
        for (int j = 0; j < s->props[i].n_line; j++) {
            grow(&f, s->props[i].line[j]);
        }
        for (int j = 0; j < s->props[i].n_outline; j++) {
            grow(&f, s->props[i].outline[j]);
        }
    }
    const int pad_x = 56, pad_top = 72, pad_bottom = 40;
    float w = (float)(lv_area_get_width(area) - 2 * pad_x), h = (float)(lv_area_get_height(area) - pad_top - pad_bottom);
    double dx = fmax(f.max_x - f.min_x, 1e-6), dy = fmax(f.max_y - f.min_y, 1e-6);
    f.scale = fminf(w / (float)dx, h / (float)dy);
    f.ox = area->x1 + pad_x + (w - (float)dx * f.scale) / 2;
    f.oy = area->y1 + pad_top + h - (h - (float)dy * f.scale) / 2;
    return f;
}

#define ROUTE_R 20                      /* a numbered place */

/* The way from place to place under the marks */
static void draw_way(lv_layer_t *layer, const fit_t *f, const match_route_t *r) {
    const match_point_t *last = NULL;
    for (int i = 0; i < r->n; i++) {
        if (!r->at[i].set) {
            continue;
        }
        if (last) {
            float x1, y1, x2, y2;
            to_screen(f, *last, &x1, &y1);
            to_screen(f, r->at[i], &x2, &y2);
            const float dx = x2 - x1, dy = y2 - y1, len = sqrtf(dx * dx + dy * dy);
            for (float d = 0; d < len; d += 13) {       /* dotted: a dashed line is drawn whole when it slants */
                circle(layer, (int)(x1 + dx * d / len), (int)(y1 + dy * d / len), 3, MV_INK, true, MV_INK, 0);
            }
        }
        last = &r->at[i];
    }
}

static void draw_places_numbered(lv_layer_t *layer, const fit_t *f, const picture_t *pic) {
    const match_route_t *r = &pic->route;
    const lv_font_t *font = pic->o.number ? pic->o.number : pic->o.fonts.caption;
    for (int i = 0; i < r->n; i++) {
        if (!r->at[i].set) {
            continue;
        }
        float x, y;
        char t[4];
        const bool here = i == r->here;
        to_screen(f, r->at[i], &x, &y);
        circle(layer, (int)x, (int)y, ROUTE_R, here ? pic->o.mark : MV_INK, true, MV_INK, 3);
        snprintf(t, sizeof t, "%d", (i + 1) % 100);
        words(layer, (int)x - 24, (int)y - lv_font_get_line_height(font) / 2, 48, t, font, MV_PANEL,
              LV_TEXT_ALIGN_CENTER);
    }
}

void match_view_touched(lv_obj_t *panel, const match_stage_t *s, const match_route_t *route, int x, int y, int *target,
                        int *place, match_point_t *at) {
    lv_area_t area;
    lv_obj_get_coords(panel, &area);
    const fit_t f = fit_of(&area, s);
    float best = 34 * 34, px, py;               /* a finger's reach: the nearest within it */
    *target = *place = -1;
    for (int i = 0; route && i < route->n; i++) {
        if (route->at[i].set) {
            to_screen(&f, route->at[i], &px, &py);
            const float d = (px - (float)x) * (px - (float)x) + (py - (float)y) * (py - (float)y);
            if (d < best) {
                best = d;
                *place = i;
            }
        }
    }
    for (int i = 0; i < s->n_targets; i++) {
        if (s->targets[i].at.set && s->targets[i].role != MATCH_ROLE_NO_SHOOT) {
            to_screen(&f, s->targets[i].at, &px, &py);
            const float d = (px - (float)x) * (px - (float)x) + (py - (float)y) * (py - (float)y);
            if (d < best) {
                best = d;
                *place = -1;
                *target = i;
            }
        }
    }
    *at = (match_point_t){.set = true, .x = f.min_x + ((float)x - f.ox) / f.scale, .y = f.min_y + (f.oy - (float)y) / f.scale};
}

static void draw_positions(lv_layer_t *layer, const lv_area_t *area, const picture_t *pic) {
    const match_stage_t *s = pic->s;
    const bool routed = pic->o.route != NULL;
    fit_t f = fit_of(area, s);
    const float w = (float)(lv_area_get_width(area) - 2 * 56);
    static taken_t taken;               /* the LVGL task draws one picture at a time */
    taken.n = 0;
    taken.bounds = (lv_area_t){area->x1 + 4, area->y1 + 44, area->x2 - 4, area->y2 - 4};
    for (int i = 0; i < s->n_props; i++) {
        draw_prop(layer, &f, &s->props[i], &taken);
    }
    if (routed) {
        draw_way(layer, &f, &pic->route);
        for (int i = 0; i < pic->route.n; i++) {
            if (pic->route.at[i].set) {
                float x, y;
                to_screen(&f, pic->route.at[i], &x, &y);
                take(&taken, (int)x - ROUTE_R, (int)y - ROUTE_R, (int)x + ROUTE_R, (int)y + ROUTE_R);
            }
        }
    } else {
        draw_moves(layer, &f, s);
    }
    /* every mark first, so no name is drawn over a mark */
    for (int i = 0; i < s->n_targets; i++) {
        if (s->targets[i].at.set) {
            float x, y;
            to_screen(&f, s->targets[i].at, &x, &y);
            draw_target(layer, &s->targets[i], x, y, pic->o.fonts.caption);
            if (routed && i < 64 && (pic->route.missing >> i & 1)) {
                circle(layer, (int)x, (int)y, 24, MV_PANEL, false, pic->o.mark, 5);
            }
            take(&taken, (int)x - 17, (int)y - 18, (int)x + 17, (int)y + 18);
        }
    }
    for (int i = 0; i < s->n_places; i++) {
        if (s->places[i].at.set) {
            float x, y;
            to_screen(&f, s->places[i].at, &x, &y);
            take(&taken, (int)x - 11, (int)y - 11, (int)x + 11, (int)y + 11);
        }
    }
    for (int i = 0; i < s->n_targets; i++) {
        if (s->targets[i].at.set) {
            float x, y;
            to_screen(&f, s->targets[i].at, &x, &y);
            const bool ringed = routed && i < 64 && (pic->route.missing >> i & 1);
            if (!routed || s->targets[i].role != MATCH_ROLE_NO_SHOOT) {     /* on a route only what is shot is named */
                name_beside(layer, &taken, (int)x, (int)y, ringed ? 26 : 18, s->targets[i].id, pic->o.fonts.caption, MV_INK);
            }
        }
    }
    for (int i = 0; i < s->n_places; i++) {
        draw_place(layer, &f, &s->places[i], pic->o.fonts.caption, &taken);
    }
    if (routed) {
        draw_places_numbered(layer, &f, pic);
    }
    if (s->frame != MATCH_FRAME_DRAWING) {
        /* a scale bar: the largest round length that fits a quarter of the width */
        double unit_px = f.scale, len = 1;
        while (len * 10 * unit_px < w / 4) {
            len *= 10;
        }
        if (len * 5 * unit_px < w / 4) {
            len *= 5;
        } else if (len * 2 * unit_px < w / 4) {
            len *= 2;
        }
        int x0 = area->x1 + 24, y0 = area->y2 - 24;
        line(layer, x0, y0, x0 + (float)(len * unit_px), y0, MV_INK, 3, 0);
        char t[24];
        snprintf(t, sizeof t, "%g %s", len, s->frame == MATCH_FRAME_YD ? "yd" : "m");
        words(layer, x0 + (int)(len * unit_px) + 12, y0 - 16, 160, t, pic->o.fonts.caption, MV_CAPTION,
              LV_TEXT_ALIGN_LEFT);
    }
}

/* ---- along the range ------------------------------------------------------------------------------------------ */

static void draw_along(lv_layer_t *layer, const lv_area_t *area, const picture_t *pic) {
    const match_stage_t *s = pic->s;
    const lv_font_t *font = pic->o.fonts.caption;
    double far = 0;
    for (int i = 0; i < s->n_targets; i++) {
        if (s->targets[i].range.set) {
            far = fmax(far, match_range_m(s->targets[i].range));
        }
    }
    for (int i = 0; i < s->n_places; i++) {
        if (s->places[i].range.set) {
            far = fmax(far, match_range_m(s->places[i].range));
        }
    }
    if (far <= 0) {
        return;
    }
    int x0 = area->x1 + 40, x1 = area->x2 - 64, y = area->y1 + (lv_area_get_height(area) + 40) / 2;
    line(layer, x0, y, x1, y, MV_CAPTION, 3, 0);
    words(layer, x0 - 24, y + 12, 48, "0", font, MV_CAPTION, LV_TEXT_ALIGN_CENTER);
    int last_x = -1000, lift = 0;
    /* targets at their own range, then firing points at theirs (their targets are where the place says) */
    for (int pass = 0; pass < 2; pass++) {
        int n = pass ? s->n_places : s->n_targets;
        for (int i = 0; i < n; i++) {
            match_range_t r = pass ? s->places[i].range : s->targets[i].range;
            const char *id = pass ? s->places[i].id : s->targets[i].id;
            if (!r.set) {
                continue;
            }
            int x = x0 + (int)((x1 - x0) * match_range_m(r) / far);
            lift = x - last_x < 96 ? !lift : 0;        /* close neighbours take turns, a line apart */
            last_x = x;
            line(layer, x, y - 12, x, y + 12, MV_INK, 4, 0);
            words(layer, x - 60, y - 44 - lift * 28, 120, id ? id : "", font, MV_INK, LV_TEXT_ALIGN_CENTER);
            char t[24];
            snprintf(t, sizeof t, "%s%g %s", r.approx ? "≈" : "", r.value, r.yards ? "yd" : "m");
            words(layer, x - 60, y + 16 + lift * 28, 120, t, font, MV_CAPTION, LV_TEXT_ALIGN_CENTER);
        }
    }
}

static void picture_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    const picture_t *pic = lv_event_get_user_data(e);
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    if (mv_picture_kind(pic->s) == MATCH_PICTURE_ALONG) {
        draw_along(layer, &area, pic);
    } else {
        draw_positions(layer, &area, pic);
    }
}

static void picture_delete_cb(lv_event_t *e) {
    lv_free(lv_event_get_user_data(e));
}

void mv_picture(lv_obj_t *panel, const match_stage_t *s, const match_view_opts_t *o) {
    picture_t *pic = lv_malloc(sizeof *pic);
    pic->s = s;
    pic->o = *o;
    if (o->route) {
        pic->route = *o->route;
    }
    lv_obj_add_event_cb(panel, picture_draw_cb, LV_EVENT_DRAW_MAIN_END, pic);
    lv_obj_add_event_cb(panel, picture_delete_cb, LV_EVENT_DELETE, pic);
}
