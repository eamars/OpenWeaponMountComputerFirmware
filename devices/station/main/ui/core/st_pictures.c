#include "st_pictures.h"

#include "st_frame.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_kit.h"
#include "st_platform.h"
#include "st_theme.h"

/* How wide caption words are (for words set to end at a place) */
static float st_text_px(const char *t) {
    lv_point_t p;
    lv_text_get_size(&p, t, st_font(ST_CAP), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return (float)p.x;
}

#define RAD(d) ((d) * 3.14159265358979323846 / 180.0)

lv_obj_t *st_panel(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_remove_style_all(p);
    lv_obj_set_pos(p, x, y);
    lv_obj_set_size(p, w, h);
    lv_obj_set_scrollable(p, false);
    lv_obj_set_clickable(p, false);
    st_raised(p);                               /* a lighter shade of the page, never a white box (35.18) */
    lv_obj_set_style_clip_corner(p, true, 0);
    return p;
}

/* ---- drawing helpers -------------------------------------------------------------------------------------------- */

static void line(lv_layer_t *layer, float x1, float y1, float x2, float y2, lv_color_t c, int w, bool round_ends,
                 int dash, int gap) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = x1;
    d.p1.y = y1;
    d.p2.x = x2;
    d.p2.y = y2;
    d.color = c;
    d.width = w;
    d.round_start = d.round_end = round_ends;
    if (dash <= 0) {
        lv_draw_line(layer, &d);
        return;
    }
    /* dashes drawn one by one: LVGL dashes only lines along an axis */
    float len = hypotf(x2 - x1, y2 - y1), ux = (x2 - x1) / len, uy = (y2 - y1) / len;
    for (float at = 0; at < len; at += (float)(dash + gap)) {
        float end = fminf(at + (float)dash, len);
        d.p1.x = x1 + ux * at;
        d.p1.y = y1 + uy * at;
        d.p2.x = x1 + ux * end;
        d.p2.y = y1 + uy * end;
        lv_draw_line(layer, &d);
    }
}

static void dot(lv_layer_t *layer, float x, float y, int r, lv_color_t c) {
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x = (int32_t)lroundf(x);
    d.center.y = (int32_t)lroundf(y);
    d.radius = r;
    d.width = r;
    d.start_angle = 0;
    d.end_angle = 360;
    d.color = c;
    lv_draw_arc(layer, &d);
}

/* An arrow's head at (x, y), pointing along (hx, hy), `len` long and `half` wide each side */
static void head(lv_layer_t *layer, float x, float y, float hx, float hy, float len, float half, lv_color_t c) {
    lv_draw_triangle_dsc_t t;
    lv_draw_triangle_dsc_init(&t);
    t.p[0].x = x;
    t.p[0].y = y;
    t.p[1].x = x + len * hx - half * hy;
    t.p[1].y = y + len * hy + half * hx;
    t.p[2].x = x + len * hx + half * hy;
    t.p[2].y = y + len * hy - half * hx;
    t.color = c;
    t.opa = LV_OPA_COVER;
    lv_draw_triangle(layer, &t);
}

/* Words with their baseline at y: from x, or centred on it, as SVG's text-anchor */
static void words(lv_layer_t *layer, const char *text, float x, float baseline, int size, lv_color_t c,
                  lv_text_align_t align) {
    const lv_font_t *f = st_font(size);
    int lh = lv_font_get_line_height(f);
    int top = (int)lroundf(baseline) - (lh - f->base_line);
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = f;
    d.color = c;
    d.text = text;
    d.text_local = 1;
    d.align = align;
    int ix = (int)lroundf(x);
    lv_area_t a = {ix, top, ix + 600, top + lh};
    if (align == LV_TEXT_ALIGN_CENTER) {
        a.x1 = ix - 100;
        a.x2 = ix + 100;
    }
    lv_draw_label(layer, &d, &a);
}

typedef struct {
    float x, y;
    const char *name;
} named_t;

typedef struct {
    float x1, y1, x2, y2;
} place_t;

static bool apart(const place_t *a, const place_t *b) {
    return a->x2 < b->x1 || b->x2 < a->x1 || a->y2 < b->y1 || b->y2 < a->y1;
}

