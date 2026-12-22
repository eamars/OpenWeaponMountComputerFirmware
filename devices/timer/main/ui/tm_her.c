/*
 * The timer's face in a girl's skin (tm_her.h). Her own face is her_view's; here is what is drawn over her, and how she
 * is on each screen.
 */
#include "tm_her.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "her_view.h"
#include "lvgl.h"
#include "plex_fonts.h"
#include "tm_kit.h"
#include "tm_platform.h"
#include "tm_settings.h"
#include "tm_ui.h"

#define TICK_MS         33
#define PI_F            3.14159265f

#define FOOT_Y          344             /* a result's caption: the name is at the top */

#define HELLO_MS        3400
#define BEEP_MS         600             /* a string's first moment: she hears the beep */
#define RIPPLE_MS       900
#define PULSE_MS        500
#define FALL_MS         1200

#define DIAL_R          180             /* inside the buttons' words, outside the figures */
#define DIAL_TURN_MS    20000           /* one turn from the beep at 12 o'clock */

#define WREATH_R        176
#define WREATH_CLASP    30              /* degrees each side of 12 o'clock left open for the name */
#define WREATH_OPEN     50              /* and each side of 6 o'clock */
#define PETAL_MS        3000            /* a petal is 3 s of a stage */
#define PETALS_MAX      30              /* the wreath full: a longer stage's petals are worth more */

#define DARK_FROM       300             /* Standby: the dark closes in to DARK_TO at one pace, whatever the wait, */
#define DARK_TO         140             /* so it never tells the wait's length */
#define DARK_AFTER_MS   400
#define DARK_MS         3000
#define DARK_STEP_MS    100

#define BURST_AFTER_MS  1600
#define BURST_MS        2600
#define BURST_PETALS    16

typedef enum {
    SCENE_NONE,
    SCENE_HELLO,
    SCENE_READY,
    SCENE_STANDBY,
    SCENE_BEEP,
    SCENE_STRING,
    SCENE_RESULT,
    SCENE_NONE_HEARD,
    SCENE_KEPT,
    SCENE_PRS_READY,
    SCENE_STAGE,
    SCENE_STAGE_LAST,
    SCENE_TIME,
    SCENE_TIME_CLEAN,
    SCENE_PAGE,
} scene_t;

static lv_timer_t *s_tick;
static uint8_t s_half = 128;
static bool s_said_hello;
static uint32_t s_hello_at;             /* 0: not saying it */

static scene_t s_scene;
static uint32_t s_scene_run;            /* the run it is of */
static uint32_t s_scene_at;
static uint32_t s_told_run;             /* the result she has shown her pleasure at */

/* What is drawn over her, in one object of the round's size */
static struct {
    lv_obj_t *obj;                      /* NULL: none on the screen */
    enum { ART_NONE, ART_DIAL, ART_WREATH, ART_SCORE } kind;
    bool ripple;
    int tail_y;                         /* a bubble's tail, 0: none */
    uint32_t left, total;               /* the wreath */
} s_art;
static uint32_t s_shots_seen, s_pulse_at;       /* the dial's newest shot ringed as it lands */
static int32_t s_petals_seen;
static uint32_t s_fall_at;                      /* the petal whose time ran out, drifting off; 0: none */
static uint32_t s_dark_at;

bool tm_her_on(void) {
    return her_view_shown();
}

void tm_her_half(uint8_t dim) {
    s_half = dim;
    s_scene = SCENE_NONE;
}

/* ---- petals: Claude's a leaf's shape, DeepSeek's a drop of the sea --------------------------------------------------- */

static const uint8_t PETAL_SIZES[] = {8, 14, 20, 25, 30};
#define SIZES           ((int)(sizeof PETAL_SIZES))
#define PETAL_STEP      10              /* degrees between two drawn; one turned half round is the same */
#define PETAL_ANGLES    (180 / PETAL_STEP)

static lv_image_dsc_t *s_petal[2][5][PETAL_ANGLES];     /* made when first drawn, kept */

