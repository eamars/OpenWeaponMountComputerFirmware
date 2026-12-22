/* Her face alive behind the timer's screens (ADR-036, 36.10). Her clock is XiaomanHID's (main/ui/views/face_view.c,
 * GPLv3, the owner's), copied and cut to what the timer uses: her expressions and animation from her pack, her blinks,
 * her glances, an expression's parts gliding to the next and her blush fading. Left out: her speech, touch, wardrobe,
 * the layouts she moves between, her bangs' spring and what covers her (the timer draws over her itself). */

#include "her_view.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "face_layers.h"
#include "face_pack.h"
#include "tm_screen.h"
#include "tm_settings.h"

#define TAG "her"

#define LAYOUT      "round"
#define TICK_MS     10
#define DONE_MAX    16
#define EMOTION_MS  20000

typedef struct {
    const char *name, *settle;
    uint16_t ms;
} moment_t;

typedef struct {
    const char *name;
    const char *eyeL, *eyeR, *mouth;
    bool gaze;
    const char *brows, *face;
    float turn_x, turn_y;
} expression_t;

#define EXPRESSIONS_MAX 32
static expression_t s_exprs[EXPRESSIONS_MAX];
static size_t s_expr_count;
static char s_expr_text[2048];

typedef struct {
    const char *name;
    float gaze_x, gaze_y, turn_x, turn_y;
} look_t;

typedef struct {
    const char *lid;
    uint16_t ms;
} lid_step_t;

#define ANIM_STEPS_MAX 8
#define ANIM_LOOKS_MAX 8
#define ANIM_MOMENTS_MAX 12
typedef struct {
    lid_step_t once[ANIM_STEPS_MAX], twice[ANIM_STEPS_MAX];
    uint8_t once_n, twice_n, double_in;
    uint16_t blink_every[2];
    float dip_down, dip_in;
    look_t looks[ANIM_LOOKS_MAX];
    uint8_t looks_n;
    uint16_t glance_look[2], glance_rest[2], glance_after[2];
    moment_t moments[ANIM_MOMENTS_MAX];
    uint8_t moments_n;
    float ease;
    const char *pass_lid;
    uint16_t pass_ms;
    float blush_s;
} animation_t;

/* Her animation's defaults, for a pack without one (XiaomanHID's) */
static const animation_t ANIMATION = {
    .once = {{"sleepy", 40}, {"closed", 70}, {"sleepy", 50}}, .once_n = 3,
    .twice = {{"sleepy", 40}, {"closed", 70}, {"sleepy", 50}, {"closed", 60}, {"sleepy", 40}}, .twice_n = 5,
    .double_in = 7, .blink_every = {2500, 6000}, .dip_down = .10f, .dip_in = .04f,
    .looks = {{"left", -.2f, 0, -1, 0}, {"right", .2f, 0, 1, 0}, {"up", 0, -.15f, 0, -1}, {"down", 0, .12f, 0, 1}},
    .looks_n = 4, .glance_look = {700, 1800}, .glance_rest = {2500, 7000}, .glance_after = {1500, 4000},
    .moments = {{"happy", "smile", 2500}, {"laugh", "smile", 2000}, {"wink", "smile", 700}, {"surprised", NULL, 1500},
                {"dizzy", NULL, 2500}},
    .moments_n = 5, .ease = .12f, .pass_lid = "sleepy", .pass_ms = 50, .blush_s = .3f,
};
static animation_t anim;
static char s_anim_text[1536];

static bool s_present;
static uint16_t *s_frame;               /* her frame, kept from one screen to the next */
static lv_image_dsc_t s_dsc;

static struct {
    bool ready;
    lv_obj_t *base;
    lv_timer_t *timer;
    float look[4], look_to[4];
    float iris_off[2][2], brow_off[2][2];
    bool pass[2];
    uint32_t pass_until;
    float blush, under;
    const char *blush_face, *under_face;
    uint32_t spring_ms;
    uint8_t blink_step, blink_steps;
    const lid_step_t *blink_seq;
    uint32_t blink_until;
    const expression_t *mood, *expr, *shown;
    uint32_t react_until, emotion_until;
    const char *gaze;
    bool told;                          /* where she looks was told (her_view_look), not her own glance */
    uint32_t next_glance, next_blink;
} fv;
static uint8_t s_dim;                   /* what her frame holds */
static uint16_t s_dark;