/* The marks' names, each beside its dot: at its right, else its left, above it or below, where no other dot and no name
 * is. Dots that touch share one place, their names in a row from left to right */
static void names(lv_layer_t *layer, named_t *m, int n, const lv_area_t *in) {
    for (int i = 1; i < n; i++) {                       /* left to right */
        const named_t k = m[i];
        int at = i;
        for (; at > 0 && m[at - 1].x > k.x; at--) {
            m[at] = m[at - 1];
        }
        m[at] = k;
    }
    place_t taken[64];                                  /* the dots, then the names as they are placed */
    int n_taken = n, group[32];
    for (int i = 0; i < n; i++) {
        taken[i] = (place_t){m[i].x - 10, m[i].y - 10, m[i].x + 10, m[i].y + 10};
        group[i] = i;
        for (int k = 0; k < i; k++) {
            if (!apart(&taken[k], &taken[i])) {
                group[i] = group[k];
                break;
            }
        }
    }
    for (int i = 0; i < n; i++) {
        if (group[i] != i) {
            continue;
        }
        char row[96] = "";
        float right = m[i].x, y = m[i].y, top = y, foot = y;
        for (int k = i; k < n; k++) {
            if (group[k] == i) {
                const size_t at = strlen(row);
                snprintf(row + at, sizeof row - at, "%s%s", at ? " " : "", m[k].name);
                right = m[k].x;
                top = fminf(top, m[k].y);
                foot = fmaxf(foot, m[k].y);
            }
        }
        const float w = st_text_px(row), mid = (m[i].x + right - w) / 2;
        y = (top + foot) / 2;
        const float at[4][2] = {{right + 16, y}, {m[i].x - 16 - w, y}, {mid, top - 26}, {mid, foot + 26}};
        int pick = 0;
        for (int c = 3; c >= 0; c--) {
            const place_t p = {at[c][0], at[c][1] - 12, at[c][0] + w, at[c][1] + 12};
            bool clear = p.x1 >= in->x1 && p.x2 <= in->x2 && p.y1 >= in->y1 && p.y2 <= in->y2;
            for (int k = 0; k < n_taken && clear; k++) {
                clear = (k < n && group[k] == i) || apart(&p, &taken[k]);
            }
            pick = clear ? c : pick;
        }
        taken[n_taken++] = (place_t){at[pick][0], at[pick][1] - 12, at[pick][0] + w, at[pick][1] + 12};
        words(layer, row, at[pick][0], at[pick][1] + 8, ST_CAP, st_c->ink, LV_TEXT_ALIGN_LEFT);
    }
}

/* ---- From above ------------------------------------------------------------------------------------------------- */

