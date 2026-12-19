/*
 * station_sim: the station's match screens rendered on a PC, off screen, to PNG files.
 *
 *   station_sim OUT_DIR [--rifle NAME] [--resolver] FILE.json...
 *
 * For each match file: the match's first page (<name>_match.png) and each stage's page (<name>_stage_<id>.png), and
 * a line a stage saying what the page chose to show. A file the station would refuse prints why, and nothing else.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libs/lodepng/lodepng.h"
#include "lvgl.h"
#include "match_model.h"
#include "match_view.h"

LV_FONT_DECLARE(station_font_24)
LV_FONT_DECLARE(station_font_32)
LV_FONT_DECLARE(station_font_40)
LV_FONT_DECLARE(station_font_48)

static void flush_cb(lv_display_t *d, const lv_area_t *area, uint8_t *px) {
    (void)area;
    (void)px;
    lv_display_flush_ready(d);
}

static char *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    *len = fread(buf, 1, (size_t)n, f);
    buf[*len] = 0;
    fclose(f);
    return buf;
}

/* The object as LVGL draws it, written as a PNG. */
static int save_png(lv_obj_t *obj, const char *path) {
    lv_obj_update_layout(obj);
    lv_draw_buf_t *buf = lv_snapshot_take(obj, LV_COLOR_FORMAT_RGB888);
    if (!buf) {
        fprintf(stderr, "%s: no snapshot\n", path);
        return 1;
    }
    unsigned w = buf->header.w, h = buf->header.h;
    unsigned char *rgb = malloc((size_t)w * h * 3);
    for (unsigned y = 0; y < h; y++) {
        const uint8_t *row = buf->data + (size_t)y * buf->header.stride;
        for (unsigned x = 0; x < w; x++) {           /* LVGL's RGB888 is blue, green, red in memory */
            rgb[(y * w + x) * 3 + 0] = row[x * 3 + 2];
            rgb[(y * w + x) * 3 + 1] = row[x * 3 + 1];
            rgb[(y * w + x) * 3 + 2] = row[x * 3 + 0];
        }
    }
    unsigned char *png = NULL;
    size_t png_len = 0;
    unsigned err = lodepng_encode24(&png, &png_len, rgb, w, h);
    free(rgb);
    lv_draw_buf_destroy(buf);
    if (err) {
        fprintf(stderr, "%s: png error %u\n", path, err);
        return 1;
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        lv_free(png);
        return 1;
    }
    fwrite(png, 1, png_len, f);
    fclose(f);
    lv_free(png);
    return 0;
}

static const char *part_words(match_part_state_t p) {
    return p == MATCH_PART_SHOWN ? "shown" : p == MATCH_PART_OWN_PAGE ? "own page" : "-";
}

static void base_name(const char *path, char *out, size_t n) {
    const char *slash = strrchr(path, '/');
    const char *back = strrchr(path, '\\');
    const char *start = slash > back ? slash + 1 : back ? back + 1 : path;
    snprintf(out, n, "%s", start);
    char *dot = strrchr(out, '.');
    if (dot) {
        *dot = 0;
    }
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: station_sim OUT_DIR [--rifle NAME] [--resolver] FILE.json...\n");
        return 2;
    }
    const char *out_dir = argv[1];
    static match_view_opts_t opts = {
        .fonts = {&station_font_24, &station_font_32, &station_font_40, &station_font_48},
    };
    lv_init();
    lv_display_t *disp = lv_display_create(1280, 720);
    static uint8_t buf[1280 * 72 * 4];
    lv_display_set_buffers(disp, buf, NULL, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);

    int failed = 0;
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--rifle") == 0 && i + 1 < argc) {
            opts.rifle = argv[++i];
            continue;
        }
        if (strcmp(argv[i], "--resolver") == 0) {
            opts.resolver = true;
            continue;
        }
        size_t len;
        char *text = read_file(argv[i], &len);
        if (!text) {
            fprintf(stderr, "%s: cannot read\n", argv[i]);
            failed++;
            continue;
        }
        char problem[MATCH_PROBLEM_LEN];
        match_t *m = match_read(text, len, problem);
        free(text);
        char name[200], path[600];
        base_name(argv[i], name, sizeof name);
        if (!m) {
            printf("%s: refused: %s\n", name, problem);
            continue;
        }
        printf("%s: %d stages, %d ignored\n", name, m->n_stages, m->n_ignored);
        for (int k = 0; k < m->n_ignored && k < 8; k++) {
            printf("  ignored %s\n", m->ignored[k]);
        }
        lv_obj_t *page = match_view_match_page(lv_screen_active(), m, &opts);
        snprintf(path, sizeof path, "%s/%s_match.png", out_dir, name);
        failed += save_png(page, path);
        lv_obj_delete(page);
        for (int s = 0; s < m->n_stages; s++) {
            match_view_layout_t lay;
            page = match_view_stage_page(lv_screen_active(), m, s, &opts, &lay);
            snprintf(path, sizeof path, "%s/%s_stage_%s.png", out_dir, name, m->stages[s].id ? m->stages[s].id : "x");
            failed += save_png(page, path);
            lv_obj_delete(page);
            static const char *const PICS[] = {"none", "from above", "as drawn", "along the range"};
            printf("  %s %s: table %s (%d/%d rows), picture %s (%s), course %s (%d/%d), brief %s, action %s\n",
                   match_word(m), m->stages[s].id ? m->stages[s].id : "?", part_words(lay.table), lay.table_rows_shown,
                   lay.table_rows, part_words(lay.picture), PICS[lay.picture_kind], part_words(lay.course),
                   lay.course_rows_shown, lay.course_rows, part_words(lay.brief),
                   lay.main_action ? lay.main_action : "none");
        }
        match_free(m);
    }
    return failed ? 1 : 0;
}