static float clamp01(float v) {
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

static const lv_image_dsc_t *petal_image(float size, float deg, bool red) {
    bool drop = tm_settings()->skin == TM_SKIN_DEEPSEEK;
    int si = 0;
    while (si < SIZES - 1 && (float)PETAL_SIZES[si + 1] <= size) {
        si++;
    }
    int ai = drop ? 0 : ((int)lroundf(deg / PETAL_STEP) % PETAL_ANGLES + PETAL_ANGLES) % PETAL_ANGLES;
    lv_image_dsc_t **slot = &s_petal[red][si][ai];
    if (*slot) {
        return *slot;
    }
    const float n = PETAL_SIZES[si];
    const int w = (int)n + 4;
    lv_image_dsc_t *im = lv_malloc(sizeof *im + (size_t)(w * w * 4));
    if (!im) {
        return NULL;
    }
    uint8_t *px = (uint8_t *)(im + 1);
    const lv_color_t body = lv_color_hex(tk_colour(red ? TK_ROLE_DANGER : TK_ROLE_PETAL));
    const lv_color_t inner = lv_color_hex(tk_colour(TK_ROLE_PETAL_IN));
    const float a = (float)(ai * PETAL_STEP) * PI_F / 180.f, ux = sinf(a), uy = -cosf(a);
    for (int y = 0; y < w; y++) {
        for (int x = 0; x < w; x++) {
            const float dx = (float)x - (float)(w - 1) / 2.f, dy = (float)y - (float)(w - 1) / 2.f;
            float cover, in;
            if (drop) {
                const float r = n * .42f;
                cover = clamp01(r - sqrtf(dx * dx + dy * dy) + .5f);
                const float hx = dx + r * .25f, hy = dy + r * .55f;
                in = clamp01(r * .2f - sqrtf(hx * hx + hy * hy) + .5f);
            } else {
                const float along = dx * ux + dy * uy, across = fabsf(dx * -uy + dy * ux);
                cover = fabsf(along) >= n / 2.f ? 0
                        : clamp01(sinf(PI_F * (along / n + .5f)) * n * .28f - across + .5f);
                in = fabsf(along) < n * .3f ? clamp01(1.5f - across) : 0;
            }
            const lv_color_t c = lv_color_mix(inner, body, (uint8_t)lroundf(in * 255.f));
            uint8_t *p = &px[(y * w + x) * 4];
            p[0] = c.blue;
            p[1] = c.green;
            p[2] = c.red;
            p[3] = (uint8_t)lroundf(cover * 255.f);
        }
    }
    *im = (lv_image_dsc_t){
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_ARGB8888, .w = (uint32_t)w, .h = (uint32_t)w,
                   .stride = (uint32_t)(w * 4)},
        .data_size = (uint32_t)(w * w * 4),
        .data = px,
    };
    *slot = im;
    return im;
}

/* ---- where things are ------------------------------------------------------------------------------------------------- */

/* A point r from the round's middle at deg, clockwise from 12 */
static void polar(float r, float deg, float *x, float *y) {
    *x = TM_ROUND_R + r * sinf(deg * PI_F / 180.f);
    *y = TM_ROUND_R - r * cosf(deg * PI_F / 180.f);
}

static float dial_deg(uint32_t at_ms) {
    return (float)at_ms * 360.f / DIAL_TURN_MS;
}

static int petals_of(uint32_t total) {
    int n = (int)((total + PETAL_MS / 2) / PETAL_MS);
    n += n & 1;                                         /* as many on each side */
    return n < 2 ? 2 : n > PETALS_MAX ? PETALS_MAX : n;
}

int32_t tm_her_petals(uint32_t left, uint32_t total) {
    int n = petals_of(total);
    return total ? (int32_t)(((uint64_t)left * (uint64_t)n + total - 1) / total) : 0;
}

/* The i-th place counted from 12 o'clock outward, right and left by turns: the time goes from the ends */
static float wreath_from_top(int i, int n) {
    const float side = 180 - WREATH_OPEN - WREATH_CLASP, off = ((float)(i / 2) + .5f) / ((float)n / 2.f) * side;
    return i % 2 == 0 ? WREATH_CLASP + off : 360 - WREATH_CLASP - off;
}

/* The k-th of n from the wreath's lower left end, over the top, to its lower right end */
static float wreath_along(int k, int n) {
    const float side = 180 - WREATH_OPEN - WREATH_CLASP, u = ((float)k + .5f) / (float)n * 2.f * side;
    return u < side ? 180 + WREATH_OPEN + u : WREATH_CLASP + (u - side);
}

/* ---- drawing over her ------------------------------------------------------------------------------------------------- */

typedef struct {
    lv_layer_t *layer;
    int32_t x0, y0;                     /* the round's top left on the screen */
} pen_t;

static bool outside(const pen_t *p, const lv_area_t *a) {
    const lv_area_t *c = &p->layer->_clip_area;
    return a->x2 < c->x1 || a->x1 > c->x2 || a->y2 < c->y1 || a->y1 > c->y2;
}