static void above_draw(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target_obj(e);
    const st_above_t *s = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_content_coords(obj, &a);
    float w = (float)lv_area_get_width(&a), h = (float)lv_area_get_height(&a);
    float ox = (float)a.x1, oy = (float)a.y1, cx = ox + w / 2, cy = oy + h - 30;
    double far = 0;
    for (int i = 0; i < s->n; i++) {
        far = fmax(far, s->marks[i].range_m);
    }
    if (s->needle) {
        far = fmax(far, s->aim.range_m);
    }
    double px = far > 0 ? (h - 84) / far : 0;

    if (s->wind_known) {                                /* the wind, coming in towards the shooter */
        double wa = RAD(s->wind_from_deg - s->ref_deg);
        float hx = (float)sin(wa), hy = (float)-cos(wa);
        /* from behind, moved up into the picture, and to the side of the shooter */
        const float up = fmaxf(0, cy + 250 * hy - (oy + h - 14));
        const float from = up > 0 && fabsf(150 * hx) < 60 ? cx + (hx < 0 ? -60 : 60) - 150 * hx : cx;
        line(layer, from + 250 * hx, cy - up + 250 * hy, from + 150 * hx, cy - up + 150 * hy, st_c->accent, 5, true, 0, 0);
        head(layer, from + 150 * hx, cy - up + 150 * hy, hx, hy, 22, 11, st_c->accent);
    }
    named_t named[32];
    for (int i = 0; i < s->n; i++) {
        const st_mark_t *m = &s->marks[i];
        double ta = RAD(m->bearing_deg - s->ref_deg);
        float x = cx + (float)(m->range_m * px * sin(ta)), y = cy - (float)(m->range_m * px * cos(ta));
        line(layer, cx, cy, x, y, st_c->frame, 2, false, 0, 0);
        dot(layer, x, y, 9, st_c->ink);
        named[i] = (named_t){x, y, m->id};
    }
    names(layer, named, s->n, &a);
    if (s->needle) {
        double na = RAD(s->aim.bearing_deg - s->ref_deg);
        float x = cx + (float)(s->aim.range_m * 1.08 * px * sin(na)), y = cy - (float)(s->aim.range_m * 1.08 * px * cos(na));
        line(layer, cx, cy, x, y, st_c->ink, 4, false, 12, 8);
        words(layer, s->aim.id, x + 16, y + 4, ST_CAP, st_c->ink, LV_TEXT_ALIGN_LEFT);
    }
    dot(layer, cx, cy, 12, st_c->ink);
    if (s->north) {
        double n = RAD(-s->ref_deg);
        float sx = (float)sin(n), sy = (float)cos(n);
        line(layer, ox + 52 - 26 * sx, oy + 64 + 26 * sy, ox + 52 + 26 * sx, oy + 64 - 26 * sy, st_c->caption, 4, true,
             0, 0);
        dot(layer, ox + 52 + 26 * sx, oy + 64 - 26 * sy, 6, st_c->caption);
        words(layer, "N", ox + 52 + 50 * sx, oy + 64 - 50 * sy + 8, ST_CAP, st_c->caption, LV_TEXT_ALIGN_CENTER);
    }
}

static void free_data(lv_event_t *e) {
    lv_free(lv_event_get_user_data(e));
}

void st_from_above(lv_obj_t *panel, const st_above_t *what) {
    st_above_t *s = lv_malloc(sizeof *s);
    *s = *what;
    lv_obj_add_event_cb(panel, above_draw, LV_EVENT_DRAW_MAIN_END, s);
    lv_obj_add_event_cb(panel, free_data, LV_EVENT_DELETE, s);
}

/* ---- the wind's clock ------------------------------------------------------------------------------------------- */

typedef struct {
    double clock_deg;
    void (*picked)(double);
    char ref[16];               /* the reference target's name, at 12 */
} ring_t;

static void ring_geometry(lv_obj_t *obj, float *cx, float *cy, float *ro, float *ri) {
    lv_area_t a;
    lv_obj_get_content_coords(obj, &a);
    float w = (float)lv_area_get_width(&a), h = (float)lv_area_get_height(&a);
    *cx = a.x1 + w / 2;
    *cy = a.y1 + h / 2;
    *ro = fminf(w, h) / 2 - 20;
    *ri = *ro - 96;
}

static void ring_draw(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target_obj(e);
    const ring_t *r = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    float cx, cy, ro, ri;
    ring_geometry(obj, &cx, &cy, &ro, &ri);
    lv_draw_arc_dsc_t band;
    lv_draw_arc_dsc_init(&band);
    band.center.x = (int32_t)cx;
    band.center.y = (int32_t)cy;
    band.radius = (uint16_t)ro;
    band.width = 96;
    band.start_angle = 0;
    band.end_angle = 360;
    band.color = st_c->card;
    lv_draw_arc(layer, &band);
    const double wa = RAD(r->clock_deg);
    const float hx = (float)sin(wa), hy = (float)-cos(wa), rm = ri + 48;
    line(layer, cx, cy, cx, cy - ri + 8, st_c->ink, 3, false, 10, 8);         /* the reference line: 12 o'clock */
    const bool left = hx > 0.1f && hy < -0.1f;                                /* its name on the side the arrow is not */
    words(layer, r->ref, left ? cx - 28 - st_text_px(r->ref) : cx + 28, cy - ri + 34, ST_CAP, st_c->ink,
          LV_TEXT_ALIGN_LEFT);
    /* the hours, but those under the disc: between two hours it says the half, in the place of both */
    char t[8];
    const double hour = r->clock_deg / 30;
    for (int hr = 1; hr <= 12; hr++) {
        if (fabs(fmod(hr - hour + 18, 12) - 6) < 1) {
            continue;
        }
        snprintf(t, sizeof t, "%d", hr);
        const double ha = RAD(hr * 30);
        words(layer, t, cx + rm * (float)sin(ha), cy - rm * (float)cos(ha) + 12, ST_VALUE, st_c->ink, LV_TEXT_ALIGN_CENTER);
    }
    /* the disc under the hour picked, joined to the arrow that comes in to the shooter */
    line(layer, cx + rm * hx, cy + rm * hy, cx + 50 * hx, cy + 50 * hy, st_c->accent, 14, false, 0, 0);
    head(layer, cx + 18 * hx, cy + 18 * hy, hx, hy, 36, 24, st_c->accent);
    dot(layer, cx + rm * hx, cy + rm * hy, 40, st_c->accent);
    const int half = (int)lround(r->clock_deg / 15) % 24, h12 = half / 2 ? half / 2 : 12;
    snprintf(t, sizeof t, half % 2 ? "%d:30" : "%d", h12);
    words(layer, t, cx + rm * hx, cy + rm * hy + (half % 2 ? 9 : 14), half % 2 ? 28 : 40, st_c->on, LV_TEXT_ALIGN_CENTER);
    dot(layer, cx, cy, 11, st_c->ink);
}

