/*
 * 35.4 Weather and wind, in 35.18's frame: where the weather comes from, its values, and the wind of the last ten
 * minutes, from which the wind in use is taken over the window picked. By hand, a value is typed where it stands, or on
 * the numpad while the keyboard is missing; Enter keeps it and goes to the next. Deleted whole, the
 * value is not known again, or the GNSS module's where it gives one (35.35).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_aim.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_number.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"
#include "st_weather.h"
#include "st_wind.h"

#define THIRD ((ST_CONTENT_W - 2 * ST_GAP) / 3)
#define ROW2 (ST_BODY_Y + 96 + ST_GAP)
#define ROW3 (ROW2 + 96 + ST_GAP)
#define DIAL (ST_BODY_Y + ST_BODY_H - ROW3)           /* the wind's dial, square to the body's foot */
#define RX (ST_CONTENT_X + DIAL + ST_GAP)
#define RW (ST_CONTENT_W - DIAL - ST_GAP)

/* What the page is doing; a page opened anew starts with nothing open */
static struct {
    int field;                  /* the value typed into (st_weather_value_t); -1 none */
    char typed[8];              /* what is typed, "" for nothing yet */
    bool emptied;               /* Delete pressed: nothing typed is then no value, not the value as it was */
    bool refused;               /* what is typed is outside its limits: they are said in its name's place */
    bool pad;                   /* the numpad wanted while the keyboard is missing: until Cancel, and at the next value */
    bool pad_up;                /* the numpad as the page was made */
    bool on_span;               /* the wind's window was stepped last: the keys stay on it */
    int body;                   /* the page but the numpad: made again as a number is typed (st_nav_part) */
} s_w = {.field = -1};

static lv_obj_t *s_spans[3];
static lv_obj_t *s_values[ST_W_N];             /* the values' input boxes; NULL for one only read */

static const char *const NAMES[ST_W_N] = {"Temperature", "Pressure", "Humidity", "Latitude"};

static void set_window(int m) {
    st_wind_set_window(m);
    s_w.on_span = true;
    st_nav_refresh();
}

static void window_tap(void *arg) {
    set_window((int)(intptr_t)arg);
}

static void source_tap(void *arg) {
    s_w.field = -1;
    s_w.on_span = false;
    st_platform_set_weather_source(arg != NULL);
    st_nav_refresh();
}

/* By hand every value is typed; with the Kestrel only the latitude, when the Kestrel gives none */
static bool typable(const st_weather_t *wx, int i) {
    return !wx->kestrel || (i == ST_W_LATITUDE && (wx->by_hand[i] || wx->by_module[i] || !wx->known[i]));
}

static bool signed_value(int i) {
    return i == ST_W_TEMPERATURE || i == ST_W_LATITUDE;
}

/* A value's words, its number as kept or as typed so far; the latitude's sign is its side */
static void value_words(int i, const char *number, char *num, size_t num_len, char *unit, size_t unit_len) {
    static const char *const UNITS[ST_W_N] = {" \xc2\xb0" "C", " hPa", " %", "\xc2\xb0 N"};
    bool south = i == ST_W_LATITUDE && number[0] == '-';
    st_copy(num, num_len, south ? number + 1 : number);
    st_copy(unit, unit_len, south ? "\xc2\xb0 S" : UNITS[i]);
}

/* What the open value shows: what is typed, else the value as it is */
static void open_number(const st_weather_t *wx, int i, char *out, size_t len) {
    if (s_w.field == i && (s_w.typed[0] || s_w.emptied)) {
        st_copy(out, len, s_w.typed);
    } else if (wx->known[i]) {
        snprintf(out, len, i == ST_W_HUMIDITY ? "%.0f" : "%.1f", wx->value[i]);
    } else {
        out[0] = 0;
    }
}

static void limits_words(int i, char *out, size_t len) {
    double min, max;
    st_weather_limits(i, &min, &max);
    if (i == ST_W_LATITUDE) {
        snprintf(out, len, "at most %.0f\xc2\xb0", max);
    } else {
        snprintf(out, len, "%.0f to %.0f", min, max);
    }
}

/* Keeps what is typed; false when it is outside its limits: it stays open and says so */
static bool keep_typed(void) {
    if (s_w.field >= 0 && strpbrk(s_w.typed, "0123456789") && !st_weather_set(s_w.field, atof(s_w.typed))) {
        s_w.refused = true;
        return false;
    }
    if (s_w.field >= 0 && !s_w.typed[0] && s_w.emptied) {
        st_weather_clear(s_w.field);
    }
    s_w.typed[0] = 0;
    s_w.refused = s_w.emptied = false;
    return true;
}