static void draw_disc(const pen_t *p, float x, float y, float r, uint32_t colour) {
    lv_area_t a = {p->x0 + lroundf(x - r), p->y0 + lroundf(y - r), p->x0 + lroundf(x + r), p->y0 + lroundf(y + r)};
    if (outside(p, &a)) {
        return;
    }
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = lv_color_hex(colour);
    lv_draw_rect(p->layer, &d, &a);
}

static void draw_ring(const pen_t *p, float x, float y, float r, int width, int from, int to, uint32_t colour,
                      lv_opa_t opa) {
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x = p->x0 + lroundf(x);
    d.center.y = p->y0 + lroundf(y);
    d.radius = (uint16_t)lroundf(r + (float)width / 2.f);
    d.width = width;
    d.start_angle = from;
    d.end_angle = to;
    d.color = lv_color_hex(colour);
    d.opa = opa;
    lv_draw_arc(p->layer, &d);
}

static void draw_petal(const pen_t *p, float x, float y, float deg, float size, bool red, lv_opa_t opa) {
    const lv_image_dsc_t *im = petal_image(size, deg, red);
    if (!im || opa == 0) {
        return;
    }
    const int32_t w = (int32_t)im->header.w;
    lv_area_t a;
    a.x1 = p->x0 + lroundf(x - (float)w / 2.f);
    a.y1 = p->y0 + lroundf(y - (float)w / 2.f);
    a.x2 = a.x1 + w - 1;
    a.y2 = a.y1 + w - 1;
    if (outside(p, &a)) {
        return;
    }
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = im;
    d.opa = opa;
    lv_draw_image(p->layer, &d, &a);
}

/* The string: a dot where each shot's time falls, her line from the beep to the newest */
static void draw_dial(const pen_t *p) {
    const tm_run_t *r = tm_run_get();
    draw_ring(p, TM_ROUND_R, TM_ROUND_R, DIAL_R, 5, 0, 360, TK_WHITE, 60);
    const tm_shot_t *last = tm_run_last(r);
    if (!last) {
        return;
    }
    const int to = (int)lroundf(dial_deg(last->at_ms));
    if (to >= 360) {
        draw_ring(p, TM_ROUND_R, TM_ROUND_R, DIAL_R, 5, 0, 360, TK_LINE, LV_OPA_COVER);
    } else if (to > 0) {
        draw_ring(p, TM_ROUND_R, TM_ROUND_R, DIAL_R, 5, 270, (270 + to) % 360, TK_LINE, LV_OPA_COVER);
    }
    float x, y;
    for (uint32_t i = 0; i < r->shots; i++) {
        if (!r->shot[i].out) {
            polar(DIAL_R, dial_deg(r->shot[i].at_ms), &x, &y);
            draw_disc(p, x, y, 6, TK_WHITE);
        }
    }
    const uint32_t t = lv_tick_elaps(s_pulse_at);
    if (s_pulse_at && t < PULSE_MS) {
        polar(DIAL_R, dial_deg(last->at_ms), &x, &y);
        draw_ring(p, x, y, 8 + 30.f * (float)t / 1000.f, 3, 0, 360, TK_LINE, (lv_opa_t)(255 - 255 * t / PULSE_MS));
    }
}

static void fall_at(float *x, float *y, float *deg, float *k) {
    const int n = petals_of(s_art.total);
    *k = clamp01((float)lv_tick_elaps(s_fall_at) / FALL_MS);
    *deg = wreath_from_top((int)tm_her_petals(s_art.left, s_art.total), n);
    polar(WREATH_R + 50 * *k, *deg, x, y);              /* outward and down, never across the time */
    *x += 8 * sinf(*k * 6);
    *y += 50 * *k;
}

/* The stage's time left: her wreath, closing in toward 12 o'clock from both ends */
static void draw_wreath(const pen_t *p) {
    const int n = petals_of(s_art.total), showing = (int)tm_her_petals(s_art.left, s_art.total);
    const bool red = s_art.left <= 10000;
    float x, y;
    for (int i = 0; i < n; i++) {
        const float deg = wreath_from_top(i, n);
        polar(WREATH_R, deg, &x, &y);
        if (i < showing) {
            draw_petal(p, x, y, deg + 90, 20, red, LV_OPA_COVER);
        } else {
            draw_disc(p, x, y, 2, TK_RING_BACK);
        }
    }
    if (s_fall_at && showing < n) {
        float deg, k;
        fall_at(&x, &y, &deg, &k);
        draw_petal(p, x, y, deg + 90 + 140 * k, 20, red, (lv_opa_t)(255.f * (1 - k)));
    }
}

