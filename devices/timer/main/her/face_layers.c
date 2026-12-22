#include "face_layers.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "face_pack.h"

#define TAG "FaceLayers"

#define ITEMS_MAX 28
#define LINE_PX 480                // the screen's longer side, and then some
#define TURN_Y_SHARE 0.6f           // a nod moves the layers less than a turn: the face is longer than it is wide

// One layer as drawn: its picture, where it is moved to, and the layer whose alpha clips it (an iris by its eye white)
// A layer can bend: each row moves across by `bend` times its share, which grows from 0 at the layer's top to 1 at
// her eyes (her bangs hang from her scalp, and their ends swing)
typedef struct {
    const face_image_t *img;
    int16_t dx, dy;
    int16_t bend;
    uint8_t opa;                    // how much of it shows, 0 to 255
    const face_image_t *clip;
    int16_t clip_dx, clip_dy;
} item_t;

static struct {
    char layout[12];
    uint16_t *frame;
    int32_t w, h;
    float turn;                     // px a layer of depth 1 moves for a full turn, on this layout
    int32_t eyes_x, eyes_y;
    item_t shown[ITEMS_MAX];
    int shown_count;
    bool composed;
    lv_area_t stale;                // where the frame was left behind because a plane covered it (x2 < x1: nowhere)
    uint32_t frames, us_sum, us_max, area_sum;
} fl;

static DRAM_ATTR uint16_t line[LINE_PX];


static const face_image_t *layer(const char *key) {
    char name[48];                  // the pack's names are under 32 bytes; a longer one is simply not found
    snprintf(name, sizeof(name), "%s/%s", fl.layout, key);
    return face_pack_find(name);
}


void face_layers_close(void) {
    fl.composed = false;
    fl.shown_count = 0;
    fl.stale = (lv_area_t) {0, 0, -1, -1};
}


bool face_layers_holds(const char *layout, const uint16_t *frame, int32_t w, int32_t h) {
    return fl.composed && fl.frame == frame && fl.w == w && fl.h == h && strcmp(fl.layout, layout) == 0;
}


bool face_layers_open(const char *layout, uint16_t *frame, int32_t w, int32_t h) {
    snprintf(fl.layout, sizeof(fl.layout), "%s", layout);
    fl.frame = frame;
    fl.w = w;
    fl.h = h;
    fl.composed = false;
    fl.shown_count = 0;
    fl.stale = (lv_area_t) {0, 0, -1, -1};
    const face_image_t *meta = layer("meta");
    if (meta == NULL || w > LINE_PX) {
        return false;
    }
    char text[96];
    const size_t n = meta->dsc.data_size < sizeof(text) - 1 ? meta->dsc.data_size : sizeof(text) - 1;
    memcpy(text, meta->dsc.data, n);
    text[n] = '\0';
    fl.turn = 0;
    fl.eyes_x = w / 2;
    fl.eyes_y = h / 3;
    const char *t = strstr(text, "turn ");
    const char *e = strstr(text, "eyes ");
    if (t != NULL) {
        fl.turn = strtof(t + 5, NULL);
    }
    if (e != NULL) {
        sscanf(e + 5, "%ld %ld", &fl.eyes_x, &fl.eyes_y);
    }
    return true;
}


void face_layers_eyes(int32_t *x, int32_t *y) {
    *x = fl.eyes_x;
    *y = fl.eyes_y;
}


bool face_layers_centre(const char *key, float *x, float *y) {
    const face_image_t *img = layer(key);
    if (img == NULL) {
        return false;
    }
    *x = img->x + img->dsc.header.w / 2.f;
    *y = img->y + img->dsc.header.h / 2.f;
    return true;
}


bool face_layers_iris(const char *seed, int side, float *x, float *y) {
    char key[32];
    snprintf(key, sizeof(key), "iris_%s_%s", seed, side == 0 ? "L" : "R");
    const face_image_t *iris = layer(key);
    if (iris == NULL) {
        return false;
    }
    *x = iris->x + iris->dsc.header.w / 2.f;
    *y = (float) (iris->y + (int32_t) iris->dsc.header.h);
    return true;
}


