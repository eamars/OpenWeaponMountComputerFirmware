#include "st_backdrop.h"

#include <string.h>

#include "st_dither.h"
#include "st_platform.h"

static lv_image_dsc_t s_page;
static uint16_t *s_page_px;

/* A picture stretched as the boards' browser does it: each pixel from the four nearest, by their distance, the edges
 * held */
static void stretch(const uint8_t *src, int sw, int sh, uint16_t *dst, int dw, int dh) {
    for (int y = 0; y < dh; y++) {
        float fy = (y + 0.5f) * sh / dh - 0.5f;
        fy = fy < 0 ? 0 : fy > sh - 1 ? (float)(sh - 1) : fy;
        int y0 = (int)fy, y1 = y0 + 1 < sh ? y0 + 1 : y0;
        float ty = fy - y0;
        for (int x = 0; x < dw; x++) {
            float fx = (x + 0.5f) * sw / dw - 0.5f;
            fx = fx < 0 ? 0 : fx > sw - 1 ? (float)(sw - 1) : fx;
            int x0 = (int)fx, x1 = x0 + 1 < sw ? x0 + 1 : x0;
            float tx = fx - x0;
            const uint8_t *p[4] = {src + 3 * (y0 * sw + x0), src + 3 * (y0 * sw + x1), src + 3 * (y1 * sw + x0),
                                   src + 3 * (y1 * sw + x1)};
            float w[4] = {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty};
            float r = 0, g = 0, b = 0;
            for (int k = 0; k < 4; k++) {
                r += w[k] * p[k][0];
                g += w[k] * p[k][1];
                b += w[k] * p[k][2];
            }
            dst[y * dw + x] = st_dither565(r, g, b, x, y);
        }
    }
}

static void describe(lv_image_dsc_t *d, const void *px, int w, int h) {
    memset(d, 0, sizeof *d);
    d->header.magic = LV_IMAGE_HEADER_MAGIC;
    d->header.cf = LV_COLOR_FORMAT_RGB565;
    d->header.w = (uint32_t)w;
    d->header.h = (uint32_t)h;
    d->header.stride = (uint32_t)(w * 2);
    d->data_size = (uint32_t)(w * h * 2);
    d->data = px;
}

void st_backdrop_make(void) {
    const st_backdrop_art_t *a = &st_backdrop_art[st_theme_skin()];
    if (!s_page_px) {
        s_page_px = st_platform_big((size_t)ST_W * ST_H * 2);
    }
    if (!s_page_px) {
        return;
    }
    stretch(a->page, a->page_w, a->page_h, s_page_px, ST_W, ST_H);
    describe(&s_page, s_page_px, ST_W, ST_H);
}

const lv_image_dsc_t *st_backdrop_page(void) {
    return s_page.data ? &s_page : NULL;
}

/* ---- the page behind a dialog --------------------------------------------------------------------------------------- */

#define SOFT 8                                  /* blurred at an eighth of the size, then stretched back */
#define SOFT_W (ST_W / SOFT)
#define SOFT_H (ST_H / SOFT)
#define SOFT_LIGHT 0.82f                        /* the board's 18% of black over it */
typedef uint16_t soft_t[SOFT_W][3];             /* a line of the small picture: 16 to a level of 255 */

/* The screen's picture made small, each pixel the mean of the 64 it stands for: one of them would do for a blur, but the
 * page's soft colours are in a 4 x 4 pattern (st_dither.h), and the same one of each would tint it */
static void shrink(const uint16_t *px, int right, int down, soft_t *soft) {
    const uint32_t level = (uint32_t)(SOFT_LIGHT * 16 * 8 / (SOFT * SOFT) * 65536);
    /* read the way it lies in memory: near, the step between neighbours there, and far, between its lines */
    const bool upright = down == 1 || down == -1;
    const int near = upright ? down : right, far = upright ? right : down;
    const int n_near = upright ? SOFT_H : SOFT_W, n_far = upright ? SOFT_W : SOFT_H;
    for (int f = 0; f < n_far; f++) {
        for (int n = 0; n < n_near; n++) {
            const uint16_t *p = px + (f * far + n * near) * SOFT;
            uint32_t rb = 0, g = 0;             /* red and blue added together, 16 bits apart */
            for (int j = 0; j < SOFT; j++, p += far) {
                for (int i = 0; i < SOFT; i++) {
                    const uint32_t c = p[i * near];
                    rb += (c & 0xF800) << 5 | (c & 31);
                    g += c >> 5 & 63;
                }
            }
            uint16_t *to = upright ? soft[n][f] : soft[f][n];
            to[0] = (uint16_t)((rb >> 16) * (uint64_t)level >> 16);
            to[1] = (uint16_t)(g * (uint64_t)level >> 17);
            to[2] = (uint16_t)((rb & 0xFFFF) * (uint64_t)level >> 16);
        }
    }
}

/* n values, step apart, each softened with its two neighbours, a quarter from each side; the edges held */
static void soften(uint16_t *v, int n, int step) {
    uint32_t before = v[0];
    for (int i = 0; i < n; i++, v += step) {
        const uint32_t here = *v, after = i + 1 < n ? v[step] : here;
        *v = (uint16_t)((before + 2 * here + after + 2) / 4);
        before = here;
    }
}

/* The small picture at the screen's size: between its pixels by their distance, a line at a time, to the panel's 16
 * bits by the pattern */