/* Time: the wreath again as the score, a hit a petal, a miss a bud, in the stage's order; a clean stage's burst */
static uint32_t score_step(uint32_t n) {
    return n > 13 ? 2000 / n : 150;
}

static void draw_score(const pen_t *p) {
    const tm_run_t *r = tm_run_get();
    const tm_tally_t c = tm_run_tally(r);
    const float t = (float)lv_tick_elaps(s_scene_at);
    uint32_t k = 0;
    float x, y;
    for (uint32_t i = 0; i < r->shots; i++) {
        const tm_shot_t *s = &r->shot[i];
        if (s->out || s->late) {
            continue;
        }
        const float deg = wreath_along((int)k, (int)c.in_time);
        polar(WREATH_R, deg, &x, &y);
        if (s->hit) {
            const float grow = clamp01((t - (float)(k * score_step(c.in_time))) / 400.f);
            draw_petal(p, x, y, deg + 90, 8 + 22 * grow, false, LV_OPA_COVER);
        } else {
            draw_disc(p, x, y, 5, TK_CAPTION);
        }
        k++;
    }
    if (s_scene == SCENE_TIME_CLEAN && t > BURST_AFTER_MS && t < BURST_AFTER_MS + BURST_MS) {
        const float b = (t - BURST_AFTER_MS) / BURST_MS;
        for (int j = 0; j < BURST_PETALS; j++) {
            const float deg = wreath_along(j, BURST_PETALS);
            polar(WREATH_R + 90 * b, deg, &x, &y);
            draw_petal(p, x, y + 70 * b * b, deg + 240 * b, 20, false, (lv_opa_t)(255.f * (1 - b)));
        }
    }
}

static void art_cb(lv_event_t *e) {
    lv_obj_t *o = lv_event_get_target_obj(e);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const pen_t p = {.layer = lv_event_get_layer(e), .x0 = a.x1, .y0 = a.y1};
    switch (s_art.kind) {
    case ART_DIAL: draw_dial(&p); break;
    case ART_WREATH: draw_wreath(&p); break;
    case ART_SCORE: draw_score(&p); break;
    case ART_NONE: break;
    }
    if (s_art.ripple) {
        const float k = (float)tm_run_get()->elapsed_ms / RIPPLE_MS;
        if (k < 1) {
            draw_ring(&p, TM_ROUND_R, TM_ROUND_R, 60 + 180 * k, 6, 0, 360, TK_LINE, (lv_opa_t)(150.f * (1 - k)));
        }
    }
    if (s_art.tail_y) {
        lv_draw_triangle_dsc_t d;
        lv_draw_triangle_dsc_init(&d);
        const int32_t x = p.x0 + TM_ROUND_R - 40, y = p.y0 + s_art.tail_y;
        d.p[0] = (lv_point_precise_t){x - 12, y + 1};
        d.p[1] = (lv_point_precise_t){x + 12, y + 1};
        d.p[2] = (lv_point_precise_t){x - 7, y - 16};
        d.color = lv_color_hex(TK_WHITE);
        lv_draw_triangle(p.layer, &d);
    }
}

static void art(void) {
    if (s_art.obj) {
        return;
    }
    memset(&s_art, 0, sizeof s_art);
    s_art.obj = lv_obj_create(tk_round);
    lv_obj_remove_style_all(s_art.obj);
    lv_obj_set_size(s_art.obj, TM_ROUND_D, TM_ROUND_D);
    lv_obj_set_clickable(s_art.obj, false);
    lv_obj_set_scrollable(s_art.obj, false);
    lv_obj_add_event_cb(s_art.obj, art_cb, LV_EVENT_DRAW_MAIN, NULL);
}

static void art_dirty(float x, float y, float r) {
    lv_area_t o;
    lv_obj_get_coords(s_art.obj, &o);
    lv_area_t a = {o.x1 + (int32_t)(x - r), o.y1 + (int32_t)(y - r), o.x1 + (int32_t)(x + r) + 1,
                   o.y1 + (int32_t)(y + r) + 1};
    lv_obj_invalidate_area(s_art.obj, &a);
}

/* ---- her words -------------------------------------------------------------------------------------------------------- */

