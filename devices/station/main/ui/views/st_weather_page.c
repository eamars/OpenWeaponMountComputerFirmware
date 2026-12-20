/*
 * 35.4 Weather and wind, in 35.18's frame: where the weather comes from, its values, and the wind of the last ten
 * minutes, from which the wind in use is taken over the window picked.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_frame.h"
#include "st_kit.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"
#include "st_weather.h"

#define THIRD ((ST_CONTENT_W - 2 * ST_GAP) / 3)
#define ROW2 (ST_BODY_Y + 96 + ST_GAP)
#define ROW3 (ROW2 + 96 + ST_GAP)
#define DIAL (ST_BODY_Y + ST_BODY_H - ROW3)           /* the wind's dial, square to the body's foot */
#define RX (ST_CONTENT_X + DIAL + ST_GAP)
#define RW (ST_CONTENT_W - DIAL - ST_GAP)

static int window_min(void) {
    char v[8];
    int m = st_platform_setting("wind_window", v, sizeof v) ? atoi(v) : 2;
    return m == 5 || m == 10 ? m : 2;
}

static void set_window(int m) {
    char v[8];
    snprintf(v, sizeof v, "%d", m);
    st_platform_set_setting("wind_window", v);
    st_nav_refresh();
}

static void window_tap(void *arg) {
    set_window((int)(intptr_t)arg);
}

static void source_tap(void *arg) {
    st_platform_set_weather_source(arg != NULL);
    st_nav_refresh();
}

/* A value read, not touched: its name over it, no fill (35.18) */
static void value_box(lv_obj_t *scr, int x, int y, int w, const char *name, const char *value) {
    lv_obj_t *col = st_stacked(st_box(scr, x, y, w, 96), 20);
    lv_obj_set_style_pad_row(col, 2, 0);
    st_line(col, name, ST_CAP, st_c->caption, w - 40);
    st_line(col, value, ST_VALUE, st_c->ink, w - 40);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_frame(scr, "Weather", ST_FRAME_BACK);
    st_weather_t wx = st_platform_weather();
    int window = window_min();

    /* where it comes from, and the values, each marked where it is typed while the Kestrel gives the rest */
    st_on_tap(st_choice(scr, ST_CONTENT_X, ST_BODY_Y, 208, 96, "Kestrel", wx.kestrel, ST_BODY), source_tap, (void *)1);
    st_on_tap(st_choice(scr, ST_CONTENT_X + 224, ST_BODY_Y, 208, 96, "By hand", !wx.kestrel, ST_BODY), source_tap,
              NULL);
    static const char *const NAMES[ST_W_N] = {"Temperature", "Pressure", "Humidity", "Latitude"};
    int hw = (ST_CONTENT_W - 448 - ST_GAP) / 2;
    const int xs[ST_W_N] = {ST_CONTENT_X + 448, ST_CONTENT_X + 448 + hw + ST_GAP, ST_CONTENT_X,
                            ST_CONTENT_X + THIRD + ST_GAP};
    for (int i = 0; i < ST_W_N; i++) {
        char v[24] = "\xe2\x80\x93", name[40];
        if (wx.known[i]) {
            double x = wx.value[i];
            switch (i) {
            case ST_W_TEMPERATURE: snprintf(v, sizeof v, "%.1f \xc2\xb0" "C", x); break;
            case ST_W_PRESSURE: snprintf(v, sizeof v, "%.1f hPa", x); break;
            case ST_W_HUMIDITY: snprintf(v, sizeof v, "%.0f %%", x); break;
            default: snprintf(v, sizeof v, "%.1f\xc2\xb0 %s", x < 0 ? -x : x, x < 0 ? "S" : "N"); break;
            }
        }
        snprintf(name, sizeof name, "%s%s", NAMES[i], wx.kestrel && wx.by_hand[i] ? " \xe2\x80\xa2 by hand" : "");
        value_box(scr, xs[i], i < 2 ? ST_BODY_Y : ROW2, i < 2 ? hw : THIRD, name, v);
    }
    char dav[24] = "\xe2\x80\x93";
    if (wx.known[ST_W_TEMPERATURE] && wx.known[ST_W_PRESSURE] && wx.known[ST_W_HUMIDITY]) {
        snprintf(dav, sizeof dav, "%.0f m", st_density_altitude(wx.value[ST_W_TEMPERATURE], wx.value[ST_W_PRESSURE],
                                                               wx.value[ST_W_HUMIDITY]));
    }
    value_box(scr, ST_CONTENT_X + 2 * (THIRD + ST_GAP), ROW2, THIRD, "Density altitude", dav);

    /* the wind: where it came from and how strong over ten minutes, the wind in use, the window it is taken over */
    static st_reading_t readings[640];
    int n = st_platform_wind_readings(readings, 640);
    st_wind_t w = st_platform_wind();
    st_wind_dial(st_panel(scr, ST_CONTENT_X, ROW3, DIAL, DIAL), readings, n, window, w.known, w.from_deg);
    int in_window = 0;
    for (int i = 0; i < n; i++) {
        in_window += readings[i].ago_min < window;
    }
    char name[40], v[40] = "none yet";
    snprintf(name, sizeof name, "Wind in use \xe2\x80\xa2 %d reading%s", in_window, in_window == 1 ? "" : "s");
    if (w.known) {
        snprintf(v, sizeof v, "%.1f / %.1f m/s from %.0f\xc2\xb0", w.speed_ms, w.gust_ms, w.from_deg);
    }
    value_box(scr, RX, ROW3, RW, name, v);
    st_speed_strip(st_box(scr, RX, ROW3 + 96 + ST_GAP, RW, DIAL - 2 * (96 + ST_GAP)), readings, n, window);
    static const int SPANS[3] = {2, 5, 10};
    int sw = (RW - 2 * ST_GAP) / 3;
    for (int i = 0; i < 3; i++) {
        char t[12];
        snprintf(t, sizeof t, "%d min", SPANS[i]);
        lv_obj_t *c = st_choice(scr, RX + i * (sw + ST_GAP), ROW3 + DIAL - 96, sw, 96, t, SPANS[i] == window, ST_BODY);
        st_on_tap(c, window_tap, (void *)(intptr_t)SPANS[i]);
        st_focus_add(c, SPANS[i] == window);
    }
}

static bool key(uint32_t k, int arg) {
    (void)arg;
    static const int SPANS[3] = {2, 5, 10};
    if (k != LV_KEY_LEFT && k != LV_KEY_RIGHT) {
        return false;
    }
    int at = window_min() == 2 ? 0 : window_min() == 5 ? 1 : 2;
    at = k == LV_KEY_LEFT ? (at > 0 ? at - 1 : 0) : (at < 2 ? at + 1 : 2);
    set_window(SPANS[at]);
    return true;
}

const st_page_t st_page_weather = {.name = "weather", .build = build, .key = key};