static uint32_t rand_between(uint32_t lo, uint32_t hi) {
    const uint32_t r = esp_random();
    return hi > lo ? lo + r % (hi - lo + 1) : lo;
}

static const expression_t *find_expression(const char *name) {
    for (size_t i = 0; i < s_expr_count; i++) {
        if (strcmp(s_exprs[i].name, name) == 0) {
            return &s_exprs[i];
        }
    }
    return NULL;
}

/* ---- her pack's texts ---------------------------------------------------------------------------------------------- */

/* Her expressions: a line each, "name eyeL eyeR brows mouth face gaze [turn_x turn_y]" */
static size_t load_expressions(void) {
    const face_image_t *t = face_pack_find("expressions");
    if (t == NULL) {
        return 0;
    }
    const size_t len = t->dsc.data_size < sizeof s_expr_text - 1 ? t->dsc.data_size : sizeof s_expr_text - 1;
    memcpy(s_expr_text, t->dsc.data, len);
    s_expr_text[len] = '\0';
    size_t n = 0;
    char *save = NULL;
    for (char *line = strtok_r(s_expr_text, "\n", &save); line != NULL && n < EXPRESSIONS_MAX;
         line = strtok_r(NULL, "\n", &save)) {
        char *f[9], *s2 = NULL;
        int k = 0;
        for (char *w = strtok_r(line, " ", &s2); w != NULL && k < 9; w = strtok_r(NULL, " ", &s2)) {
            f[k++] = w;
        }
        if (k >= 7) {
            s_exprs[n++] = (expression_t){f[0], f[1], f[2], f[4], f[6][0] == '1', f[3], f[5],
                                          k == 9 ? strtof(f[7], NULL) : 0, k == 9 ? strtof(f[8], NULL) : 0};
        }
    }
    return n;
}

/* Her animation: a line each, its first word saying what it is (tools/her_face/animation.py); what a line does not say
 * keeps its default. Her talking mouths and her wardrobe's pace are XiaomanHID's, not read */
static void load_animation(void) {
    anim = ANIMATION;
    const face_image_t *t = face_pack_find("animation");
    if (t == NULL) {
        return;
    }
    const size_t len = t->dsc.data_size < sizeof s_anim_text - 1 ? t->dsc.data_size : sizeof s_anim_text - 1;
    memcpy(s_anim_text, t->dsc.data, len);
    s_anim_text[len] = '\0';
    char *save = NULL;
    for (char *line = strtok_r(s_anim_text, "\n", &save); line != NULL; line = strtok_r(NULL, "\n", &save)) {
        char *w[2 + 2 * ANIM_STEPS_MAX], *s2 = NULL;
        int n = 0;
        for (char *x = strtok_r(line, " ", &s2); x != NULL && n < (int)(sizeof w / sizeof w[0]);
             x = strtok_r(NULL, " ", &s2)) {
            w[n++] = x;
        }
        if (n == 0) {
            continue;
        }
        const char *k = w[0];
        const char *none = "-";
        if ((strcmp(k, "blink") == 0 || strcmp(k, "blink2") == 0) && n >= 3) {
            lid_step_t *steps = k[5] ? anim.twice : anim.once;
            uint8_t m = 0;
            for (int i = 1; i + 1 < n && m < ANIM_STEPS_MAX; i += 2) {
                steps[m++] = (lid_step_t){w[i], (uint16_t)atoi(w[i + 1])};
            }
            *(k[5] ? &anim.twice_n : &anim.once_n) = m;
        } else if (strcmp(k, "blink_every") == 0 && n >= 4) {
            anim.blink_every[0] = (uint16_t)atoi(w[1]);
            anim.blink_every[1] = (uint16_t)atoi(w[2]);
            anim.double_in = (uint8_t)atoi(w[3]);
        } else if (strcmp(k, "dip") == 0 && n >= 3) {
            anim.dip_down = strtof(w[1], NULL);
            anim.dip_in = strtof(w[2], NULL);
        } else if (strcmp(k, "look") == 0 && n >= 6) {
            if (anim.looks_n == ANIMATION.looks_n && anim.looks[0].name == ANIMATION.looks[0].name) {
                anim.looks_n = 0;
            }
            if (anim.looks_n < ANIM_LOOKS_MAX) {
                anim.looks[anim.looks_n++] = (look_t){w[1], strtof(w[2], NULL), strtof(w[3], NULL),
                                                      strtof(w[4], NULL), strtof(w[5], NULL)};
            }
        } else if (strcmp(k, "glance") == 0 && n >= 7) {
            uint16_t *g[] = {&anim.glance_look[0], &anim.glance_look[1], &anim.glance_rest[0], &anim.glance_rest[1],
                             &anim.glance_after[0], &anim.glance_after[1]};
            for (int i = 0; i < 6; i++) {
                *g[i] = (uint16_t)atoi(w[i + 1]);
            }
        } else if (strcmp(k, "moment") == 0 && n >= 4) {
            if (anim.moments_n == ANIMATION.moments_n && anim.moments[0].name == ANIMATION.moments[0].name) {
                anim.moments_n = 0;
            }
            if (anim.moments_n < ANIM_MOMENTS_MAX) {
                anim.moments[anim.moments_n++] = (moment_t){w[1], strcmp(w[2], none) == 0 ? NULL : w[2],
                                                            (uint16_t)atoi(w[3])};
            }
        } else if (strcmp(k, "ease") == 0 && n >= 2) {
            anim.ease = strtof(w[1], NULL);
        } else if (strcmp(k, "pass") == 0 && n >= 3) {
            anim.pass_lid = w[1];
            anim.pass_ms = (uint16_t)atoi(w[2]);
        } else if (strcmp(k, "blush") == 0 && n >= 2) {
            anim.blush_s = (float)atoi(w[1]) / 1000.f;
        }
    }
}

