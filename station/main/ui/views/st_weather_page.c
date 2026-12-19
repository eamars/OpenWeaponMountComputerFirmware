/*
 * 35.4 Weather and wind: where the weather comes from, its values, and the wind of the last ten minutes, from which
 * the wind in use is taken.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_kit.h"
#include "st_pictures.h"
#include "st_platform.h"
#include "st_views.h"
#include "st_weather.h"

#define SPAN_W 344
#define DIAL 288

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

/* A value of the weather: its caption left, the value right, marked only where its source differs from the page's */
static void value_row(lv_obj_t *scr, int x, int y, int w, const char *caption, const char *value, const char *mark) {
    lv_obj_t *r = st_card(scr, x, y, w, 96, st_c->card, true);
    lv_obj_align(st_line(r, caption, ST_CAP, st_c->caption, 0), LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_t *right = lv_obj_create(r);
    lv_obj_remove_style_all(right);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_clickable(right, false);
    lv_obj_set_event_bubble(right, true);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    st_line(right, value, 32, st_c->ink, 0);
    if (mark) {
        st_line(right, mark, ST_CAP, st_c->caption, 0);
    }
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -20, 0);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    st_rail(scr, ST_PART_WEATHER);
    st_weather_t wx = st_platform_weather();
    int window = window_min();

    char sub[80];
    if (!wx.kestrel) {
        snprintf(sub, sizeof sub, "By hand");
    } else if (wx.meter) {
        snprintf(sub, sizeof sub, "Wind: a meter, each second \xe2\x80\xa2 the rest: Kestrel");
    } else if (wx.age_s >= 0) {
        snprintf(sub, sizeof sub, "From the %s \xe2\x80\xa2 %d s ago", wx.device, wx.age_s);
    } else {
        snprintf(sub, sizeof sub, "From the %s \xe2\x80\xa2 no reading yet", wx.device);
    }
    st_page_title(scr, ST_X0, ST_EDGE, 560, "Weather", sub, 32);
    int cw = 236;
    lv_obj_t *k = st_choice(scr, ST_X0 + ST_CW - 2 * cw - ST_GAP, ST_EDGE, cw, 96, "Kestrel", wx.kestrel, ST_BODY);
    lv_obj_t *h = st_choice(scr, ST_X0 + ST_CW - cw, ST_EDGE, cw, 96, "By hand", !wx.kestrel, ST_BODY);
    st_on_tap(k, source_tap, (void *)1);
    st_on_tap(h, source_tap, NULL);

    /* the values, each marked only where it is typed while the Kestrel gives the rest */
    static const char *const CAPS[ST_W_N] = {"Temperature", "Pressure", "Humidity", "Latitude"};
    int vw = (ST_CW - 2 * ST_GAP) / 3;
    for (int i = 0; i < ST_W_N; i++) {
        char v[24] = "\xe2\x80\x93";
        if (wx.known[i]) {
            double x = wx.value[i];
            switch (i) {
            case ST_W_TEMPERATURE: snprintf(v, sizeof v, "%.1f \xc2\xb0" "C", x); break;
            case ST_W_PRESSURE: snprintf(v, sizeof v, "%.1f hPa", x); break;
            case ST_W_HUMIDITY: snprintf(v, sizeof v, "%.0f %%", x); break;
            default: snprintf(v, sizeof v, "%.1f\xc2\xb0 %s", x < 0 ? -x : x, x < 0 ? "S" : "N"); break;
            }
        }
        value_row(scr, ST_X0 + (i % 3) * (vw + ST_GAP), 128 + (i / 3) * (96 + ST_GAP), vw, CAPS[i], v,
                  wx.kestrel && wx.by_hand[i] ? "by hand" : NULL);
    }
    lv_obj_t *da = st_stacked(st_box(scr, ST_X0 + vw + ST_GAP, 240, 2 * vw + ST_GAP, 96), 20);
    st_line(da, "Density altitude", ST_CAP, st_c->caption, 0);
    char dav[24] = "\xe2\x80\x93";
    if (wx.known[ST_W_TEMPERATURE] && wx.known[ST_W_PRESSURE] && wx.known[ST_W_HUMIDITY]) {
        snprintf(dav, sizeof dav, "%.0f m", st_density_altitude(wx.value[ST_W_TEMPERATURE], wx.value[ST_W_PRESSURE],
                                                               wx.value[ST_W_HUMIDITY]));
    }
    st_line(da, dav, 32, st_c->ink, 0);

    /* the wind: where it came from, how strong over ten minutes, and the wind in use */
    static st_reading_t readings[640];
    int n = st_platform_wind_readings(readings, 640);
    st_wind_t w = st_platform_wind();
    st_wind_dial(st_panel(scr, ST_X0, 352, DIAL, DIAL), readings, n, window, w.known, w.from_deg);
    int sw = ST_CW - DIAL - SPAN_W - 2 * ST_GAP;
    lv_obj_t *strip = st_box(scr, ST_X0 + DIAL + ST_GAP, 352, sw, DIAL);
    lv_obj_t *cap = st_line(strip, wx.meter ? "m/s, every second" : "m/s, each reading", ST_CAP, st_c->caption, 0);
    lv_obj_set_pos(cap, 16, 10);
    lv_obj_t *chart = st_box(strip, 0, 44, sw, DIAL - 44);
    st_speed_strip(chart, readings, n, window);

    int sx = ST_X0 + ST_CW - SPAN_W, in_window = 0;
    for (int i = 0; i < n; i++) {
        in_window += readings[i].ago_min < window;
    }
    lv_obj_t *use = st_box(scr, sx, 352, SPAN_W, 176);
    lv_obj_t *uc = st_stacked(use, 20);
    lv_obj_set_style_pad_row(uc, 4, 0);
    st_line(uc, "Wind in use", ST_CAP, st_c->caption, 0);
    if (w.known) {
        char a[32], b[24], c[40];
        snprintf(a, sizeof a, "%.1f / %.1f m/s", w.speed_ms, w.gust_ms);
        snprintf(b, sizeof b, "from %.0f\xc2\xb0", w.from_deg);
        snprintf(c, sizeof c, "average of %d reading%s", in_window, in_window == 1 ? "" : "s");
        st_line(uc, a, ST_VALUE, st_c->ink, 0);
        st_line(uc, b, ST_BODY, st_c->ink, 0);
        st_line(uc, c, ST_CAP, st_c->caption, 0);
    } else {
        st_line(uc, "none yet", ST_BODY, st_c->ink, 0);
    }
    static const int SPANS[3] = {2, 5, 10};
    for (int i = 0; i < 3; i++) {
        char t[12];
        snprintf(t, sizeof t, "%d min", SPANS[i]);
        lv_obj_t *c = st_choice(scr, sx + i * (104 + 16), 544, 104, 96, t, SPANS[i] == window, ST_CAP);
        st_on_tap(c, window_tap, (void *)(intptr_t)SPANS[i]);
        st_focus_add(c, SPANS[i] == window);
    }
    const char *keys[] = {"\xe2\x86\x90 \xe2\x86\x92", "2, 5 or 10 min", "Tab", "the next part", "M", "the match", NULL};
    st_key_strip(scr, keys);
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

const st_page_t st_page_weather = {.name = "weather", .part = ST_PART_WEATHER, .build = build, .key = key};
