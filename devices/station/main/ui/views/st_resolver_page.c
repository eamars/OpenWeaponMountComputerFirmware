/*
 * 35.29 The resolver: one target's holds, large, and what they stand on under them, each changed in its place. The wind
 * is the one in use until it is changed here; it is then a question (What if), which no other page takes and which is
 * gone when the page is left. A page opened from it (the angle, Weather, Rifles) does not leave it. Nothing of it goes
 * to the rifle: what is sent is a stage or a list from Targets.
 *
 * A step or the ring changes the numbers where they stand, so the button under the finger stays; a number typed makes the
 * page's body again, as on every page with a field.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_number.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"

#define COL_W 376                               /* two columns of steppers, then the wind's ring */
#define COL_2 (ST_CONTENT_X + COL_W + ST_GAP)
#define RING_X (ST_CONTENT_X + 2 * (COL_W + ST_GAP))
#define RING_W (ST_CONTENT_W - 2 * (COL_W + ST_GAP))
#define HALF ((COL_W - ST_GAP) / 2)
#define FIELD_W (COL_W - 2 * (ST_BUTTON + ST_GAP))
#define ROW(i) (ST_BODY_Y + 192 + (i) * 112)    /* under the answer */
#define ANSWER 140                              /* its digits, the running clock's (35.15) */

enum { F_RANGE, F_WIND, F_GUST, F_PLATE, FIELDS };
static const char *const NAMES[FIELDS] = {"Range, m", "Wind, m/s", "Gust, m/s", "Plate, mm"};
static const double STEPS[F_PLATE] = {5, 0.5, 0.5};

typedef struct {
    bool known;
    double speed, gust, clock_deg;              /* where it is from against the target's line, 0 down the range */
} asked_wind_t;

static struct {
    double range_m, inclination_deg, plate_mm;
    bool from_target, opened;                   /* asked about a target: its line; until the page opens */
    double line_deg;
    bool what_if;
    asked_wind_t wind;                          /* the wind asked about, in a what if */
    st_number_t n;
} s = {.range_m = 100, .n = {.field = -1}};

/* What changes in its place, while the page stands */
static struct {
    lv_obj_t *body, *answer[3], *beyond, *asked, *field[FIELDS], *from, *sure, *why, *use, *choice[2];
    bool drawn_what_if;
} s_w;

static double wrap360(double d) {
    d = fmod(d, 360);
    return d < 0 ? d + 360 : d;
}

/* The wind in use, against the target's line; before any target is aimed, the line it was read against */
static asked_wind_t wind_now(void) {
    const st_wind_t w = st_platform_wind();
    const double line = s.from_target ? s.line_deg : w.has_line ? w.line_deg : 0;
    return (asked_wind_t){w.known, w.known ? w.speed_ms : 0, w.known ? w.gust_ms : 0, w.known ? wrap360(w.from_deg - line) : 0};
}

static double value_of(int field) {
    const asked_wind_t w = s.what_if ? s.wind : wind_now();
    return field == F_RANGE ? s.range_m : field == F_WIND ? w.speed : field == F_GUST ? w.gust : s.plate_mm;
}

static void words_of(int field, char *out, size_t len) {
    const bool wind = field == F_WIND || field == F_GUST;
    if ((wind && !s.what_if && !wind_now().known) || (field == F_PLATE && s.plate_mm <= 0)) {
        out[0] = 0;
    } else {
        snprintf(out, len, wind ? "%.1f" : "%.0f", value_of(field));
    }
}

/* The wind changed here: a question from now on, starting from the wind in use */
static void ask_wind(void) {
    if (!s.what_if) {
        s.wind = wind_now();
        s.wind.known = true;
        s.what_if = true;
    }
}

static void put_value(int field, double v) {
    if (field == F_RANGE) {
        s.range_m = v;
    } else if (field == F_PLATE) {
        s.plate_mm = v;
    } else {
        ask_wind();
        if (field == F_WIND) {
            s.wind.speed = v;
            s.wind.gust = fmax(s.wind.gust, v);     /* never under the wind */
        } else {
            s.wind.gust = v;
            s.wind.speed = fmin(s.wind.speed, v);
        }
    }
}