static const char *const GIRLS[TM_SKINS] = {[TM_SKIN_CLAUDE] = "claude", [TM_SKIN_DEEPSEEK] = "deepseek"};
static bool s_in_flash[TM_SKINS];

bool her_pack_in_flash(uint8_t skin) {
    return skin < TM_SKINS && s_in_flash[skin];
}

void her_pack_start(uint8_t skin) {
    for (int i = 0; i < TM_SKINS; i++) {
        s_in_flash[i] = GIRLS[i] && face_pack_there(GIRLS[i]);
    }
    if (!her_pack_in_flash(skin)) {
        return;
    }
    if (face_pack_init(GIRLS[skin]) != ESP_OK) {
        ESP_LOGI(TAG, "no pack of hers in flash");
        return;
    }
    s_expr_count = load_expressions();
    load_animation();
    s_present = s_expr_count > 0 && face_pack_find(LAYOUT "/meta") != NULL;
    ESP_LOGI(TAG, "%s: %u expressions, %s", her_name(), (unsigned)s_expr_count,
             s_present ? "a round layout" : "no round layout");
}

bool her_present(void) {
    return s_present;
}

const char *her_name(void) {
    const char *n = face_pack_text("name");
    return n ? n : "none";
}

/* ---- composing ----------------------------------------------------------------------------------------------------- */

static void layers_show(bool all) {
    const expression_t *e = fv.shown;
    const char *lid = fv.blink_step < fv.blink_steps ? fv.blink_seq[fv.blink_step].lid : NULL;
    const char *eye[2] = {e->eyeL, e->eyeR};
    for (int i = 0; i < 2; i++) {
        float x, y;
        if (lid != NULL && face_layers_iris(eye[i], i, &x, &y)) {
            eye[i] = lid;
        } else if (fv.pass[i]) {
            eye[i] = anim.pass_lid;
        }
    }
    const face_layers_state_t st = {
        .eyeL = eye[0], .eyeR = eye[1],
        .brows = e->brows, .mouth = e->mouth,
        .face = fv.blush_face ? fv.blush_face : "calm", .face_opa = (uint8_t)lroundf(fv.blush * 255.f),
        .under = fv.under_face, .under_opa = (uint8_t)lroundf(fv.under * 255.f),
        .brow_dx = {fv.brow_off[0][0], fv.brow_off[1][0]}, .brow_dy = {fv.brow_off[0][1], fv.brow_off[1][1]},
        .gaze_x = fv.look[0], .gaze_y = fv.look[1], .turn_x = fv.look[2], .turn_y = fv.look[3],
        .iris_dx = {fv.iris_off[0][0], fv.iris_off[1][0]}, .iris_dy = {fv.iris_off[0][1], fv.iris_off[1][1]},
        .dip_down = lid ? anim.dip_down : 0, .dip_in = lid ? anim.dip_in : 0,
        .wear_new = 255,
    };
    lv_area_t done[DONE_MAX];
    const int n = face_layers_show(&st, all, NULL, 0, done, DONE_MAX);
    for (int i = 0; i < n; i++) {           /* the composer's areas are her frame's; the screen's are the round's */
        lv_area_t a = done[i];
        lv_area_move(&a, TM_ROUND_X, TM_ROUND_Y);
        lv_obj_invalidate_area(fv.base, &a);
    }
}