static void value_tap(void *arg) {
    if (keep_typed()) {
        s_w.field = (int)(intptr_t)arg;
        s_w.pad = true;
        s_w.on_span = false;
    }
    st_nav_refresh();
}

static bool pad_wanted(void) {
    return s_w.field >= 0 && s_w.pad && !st_platform_keyboard();
}

static void type_key(uint32_t key) {
    st_weather_t wx = st_platform_weather();
    size_t n = strlen(s_w.typed);
    const char *point = strchr(s_w.typed, '.');
    bool same = true;                                   /* only what is typed changed */
    s_w.refused = false;
    if (key >= '0' && key <= '9') {
        if (n + 1 < sizeof s_w.typed && !(point && point[1])) {     /* to a tenth */
            s_w.typed[n] = (char)key;
            s_w.typed[n + 1] = 0;
        }
    } else if (key == '.') {
        if (s_w.field != ST_W_HUMIDITY && !point && n + 1 < sizeof s_w.typed) {
            s_w.typed[n] = '.';
            s_w.typed[n + 1] = 0;
        }
    } else if (key == '-' && signed_value(s_w.field)) {             /* the other side of zero, typed or as it is */
        char now[8];
        open_number(&wx, s_w.field, now, sizeof now);
        if (now[0] == '-') {
            st_copy(s_w.typed, sizeof s_w.typed, now + 1);
        } else if (strlen(now) + 1 < sizeof s_w.typed) {
            snprintf(s_w.typed, sizeof s_w.typed, "-%.6s", now);
        }
    } else if (st_key_deletes(key)) {
        st_typed_delete(s_w.typed, &s_w.emptied, key);
    } else if (key == LV_KEY_ESC) {                     /* the value as it was */
        s_w.typed[0] = 0;
        s_w.emptied = false;
        s_w.field = -1;
        same = false;
    } else if (key == LV_KEY_ENTER) {                   /* kept, then the next one, and after the last none */
        if (keep_typed()) {
            do {
                s_w.field++;
            } while (s_w.field < ST_W_N && !typable(&wx, s_w.field));
            s_w.field = s_w.field < ST_W_N ? s_w.field : -1;
        }
        same = false;
    }
    if (same && pad_wanted() == s_w.pad_up) {
        st_nav_part_again(s_w.body);
    } else {
        st_nav_refresh();
    }
}

/* The numpad's keys: as the keyboard's, but Cancel also closes it */
static void pad_key(uint32_t key) {
    s_w.pad = key != LV_KEY_ESC;
    type_key(key);
}

/* A value read is not touched: its name over it, no fill (35.18). One typed by hand is a card, the same words in it */
static void value(lv_obj_t *scr, const st_weather_t *wx, int i, int x, int y, int w, bool first) {
    char number[16], num[16], unit[12], name[40];
    open_number(wx, i, number, sizeof number);
    value_words(i, number, num, sizeof num, unit, sizeof unit);
    snprintf(name, sizeof name, "%s%s", NAMES[i], wx->kestrel && wx->by_hand[i] ? " \xe2\x80\xa2 by hand" :
             !wx->by_module[i] ? "" : i == ST_W_LATITUDE ? " \xe2\x80\xa2 GNSS" : " \xe2\x80\xa2 barometer");
    bool typing = s_w.field == i && (s_w.pad_up || st_platform_keyboard());
    if (!typable(wx, i)) {
        char v[32];
        snprintf(v, sizeof v, "%s%s", num[0] ? num : "\xe2\x80\x93", num[0] ? unit : "");
        st_value_box(scr, x, y, w, name, v);
        return;
    }
    char limits[32];
    limits_words(i, limits, sizeof limits);
    lv_obj_t *box = st_input(scr, x, y, w, 96, &(st_input_t){
        .caption = name, .over = true, .value = num, .unit = num[0] || typing ? unit : NULL,
        .hint = typing ? NULL : "\xe2\x80\x93", .refused = typing && s_w.refused ? limits : NULL, .open = typing,
        .kept = !typing || !s_w.typed[0], .held = typing});
    st_on_tap(box, value_tap, (void *)(intptr_t)i);
    st_focus_add(box, first);
    s_values[i] = box;
}