static void ring_press(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target_obj(e);
    ring_t *r = lv_event_get_user_data(e);
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    float cx, cy, ro, ri;
    ring_geometry(obj, &cx, &cy, &ro, &ri);
    double dx = p.x - cx, dy = p.y - cy;
    if (hypot(dx, dy) < 40) {
        return;                                         /* the middle says nothing about a side */
    }
    double deg = fmod(atan2(dx, -dy) * 180 / 3.14159265358979323846 + 360, 360);
    deg = fmod(round(deg / 15) * 15, 360);              /* 0:30 steps */
    if (deg != r->clock_deg) {
        r->clock_deg = deg;
        lv_obj_invalidate(obj);
        if (r->picked) {
            r->picked(deg);
        }
    }
}

void st_wind_ring(lv_obj_t *panel, const char *ref, double clock_deg, void (*picked)(double clock_deg)) {
    ring_t *r = lv_malloc(sizeof *r);
    st_copy(r->ref, sizeof r->ref, ref);
    r->clock_deg = clock_deg;
    r->picked = picked;
    lv_obj_set_clickable(panel, true);
    lv_obj_add_event_cb(panel, ring_draw, LV_EVENT_DRAW_MAIN_END, r);
    lv_obj_add_event_cb(panel, ring_press, LV_EVENT_PRESSING, r);
    lv_obj_add_event_cb(panel, free_data, LV_EVENT_DELETE, r);
}

/* ---- the wind of the last ten minutes (35.4) ----------------------------------------------------------------- */

typedef struct {
    st_reading_t *r;
    int n;
    double window_min, mean_from;
    bool mean_known;
} wind_pic_t;

static void wind_free(lv_event_t *e) {
    wind_pic_t *w = lv_event_get_user_data(e);
    lv_free(w->r);
    lv_free(w);
}

static wind_pic_t *wind_copy(const st_reading_t *r, int n, double window_min, bool mean_known, double mean_from) {
    wind_pic_t *w = lv_malloc(sizeof *w);
    w->r = lv_malloc(sizeof *r * (size_t)(n > 0 ? n : 1));
    memcpy(w->r, r, sizeof *r * (size_t)n);
    w->n = n;
    w->window_min = window_min;
    w->mean_known = mean_known;
    w->mean_from = mean_from;
    return w;
}

static void dot_opa(lv_layer_t *layer, float x, float y, int r, lv_color_t c, lv_opa_t opa) {
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x = (int32_t)lroundf(x);
    d.center.y = (int32_t)lroundf(y);
    d.radius = r;
    d.width = r;
    d.start_angle = 0;
    d.end_angle = 360;
    d.color = c;
    d.opa = opa;
    lv_draw_arc(layer, &d);
}