static void layers_rest(void) {
    const expression_t *e = fv.shown;
    const look_t *look = NULL;
    for (size_t i = 0; (e->gaze || fv.told) && fv.gaze != NULL && i < anim.looks_n; i++) {
        if (strcmp(anim.looks[i].name, fv.gaze) == 0) {
            look = &anim.looks[i];
        }
    }
    fv.look_to[0] = look ? look->gaze_x : 0;
    fv.look_to[1] = look ? look->gaze_y : 0;
    fv.look_to[2] = look ? look->turn_x : e->turn_x;
    fv.look_to[3] = look ? look->turn_y : e->turn_y;
    layers_show(false);
}

static void layers_tick(uint32_t now) {
    bool changed = false;
    const float dt = fminf((float)(now - fv.spring_ms) / 1000.f, .05f);
    fv.spring_ms = now;
    if (fv.blink_step < fv.blink_steps && (int32_t)(now - fv.blink_until) >= 0) {
        fv.blink_step++;
        fv.blink_until = now + (fv.blink_step < fv.blink_steps ? fv.blink_seq[fv.blink_step].ms : 0);
        changed = true;
    }
    for (int i = 0; i < 4; i++) {
        const float d = fv.look_to[i] - fv.look[i];
        if (d != 0) {
            fv.look[i] = fabsf(d) < .01f ? fv.look_to[i] : fv.look[i] + d * anim.ease;
            changed = true;
        }
    }
    if ((fv.pass[0] || fv.pass[1]) && (int32_t)(now - fv.pass_until) >= 0) {
        fv.pass[0] = fv.pass[1] = false;
        changed = true;
    }
    /* Her blush comes and goes; one blush changing to another fades in as the one before fades out */
    const bool blushing = fv.shown != NULL && strcmp(fv.shown->face, "calm") != 0;
    if (blushing && (fv.blush_face == NULL || strcmp(fv.blush_face, fv.shown->face) != 0)) {
        if (fv.blush_face != NULL && fv.blush > 0 && fv.blush >= fv.under) {
            fv.under_face = fv.blush_face;
            fv.under = fv.blush;
        }
        fv.blush_face = fv.shown->face;
        fv.blush = 0;
        changed = true;
    }
    const float blush_to = blushing ? 1.f : 0.f;
    if (dt > 0 && (fv.blush != blush_to || fv.under > 0)) {
        const float step = dt / anim.blush_s;
        fv.blush = fabsf(blush_to - fv.blush) <= step ? blush_to : fv.blush + (blush_to > fv.blush ? step : -step);
        fv.under = fv.under <= step ? 0 : fv.under - step;
        if (fv.under == 0) {
            fv.under_face = NULL;
        }
        changed = true;
    }
    float *offsets[] = {fv.iris_off[0], fv.iris_off[1], fv.brow_off[0], fv.brow_off[1]};
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 2; j++) {
            float *o = &offsets[i][j];
            if (*o != 0) {
                *o = fabsf(*o) < .3f ? 0 : *o * (1.f - anim.ease);
                changed = true;
            }
        }
    }
    if (changed) {
        layers_show(false);
    }
}

/* An expression's change: what moves on a face moves (each new iris and brow glides from where the old one was), what
 * changes shape cuts; an eye that opens or shuts passes through her half-shut lids */