// A layer, moved by its depth for her head's turn; `bend`: her bangs' swing
static void add_bent(item_t *items, int *n, const face_image_t *img, const face_layers_state_t *s, int16_t bend) {
    if (img == NULL || *n >= ITEMS_MAX) {
        return;
    }
    const float d = img->depth / 1000.f * fl.turn;
    items[(*n)++] = (item_t) {.img = img, .dx = (int16_t) lroundf(s->turn_x * d),
                              .dy = (int16_t) lroundf(s->turn_y * d * TURN_Y_SHARE), .bend = bend, .opa = 255};
}


static void add(item_t *items, int *n, const face_image_t *img, const face_layers_state_t *s) {
    add_bent(items, n, img, s, 0);
}


// A wardrobe item's layer ("body@sailor") at an opacity; nothing for no item or none of it showing
static void worn(item_t *items, int *n, const char *kind, const char *item, uint8_t opa, const face_layers_state_t *s) {
    char key[32];
    if (item == NULL || opa == 0) {
        return;
    }
    snprintf(key, sizeof(key), "%s@%s", kind, item);
    const int before = *n;
    add(items, n, layer(key), s);
    if (*n > before) {
        items[*n - 1].opa = opa;
    }
}


// Her mouth as a look of makeup draws it ("mouth_smile@makeup"), or her own (no look, or none of it for this mouth)
static void mouth(item_t *items, int *n, const char *look, uint8_t opa, const face_layers_state_t *s) {
    char key[32];
    const face_image_t *img = NULL;
    if (opa == 0) {
        return;
    }
    if (look != NULL) {
        snprintf(key, sizeof(key), "mouth_%s@%s", s->mouth, look);
        img = layer(key);
    }
    if (img == NULL) {
        snprintf(key, sizeof(key), "mouth_%s", s->mouth);
        img = layer(key);
    }
    const int before = *n;
    add(items, n, img, s);
    if (*n > before) {
        items[*n - 1].opa = opa;
    }
}


// The layers of a state, back to front
static int items_of(const face_layers_state_t *s, item_t *items) {
    char key[32];
    int n = 0;
    add(items, &n, layer("back"), s);
    // still, over what turns behind her face (a pack may have none): her outfit, over the one before while it changes
    if (s->outfit == NULL) {
        add(items, &n, layer("body"), s);
    } else {
        worn(items, &n, "body", s->changing == 1 ? s->outfit_from : NULL, s->wear_old, s);
        worn(items, &n, "body", s->outfit, s->changing == 1 ? s->wear_new : 255, s);
    }
    add(items, &n, layer("face"), s);
    add(items, &n, layer("nose"), s);
    // Other skins (her blush, its own nose drawn in) over her calm skin and nose, each shown by its opacity: the one
    // fading out (under) below the one fading in (face)
    const char *skin[2] = {s->under, s->face};
    const uint8_t opa[2] = {s->under_opa, s->face_opa};
    for (int i = 0; i < 2; i++) {
        if (skin[i] == NULL || strcmp(skin[i], "calm") == 0 || opa[i] == 0) {
            continue;
        }
        snprintf(key, sizeof(key), "face_%s", skin[i]);
        const int before = n;
        add(items, &n, layer(key), s);
        if (n > before) {
            items[n - 1].opa = opa[i];
        }
    }

    const char *eye[2] = {s->eyeL, s->eyeR};
    const char *side[2] = {"L", "R"};
    for (int i = 0; i < 2; i++) {
        snprintf(key, sizeof(key), "eyewhite_%s_%s", eye[i], side[i]);
        const face_image_t *white = layer(key);
        add(items, &n, white, s);
        snprintf(key, sizeof(key), "iris_%s_%s", eye[i], side[i]);
        const face_image_t *iris = layer(key);
        const bool clips = white != NULL && !white->runs && white->dsc.header.cf == LV_COLOR_FORMAT_RGB565A8;
        if (clips && iris != NULL && n < ITEMS_MAX) {
            const item_t *w = &items[n - 1];
            add(items, &n, iris, s);
            item_t *it = &items[n - 1];
            const float in = i == 0 ? 1.f : -1.f;   // her nose is right of the left eye, left of the right one
            it->dx += (int16_t) lroundf((s->gaze_x + s->dip_in * in) * white->dsc.header.w + s->iris_dx[i]);
            it->dy += (int16_t) lroundf(s->gaze_y * white->dsc.header.h + s->dip_down * white->dsc.header.w +
                                        s->iris_dy[i]);
            it->clip = white;
            it->clip_dx = w->dx;
            it->clip_dy = w->dy;
        }
    }
    for (int i = 0; i < 2; i++) {
        snprintf(key, sizeof(key), "eyelash_%s_%s", eye[i], side[i]);
        add(items, &n, layer(key), s);
    }
    for (int i = 0; i < 2; i++) {
        snprintf(key, sizeof(key), "brow_%s_%s", s->brows, side[i]);
        const int before = n;
        add(items, &n, layer(key), s);
        if (n > before) {
            items[n - 1].dx += (int16_t) lroundf(s->brow_dx[i]);
            items[n - 1].dy += (int16_t) lroundf(s->brow_dy[i]);
        }
    }
    if (s->changing == 3) {
        mouth(items, &n, s->look_from, s->wear_old, s);
    }
    mouth(items, &n, s->look, s->changing == 3 ? s->wear_new : 255, s);
    add_bent(items, &n, layer("front_hair"), s, s->sway_x);
    add(items, &n, layer("headwear"), s);
    worn(items, &n, "headwear", s->changing == 2 ? s->accessory_from : NULL, s->wear_old, s);
    worn(items, &n, "headwear", s->accessory, s->changing == 2 ? s->wear_new : 255, s);
    return n;
}