static lv_obj_t *capsule(int y, int h, int pad, const lv_font_t *font, const char *words, uint32_t ground,
                         lv_opa_t opa, uint32_t ink) {
    lv_obj_t *l = lv_label_create(tk_round);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(ink), 0);
    lv_obj_set_style_bg_color(l, lv_color_hex(ground), 0);
    lv_obj_set_style_bg_opa(l, opa, 0);
    lv_obj_set_style_radius(l, h / 2, 0);
    lv_obj_set_style_pad_hor(l, pad, 0);
    lv_obj_set_style_pad_top(l, (h - lv_font_get_line_height(font)) / 2, 0);
    lv_obj_set_height(l, h);
    lv_label_set_text(l, words);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

static void bubble(int y, int size, const char *words, bool tail) {
    const lv_font_t *font = size >= 48 ? &plex_48 : size >= 40 ? &plex_40 : size >= 32 ? &plex_32 : &plex_24;
    if (tail) {
        art();
        s_art.tail_y = y;
    }
    capsule(y, size * 3 / 2, 22, font, words, TK_WHITE, LV_OPA_COVER, tk_colour(TK_ROLE_GROUND));
}

static void battery(void) {
    int pct = tm_platform_battery_pct();
    if (pct < 0) {
        return;
    }
    char a[16];
    snprintf(a, sizeof a, "%d%%", pct);
    if (tk_battery_low()) {
        tk_battery();                   /* the tag, as in Standard */
    } else {
        capsule(22, 34, 12, &plex_24, a, tk_colour(TK_ROLE_GROUND), 200, TK_CAPTION);
    }
}

/* The caption at the foot, the battery in it: "String 3 · 82%"; beside it a tag to look at (late shots, a low battery) */
static void foot(const char *words, const char *tag) {
    char a[64], low[16];
    int pct = tm_platform_battery_pct();
    if (tk_battery_low()) {
        snprintf(a, sizeof a, tag ? "%s, %s" : "%s", words, tag);
        snprintf(low, sizeof low, "%d%%", pct);
        tag = low;
    } else if (pct >= 0) {
        snprintf(a, sizeof a, "%s \xC2\xB7 %d%%", words, pct);
    } else {
        snprintf(a, sizeof a, "%s", words);
    }
    if (tag) {
        tk_caption_tag(FOOT_Y - 4, a, tag);
    } else {
        tk_caption(FOOT_Y, a);
    }
}

/* ---- how she is on each screen ---------------------------------------------------------------------------------------- */

static void scene(scene_t s, uint32_t run) {
    if (s == s_scene && run == s_scene_run) {
        return;
    }
    s_scene = s;
    s_scene_run = run;
    s_scene_at = lv_tick_get();
    s_dark_at = 0;
    s_fall_at = 0;
    s_petals_seen = -1;
    s_pulse_at = 0;
    s_shots_seen = tm_run_get()->shots;
    const bool told = run == s_told_run;
    const bool as_she_is = s == SCENE_HELLO || s == SCENE_READY || s == SCENE_STANDBY || s == SCENE_BEEP;
    her_view_dim(as_she_is ? 0 : s_half);
    switch (s) {
    case SCENE_HELLO: her_view_be("sleepy", 1400, "happy"); break;
    case SCENE_READY: her_view_be(NULL, 0, tk_battery_low() ? "sleepy" : "neutral"); break;
    case SCENE_STANDBY: her_view_be("neutral", DARK_AFTER_MS, "listen"); break;
    case SCENE_BEEP: her_view_be("beep", 500, "surprised"); break;
    case SCENE_STRING: her_view_be(NULL, 0, "focus"); break;
    case SCENE_RESULT: her_view_be(told ? NULL : "happy", 2500, tk_battery_low() ? "sleepy" : "smile"); break;
    case SCENE_NONE_HEARD: her_view_be(NULL, 0, "thinking"); break;
    case SCENE_KEPT: her_view_be(told ? NULL : "dizzy", 2500, "smile"); break;
    case SCENE_STAGE: her_view_be(tm_run_get()->elapsed_ms < BEEP_MS ? "beep" : NULL, BEEP_MS, "focus"); break;
    case SCENE_STAGE_LAST: her_view_be(NULL, 0, "surprised"); break;
    case SCENE_TIME_CLEAN:
        her_view_be(NULL, 0, "smile");
        if (told) {
            s_scene_at -= BURST_AFTER_MS + BURST_MS;    /* back from Review: the score in bloom, no burst again */
        }
        break;
    case SCENE_TIME:
        her_view_be(NULL, 0, "smile");
        if (told) {
            s_scene_at -= BURST_AFTER_MS + BURST_MS;
        }
        break;
    case SCENE_PRS_READY:
    case SCENE_PAGE:
    case SCENE_NONE: her_view_be(NULL, 0, tk_battery_low() ? "sleepy" : "smile"); break;
    }
    if (s == SCENE_RESULT || s == SCENE_KEPT || s == SCENE_TIME || s == SCENE_TIME_CLEAN) {
        s_told_run = run;
    }
}