/* All but the numpad; a number typed makes it again (a part) */
static void make_body(lv_obj_t *scr, int arg) {
    (void)arg;
    st_weather_t wx = st_platform_weather();
    int window = st_wind_window();

    /* where it comes from, and the values, each marked where it is typed while the Kestrel gives the rest */
    lv_obj_t *source = st_choice(scr, ST_CONTENT_X, ST_BODY_Y, 208, 96, "Kestrel", wx.kestrel, ST_BODY);
    st_on_tap(source, source_tap, (void *)1);
    st_focus_add(source, false);
    source = st_choice(scr, ST_CONTENT_X + 224, ST_BODY_Y, 208, 96, "By hand", !wx.kestrel, ST_BODY);
    st_on_tap(source, source_tap, NULL);
    st_focus_add(source, false);
    /* the keys start on the open value, else the first one missing, else the wind's window */
    int at = s_w.field;
    for (int i = 0; i < ST_W_N && at < 0 && !s_w.on_span; i++) {
        at = typable(&wx, i) && !wx.known[i] ? i : -1;
    }
    memset(s_values, 0, sizeof s_values);
    int hw = (ST_CONTENT_W - 448 - ST_GAP) / 2;
    const int xs[ST_W_N] = {ST_CONTENT_X + 448, ST_CONTENT_X + 448 + hw + ST_GAP, ST_CONTENT_X,
                            ST_CONTENT_X + THIRD + ST_GAP};
    for (int i = 0; i < ST_W_N; i++) {
        value(scr, &wx, i, xs[i], i < 2 ? ST_BODY_Y : ROW2, i < 2 ? hw : THIRD, i == at);
    }
    char dav[24] = "\xe2\x80\x93";
    if (wx.known[ST_W_TEMPERATURE] && wx.known[ST_W_PRESSURE] && wx.known[ST_W_HUMIDITY]) {
        snprintf(dav, sizeof dav, "%.0f m", st_density_altitude(wx.value[ST_W_TEMPERATURE], wx.value[ST_W_PRESSURE],
                                                               wx.value[ST_W_HUMIDITY]));
    }
    st_value_box(scr, ST_CONTENT_X + 2 * (THIRD + ST_GAP), ROW2, THIRD, "Density altitude", dav);

    /* the wind: where it came from and how strong over ten minutes, the wind in use, the window it is taken over */
    static ST_LARGE st_reading_t readings[640];
    int n = st_platform_wind_readings(readings, 640);
    st_wind_t w = st_platform_wind();
    double from;
    const bool bearing = st_aim_wind_bearing(&w, &from);    /* else the wind was aimed into with no north: its clock */
    st_wind_dial(st_panel(scr, ST_CONTENT_X, ROW3, DIAL, DIAL), readings, n, window, w.known && bearing, from);
    int in_window = 0;
    for (int i = 0; i < n; i++) {
        in_window += readings[i].ago_min < window;
    }
    char name[72], v[40] = "none yet";
    if (wx.kestrel && wx.state[0]) {                    /* why no reading comes; an old one's age */
        char old[24] = "";
        if (wx.age_s >= 60) {
            snprintf(old, sizeof old, ", last read %d min ago", wx.age_s / 60 > 999 ? 999 : wx.age_s / 60);
        }
        snprintf(name, sizeof name, "Wind in use \xe2\x80\xa2 %s%s", wx.state, old);
    } else if (w.readings == 0 && w.known) {
        snprintf(name, sizeof name, "Wind in use \xe2\x80\xa2 as set");     /* typed, or the Kestrel's of before */
    } else {
        snprintf(name, sizeof name, "Wind in use \xe2\x80\xa2 %d reading%s", in_window, in_window == 1 ? "" : "s");
    }
    if (w.known && bearing) {
        snprintf(v, sizeof v, "%.1f / %.1f m/s from %.0f\xc2\xb0", w.speed_ms, w.gust_ms, from);
    } else if (w.known) {
        char clock[8];
        st_clock_words(from, clock, sizeof clock);
        snprintf(v, sizeof v, "%.1f / %.1f m/s from %s", w.speed_ms, w.gust_ms, clock);
    }
    st_value_box(scr, RX, ROW3, RW, name, v);
    st_speed_strip(st_box(scr, RX, ROW3 + 96 + ST_GAP, RW, DIAL - 2 * (96 + ST_GAP)), readings, n, window);
    static const int SPANS[3] = {2, 5, 10};
    int sw = (RW - 2 * ST_GAP) / 3;
    for (int i = 0; i < 3; i++) {
        char t[12];
        snprintf(t, sizeof t, "%d min", SPANS[i]);
        lv_obj_t *c = st_choice(scr, RX + i * (sw + ST_GAP), ROW3 + DIAL - 96, sw, 96, t, SPANS[i] == window, ST_BODY);
        st_on_tap(c, window_tap, (void *)(intptr_t)SPANS[i]);
        st_focus_add(c, at < 0 && SPANS[i] == window);
        s_spans[i] = c;
    }
    if (s_w.pad_up && s_w.field >= 0) {                 /* the numpad's head, drawn after this as a part of its own */
        char number[16], num[16], unit[12];
        open_number(&wx, s_w.field, number, sizeof number);
        value_words(s_w.field, number, num, sizeof num, unit, sizeof unit);
        st_numpad_typed(num, unit, !s_w.typed[0]);
    }
}