/* What is typed, kept; false when it can't be: why stands under the fields */
static bool keep_typed(void) {
    if (s.n.typed[0]) {
        const double v = atof(s.n.typed);
        const char *no = s.n.field == F_RANGE && (v < 1 || v > 3000) ? "Range: 1 to 3000 m" :
                         (s.n.field == F_WIND || s.n.field == F_GUST) && v > 40 ? "Wind: 40 m/s at most" : NULL;
        if (no) {
            st_copy(s.n.refused, sizeof s.n.refused, no);
            return false;
        }
        put_value(s.n.field, v);
    }
    st_number_clear(&s.n);
    return true;
}

/* ---- the answer ---------------------------------------------------------------------------------------------------- */

/* What the answer is worked out for: as kept, with what is being typed in its place */
static void asked(double *range_m, double *plate_mm, asked_wind_t *w) {
    *range_m = s.range_m;
    *plate_mm = s.plate_mm;
    *w = s.what_if ? s.wind : wind_now();
    if (s.n.field < 0 || !s.n.typed[0]) {
        return;
    }
    const double v = atof(s.n.typed);
    if (s.n.field == F_RANGE) {
        *range_m = v;
    } else if (s.n.field == F_PLATE) {
        *plate_mm = v;
    } else {
        w->known = true;
        *(s.n.field == F_WIND ? &w->speed : &w->gust) = v;
        w->gust = fmax(w->gust, w->speed);
    }
}

static double signed_wind(bool right, double mil) {
    return right ? mil : -mil;
}

/* What ten metres and one m/s are worth here, and how much of either half the plate is: which of the two to measure again */
static void sure_words(double range_m, double plate_mm, const asked_wind_t *w, char *out, size_t len) {
    st_hold_t near, far, more;
    const double by = range_m > 6 ? 5 : range_m - 1;
    double on = 5;
    out[0] = 0;
    if (!st_holds_for(range_m + on, s.inclination_deg, 0, 0, 0, &far)) {
        on = 0;                                             /* at the end of the rifle's reach: from the near side alone */
    }
    if (!st_holds_for(range_m - by, s.inclination_deg, 0, 0, 0, &near) || by + on <= 0 ||
        (on == 0 && !st_holds_for(range_m, s.inclination_deg, 0, 0, 0, &far)) ||
        !st_holds_for(range_m, s.inclination_deg, w->speed, w->speed + 1, w->clock_deg, &more)) {
        return;
    }
    const double ten = fabs(far.drop - near.drop) / (by + on) * 10;
    const double one = fabs(signed_wind(more.gust_right, more.gust) - signed_wind(more.right, more.wind));
    int at = snprintf(out, len, "10 m is %.1f mil \xe2\x80\xa2 1 m/s is %.1f mil", ten, one);
    const double half = plate_mm / range_m / 2, m = half / ten * 10, ms = half / one;
    const bool say_m = plate_mm > 0 && ten > 0.005 && m < 500, say_ms = plate_mm > 0 && one > 0.005 && ms < 30;
    if ((say_m || say_ms) && at > 0 && (size_t)at < len) {
        char a[16] = "", b[24] = "";
        if (say_m) {
            snprintf(a, sizeof a, "%.0f m", m);
        }
        if (say_ms) {
            snprintf(b, sizeof b, "%s%.1f m/s", say_m ? " or " : "", ms);
        }
        snprintf(out + at, len - (size_t)at, " \xe2\x80\xa2 the plate forgives %s%s", a, b);
    }
}

/* The wind in use, whatever is asked: how old it is, or what it is while another is asked about */
static void use_words(char *out, size_t len) {
    static ST_LARGE st_reading_t r[128];
    const asked_wind_t w = wind_now();
    if (!w.known) {
        st_copy(out, len, "none yet");
    } else if (s.what_if) {
        char clock[8];
        st_clock_words(w.clock_deg, clock, sizeof clock);
        snprintf(out, len, "%.1f / %.1f m/s from %s", w.speed, w.gust, clock);
    } else {
        const int n = st_platform_wind_readings(r, 128);
        const double min = n > 0 ? r[n - 1].ago_min : -1;
        if (min < 0) {
            st_copy(out, len, st_platform_weather().kestrel ? "more than 10 min ago" : "by hand");
        } else if (min < 1) {
            snprintf(out, len, "%.0f s ago", fmax(1, floor(min * 60)));
        } else {
            snprintf(out, len, "%.0f min ago", floor(min));
        }
    }
}