static void enlarge(const soft_t *soft, uint16_t *px) {
    static int32_t line[SOFT_W + 2][3];         /* 1 << 8 to a level, its ends held */
    for (int y = 0; y < ST_H; y++) {
        const int at = 2 * y + 1 + SOFT;        /* in sixteenths of a small pixel, from the middle of one before the first */
        const int y1 = at / (2 * SOFT), t = at % (2 * SOFT), y0 = y1 > 0 ? y1 - 1 : 0;
        const soft_t *a = &soft[y0], *b = &soft[y1 < SOFT_H ? y1 : SOFT_H - 1];
        for (int x = 0; x < SOFT_W; x++) {
            for (int c = 0; c < 3; c++) {
                line[x + 1][c] = (*a)[x][c] * (2 * SOFT - t) + (*b)[x][c] * t;
            }
        }
        memcpy(line[0], line[1], sizeof line[0]);
        memcpy(line[SOFT_W + 1], line[SOFT_W], sizeof line[0]);
        /* the pattern, a level's part of the panel's steps: 8 levels, 4 for green */
        int32_t d[4];
        for (int i = 0; i < 4; i++) {
            d[i] = ST_BAYER[y & 3][i] * 2 + 1;
        }
        /* from the middle of one small pixel to the next, SOFT pixels, in equal steps; half as many at each end */
        int x = 0;
        for (int k = 0; k <= SOFT_W; k++) {
            const int from = k ? 0 : SOFT / 2, to = k < SOFT_W ? SOFT : SOFT / 2;
            const int32_t *p = line[k], *q = line[k + 1];
            const int32_t dr = q[0] - p[0], dg = q[1] - p[1], db = q[2] - p[2];
            int32_t r = p[0] * 16 + dr * (2 * from + 1), g = p[1] * 16 + dg * (2 * from + 1),
                    l = p[2] * 16 + db * (2 * from + 1);
            for (int i = from; i < to; i++, x++) {
                const int32_t e = d[x & 3];
                px[x] = (uint16_t)((r + (e << 10)) >> 15 << 11 | (g + (e << 9)) >> 14 << 5 | (l + (e << 10)) >> 15);
                r += 2 * dr;
                g += 2 * dg;
                l += 2 * db;
            }
        }
        px += ST_W;
    }
}

const lv_image_dsc_t *st_backdrop_behind(void) {
    static lv_image_dsc_t image;
    static uint16_t *px;                        /* both kept: a dialog must not fail for want of them */
    static soft_t *soft;
    soft = soft ? soft : st_platform_big(SOFT_H * sizeof *soft);
    px = px ? px : st_platform_big((size_t)ST_W * ST_H * 2);
    int right, down;
    const uint16_t *shown = soft && px ? st_platform_screen(&right, &down) : NULL;
    if (!shown) {
        return NULL;
    }
    shrink(shown, right, down, soft);
    for (int i = 0; i < 6; i++) {               /* each colour twice: once leaves the letters lumps, not a blur */
        const int c = i % 3;
        for (int y = 0; y < SOFT_H; y++) {
            soften(&soft[y][0][c], SOFT_W, 3);
        }
        for (int x = 0; x < SOFT_W; x++) {
            soften(&soft[0][x][c], SOFT_H, SOFT_W * 3);
        }
    }
    enlarge(soft, px);
    describe(&image, px, ST_W, ST_H);
    return &image;
}

/* The fade behind a title, as the boards have it (station_boards.title_cover): it begins FADE_IN px before the title's end,
 * and never nearer the left than for one that ends at LEAST, so she stands the same on every page */
#define FADE 290
#define FADE_IN 60
#define LEAST 330
#define COVER (0.95f * 256)

const lv_image_dsc_t *st_backdrop_band(st_mood_t mood, int title_end) {
    const st_backdrop_art_t *a = &st_backdrop_art[st_theme_skin()];
    if (!a->band[mood]) {
        return NULL;
    }
    static lv_image_dsc_t image;
    static uint16_t *px;
    px = px ? px : st_platform_big((size_t)ST_W * ST_BAND_H * 2);
    if (!px || !s_page_px) {
        describe(&image, a->band[mood], ST_W, ST_BAND_H);
        return &image;
    }
    static uint16_t cover[ST_W];                /* of the page over her picture, of 256 */
    const int from = (title_end > LEAST ? title_end : LEAST) - FADE_IN;
    const int to = from + FADE < ST_W ? from + FADE : ST_W;
    for (int x = 0; x < to; x++) {
        const float t = x > from ? (float)(x - from) / FADE : 0;
        cover[x] = (uint16_t)(COVER * (1 - t * t * (3 - 2 * t)));
    }
    for (int y = 0; y < ST_BAND_H; y++) {
        const uint16_t *under = s_page_px + y * ST_W, *hers = (const uint16_t *)a->band[mood] + y * ST_W;
        uint16_t *out = px + y * ST_W;
        for (int x = 0; x < to; x++) {
            const uint32_t c = cover[x], d = ST_BAYER[y & 3][x & 3] * 16u + 8, p = under[x], h = hers[x];
            const uint32_t r = ((p >> 11) * c + (h >> 11) * (256 - c) + d) >> 8;
            const uint32_t g = ((p >> 5 & 63) * c + (h >> 5 & 63) * (256 - c) + d) >> 8;
            const uint32_t b = ((p & 31) * c + (h & 31) * (256 - c) + d) >> 8;
            out[x] = (uint16_t)(r << 11 | g << 5 | b);
        }
        memcpy(out + to, hers + to, (size_t)(ST_W - to) * 2);
    }
    describe(&image, px, ST_W, ST_BAND_H);
    return &image;
}