static void area_of(const item_t *it, lv_area_t *a) {
    a->x1 = it->img->x + it->dx + LV_MIN(0, it->bend);
    a->y1 = it->img->y + it->dy;
    a->x2 = it->img->x + it->dx + (int32_t) it->img->dsc.header.w - 1 + LV_MAX(0, it->bend);
    a->y2 = a->y1 + (int32_t) it->img->dsc.header.h - 1;
}


// How far row y of a bending layer whose top is at `top` moves, in 1/256 px: none at its top, growing as a hanging
// strand bends, all of `bend` from her eyes down
static int32_t bend_at(const item_t *it, int32_t top, int32_t y) {
    if (it->bend == 0) {
        return 0;
    }
    const int32_t len = fl.eyes_y - top;
    float share = len > 0 ? (float) (y - top) / (float) len : 1.f;
    share = share < 0 ? 0 : share > 1 ? 1 : share;
    return (int32_t) lroundf(it->bend * share * share * 256.f);
}


static bool same(const item_t *a, const item_t *b) {
    return a->img == b->img && a->dx == b->dx && a->dy == b->dy && a->bend == b->bend && a->opa == b->opa &&
           a->clip_dx == b->clip_dx &&
           a->clip_dy == b->clip_dy;
}


// One pixel of RGB565 over another by alpha (0-255), the three channels at once
static inline uint16_t blend(uint16_t fg, uint16_t bg, uint32_t a) {
    const uint32_t a5 = (a + 4) >> 3;
    uint32_t f = (fg | ((uint32_t) fg << 16)) & 0x07E0F81F;
    uint32_t b = (bg | ((uint32_t) bg << 16)) & 0x07E0F81F;
    const uint32_t r = ((((f - b) * a5) >> 5) + b) & 0x07E0F81F;
    return (uint16_t) (r | (r >> 16));
}