static void build(lv_obj_t *scr, int arg) {
    if (!st_nav_again()) {
        s_w.field = -1;
        s_w.typed[0] = 0;
        s_w.emptied = s_w.refused = s_w.pad = s_w.on_span = false;
        st_weather_t wx = st_platform_weather();        /* the keyboard on: the first one missing open to type into */
        for (int i = 0; i < ST_W_N && s_w.field < 0 && st_platform_keyboard(); i++) {
            s_w.field = typable(&wx, i) && !wx.known[i] ? i : -1;
        }
    }
    st_frame(scr, "Weather", ST_FRAME_BACK);
    s_w.pad_up = pad_wanted();
    s_w.body = st_nav_part(scr, make_body, arg);
    if (s_w.pad_up) {
        st_weather_t wx = st_platform_weather();
        char number[16], num[16], unit[12], what[64], limits[32];
        open_number(&wx, s_w.field, number, sizeof number);
        value_words(s_w.field, number, num, sizeof num, unit, sizeof unit);
        limits_words(s_w.field, limits, sizeof limits);
        snprintf(what, sizeof what, "%s%s%s", NAMES[s_w.field], s_w.refused ? " \xe2\x80\xa2 " : "",
                 s_w.refused ? limits : "");
        st_numpad(scr, what, num, unit, s_w.field == ST_W_LATITUDE ? "N / S" : NULL, pad_key);
    }
}

/* The value the keys are on, or -1 */
static int value_under_keys(void) {
    for (int i = 0; i < ST_W_N; i++) {
        if (s_values[i] && st_focus_on() == s_values[i]) {
            return i;
        }
    }
    return -1;
}

static bool key(uint32_t k, int arg) {
    (void)arg;
    static const int SPANS[3] = {2, 5, 10};
    /* a value the keys are on is typed into at once; the arrows and Tab leave the open one, what is typed kept */
    int under = value_under_keys();
    if (s_w.field < 0 && under >= 0 && ((k >= '0' && k <= '9') || k == '.' || k == '-' || k == LV_KEY_DEL ||
                                        k == LV_KEY_ENTER || (under == ST_W_LATITUDE && k < 0x80 && strchr("nNsS", (int)k)))) {
        s_w.field = under;
        st_nav_refresh();                               /* open, and by its page now */
    } else if (s_w.field >= 0 && (k == LV_KEY_UP || k == LV_KEY_DOWN || k == LV_KEY_LEFT || k == LV_KEY_RIGHT ||
                                  k == LV_KEY_NEXT)) {
        if (!keep_typed()) {
            st_nav_refresh();                           /* outside its limits: it stays, and says so */
            return true;
        }
        s_w.field = -1;
        st_nav_refresh();
        return false;
    }
    if (s_w.field >= 0) {
        bool side = s_w.field == ST_W_LATITUDE && (k == 'n' || k == 'N' || k == 's' || k == 'S');
        if (side) {                                     /* the latitude's side by its letter */
            st_weather_t wx = st_platform_weather();
            char now[8];
            open_number(&wx, s_w.field, now, sizeof now);
            if ((now[0] == '-') != (k == 's' || k == 'S')) {
                type_key('-');
            }
            return true;
        }
        if (st_number_types(k) || k == '-' || k == LV_KEY_ENTER ||
            k == LV_KEY_ESC) {
            type_key(k);
            return true;
        }
    }
    bool on_span = false;
    for (int i = 0; i < 3; i++) {
        on_span |= st_focus_on() == s_spans[i];
    }
    if (!on_span || (k != LV_KEY_LEFT && k != LV_KEY_RIGHT)) {
        return false;
    }
    int at = st_wind_window() == 2 ? 0 : st_wind_window() == 5 ? 1 : 2;
    at = k == LV_KEY_LEFT ? (at > 0 ? at - 1 : 0) : (at < 2 ? at + 1 : 2);
    set_window(SPANS[at]);
    return true;
}

const st_page_t st_page_weather = {.name = "weather", .build = build, .key = key};