void tm_her_page(void) {
    scene(SCENE_PAGE, 0);
}

void tm_her_sleep(void) {
    s_scene = SCENE_NONE;
    s_hello_at = 0;
    her_view_be("sleepy", 1200, "listen");
}

void tm_her_going_off(void) {
    her_view_dim(0);
    tm_her_sleep();
    bubble(352, 40, "Going off", false);
}

/* ---- the clock: what moves over her ----------------------------------------------------------------------------------- */

static void tick_cb(lv_timer_t *t) {
    (void)t;
    if (!her_view_shown() || tm_ui_dark()) {
        return;
    }
    const uint32_t in = lv_tick_elaps(s_scene_at);
    const tm_run_t *r = tm_run_get();
    if (s_hello_at && lv_tick_elaps(s_hello_at) >= HELLO_MS) {
        s_hello_at = 0;
        tk_rebuild_soon();
    }
    if (s_scene == SCENE_BEEP && r->elapsed_ms >= BEEP_MS) {
        tk_rebuild_soon();
    }
    if (s_scene == SCENE_STANDBY && in >= DARK_AFTER_MS && in <= DARK_AFTER_MS + DARK_MS + DARK_STEP_MS &&
        lv_tick_elaps(s_dark_at) >= DARK_STEP_MS) {
        const uint32_t k = in - DARK_AFTER_MS > DARK_MS ? DARK_MS : in - DARK_AFTER_MS;
        s_dark_at = lv_tick_get();
        her_view_dark((uint16_t)(DARK_FROM - (DARK_FROM - DARK_TO) * k / DARK_MS));
    }
    if (!s_art.obj) {
        return;
    }
    float x, y;
    if (s_art.ripple) {
        if (r->elapsed_ms >= RIPPLE_MS) {
            s_art.ripple = false;
        }
        lv_obj_invalidate(s_art.obj);
    }
    if (s_art.kind == ART_DIAL && s_pulse_at) {
        const tm_shot_t *last = tm_run_last(r);
        if (last) {
            polar(DIAL_R, dial_deg(last->at_ms), &x, &y);
            art_dirty(x, y, 30);
        }
        if (lv_tick_elaps(s_pulse_at) >= PULSE_MS) {
            s_pulse_at = 0;
        }
    }
    if (s_art.kind == ART_WREATH && s_fall_at) {
        float deg, k;
        fall_at(&x, &y, &deg, &k);
        art_dirty(x, y, 20);            /* a tick's move is under 4 px: where it was is in it too */
        if (lv_tick_elaps(s_fall_at) >= FALL_MS) {
            s_fall_at = 0;
        }
    }
    if (s_art.kind == ART_SCORE) {
        const uint32_t n = tm_run_tally(r).in_time, step = score_step(n);
        for (uint32_t k = 0; k < n; k++) {
            if (in >= k * step && in < k * step + 400 + 2 * TICK_MS) {
                polar(WREATH_R, wreath_along((int)k, (int)n), &x, &y);
                art_dirty(x, y, 18);
            }
        }
        static uint32_t laughed;
        if (s_scene == SCENE_TIME_CLEAN && in >= BURST_AFTER_MS && in < BURST_AFTER_MS + BURST_MS + 2 * TICK_MS) {
            if (laughed != s_scene_at) {
                laughed = s_scene_at;
                her_view_be("laugh", BURST_MS, "smile");
            }
            lv_obj_invalidate(s_art.obj);
        }
    }
}

/* ---- the faces -------------------------------------------------------------------------------------------------------- */

static uint32_t run_key(const tm_run_t *r) {
    return r->string_no * 2 + (uint32_t)r->timer + 1;
}

static void number_ms(uint32_t ms) {
    char a[16];
    tk_seconds(a, sizeof a, ms);
    tk_number(a, TK_WHITE);
}

static void standby(const tm_run_t *r) {
    scene(SCENE_STANDBY, run_key(r));
    bubble(352, 40, "Standby", false);
    tk_hints(NULL, TK_JOB_NONE, "Cancel", TK_JOB_RUN);
}