static void move_parts(const expression_t *from, const expression_t *to) {
    const char *old[2] = {from->eyeL, from->eyeR}, *now[2] = {to->eyeL, to->eyeR};
    const char *side[2] = {"L", "R"};
    for (int i = 0; i < 2; i++) {
        float ox, oy, nx, ny;
        char a[32], b[32];
        if (strcmp(from->brows, to->brows) != 0) {
            snprintf(a, sizeof a, "brow_%s_%s", from->brows, side[i]);
            snprintf(b, sizeof b, "brow_%s_%s", to->brows, side[i]);
            if (face_layers_centre(a, &ox, &oy) && face_layers_centre(b, &nx, &ny)) {
                fv.brow_off[i][0] += ox - nx;
                fv.brow_off[i][1] += oy - ny;
            }
        }
        if (strcmp(old[i], now[i]) == 0) {
            continue;
        }
        const bool was_open = face_layers_iris(old[i], i, &ox, &oy), open = face_layers_iris(now[i], i, &nx, &ny);
        if (was_open && open) {
            fv.iris_off[i][0] += ox - nx;
            fv.iris_off[i][1] += oy - ny;
        } else {
            fv.iris_off[i][0] = fv.iris_off[i][1] = 0;
        }
        float hx, hy;
        if (was_open != open && face_layers_iris(anim.pass_lid, i, &hx, &hy)) {
            fv.pass[i] = true;
            fv.pass_until = lv_tick_get() + anim.pass_ms;
        }
    }
}

static void show_expression(const expression_t *e) {
    if (fv.shown != NULL) {
        move_parts(fv.shown, e);
    }
    fv.shown = e;
    fv.blink_steps = 0;
    layers_rest();
}

/* ---- her own life ---------------------------------------------------------------------------------------------------- */

static void blink(void) {
    const bool twice = anim.double_in > 0 && esp_random() % anim.double_in == 0 && anim.twice_n > 0;
    fv.blink_seq = twice ? anim.twice : anim.once;
    fv.blink_step = 0;
    fv.blink_steps = twice ? anim.twice_n : anim.once_n;
    fv.blink_until = lv_tick_get() + fv.blink_seq[0].ms;
    layers_show(false);
}

static const moment_t *moment_of(const expression_t *e) {
    for (size_t i = 0; i < anim.moments_n; i++) {
        if (strcmp(anim.moments[i].name, e->name) == 0) {
            return &anim.moments[i];
        }
    }
    return NULL;
}

/* The face a moment settles into; NULL when it settles back to what was before it */
static const expression_t *settled(const expression_t *e) {
    const moment_t *m = moment_of(e);
    return m == NULL ? e : m->settle != NULL ? find_expression(m->settle) : NULL;
}

static void begin_emotion(const expression_t *e, uint32_t now) {
    const moment_t *m = moment_of(e);
    const expression_t *keep = settled(e);
    if (keep != NULL) {
        fv.expr = keep;
        fv.emotion_until = now + EMOTION_MS;
    }
    show_expression(e);
    fv.react_until = m != NULL ? now + m->ms : 0;
}

static void tick_cb(lv_timer_t *t) {
    (void)t;
    const uint32_t now = lv_tick_get();
    if (!fv.ready) {
        return;
    }
    if (fv.react_until != 0 && (int32_t)(now - fv.react_until) >= 0) {
        fv.react_until = 0;
        show_expression(fv.expr);
    }
    if (fv.emotion_until != 0 && (int32_t)(now - fv.emotion_until) >= 0) {
        fv.emotion_until = 0;
        fv.expr = fv.mood;
        if (fv.react_until == 0) {
            show_expression(fv.expr);
        }
    }
    if ((int32_t)(now - fv.next_glance) >= 0) {
        fv.gaze = fv.gaze == NULL && anim.looks_n > 0 ? anim.looks[esp_random() % anim.looks_n].name : NULL;
        fv.told = false;
        fv.next_glance = now + (fv.gaze ? rand_between(anim.glance_look[0], anim.glance_look[1])
                                        : rand_between(anim.glance_rest[0], anim.glance_rest[1]));
        layers_rest();
    }
    if ((int32_t)(now - fv.next_blink) >= 0) {
        fv.next_blink = now + rand_between(anim.blink_every[0], anim.blink_every[1]);
        float x, y;
        if (face_layers_iris(fv.shown->eyeL, 0, &x, &y) || face_layers_iris(fv.shown->eyeR, 1, &x, &y)) {
            blink();
        }
    }
    layers_tick(now);
}

/* ---- a touch on her ------------------------------------------------------------------------------------------------ */

/* Her touch map (`round/touch` in her pack, tools/her_face/touch_map.py): the round in squares of `cell` px, each a
 * place on her in words. Read as XiaomanHID's face_view.c reads it */
#define PLACES_MAX 32
static struct {
    bool tried;
    char *text;
    const char *places[PLACES_MAX];
    unsigned places_n;
    uint8_t *cells;
    int cell, w, h;
} touch_map;