// One row of a layer stored as runs (face_pack.h), its left edge at ox, onto line[sx1..sx2]: a solid run copied, a soft
// one blended by its alpha. The bake stores no layer that bends or is clipped (or clips) as runs
static void compose_runs(const item_t *it, int32_t iy, int32_t ox, int32_t sx1, int32_t sx2) {
    const uint8_t *data = it->img->dsc.data;
    const uint32_t *rows = (const uint32_t *) data;
    const uint8_t *p = data + rows[iy], *end = data + rows[iy + 1];
    const uint32_t opa = it->opa;
    while (p < end) {
        const uint16_t *head = (const uint16_t *) p;
        const int32_t at = ox + head[0], n = head[1] & 0x7FFF;
        const bool soft = (head[1] & 0x8000) != 0;
        const uint16_t *rgb = head + 2 - at;                    // rgb[x]: the pixel at x on the panel
        const uint8_t *alpha = soft ? (const uint8_t *) (head + 2 + n) - at : NULL;
        p = (const uint8_t *) (head + 2 + n) + (soft ? (n + 1) & ~1 : 0);
        if (at > sx2) {
            break;
        }
        const int32_t a1 = LV_MAX(sx1, at), a2 = LV_MIN(sx2, at + n - 1);
        if (a2 < a1) {
            continue;
        }
        if (!soft) {                        // a solid run: copied, or all of it blended by the layer's opacity
            if (opa >= 250) {
                memcpy(&line[a1], rgb + a1, (size_t) (a2 - a1 + 1) * 2);
            } else if (opa != 0) {
                for (int32_t x = a1; x <= a2; x++) {
                    line[x] = blend(rgb[x], line[x], opa);
                }
            }
        } else if (opa == 255) {            // a soft run of a layer shown whole: its own alpha
            for (int32_t x = a1; x <= a2; x++) {
                const uint32_t a = alpha[x];
                if (a != 0) {
                    line[x] = a >= 250 ? rgb[x] : blend(rgb[x], line[x], a);
                }
            }
        } else {
            for (int32_t x = a1; x <= a2; x++) {
                const uint32_t a = alpha[x] * opa / 255;
                if (a != 0) {
                    line[x] = a >= 250 ? rgb[x] : blend(rgb[x], line[x], a);
                }
            }
        }
    }
}


/* The timer's (ADR-036): her frame dimmed as it is composed, so the screen copies it as it is. 256: as she is */
static uint16_t s_keep = 256;

void face_layers_dim(uint8_t dim) {
    s_keep = (uint16_t)(256 - dim);
}

static uint16_t s_dark;
#define DARK_SOFT   120         /* px from as she is to dark, half of it inside the radius */
#define DARK_STEPS  60

void face_layers_dark(uint16_t radius) {
    s_dark = radius;
}

static void dim_row(uint16_t *px, int32_t n, uint32_t k) {
    for (int32_t i = 0; i < n; i++) {
        const uint32_t c = px[i];
        const uint32_t r = ((c >> 11) * k) >> 8, g = (((c >> 5) & 0x3F) * k) >> 8, b = ((c & 0x1F) * k) >> 8;
        px[i] = (uint16_t)((r << 11) | (g << 5) | b);
    }
}

/* A row's pixels x1 to x2 kept by how far each is from the middle: rings of one share, from the soft edge's inside out */
static void dark_row(uint16_t *px, int32_t x1, int32_t x2, int32_t y) {
    const float cx = (fl.w - 1) / 2.f, dy = (float) y - (fl.h - 1) / 2.f;
    int32_t in1 = x2 + 1, in2 = x1 - 1;         /* what the rings before covered: in1 to in2, none yet */
    bool any = false;
    for (int s = 0; s <= DARK_STEPS; s++) {
        int32_t a = x1, b = x2;                 /* the last ring: everything left */
        if (s < DARK_STEPS) {
            const float radius = (float) s_dark - DARK_SOFT / 2.f + (float) DARK_SOFT * s / DARK_STEPS;
            const float half2 = radius * radius - dy * dy;
            if (radius <= 0 || half2 <= 0) {
                continue;
            }
            const float half = sqrtf(half2);
            a = LV_MAX(x1, (int32_t) ceilf(cx - half));
            b = LV_MIN(x2, (int32_t) floorf(cx + half));
            if (b < a) {
                continue;
            }
        }
        const float t = 1.f - (float) s / DARK_STEPS;
        const uint32_t keep = (uint32_t) ((float) s_keep * t * t * (3.f - 2.f * t));
        if (!any) {
            in1 = b + 1;
            in2 = b;
            any = true;
        }
        if (keep < 256) {
            if (in1 > a) {
                dim_row(&px[a], in1 - a, keep);
            }
            if (b > in2) {
                dim_row(&px[in2 + 1], b - in2, keep);
            }
        }
        in1 = LV_MIN(in1, a);
        in2 = LV_MAX(in2, b);
    }
}