static void now_tap(void *arg);

static void choices(void) {
    static const char *const WORDS[2] = {"Now", "What if"};
    for (int i = 0; i < 2; i++) {
        if (s_w.choice[i]) {
            lv_obj_delete(s_w.choice[i]);
        }
        s_w.choice[i] = st_choice(s_w.body, ST_CONTENT_X + i * (HALF + ST_GAP), ROW(2), HALF, 96, WORDS[i], s.what_if == (i == 1),
                                  ST_BODY);
        st_on_tap(s_w.choice[i], now_tap, (void *)(intptr_t)i);
    }
    s_w.drawn_what_if = s.what_if;
}

/* The numbers as they now are, in their places */
static void show(void) {
    double range_m, plate_mm;
    asked_wind_t w;
    asked(&range_m, &plate_mm, &w);
    st_hold_t h = {0};
    const bool has = range_m >= 1 && st_holds_for(range_m, s.inclination_deg, w.speed, w.gust, w.clock_deg, &h);
    char t[3][16] = {"\xe2\x80\x93", "\xe2\x80\x93", "\xe2\x80\x93"}, words[128] = "";
    if (has) {
        st_data_elevation_words(h.drop, t[0], sizeof t[0]);
    }
    if (has && w.known) {
        st_data_hold_words(h.right, h.wind, t[1], sizeof t[1]);
        st_data_hold_words(h.gust_right, h.gust, t[2], sizeof t[2]);
        sure_words(range_m, plate_mm, &w, words, sizeof words);
    }
    for (int i = 0; i < 3; i++) {
        lv_label_set_text(s_w.answer[i], t[i]);
    }
    lv_label_set_text(s_w.sure, words);
    if (s_w.why) {
        lv_obj_delete(s_w.why);
        s_w.why = NULL;
    }
    lv_obj_set_hidden(s_w.sure, s.n.refused[0] != 0);
    if (s.n.refused[0]) {
        s_w.why = st_tag(s_w.body, s.n.refused, ST_CAP);
        lv_obj_set_pos(s_w.why, ST_CONTENT_X, ROW(3));
    }
    lv_obj_set_hidden(s_w.beyond, has || range_m < 1);
    lv_obj_set_hidden(s_w.asked, !s.what_if && !((s.n.field == F_WIND || s.n.field == F_GUST) && s.n.typed[0]));
    st_clock_words(w.clock_deg, words, sizeof words);
    lv_label_set_text(s_w.from, w.known ? words : "\xe2\x80\x93");
    use_words(words, sizeof words);
    lv_label_set_text(s_w.use, words);
    if (s_w.drawn_what_if != s.what_if) {
        choices();
    }
}

static void use_tick(lv_timer_t *t) {
    (void)t;
    char words[48];
    use_words(words, sizeof words);
    if (strcmp(words, lv_label_get_text(s_w.use)) != 0) {
        lv_label_set_text(s_w.use, words);
    }
}

/* ---- what it stands on ----------------------------------------------------------------------------------------------- */

static void field_tap(void *arg) {
    if (keep_typed()) {
        st_number_open(&s.n, (int)(intptr_t)arg);
    }
    st_nav_refresh();
}

/* A field in its place, made again there when a step changed it */
static void draw_field(int i) {
    const int x = i == F_PLATE ? COL_2 + HALF + ST_GAP : (i == F_GUST ? COL_2 : ST_CONTENT_X) + ST_BUTTON + ST_GAP;
    const bool typing = st_number_typing(&s.n, i);
    char v[16];
    words_of(i, v, sizeof v);
    if (s_w.field[i]) {
        lv_obj_delete(s_w.field[i]);
    }
    const char *value = st_number_shown(&s.n, i, v);
    s_w.field[i] = st_input(s_w.body, x, ROW(i == F_WIND || i == F_GUST), i == F_PLATE ? HALF : FIELD_W, 96, &(st_input_t){
        .caption = NAMES[i], .over = true, .value = value,
        .hint = typing ? NULL : i == F_PLATE ? "not given" : "\xe2\x80\x93",
        .open = typing, .kept = st_number_kept(&s.n), .held = typing});
    st_on_tap(s_w.field[i], field_tap, (void *)(intptr_t)i);
}

