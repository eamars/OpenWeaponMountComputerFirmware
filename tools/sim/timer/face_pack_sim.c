/* The PC's stand-in for the timer's face_pack.c (ADR-036, 36.10): her pack read whole from its file, claude.bin or
 * deepseek.bin of tools/her_face/packs, baked by tools/her_face/bake_her.py.
 * The skin is the environment variable OWMC_HER's (claude or deepseek), Standard without it (sim_main.c). The images are the same entries the StopWatch reads from
 * its `her` partition, so her engine (her_view.c, face_layers.c) composes her here as it does there. */

#include "face_pack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAME_LEN    32
#define MAX_IMAGES  1024

enum { FORMAT_RGB565 = 0, FORMAT_RGB565A8 = 1, FORMAT_TEXT = 2, FORMAT_RUNS = 3 };

typedef struct {
    char name[NAME_LEN];
    face_image_t image;
} pack_image_t;

static uint8_t *s_file;
static pack_image_t *s_images;
static uint32_t s_count;

static uint16_t u16(const uint8_t *p) {
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int by_name(const void *a, const void *b) {
    return strcmp(((const pack_image_t *)a)->name, ((const pack_image_t *)b)->name);
}

bool face_pack_there(const char *girl) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s.bin", HER_PACKS_DIR, girl);
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
    }
    return f != NULL;
}

esp_err_t face_pack_init(const char *girl) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s.bin", HER_PACKS_DIR, girl);
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "no pack of hers at %s (tools/her_face/bake_her.py %s)\n", path, girl);
        return ESP_ERR_NOT_FOUND;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    s_file = malloc((size_t)size);
    if (!s_file || fread(s_file, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        return ESP_FAIL;
    }
    fclose(f);
    const uint32_t count = u32(s_file + 8);
    if (size < 12 || memcmp(s_file, "XFAC", 4) != 0 || count == 0 || count > MAX_IMAGES) {
        return ESP_ERR_INVALID_STATE;
    }
    s_images = calloc(count, sizeof *s_images);
    const size_t entry = NAME_LEN + 2 + 2 + 2 + 2 + 2 + 2 + 4 + 4;      /* "<32shhHHHhII" */
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *e = s_file + 12 + i * entry;
        const uint16_t w = u16(e + 36), h = u16(e + 38), format = u16(e + 40);
        const uint32_t offset = u32(e + 44), bytes = u32(e + 48);
        if ((uint64_t)offset + bytes > (uint64_t)size || format > FORMAT_RUNS) {
            continue;
        }
        pack_image_t *img = &s_images[s_count++];
        memcpy(img->name, e, NAME_LEN);
        img->name[NAME_LEN - 1] = '\0';
        img->image.x = (int16_t)u16(e + 32);
        img->image.y = (int16_t)u16(e + 34);
        img->image.depth = (int16_t)u16(e + 42);
        img->image.runs = format == FORMAT_RUNS;
        img->image.dsc = (lv_image_dsc_t){
            .header = {.magic = LV_IMAGE_HEADER_MAGIC,
                       .cf = format == FORMAT_RGB565A8 ? LV_COLOR_FORMAT_RGB565A8
                             : format == FORMAT_RGB565 ? LV_COLOR_FORMAT_RGB565 : LV_COLOR_FORMAT_RAW,
                       .w = w, .h = h, .stride = (uint32_t)w * 2},
            .data_size = bytes,
            .data = s_file + offset,
        };
    }
    qsort(s_images, s_count, sizeof *s_images, by_name);
    fprintf(stderr, "her pack: %s, %u images\n", girl, (unsigned)s_count);
    return ESP_OK;
}

const face_image_t *face_pack_find(const char *name) {
    uint32_t lo = 0, hi = s_count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2;
        const int c = strcmp(s_images[mid].name, name);
        if (c == 0) {
            return &s_images[mid].image;
        }
        if (c < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return NULL;
}

esp_err_t face_pack_load(const char *const *layouts, int n, size_t keep_free) {
    (void)layouts;
    (void)n;
    (void)keep_free;
    return ESP_OK;
}

void face_pack_keep_only(const char *const *layouts, int n) {
    (void)layouts;
    (void)n;
}

esp_err_t face_pack_wear(const char *item, size_t keep_free) {
    (void)item;
    (void)keep_free;
    return ESP_ERR_NOT_FOUND;
}

void face_pack_unwear(const char *item) {
    (void)item;
}

const char *face_pack_text(const char *name) {
    static struct {
        char name[NAME_LEN];
        char *text;
    } kept[4];
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; i++) {
        if (kept[i].text != NULL && strcmp(kept[i].name, name) == 0) {
            return kept[i].text;
        }
    }
    const face_image_t *t = face_pack_find(name);
    if (t == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; i++) {
        if (kept[i].text == NULL) {
            char *text = malloc(t->dsc.data_size + 1);
            memcpy(text, t->dsc.data, t->dsc.data_size);
            text[t->dsc.data_size] = '\0';
            snprintf(kept[i].name, sizeof kept[i].name, "%s", name);
            kept[i].text = text;
            return text;
        }
    }
    return NULL;
}