static void ring_line(lv_layer_t *layer, float cx, float cy, float r, int width, lv_color_t c) {
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x = (int32_t)lroundf(cx);
    d.center.y = (int32_t)lroundf(cy);
    d.radius = (uint16_t)lroundf(r + width / 2.0f);
    d.width = width;
    d.start_angle = 0;
    d.end_angle = 360;
    d.color = c;
    lv_draw_arc(layer, &d);
}

static void dial_draw(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target_obj(e);
    const wind_pic_t *w = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_content_coords(obj, &a);
    float size = (float)lv_area_get_width(&a), c = size / 2, r = size / 2 - 30;
    float ox = (float)a.x1, oy = (float)a.y1;
    double strongest = 0;
    for (int i = 0; i < w->n; i++) {
        strongest = fmax(strongest, w->r[i].speed_ms);
    }
    int top = 2 * (int)ceil(strongest / 2);         /* the outer ring: the strongest read, in 2 m/s */
    top = top < 2 ? 2 : top;
    for (int v = 2; v <= top; v += 2) {
        ring_line(layer, ox + c, oy + c, r * v / top, 2, st_c->frame);
    }
    char t[12];
    snprintf(t, sizeof t, "%d", top);
    words(layer, t, ox + c + 6, oy + c - r + 26, ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT);
    static const char *const NESW[4] = {"N", "E", "S", "W"};
    for (int k = 0; k < 4; k++) {
        double g = RAD(k * 90);
        words(layer, NESW[k], ox + c + (r + 16) * (float)sin(g), oy + c - (r + 16) * (float)cos(g) + 8, ST_CAP,
              st_c->caption, LV_TEXT_ALIGN_CENTER);
    }
    if (w->mean_known) {                            /* the average, under the readings so none is hidden */
        double m = RAD(w->mean_from);
        line(layer, ox + c, oy + c, ox + c + r * 0.95f * (float)sin(m), oy + c - r * 0.95f * (float)cos(m), st_c->accent,
             5, true, 0, 0);
    }
    bool dense = w->n > 30;
    for (int i = 0; i < w->n; i++) {
        const st_reading_t *x = &w->r[i];
        if (!x->has_bearing) {
            continue;
        }
        double b = RAD(x->from_deg);
        float px = ox + c + r * (float)(x->speed_ms / top * sin(b)), py = oy + c - r * (float)(x->speed_ms / top * cos(b));
        bool inside = x->ago_min <= w->window_min;
        lv_opa_t opa = dense ? (inside ? 230 : 64) : (inside ? LV_OPA_COVER : 77);
        dot_opa(layer, px, py, dense ? 3 : 8, st_c->ink, opa);
    }
}

void st_wind_dial(lv_obj_t *panel, const st_reading_t *r, int n, double window_min, bool mean_known,
                  double mean_from) {
    wind_pic_t *w = wind_copy(r, n, window_min, mean_known, mean_from);
    lv_obj_add_event_cb(panel, dial_draw, LV_EVENT_DRAW_MAIN_END, w);
    lv_obj_add_event_cb(panel, wind_free, LV_EVENT_DELETE, w);
}

static void strip_draw(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target_obj(e);
    const wind_pic_t *w = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    float ox = (float)a.x1, oy = (float)a.y1, wd = (float)lv_area_get_width(&a), ht = (float)lv_area_get_height(&a);
    const float pl = 52, pr = 12, pt = 12, pb = 40, smax = 6;
    float gw = wd - pl - pr, gh = ht - pt - pb;
#define SX(ago) (ox + pl + gw * (float)(10 - (ago)) / 10)
#define SY(sp) (oy + pt + gh - (float)(sp) / smax * gh)
    lv_draw_rect_dsc_t shade;
    lv_draw_rect_dsc_init(&shade);
    shade.bg_color = st_c->accent;
    shade.bg_opa = 36;                              /* 0.14 */
    lv_area_t sa = {(int32_t)SX(w->window_min), (int32_t)(oy + pt), (int32_t)SX(0), (int32_t)(oy + pt + gh)};
    lv_draw_rect(layer, &shade, &sa);
    for (int v = 0; v <= 6; v += 3) {
        line(layer, ox + pl, SY(v), ox + pl + gw, SY(v), st_c->frame, 1, false, 0, 0);
        char t[4];
        snprintf(t, sizeof t, "%d", v);
        words(layer, t, ox + pl - 10 - st_text_px(t), SY(v) + 8, ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT);
    }
    bool joined = w->n > 30;                        /* a meter's every second as a line; a Kestrel's as dots */
    for (int i = 0; i < w->n; i++) {
        const st_reading_t *x = &w->r[i];
        if (joined) {
            if (i > 0) {
                line(layer, SX(w->r[i - 1].ago_min), SY(w->r[i - 1].speed_ms), SX(x->ago_min), SY(x->speed_ms),
                     st_c->ink, 3, true, 0, 0);
            }
        } else if (x->has_bearing) {
            dot(layer, SX(x->ago_min), SY(x->speed_ms), 8 + 1, st_c->ink);
        } else {
            ring_line(layer, SX(x->ago_min), SY(x->speed_ms), 8 - 1.5f, 3, st_c->ink);
        }
    }
    words(layer, "10 min ago", ox + pl, oy + ht - 8, ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT);
    words(layer, "now", ox + pl + gw - st_text_px("now"), oy + ht - 8, ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT);
#undef SX
#undef SY
}