/* To the next whole step: 152 m and 5 more is 155 */
static void step(int field, int by) {
    if (field >= F_PLATE || !keep_typed()) {
        return;
    }
    const double size = STEPS[field], at = value_of(field) / size;
    double v = (by > 0 ? floor(at + 1e-6) + 1 : ceil(at - 1e-6) - 1) * size;
    v = field == F_RANGE ? fmin(fmax(v, 5), 3000) : fmin(fmax(v, 0), 40);
    put_value(field, v);
}

static void step_tap(void *arg) {
    const int code = (int)(intptr_t)arg, field = code / 2;
    step(field, code % 2 ? 1 : -1);
    draw_field(field);
    if (field != F_RANGE) {                     /* the wind and the gust move each other */
        draw_field(field == F_WIND ? F_GUST : F_WIND);
    }
    if (s.n.field >= 0 && s.n.field != field) {     /* what was typed there is kept, or says why not */
        draw_field(s.n.field);
    }
    show();
}

static void turned(double clock_deg) {
    if (keep_typed()) {
        ask_wind();
        s.wind.clock_deg = clock_deg;
        show();
    }
}

static void now_tap(void *arg) {
    if (keep_typed()) {
        if (arg) {
            ask_wind();
        } else {
            s.what_if = false;
        }
    }
    st_nav_refresh();
}

static void angle_tap(void *arg) {
    (void)arg;
    if (keep_typed()) {
        st_nav_go(&st_page_angle, 0);
    } else {
        st_nav_refresh();
    }
}

static void angle_words(double deg, bool level, char *out, size_t len) {
    if (level && fabs(deg) < 0.5) {
        st_copy(out, len, "level");
    } else {
        snprintf(out, len, "%.0f\xc2\xb0 %s", fabs(deg), deg >= 0 ? "up" : "down");
    }
}

static lv_obj_t *answer_name(lv_obj_t *scr, int x, const char *name) {
    lv_obj_t *row = st_run(st_box(scr, x, ST_BODY_Y, COL_W, 40), 12);
    lv_obj_align(row, LV_ALIGN_LEFT_MID, 0, 0);
    st_line(row, name, ST_CAP, st_c->caption, 0);
    return row;
}

static void open_rifles(void *arg) {
    (void)arg;
    st_nav_go(&st_page_rifles, 0);
}

static void open_weather(void *arg) {
    (void)arg;
    st_nav_go(&st_page_weather, 0);
}

static void make_body(lv_obj_t *scr, int arg) {
    (void)arg;
    memset(&s_w, 0, sizeof s_w);
    s_w.body = scr;
    static const char *const HEAD[3] = {"Elevation, mil", "Wind, mil", "Gust, mil"};
    const int xs[3] = {ST_CONTENT_X, COL_2, RING_X};
    lv_obj_t *names[3];
    for (int i = 0; i < 3; i++) {
        names[i] = answer_name(scr, xs[i], HEAD[i]);
        s_w.answer[i] = st_text(scr, xs[i], ST_BODY_Y + 54, i == 2 ? RING_W : COL_W, "", ANSWER, st_c->ink, LV_TEXT_ALIGN_LEFT, 0);
    }
    s_w.beyond = st_tag(names[0], "Beyond reach", ST_CAP);
    s_w.asked = st_tag(names[1], "What if", ST_CAP);

    for (int i = 0; i < F_PLATE; i++) {
        const int x = i == F_GUST ? COL_2 : ST_CONTENT_X, y = ROW(i > 0);
        for (int k = 0; k < 2; k++) {
            lv_obj_t *b = st_card(scr, x + k * (COL_W - ST_BUTTON), y, ST_BUTTON, ST_BUTTON, st_c->card, true);
            st_centred(b, k ? "+" : "\xe2\x88\x92", 40, st_c->ink, NULL, st_c->ink, ST_CAP);
            st_on_tap_held(b, step_tap, (void *)(intptr_t)(i * 2 + k));
        }
    }
    for (int i = 0; i < FIELDS; i++) {
        draw_field(i);
    }
    char words[48];
    angle_words(s.inclination_deg, true, words, sizeof words);
    lv_obj_t *angle = st_card(scr, COL_2, ROW(0), HALF, 96, st_c->card, true);
    lv_obj_t *col = st_stacked(angle, 20);
    st_line(col, "Angle", ST_CAP, st_c->caption, 0);
    st_line(col, words, ST_VALUE, st_c->ink, HALF - 40);
    st_on_tap(angle, angle_tap, NULL);

    choices();
    col = st_stacked(st_box(scr, COL_2, ROW(2), COL_W, 96), 16);
    st_line(col, "Wind in use", ST_CAP, st_c->caption, 0);
    s_w.use = st_line(col, "", ST_CAP, st_c->ink, COL_W - 32);
    st_timer(s_w.use, use_tick, 1000, NULL);
    s_w.sure = st_text(scr, ST_CONTENT_X, ROW(3) + 8, 2 * COL_W + ST_GAP, "", ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);

    lv_obj_t *panel = st_panel(scr, RING_X, ROW(0), RING_W, ST_BODY_Y + ST_BODY_H - ROW(0));
    st_wind_ring(panel, "Aim", (s.what_if ? s.wind : wind_now()).clock_deg, turned);
    col = st_stacked(st_box(scr, RING_X + 20, ROW(0) + 8, 110, 76), 0);
    st_line(col, "From", ST_CAP, st_c->caption, 0);
    s_w.from = st_line(col, "", ST_VALUE, st_c->ink, 0);

    show();
    char v[16] = "";
    if (s.n.field >= 0) {
        words_of(s.n.field, v, sizeof v);
    }
    st_number_pad_typed(&s.n, v);
}