static bool load_touch_map(void) {
    if (touch_map.tried) {
        return touch_map.cells != NULL;
    }
    touch_map.tried = true;
    const face_image_t *t = face_pack_find(LAYOUT "/touch");
    if (t == NULL) {
        return false;
    }
    const size_t n = t->dsc.data_size;
    touch_map.text = heap_caps_malloc(n + 1, MALLOC_CAP_SPIRAM);
    if (touch_map.text == NULL) {
        return false;
    }
    memcpy(touch_map.text, t->dsc.data, n);
    touch_map.text[n] = '\0';
    char *save = NULL;
    int row = 0;
    for (char *line = strtok_r(touch_map.text, "\n", &save); line != NULL; line = strtok_r(NULL, "\n", &save)) {
        if (strncmp(line, "cell ", 5) == 0) {
            touch_map.cell = atoi(line + 5);
            if (touch_map.cell <= 0) {
                break;
            }
            touch_map.w = (TM_ROUND_D + touch_map.cell - 1) / touch_map.cell;
            touch_map.h = (TM_ROUND_D + touch_map.cell - 1) / touch_map.cell;
            touch_map.cells = heap_caps_calloc((size_t)touch_map.w * touch_map.h, 1, MALLOC_CAP_SPIRAM);
        } else if (strncmp(line, "place ", 6) == 0 && touch_map.places_n < PLACES_MAX) {
            touch_map.places[touch_map.places_n++] = line + 6;
        } else if (strncmp(line, "row ", 4) == 0 && touch_map.cells != NULL && row < touch_map.h) {
            int x = 0;
            char *c = line + 4, *end;
            for (;;) {
                const long place = strtol(c, &end, 10);
                if (end == c) {
                    break;
                }
                const long count = strtol(end, &c, 10);
                if (c == end || place < 0 || (unsigned long)place >= touch_map.places_n) {
                    break;
                }
                for (long i = 0; i < count && x < touch_map.w; i++) {
                    touch_map.cells[row * touch_map.w + x++] = (uint8_t)place;
                }
            }
            row++;
        }
    }
    if (touch_map.cells == NULL || touch_map.places_n == 0) {
        ESP_LOGW(TAG, "her touch map can't be read");
        free(touch_map.cells);
        touch_map.cells = NULL;
        return false;
    }
    return true;
}

/* What she does where she is touched, scripted (no agent): the first entry whose words are in the place's. Nothing
 * here frowns (36.10). A moment of her pack's shows for its own time; another face for REACT_MS */
#define REACT_MS 2500
static const struct {
    const char *words, *face;
} REACTIONS[] = {
    {"eyebrow", "wink"}, {"eye", "wink"},            /* "beside your left eye" too */
    {"nose", "surprised"},
    {"cheek", "shy"}, {"ear", "shy"},
    {"lips", "tease"},
    {"forehead", "laugh"},
    {"head", "happy"}, {"bangs", "happy"}, {"hair", "happy"}, {"chin", "happy"},
    {"neck", "surprised"}, {"chest", "surprised"}, {"shoulder", "surprised"},
};

const char *her_view_touch(int32_t x, int32_t y) {
    if (!fv.ready || !load_touch_map()) {
        return NULL;
    }
    const int cx = LV_CLAMP(0, x / touch_map.cell, touch_map.w - 1);
    const int cy = LV_CLAMP(0, y / touch_map.cell, touch_map.h - 1);
    const char *place = touch_map.places[touch_map.cells[cy * touch_map.w + cx]];
    for (size_t i = 0; i < sizeof REACTIONS / sizeof REACTIONS[0]; i++) {
        const expression_t *e = strstr(place, REACTIONS[i].words) ? find_expression(REACTIONS[i].face) : NULL;
        if (e) {
            const uint32_t now = lv_tick_get();
            const moment_t *m = moment_of(e);
            show_expression(e);             /* then back to what she showed before (tick_cb) */
            fv.react_until = now + (m ? m->ms : REACT_MS);
            ESP_LOGI(TAG, "touch at %" PRId32 ",%" PRId32 ": %s, %s", x, y, place, e->name);
            break;
        }
    }
    return place;
}

/* ---- on the screen --------------------------------------------------------------------------------------------------- */