static void compose(const item_t *items, int n, const lv_area_t *r) {
    const int32_t x1 = r->x1, x2 = r->x2;
    for (int32_t y = r->y1; y <= r->y2; y++) {
        memset(&line[x1], 0, (size_t) (x2 - x1 + 1) * 2);
        for (int i = 0; i < n; i++) {
            const item_t *it = &items[i];
            const face_image_t *img = it->img;
            const int32_t w = img->dsc.header.w, h = img->dsc.header.h;
            const int32_t oy = img->y + it->dy;
            const int32_t shift = bend_at(it, oy, y);           // 1/256 px
            const int32_t ox = img->x + it->dx + (shift >> 8);  // whole pixels (floor)
            const uint32_t frac = (uint32_t) (shift & 0xFF);    // and the part of the next one
            const int32_t iy = y - oy;
            if (iy < 0 || iy >= h) {
                continue;
            }
            const int32_t sx1 = LV_MAX(x1, ox), sx2 = LV_MIN(x2, ox + w - 1 + (frac ? 1 : 0));
            if (sx2 < sx1) {
                continue;
            }
            if (img->runs) {
                compose_runs(it, iy, ox, sx1, sx2);
                continue;
            }
            const uint16_t *rgb = (const uint16_t *) img->dsc.data + iy * w - ox;
            const uint32_t opa = it->opa;
            if (img->dsc.header.cf == LV_COLOR_FORMAT_RGB565) {
                if (opa == 255) {
                    memcpy(&line[sx1], rgb + sx1, (size_t) (sx2 - sx1 + 1) * 2);
                } else {
                    for (int32_t x = sx1; x <= sx2; x++) {
                        line[x] = blend(rgb[x], line[x], opa);
                    }
                }
                continue;
            }
            const uint8_t *alpha = img->dsc.data + (size_t) w * h * 2 + iy * w - ox;
            const uint8_t *clip = NULL;
            int32_t cx1 = 0, cx2 = -1, cox = 0;
            if (it->clip != NULL) {
                const face_image_t *c = it->clip;
                const int32_t cw = c->dsc.header.w, ch = c->dsc.header.h;
                cox = c->x + it->clip_dx;
                const int32_t cy = y - (c->y + it->clip_dy);
                if (cy < 0 || cy >= ch) {
                    continue;
                }
                clip = c->dsc.data + (size_t) cw * ch * 2 + cy * cw - cox;
                cx1 = cox;
                cx2 = cox + cw - 1;
            }
            if (frac != 0) {
                // Moved by a part of a pixel: each pixel between the picture's pixel at it and the one before
                for (int32_t x = sx1; x <= sx2; x++) {
                    const uint32_t a0 = x - ox < w ? alpha[x] : 0, a1 = x - ox > 0 ? alpha[x - 1] : 0;
                    const uint32_t a = ((a0 * (256 - frac) + a1 * frac) >> 8) * opa / 255;
                    if (a == 0) {
                        continue;
                    }
                    // The colour between the two, each by how much of it covers this pixel
                    const uint32_t w0 = a0 * (256 - frac), w1 = a1 * frac;
                    const uint16_t c = w1 == 0 ? rgb[x] : w0 == 0 ? rgb[x - 1] : blend(rgb[x - 1], rgb[x], w1 * 255 / (w0 + w1));
                    line[x] = a >= 250 ? c : blend(c, line[x], a);
                }
                continue;
            }
            if (clip == NULL && opa == 255) {           // most of them: a layer shown whole, by its own alpha
                for (int32_t x = sx1; x <= sx2; x++) {
                    const uint32_t a = alpha[x];
                    if (a != 0) {
                        line[x] = a >= 250 ? rgb[x] : blend(rgb[x], line[x], a);
                    }
                }
                continue;
            }
            for (int32_t x = sx1; x <= sx2; x++) {
                uint32_t a = opa == 255 ? alpha[x] : alpha[x] * opa / 255;
                if (clip != NULL) {
                    a = (x < cx1 || x > cx2) ? 0 : a * clip[x] / 255;
                }
                if (a == 0) {
                    continue;
                }
                line[x] = a >= 250 ? rgb[x] : blend(rgb[x], line[x], a);
            }
        }
        if (s_dark) {
            dark_row(line, x1, x2, y);
        } else if (s_keep < 256) {
            dim_row(&line[x1], x2 - x1 + 1, s_keep);
        }
        memcpy(&fl.frame[y * fl.w + x1], &line[x1], (size_t) (x2 - x1 + 1) * 2);
    }
}