static void key(uint32_t k) {
    if (st_number_key(&s.n, k, s.n.field == F_WIND || s.n.field == F_GUST)) {
        return;
    }
    if (k == LV_KEY_ESC) {
        st_number_open(&s.n, st_platform_keyboard() ? s.n.field : -1);          /* the value as it was, the numpad away */
    } else if (k == LV_KEY_ENTER && keep_typed() && !st_platform_keyboard()) {
        st_number_open(&s.n, -1);
    }
    st_nav_refresh();
}

static void build(lv_obj_t *scr, int arg) {
    char title[80] = "Resolver", rifle[40], line[64], v[16] = "";
    if (!st_nav_again()) {
        if (!st_nav_returned()) {               /* opened: the wind in use, for the target it was opened from */
            s.what_if = false;
            s.from_target = s.opened;
            s.opened = false;
        }                                       /* either way the range is typed at once */
        st_number_open(&s.n, st_platform_keyboard() ? F_RANGE : -1);
    }
    st_nav_watch(scr, st_holds_ready, 500);
    if (st_holds_rifle(rifle, sizeof rifle, line, sizeof line)) {
        snprintf(title, sizeof title, "Resolver \xe2\x80\xa2 %s", rifle);
    }
    st_frame(scr, title, ST_FRAME_BACK);
    if (!st_holds_present() || !st_holds_air()) {           /* no holds yet: what they wait for, and the way to it */
        const bool has_rifle = st_holds_present();
        st_label(scr, ST_CONTENT_X + 16, ST_BODY_Y, ST_CONTENT_W - 32, has_rifle ? "Weather?" : "Rifle?", ST_CAP,
                 has_rifle ? "The holds need a temperature and a pressure" :
                 st_holds_resolver() ? "The holds need a rifle in use" : "This station works out no holds", true);
        if (has_rifle || st_holds_resolver()) {
            st_on_tap(st_action(scr, 0, 1, has_rifle ? "Weather" : "Rifles", "then the holds", true),
                      has_rifle ? open_weather : open_rifles, NULL);
        }
        return;
    }
    st_number_body(scr, &s.n, make_body, arg);
    if (s.n.field >= 0) {
        words_of(s.n.field, v, sizeof v);
        st_number_pad(scr, &s.n, NAMES[s.n.field], v, NULL, key);
    }
}

/* Digits go into the field that is open, the range when none is; - and + step it; the arrows up and down and Tab open the
 * next one; left and right turn the wind by half an hour; N is now or what if, A the angle */
