#include "st_start.h"

#include <stdlib.h>

#include "st_dither.h"
#include "st_kit.h"

/* 35.23 (proposal_boards.py, boot_screen): where the words and the ring or the bar begin, in the middle of the screen,
 * or under her world */
#define TOP 216
#define TOP_HERS 448
#define RING_SIDE 82
#define RING_W 10
#define RING_TURN_MS 1000
#define RING_ARC_DEG 90
#define BAR_W 560
#define BAR_H 16
#define VERSION_Y 672
#define NAME_SIZE 40

lv_image_dsc_t *st_start_read(st_start_picture_t which) {
    lv_image_dsc_t *d = calloc(1, sizeof *d);
    uint8_t *px = d ? st_start_pixels(st_theme_skin(), which) : NULL;
    if (!px) {
        free(d);
        return NULL;
    }
    /* three bytes a pixel to the panel's two, in their own place: what is written never passes what is read */
    const uint8_t *from = px;
    uint16_t *to = (uint16_t *)px;
    for (int y = 0; y < ST_H; y++) {
        for (int x = 0; x < ST_W; x++, from += 3) {
            *to++ = st_dither565(from[2], from[1], from[0], x, y);
        }
    }
    d->header.magic = LV_IMAGE_HEADER_MAGIC;
    d->header.cf = LV_COLOR_FORMAT_RGB565;
    d->header.w = ST_W;
    d->header.h = ST_H;
    d->header.stride = ST_W * 2;
    d->data_size = ST_W * ST_H * 2;
    d->data = px;
    return d;
}

void st_start_give_back(lv_image_dsc_t *picture) {
    if (picture) {
        st_start_pixels_free((uint8_t *)picture->data);
        free(picture);
    }
}

static void gone(lv_event_t *e) {
    st_start_give_back(lv_event_get_user_data(e));
}

static void middle(lv_obj_t *s, int y, const char *words, int size, lv_color_t colour) {
    lv_obj_t *l = st_line(s, words, size, colour, ST_W - 2 * ST_CONTENT_X);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(l, ST_CONTENT_X, y);
}

static void ring(lv_obj_t *s, int y) {
    lv_obj_t *r = lv_spinner_create(s);
    lv_obj_remove_style_all(r);
    lv_spinner_set_anim_params(r, RING_TURN_MS, RING_ARC_DEG);
    lv_obj_set_pos(r, (ST_W - RING_SIDE) / 2, y);
    lv_obj_set_size(r, RING_SIDE, RING_SIDE);
    lv_obj_set_clickable(r, false);
    lv_obj_set_style_arc_width(r, RING_W, LV_PART_MAIN);
    lv_obj_set_style_arc_width(r, RING_W, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(r, st_c->frame, LV_PART_MAIN);
    lv_obj_set_style_arc_color(r, st_c->accent, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(r, true, LV_PART_INDICATOR);
}

/* The bar's fill and its words, kept with the screen they are on */
typedef struct {
    lv_obj_t *fill, *words;
    int percent;
} bar_t;

static void bar_gone(lv_event_t *e) {
    free(lv_event_get_user_data(e));
}

lv_obj_t *st_start_make(lv_obj_t *parent, lv_image_dsc_t *picture, const char *caption, const char *name,
                        const char *version) {
    lv_obj_t *s = st_box(parent, 0, 0, ST_W, ST_H);
    lv_obj_set_clickable(s, true);                      /* nothing under it is reached */
    lv_obj_set_style_bg_color(s, st_c->screen, 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    if (picture) {
        lv_obj_t *image = lv_image_create(s);
        lv_image_set_src(image, picture);
        lv_obj_add_event_cb(s, gone, LV_EVENT_DELETE, picture);
    }
    int top = picture && st_theme_skin() != ST_SKIN_STANDARD ? TOP_HERS : TOP;
    if (!name) {
        ring(s, top + 56 - RING_SIDE / 2);
        middle(s, top + 120, caption, ST_BODY, st_c->ink);
    } else {
        top += top == TOP_HERS ? 12 : 0;
        middle(s, top, caption, ST_BODY, st_c->caption);
        middle(s, top + 44, name, NAME_SIZE, st_c->ink);
        lv_obj_t *track = st_box(s, (ST_W - BAR_W) / 2, top + 112, BAR_W, BAR_H);
        lv_obj_set_style_bg_color(track, st_c->frame, 0);
        lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(track, BAR_H / 2, 0);
        bar_t *b = calloc(1, sizeof *b);
        if (b) {
            b->percent = -1;
            b->fill = st_box(track, 0, 0, 0, BAR_H);
            lv_obj_set_style_bg_color(b->fill, st_c->accent, 0);
            lv_obj_set_style_bg_opa(b->fill, LV_OPA_COVER, 0);
            lv_obj_set_style_radius(b->fill, BAR_H / 2, 0);
            b->words = st_line(s, "", ST_BODY, st_c->ink, BAR_W);
            lv_obj_set_style_text_align(b->words, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_pos(b->words, (ST_W - BAR_W) / 2, top + 136);
            lv_obj_set_user_data(s, b);
            lv_obj_add_event_cb(s, bar_gone, LV_EVENT_DELETE, b);
            st_start_percent(s, 0);
        }
    }
    middle(s, VERSION_Y, version, ST_CAP, st_c->caption);
    return s;
}

void st_start_percent(lv_obj_t *start, int percent) {
    bar_t *b = lv_obj_get_user_data(start);
    percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    if (!b || b->percent == percent) {
        return;
    }
    b->percent = percent;
    const int w = BAR_W * percent / 100;
    lv_obj_set_width(b->fill, w && w < BAR_H ? BAR_H : w);         /* a fill narrower than round is a sliver */
    lv_label_set_text_fmt(b->words, "%d%%", percent);
}