static void hello(void) {
    char name[40], ver[40];
    tm_platform_identity(name, sizeof name, ver, sizeof ver);
    scene(SCENE_HELLO, 0);
    bubble(350, 32, name, false);
    tk_hints(NULL, TK_JOB_NONE, "Ready", TK_JOB_RUN);
}

static void string_running(const tm_run_t *r) {
    char a[64], b[16];
    if (!r->shots && r->elapsed_ms < BEEP_MS) {
        scene(SCENE_BEEP, run_key(r));
        art();
        s_art.ripple = true;
        bubble(352, 40, "Beep!", false);
        tk_hints(NULL, TK_JOB_NONE, "Stop", TK_JOB_RUN);
        return;
    }
    scene(SCENE_STRING, run_key(r));
    art();
    s_art.kind = ART_DIAL;
    s_art.ripple = r->elapsed_ms < RIPPLE_MS;
    tk_working(TK_CAP_Y, "Listening");
    if (r->shots) {
        const uint32_t at = r->shot[r->shots - 1].at_ms;
        if (r->shots != s_shots_seen) {             /* she looks to where it landed */
            float x, y;
            polar(DIAL_R, dial_deg(at), &x, &y);
            her_view_look(x > TM_ROUND_R + 20 ? "right" : x < TM_ROUND_R - 20 ? "left" : "up", 600);
            s_shots_seen = r->shots;
            s_pulse_at = lv_tick_get();
        }
        number_ms(at);
        tk_seconds(b, sizeof b, r->shots > 1 ? at - r->shot[r->shots - 2].at_ms : at);
        snprintf(a, sizeof a, "%u shot%s \xC2\xB7 split %s", (unsigned)r->shots, r->shots == 1 ? "" : "s", b);
        tk_body(TK_LINE_Y, a);
    } else {
        tk_number("0.00", TK_CAPTION);
    }
    tk_hints(NULL, TK_JOB_NONE, "Stop", TK_JOB_RUN);
}

static void par_bubble(void) {
    const char *par = tm_ui_par_words();
    if (par) {
        bubble(412, 24, par, false);
    }
}

static void ipsc(const tm_run_t *r) {
    char a[64], b[16];
    if (r->state == TM_STATE_RUNNING) {
        string_running(r);
        return;
    }
    if (r->state == TM_STATE_ARMED) {               /* made ready: Start is the RO's call */
        scene(SCENE_READY, 0);
        battery();
        bubble(292, 48, "Ready", true);
        bubble(370, 24, tm_ui_start_words(r, true), false);
        par_bubble();
        tk_hints("Back", TK_JOB_RUN, "Start", TK_JOB_RUN);
        return;
    }
    if (!r->has_result) {
        scene(SCENE_READY, 0);
        battery();
        tk_name_tag("IPSC");
        bubble(340, 32, "Ready, then Start", true);
        par_bubble();
        tk_hints(NULL, TK_JOB_NONE, "Ready", TK_JOB_RUN);
        return;
    }
    const tm_shot_t *last = tm_run_last(r);
    snprintf(a, sizeof a, "String %u%s", (unsigned)r->string_no, r->kept ? ", kept" : "");
    if (!last) {
        scene(SCENE_NONE_HEARD, run_key(r));
        tk_name_tag("IPSC");
        tk_tag_words(TM_ROUND_R - 22, "No shots heard");
        foot(a, NULL);
        tk_hints("Microphone", TK_JOB_MICROPHONE, "Ready", TK_JOB_RUN);
        return;
    }
    scene(r->cut_short ? SCENE_KEPT : SCENE_RESULT, run_key(r));
    art();
    s_art.kind = ART_DIAL;
    tk_name_tag("IPSC");
    number_ms(r->elapsed_ms);
    foot(a, NULL);
    const uint32_t counted = tm_run_counted(r);
    const tm_shot_t *first = r->shot;
    while (first->out) {
        first++;
    }
    tk_seconds(b, sizeof b, first->at_ms);
    if (r->cut_short) {
        snprintf(a, sizeof a, "%u shot%s, then a restart", (unsigned)counted, counted == 1 ? "" : "s");
    } else {
        snprintf(a, sizeof a, "%u shot%s \xC2\xB7 first %s", (unsigned)counted, counted == 1 ? "" : "s", b);
    }
    tk_body(TK_LINE_Y, a);
    tk_hints("Review", TK_JOB_REVIEW, "Ready", TK_JOB_RUN);
}