static bool page_key(uint32_t k, int arg) {
    (void)arg;
    if (!st_holds_present() || !st_holds_air()) {
        return false;
    }
    const uint32_t c = k & ~ST_KEY_HELD;
    if (st_number_types(c) && !st_key_deletes(c) && s.n.field < 0) {
        st_number_open(&s.n, F_RANGE);
    }
    if (s.n.field >= 0 && (st_number_types(c) || c == LV_KEY_ENTER || (c == LV_KEY_ESC && (!st_number_kept(&s.n) || !st_platform_keyboard())))) {
        key(c);
        return true;
    }
    switch (c) {
    case '-': case '+': case '=':
        step(s.n.field < 0 ? F_RANGE : s.n.field, c == '-' ? -1 : 1);
        break;
    case LV_KEY_UP: case LV_KEY_DOWN: case LV_KEY_NEXT:
        if (keep_typed()) {
            st_number_open(&s.n, (s.n.field + (c == LV_KEY_UP ? FIELDS - 1 : 1)) % FIELDS);
        }
        break;
    case LV_KEY_LEFT: case LV_KEY_RIGHT:
        if (keep_typed()) {
            ask_wind();
            s.wind.clock_deg = wrap360((round(s.wind.clock_deg / 15) + (c == LV_KEY_RIGHT ? 1 : -1)) * 15);
        }
        break;
    case 'n': case 'N':
        now_tap((void *)(intptr_t)!s.what_if);
        return true;
    case 'a': case 'A':
        angle_tap(NULL);
        return true;
    default:
        return false;
    }
    st_nav_refresh();
    return true;
}

const st_page_t st_page_resolver = {.name = "resolver", .build = build, .key = page_key};

void st_resolver_ask(double range_m, double inclination_deg, double plate_mm, double line_deg) {
    s.range_m = range_m;
    s.inclination_deg = inclination_deg;
    s.plate_mm = plate_mm;
    s.line_deg = line_deg;
    s.opened = true;
    st_nav_go(&st_page_resolver, 0);
}

lv_obj_t *st_holds_button(lv_obj_t *parent, int x, int y, int w, const char *name, const char *holds) {
    lv_obj_t *b = st_card(parent, x, y, w, 96, st_c->card, true);
    lv_obj_t *col = st_stacked(b, 20);
    lv_obj_set_style_pad_row(col, 2, 0);
    st_line(col, name, ST_CAP, st_c->caption, w - 120);
    st_line(col, holds, ST_VALUE, st_c->ink, w - 120);
    lv_obj_align(st_line(b, "what if", ST_CAP, st_c->caption, 0), LV_ALIGN_RIGHT_MID, -20, 0);
    return b;
}

/* ---- the angle to the target ------------------------------------------------------------------------------------------ */

uint32_t st_attitude_now(void) {
    const st_attitude_t a = st_platform_attitude();
    return a.known ? 1 + (uint32_t)(lround(wrap360(a.yaw_deg)) * 512 + lround(a.inclination_deg) + 256) : 0;
}

static void level_tap(void *arg) {
    (void)arg;
    s.inclination_deg = 0;
    st_nav_back();
}

static void set_tap(void *arg) {
    (void)arg;
    const st_attitude_t a = st_platform_attitude();
    if (a.known) {
        s.inclination_deg = a.inclination_deg;
        st_nav_back();
    }
}

static void build_angle(lv_obj_t *scr, int arg) {
    (void)arg;
    st_nav_watch(scr, st_attitude_now, 200);
    const st_attitude_t a = st_platform_attitude();
    char words[24] = "\xe2\x80\x93";
    if (a.known) {
        angle_words(a.inclination_deg, false, words, sizeof words);
    }
    st_frame(scr, "Angle to the target", ST_FRAME_BACK);
    st_value_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_ROW_W, "Inclination", words);
    st_text(scr, ST_CONTENT_X + 20, ST_BODY_Y + 112, ST_CONTENT_W - 40, "Hold the station upright, its back to the target.", ST_BODY,
            st_c->ink, LV_TEXT_ALIGN_LEFT, 42);
    st_on_tap(st_action(scr, 0, 2, "Level", "no angle", false), level_tap, NULL);
    st_on_tap(st_action(scr, 1, 2, "Set", words, true), set_tap, NULL);
}

const st_page_t st_page_angle = {.name = "angle", .build = build_angle};