static bool empty(const lv_area_t *a) {
    return a->x2 < a->x1 || a->y2 < a->y1;
}


// Where a and b overlap, into out; false if they do not
static bool overlap(lv_area_t *out, const lv_area_t *a, const lv_area_t *b) {
    *out = (lv_area_t) {LV_MAX(a->x1, b->x1), LV_MAX(a->y1, b->y1), LV_MIN(a->x2, b->x2), LV_MIN(a->y2, b->y2)};
    return !empty(out);
}


// The rectangle holding both
static void join(lv_area_t *out, const lv_area_t *a, const lv_area_t *b) {
    *out = (lv_area_t) {LV_MIN(a->x1, b->x1), LV_MIN(a->y1, b->y1), LV_MAX(a->x2, b->x2), LV_MAX(a->y2, b->y2)};
}


// `r` less the rectangles in `skip`, into up to `max` rectangles; -1 if they do not fit
static int subtract(const lv_area_t *r, const lv_area_t *skip, int skip_n, lv_area_t *out, int max) {
    int n = 0;
    out[n++] = *r;
    for (int s = 0; s < skip_n; s++) {
        const lv_area_t *k = &skip[s];
        lv_area_t next[ITEMS_MAX];
        int m = 0;
        for (int i = 0; i < n; i++) {
            const lv_area_t a = out[i];
            lv_area_t c;
            if (!overlap(&c, &a, k)) {
                if (m >= max) return -1;
                next[m++] = a;
                continue;
            }
            const lv_area_t parts[4] = {
                {a.x1, a.y1, a.x2, c.y1 - 1},           // above
                {a.x1, c.y2 + 1, a.x2, a.y2},           // below
                {a.x1, c.y1, c.x1 - 1, c.y2},           // left
                {c.x2 + 1, c.y1, a.x2, c.y2},           // right
            };
            for (int p = 0; p < 4; p++) {
                if (!empty(&parts[p])) {
                    if (m >= max) return -1;
                    next[m++] = parts[p];
                }
            }
        }
        memcpy(out, next, sizeof(lv_area_t) * m);
        n = m;
    }
    return n;
}


// Compose `r` but where `skip` covers it; what was skipped is left behind (stale). Returns the rectangles composed,
// and adds what it took to *us and *px
static int compose_visible(const item_t *items, int n_items, const lv_area_t *r, const lv_area_t *skip, int skip_n,
                           lv_area_t *done, int done_max, uint32_t *us, uint32_t *px) {
    int n = subtract(r, skip, skip_n, done, done_max);
    if (n < 0) {
        done[0] = *r;               // too many pieces: all of it, which is only more work
        n = 1;
    } else {
        for (int s = 0; s < skip_n; s++) {
            lv_area_t c;
            if (overlap(&c, r, &skip[s])) {
                if (empty(&fl.stale)) {
                    fl.stale = c;
                } else {
                    join(&fl.stale, &fl.stale, &c);
                }
            }
        }
    }
    if (n == 0) {
        return 0;
    }
    const int64_t t0 = esp_timer_get_time();
    for (int i = 0; i < n; i++) {
        compose(items, n_items, &done[i]);
        *px += (uint32_t) lv_area_get_size(&done[i]);
    }
    *us += (uint32_t) (esp_timer_get_time() - t0);
    fl.composed = true;
    return n;
}


// One frame composed, for the stats: all the rectangles of one change
static void count_frame(uint32_t us, uint32_t px) {
    if (px == 0) {
        return;
    }
    fl.frames++;
    fl.us_sum += us;
    fl.us_max = LV_MAX(fl.us_max, us);
    fl.area_sum += (uint32_t) ((int64_t) px * 100 / (fl.w * fl.h));
}