static void prs(const tm_run_t *r) {
    char a[64], b[16];
    const tm_tally_t c = tm_run_tally(r);
    if (r->state == TM_STATE_RUNNING) {
        const uint32_t left = r->elapsed_ms < r->stage_ms ? r->stage_ms - r->elapsed_ms : 0;
        scene(left <= 10000 ? SCENE_STAGE_LAST : SCENE_STAGE, run_key(r));
        art();
        s_art.kind = ART_WREATH;
        s_art.left = left;
        s_art.total = r->stage_ms;
        s_art.ripple = r->elapsed_ms < RIPPLE_MS;
        const int32_t petals = tm_her_petals(left, r->stage_ms);
        if (s_petals_seen > petals) {
            s_fall_at = lv_tick_get();
        }
        s_petals_seen = petals;
        tk_caption(TK_CAP_Y, "time left");
        if (left <= 10000) {
            tk_figures_tag();
        }
        tk_mmss(a, sizeof a, left + 999, false);
        tk_number(a, TK_WHITE);
        snprintf(a, sizeof a, "%u shot%s \xC2\xB7 %u hit%s", (unsigned)c.in_time, c.in_time == 1 ? "" : "s",
                 (unsigned)c.hits, c.hits == 1 ? "" : "s");
        tk_body(TK_LINE_Y, a);
        tk_hints("Hit", TK_JOB_RUN, "Hold to stop", TK_JOB_RUN);
        return;
    }
    const bool made_ready = r->state == TM_STATE_ARMED;
    if (made_ready || !r->has_result) {
        scene(SCENE_PRS_READY, 0);
        tk_mmss(a, sizeof a, tm_settings()->prs_stage_ms, false);
        tk_number(a, TK_WHITE);
        tk_caption(TK_LINE_Y, made_ready ? tm_ui_start_words(r, true) : tm_ui_warn_words());
        foot(made_ready ? "Ready" : "Stage time", NULL);
        if (made_ready) {
            tk_hints("Back", TK_JOB_RUN, "Start", TK_JOB_RUN);
        } else {
            tk_name_tag("PRS");
            tk_hints(NULL, TK_JOB_NONE, "Ready", TK_JOB_RUN);
        }
        return;
    }
    const bool clean = c.in_time && c.hits == c.in_time && !c.late && !r->cut_short;
    scene(r->cut_short ? SCENE_KEPT : clean ? SCENE_TIME_CLEAN : SCENE_TIME, run_key(r));
    art();
    s_art.kind = ART_SCORE;
    tk_name_tag("PRS");
    snprintf(b, sizeof b, "%u late", (unsigned)c.late);
    foot(r->cut_short ? "Kept" : r->kept ? "Time, kept" : "Time", c.late ? b : NULL);
    snprintf(a, sizeof a, "%u", (unsigned)c.hits);
    tk_number(a, TK_WHITE);
    tk_mmss(b, sizeof b, c.last_in_time_ms, true);
    if (r->cut_short) {
        snprintf(a, sizeof a, "hits of %u, then a restart", (unsigned)c.in_time);
    } else {
        snprintf(a, sizeof a, "hits of %u \xC2\xB7 last %s", (unsigned)c.in_time, b);
    }
    tk_body(TK_LINE_Y, a);
    tk_hints("Review", TK_JOB_REVIEW, "Ready", TK_JOB_RUN);
}

void tm_her_face(const tm_run_t *r) {
    if (r->state != TM_STATE_READY) {
        s_hello_at = 0;
    }
    if (s_hello_at) {
        hello();
    } else if (r->state == TM_STATE_STANDBY) {
        standby(r);
    } else if (r->timer == TM_TIMER_PRS) {
        prs(r);
    } else {
        ipsc(r);
    }
}

void tm_her_gone(void) {
    s_art.obj = NULL;
}

void tm_her_start(void) {
    s_scene = SCENE_NONE;
    s_told_run = 0;
    if (!her_view_shown()) {
        return;
    }
    if (!s_said_hello && !tm_run_get()->cut_short) {        /* a string cut short is shown at once */
        s_hello_at = lv_tick_get();
    }
    s_said_hello = true;
    if (!s_tick) {
        s_tick = lv_timer_create(tick_cb, TICK_MS, NULL);
    }
}

void tm_her_stop(void) {
    tm_her_gone();
    if (s_tick) {
        lv_timer_delete(s_tick);
        s_tick = NULL;
    }
}