void her_view_create(lv_obj_t *parent, uint8_t dim) {
    her_view_delete();
    if (!s_present) {
        return;
    }
    if (!s_frame) {
        s_frame = heap_caps_malloc((size_t)TM_ROUND_D * TM_ROUND_D * 2, MALLOC_CAP_SPIRAM);
        if (!s_frame) {
            ESP_LOGE(TAG, "no room for her frame");
            return;
        }
    }
    bool held = face_layers_holds(LAYOUT, s_frame, TM_ROUND_D, TM_ROUND_D);
    if (!held && !face_layers_open(LAYOUT, s_frame, TM_ROUND_D, TM_ROUND_D)) {
        return;
    }
    s_dsc = (lv_image_dsc_t){
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = TM_ROUND_D, .h = TM_ROUND_D,
                   .stride = TM_ROUND_D * 2},
        .data_size = TM_ROUND_D * TM_ROUND_D * 2,
        .data = (const uint8_t *)s_frame,
    };
    memset(&fv, 0, sizeof fv);
    fv.base = lv_image_create(parent);
    lv_obj_set_clickable(fv.base, false);
    lv_obj_set_pos(fv.base, TM_ROUND_X, TM_ROUND_Y);
    lv_image_set_src(fv.base, &s_dsc);
    lv_obj_move_to_index(fv.base, 0);
    if (held && (s_dim != dim || s_dark != 0)) {
        held = false;
    }
    s_dim = dim;
    s_dark = 0;
    face_layers_dim(dim);
    face_layers_dark(0);
    fv.mood = fv.expr = fv.shown = find_expression("smile") ? find_expression("smile") : &s_exprs[0];
    const uint32_t now = lv_tick_get();
    fv.spring_ms = now;
    fv.next_blink = now + 1500;
    fv.next_glance = now + 3000;
    fv.look_to[2] = fv.look[2] = fv.shown->turn_x;
    fv.look_to[3] = fv.look[3] = fv.shown->turn_y;
    fv.ready = true;
    layers_show(!held);                     /* whole, when her frame does not hold her already */
    fv.timer = lv_timer_create(tick_cb, TICK_MS, NULL);
}

void her_view_delete(void) {
    if (fv.timer) {
        lv_timer_delete(fv.timer);
    }
    if (fv.base) {
        lv_obj_delete(fv.base);
    }
    memset(&fv, 0, sizeof fv);
}

void her_view_pause(bool pause) {
    if (!fv.timer) {
        return;
    }
    if (pause) {
        lv_timer_pause(fv.timer);
    } else {
        lv_timer_resume(fv.timer);
    }
}

bool her_view_shown(void) {
    return fv.ready;
}

bool her_view_express(const char *name) {
    const expression_t *e = find_expression(name);
    if (!fv.ready || !e) {
        return false;
    }
    begin_emotion(e, lv_tick_get());
    return true;
}

void her_view_be(const char *first, uint32_t ms, const char *rest) {
    const expression_t *r = find_expression(rest), *f = first ? find_expression(first) : NULL;
    if (!fv.ready || !r) {
        return;
    }
    fv.mood = fv.expr = r;
    fv.emotion_until = 0;
    const uint32_t now = lv_tick_get();
    fv.react_until = f ? now + ms : 0;
    fv.next_blink = now + (f && ms > 1500 ? ms : 1500);        /* no blink on the change itself: the beep's eyes are open */
    show_expression(f ? f : r);
}

void her_view_look(const char *where, uint32_t ms) {
    if (!fv.ready) {
        return;
    }
    fv.gaze = where;
    fv.told = true;
    fv.next_glance = lv_tick_get() + ms;
    layers_rest();
}

/* Dimmed in her frame as it is composed (face_layers_dim): the screen copies her, never blends her */
void her_view_dim(uint8_t dim) {
    if (fv.ready && (dim != s_dim || s_dark != 0)) {
        s_dim = dim;
        s_dark = 0;
        face_layers_dim(dim);
        face_layers_dark(0);
        layers_show(true);
    }
}

void her_view_dark(uint16_t radius) {
    if (fv.ready && radius != s_dark) {
        s_dark = radius;
        face_layers_dark(radius);
        layers_show(true);
    }
}

void her_view_stats(uint32_t *frames, uint32_t *mean_us, uint32_t *max_us, uint32_t *area_pct) {
    face_layers_take_stats(frames, mean_us, max_us, area_pct);
}
