/* The pictures of the screen before the first page (st_start.h) on a PC: the same files, read by LVGL's TJpgDec. They are
 * in video's range, as the P4's decoder takes them (make_station_skins.py): brought to the whole range here */
#include <stdio.h>
#include <stdlib.h>

#include "libs/tjpgd/tjpgd.h"
#include "st_start.h"

typedef struct {
    FILE *f;
    uint8_t *px;
} job_t;

static size_t take(JDEC *jd, uint8_t *to, size_t n) {
    job_t *j = jd->device;
    return to ? fread(to, 1, n, j->f) : fseek(j->f, (long)n, SEEK_CUR) == 0 ? n : 0;
}

static uint8_t byte(float v) {
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f);
}

static int put(JDEC *jd, void *from, JRECT *r) {        /* LVGL's TJpgDec gives blue first, as the station takes it */
    job_t *j = jd->device;
    const uint8_t *p = from;
    for (int y = r->top; y <= r->bottom; y++) {
        for (int x = r->left; x <= r->right; x++, p += 3) {
            uint8_t *q = j->px + 3 * (y * ST_W + x);
            const float b = p[0], g = p[1], r = p[2];
            const float luma = 1.164f * (0.299f * r + 0.587f * g + 0.114f * b - 16);
            const float cb = -0.1687f * r - 0.3313f * g + 0.5f * b, cr = 0.5f * r - 0.4187f * g - 0.0813f * b;
            q[0] = byte(luma + 2.017f * cb);
            q[1] = byte(luma - 0.392f * cb - 0.813f * cr);
            q[2] = byte(luma + 1.596f * cr);
        }
    }
    return 1;
}

uint8_t *st_start_pixels(st_skin_t skin, st_start_picture_t which) {
    static const char *const FILES[ST_SKINS][2] = {
        {"standard_start", "standard_start"}, {"claude_start", "claude_page"}, {"deepseek_start", "deepseek_page"}};
    static uint8_t pool[16 * 1024];
    char path[512];
    snprintf(path, sizeof path, STATION_SKINS "/%s.jpg", FILES[skin][which]);
    job_t j = {.f = fopen(path, "rb"), .px = malloc((size_t)ST_W * ST_H * 3)};
    JDEC jd;
    JRESULT err = j.f && j.px ? jd_prepare(&jd, take, pool, sizeof pool, &j) : JDR_INP;
    err = err == JDR_OK && jd.width == ST_W && jd.height == ST_H ? jd_decomp(&jd, put, 0) : err ? err : JDR_PAR;
    if (j.f) {
        fclose(j.f);
    }
    if (err != JDR_OK) {
        fprintf(stderr, "%s: not read, %d\n", path, (int)err);
        free(j.px);
        return NULL;
    }
    return j.px;
}

void st_start_pixels_free(uint8_t *pixels) {
    free(pixels);
}
