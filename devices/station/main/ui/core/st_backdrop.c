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

const lv_image_dsc_t *st_backdrop_band(st_mood_t mood) {
    const st_backdrop_art_t *a = &st_backdrop_art[st_theme_skin()];
    if (!a->band[mood]) {
        return NULL;
    }
    static lv_image_dsc_t bands[3];
    describe(&bands[mood], a->band[mood], ST_W, ST_BAND_H);
    return &bands[mood];
}