void st_speed_strip(lv_obj_t *box, const st_reading_t *r, int n, double window_min) {
    wind_pic_t *w = wind_copy(r, n, window_min, false, 0);
    lv_obj_add_event_cb(box, strip_draw, LV_EVENT_DRAW_MAIN_END, w);
    lv_obj_add_event_cb(box, wind_free, LV_EVENT_DELETE, w);
}

/* ---- the compass's calibration (35.33) --------------------------------------------------------------------------- */

typedef struct {
    st_turn_t turn;
    int percent;
} turn_pic_t;

/* The station, its middle at x, y: its screen, and a mark on it that says which side is the front */
static void station(lv_layer_t *layer, float x, float y) {
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.radius = 12;
    r.bg_color = st_c->card;
    r.border_color = st_c->ink;
    r.border_width = 4;
    const lv_area_t a = {(int32_t)x - 75, (int32_t)y - 46, (int32_t)x + 75, (int32_t)y + 46};
    lv_draw_rect(layer, &r, &a);
    line(layer, x - 22, y, x + 22, y, st_c->accent, 8, true, 0, 0);
}

/* Two arrows after each other round an ellipse, each half of it: turn on, one way, all the way round */
static void cycle(lv_layer_t *layer, float cx, float cy, float rx, float ry, float start_deg, int w) {
    for (int half = 0; half < 2; half++) {
        float x = 0, y = 0, hx = 1, hy = 0;
        for (int i = 0; i <= 23; i++) {
            const double t = RAD(start_deg + 180.0f * (float)half + 6.0f * (float)i);
            const float nx = cx + rx * (float)cos(t), ny = cy + ry * (float)sin(t);
            if (i > 0) {
                const float n = hypotf(x - nx, y - ny);
                hx = (x - nx) / n;
                hy = (y - ny) / n;
                line(layer, x, y, nx, ny, st_c->accent, w, true, 0, 0);
            }
            x = nx;
            y = ny;
        }
        const float len = 3.0f * (float)w;
        head(layer, x - hx * len / 2, y - hy * len / 2, hx, hy, len, len * 0.55f, st_c->accent);
    }
}

