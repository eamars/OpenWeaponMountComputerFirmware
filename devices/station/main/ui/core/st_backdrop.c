#include "st_backdrop.h"

#include <string.h>

#include "st_platform.h"

static lv_image_dsc_t s_page, s_rail;
static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static uint16_t *s_page_px, *s_rail_px;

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
            /* to the panel's 16 bits through a 4 x 4 pattern: a gradient this soft would otherwise show its steps */
            float d = (BAYER[y & 3][x & 3] + 0.5f) / 16.0f;
            int r5 = (int)(r * 31 / 255.0f + d), g6 = (int)(g * 63 / 255.0f + d), b5 = (int)(b * 31 / 255.0f + d);
            r5 = r5 > 31 ? 31 : r5;
            g6 = g6 > 63 ? 63 : g6;
            b5 = b5 > 31 ? 31 : b5;
            dst[y * dw + x] = (uint16_t)((r5 << 11) | (g6 << 5) | b5);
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
        s_rail_px = st_platform_big((size_t)ST_GLASS_W * ST_GLASS_H * 2);
    }
    if (!s_page_px || !s_rail_px) {
        return;
    }
    stretch(a->page, a->page_w, a->page_h, s_page_px, ST_W, ST_H);
    describe(&s_page, s_page_px, ST_W, ST_H);
    if (a->rail_w == ST_GLASS_W && a->rail_h == ST_GLASS_H) {
        describe(&s_rail, a->rail, ST_GLASS_W, ST_GLASS_H);       /* her picture, at its size: as stored */
    } else {
        stretch(a->rail, a->rail_w, a->rail_h, s_rail_px, ST_GLASS_W, ST_GLASS_H);
        describe(&s_rail, s_rail_px, ST_GLASS_W, ST_GLASS_H);
    }
}

const lv_image_dsc_t *st_backdrop_page(void) {
    return s_page.data ? &s_page : NULL;
}

const lv_image_dsc_t *st_backdrop_rail(st_mood_t mood) {
    const st_backdrop_art_t *a = &st_backdrop_art[st_theme_skin()];
    if (mood != ST_MOOD_READY && a->moods[mood - 1]) {
        static lv_image_dsc_t moods[2];
        describe(&moods[mood - 1], a->moods[mood - 1], ST_GLASS_W, ST_GLASS_H);
        return &moods[mood - 1];
    }
    return s_rail.data ? &s_rail : NULL;
}