int face_layers_reveal(const lv_area_t *area, const lv_area_t *skip, int skip_n, lv_area_t *done, int done_max) {
    lv_area_t r;
    if (empty(&fl.stale) || fl.shown_count == 0 || !overlap(&r, &fl.stale, area)) {
        return 0;
    }
    const lv_area_t was = fl.stale;
    const bool all = r.x1 == was.x1 && r.y1 == was.y1 && r.x2 == was.x2 && r.y2 == was.y2;
    fl.stale = (lv_area_t) {0, 0, -1, -1};
    uint32_t us = 0, px = 0;
    const int n = compose_visible(fl.shown, fl.shown_count, &r, skip, skip_n, done, done_max, &us, &px);
    count_frame(us, px);
    if (!all) {
        join(&fl.stale, empty(&fl.stale) ? &was : &fl.stale, &was);   // part of it still behind: kept whole
    }
    return n;
}


// What changed is composed as a few rectangles, not the one that holds them all: a blink is her two eyes, not the band
// of her face between them
#define CHANGED_MAX 4

// A changed layer's rectangle into the list: joined with one it overlaps, or one so near that the two as one are
// hardly more to compose (a quarter more at most) than apart
static void changed(lv_area_t *list, int *n, const item_t *it) {
    lv_area_t a, on = {0, 0, fl.w - 1, fl.h - 1};
    area_of(it, &a);
    if (!overlap(&a, &a, &on)) {
        return;
    }
    for (int i = 0; i < *n;) {
        lv_area_t both, common;
        join(&both, &list[i], &a);
        if (overlap(&common, &list[i], &a) ||
            lv_area_get_size(&both) * 4 <= (lv_area_get_size(&list[i]) + lv_area_get_size(&a)) * 5) {
            a = both;
            list[i] = list[--*n];
            i = 0;                  // larger now: it may reach the others
        } else {
            i++;
        }
    }
    if (*n < CHANGED_MAX) {
        list[(*n)++] = a;
        return;
    }
    int nearest = 0;                // no room for one more: with the one it makes the smallest rectangle with
    uint32_t least = UINT32_MAX;
    for (int i = 0; i < *n; i++) {
        lv_area_t both;
        join(&both, &list[i], &a);
        if (lv_area_get_size(&both) < least) {
            least = lv_area_get_size(&both);
            nearest = i;
        }
    }
    join(&list[nearest], &list[nearest], &a);
}


int face_layers_show(const face_layers_state_t *state, bool all, const lv_area_t *skip, int skip_n, lv_area_t *done,
                     int done_max) {
    item_t items[ITEMS_MAX];
    const int n = items_of(state, items);
    lv_area_t d[CHANGED_MAX];
    int d_n = 0;
    if (all || !fl.composed) {
        d[d_n++] = (lv_area_t) {0, 0, fl.w - 1, fl.h - 1};
        if (skip_n == 0) {
            fl.stale = (lv_area_t) {0, 0, -1, -1};     // all of it is composed: nothing is left behind
        }
    } else {
        // What is drawn now and was not before, and what was drawn before and is not now
        for (int i = 0; i < n; i++) {
            bool found = false;
            for (int j = 0; j < fl.shown_count && !found; j++) {
                found = same(&items[i], &fl.shown[j]);
            }
            if (!found) {
                changed(d, &d_n, &items[i]);
            }
        }
        for (int j = 0; j < fl.shown_count; j++) {
            bool found = false;
            for (int i = 0; i < n && !found; i++) {
                found = same(&items[i], &fl.shown[j]);
            }
            if (!found) {
                changed(d, &d_n, &fl.shown[j]);
            }
        }
    }
    memcpy(fl.shown, items, sizeof(item_t) * n);
    fl.shown_count = n;
    int total = 0;
    uint32_t us = 0, px = 0;
    for (int i = 0; i < d_n; i++) {     // each with its share of `done`: more pieces than that, and it is composed whole
        total += compose_visible(items, n, &d[i], skip, skip_n, done + total, (done_max - total) / (d_n - i), &us, &px);
    }
    count_frame(us, px);
    return total;
}


void face_layers_take_stats(uint32_t *frames, uint32_t *mean_us, uint32_t *max_us, uint32_t *mean_area_pct) {
    *frames = fl.frames;
    *mean_us = fl.frames ? fl.us_sum / fl.frames : 0;
    *max_us = fl.us_max;
    *mean_area_pct = fl.frames ? fl.area_sum / fl.frames : 0;
    fl.frames = fl.us_sum = fl.us_max = fl.area_sum = 0;
}