static void turn_draw(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target_obj(e);
    const turn_pic_t *p = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_content_coords(obj, &a);
    const float cx = (float)(a.x1 + a.x2) / 2, cy = (float)(a.y1 + a.y2) / 2;
    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init(&ring);
    ring.center.x = (int32_t)cx;
    ring.center.y = (int32_t)cy;
    ring.radius = 206;
    ring.width = 24;
    ring.color = st_c->frame;
    ring.start_angle = 0;
    ring.end_angle = 360;
    lv_draw_arc(layer, &ring);
    if (p->percent > 0) {
        ring.color = st_c->accent;
        ring.start_angle = 270;
        ring.end_angle = 270 + 3.6f * (float)p->percent;
        lv_draw_arc(layer, &ring);
    }
    switch (p->turn) {
    case ST_TURN_NONE: {                                /* lying on a table */
        const float at[4][2] = {{-108, 48}, {-58, -4}, {108, -4}, {58, 48}};
        line(layer, cx - 134, cy + 56, cx + 134, cy + 56, st_c->caption, 6, true, 0, 0);
        for (int i = 0; i < 4; i++) {
            const int k = (i + 1) % 4;
            line(layer, cx + at[i][0], cy + at[i][1], cx + at[k][0], cy + at[k][1], st_c->ink, 5, true, 0, 0);
        }
        line(layer, cx - 18, cy + 22, cx + 18, cy + 22, st_c->accent, 8, true, 0, 0);
        break;
    }
    case ST_TURN_WHEEL:                                 /* about the way out of its screen */
        station(layer, cx, cy);
        cycle(layer, cx, cy, 124, 124, -60, 8);
        break;
    case ST_TURN_OVER:                                  /* about the line from left to right, its arrows on it */
        line(layer, cx - 150, cy, cx + 150, cy, st_c->caption, 4, false, 10, 10);
        station(layer, cx - 38, cy);
        cycle(layer, cx + 86, cy, 26, 60, -110, 7);
        break;
    case ST_TURN_DOOR:                                  /* about the line up it, its arrows under it */
        line(layer, cx, cy - 130, cx, cy + 130, st_c->caption, 4, false, 10, 10);
        station(layer, cx, cy - 32);
        cycle(layer, cx, cy + 66, 72, 24, 160, 7);
        break;
    case ST_TURN_STAND:                                 /* standing on a table */
        line(layer, cx - 134, cy + 52, cx + 134, cy + 52, st_c->caption, 6, true, 0, 0);
        station(layer, cx, cy);
        break;
    }
}

void st_turn_picture(lv_obj_t *panel, st_turn_t turn, int percent) {
    turn_pic_t *p = lv_malloc(sizeof *p);
    *p = (turn_pic_t){turn, percent};
    lv_obj_set_user_data(panel, p);
    lv_obj_add_event_cb(panel, turn_draw, LV_EVENT_DRAW_MAIN_END, p);
    lv_obj_add_event_cb(panel, free_data, LV_EVENT_DELETE, p);
}

void st_turn_percent(lv_obj_t *panel, int percent) {
    turn_pic_t *p = lv_obj_get_user_data(panel);
    if (p->percent != percent) {
        p->percent = percent;
        lv_obj_invalidate(panel);
    }
}

/* The unit's limits (compass_calibration_view.c), uT: the Earth's field between the first two, near metal past the third */
#define GAUGE_END 120.0f
static const float ZONES[5] = {0, 20, 65, 80, GAUGE_END};

static void gauge_draw(lv_event_t *e) {
    const float ut = (float)(intptr_t)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    const float x = (float)a.x1, y = (float)(a.y1 + a.y2) / 2, w = (float)lv_area_get_width(&a);
    const lv_color_t colours[4] = {st_c->amber, st_c->caption, st_c->amber, st_c->danger};
    for (int i = 0; i < 4; i++) {
        line(layer, x + w * ZONES[i] / GAUGE_END, y, x + w * ZONES[i + 1] / GAUGE_END, y, colours[i], 14, false, 0, 0);
    }
    const float at = x + w * fminf(ut, GAUGE_END - 2) / GAUGE_END;
    line(layer, at, y - 22, at, y + 22, st_c->screen, 14, true, 0, 0);
    line(layer, at, y - 20, at, y + 20, st_c->ink, 8, true, 0, 0);
}

void st_field_gauge(lv_obj_t *parent, int x, int y, int w, const char *name, double ut) {
    const float f = (float)ut;
    const char *word = f > ZONES[3] ? "Strong" : f >= ZONES[1] && f <= ZONES[2] ? "Clear" : "Some";
    char value[40];
    snprintf(value, sizeof value, "%.0f \xc2\xb5T \xe2\x80\xa2 %s", ut, word);
    st_value_box(parent, x, y, 288, name, value);
    lv_obj_t *bar = st_box(parent, x + 288, y, w - 288 - 20, 96);
    lv_obj_add_event_cb(bar, gauge_draw, LV_EVENT_DRAW_MAIN_END, (void *)(intptr_t)lround(ut));
}
