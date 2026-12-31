/*
 * What the status corner opens, from any page: Wi-Fi, Bluetooth, the Kestrel and the GNSS module's receiver, where there
 * is one, each switched, and what the unit's power button does, restart and switch off. The Tab5's own button is its power chip's alone: a press never reaches the
 * station, so the corner is the button.
 */
#include <stdio.h>
#include <string.h>

#include "st_frame.h"
#include "st_kit.h"
#include "st_nav.h"
#include "st_platform.h"
#include "st_views.h"

#define PAD 16
#define ROW_H 96
#define ROW_W (ST_SHEET_W - 2 * PAD)
#define BUTTON_W ((ROW_W - 2 * PAD) / 3)
#define LOOK_MS 500

enum { WIFI, BLUETOOTH, KESTREL, GNSS, ROWS, CLOSE = ROWS, RESTART, SWITCH_OFF, PLACES };

static struct {
    lv_obj_t *body;                             /* on the sheet: made again when what it shows changes */
    lv_obj_t *place[PLACES];
    int at;                                     /* the keys' place; -1 until a key moves it */
    uint32_t shown;
} s;

typedef struct {
    bool on;
    char sub[64];
} state_t;

/* The receiver's row is last, and there with its module only */
static int rows(void) {
    return st_platform_gnss().fitted ? ROWS : GNSS;
}

static void read(state_t now[ROWS]) {
    const st_wifi_t wifi = st_platform_wifi();
    const st_weather_t air = st_platform_weather();
    const bool bluetooth = st_platform_bluetooth();
    now[WIFI].on = wifi.on;
    st_copy(now[WIFI].sub, sizeof now[WIFI].sub, strcmp(wifi.state, "connected") == 0 ? wifi.name : wifi.state);
    now[BLUETOOTH].on = bluetooth;
    st_copy(now[BLUETOOTH].sub, sizeof now[BLUETOOTH].sub, "the rifle and the Kestrel");
    now[KESTREL].on = bluetooth && air.kestrel && st_platform_kestrel_wanted();
    const st_link_t link = st_platform_link(ST_LINK_KESTREL);
    st_copy(now[KESTREL].sub, sizeof now[KESTREL].sub,
            !bluetooth ? "Bluetooth is off" : !air.kestrel ? "the weather is set by hand" :
            !st_platform_kestrel_wanted() ? "let go: the weather as last read" :
            link != ST_LINK_OFF ? air.device : air.state);
    now[GNSS].on = st_platform_gnss().on;
    st_gnss_line(now[GNSS].sub, sizeof now[GNSS].sub);
}

static uint32_t hash_of(const state_t now[ROWS]) {
    uint32_t h = 0;
    for (int i = 0; i < ROWS; i++) {
        h = st_words_hash(h * 2 + now[i].on, now[i].sub);
    }
    return h;
}

static void make(void);

static void switch_off(void *arg) {
    (void)arg;
    st_platform_switch_off(ST_OFF_MENU);
}

static void press(void *arg) {
    state_t now[ROWS];
    read(now);
    switch ((int)(intptr_t)arg) {
    case WIFI:
        st_platform_wifi_on(!now[WIFI].on);
        break;
    case BLUETOOTH:
        st_platform_set_bluetooth(!now[BLUETOOTH].on);
        break;
    case KESTREL:
        if (!st_platform_bluetooth()) {
            return;                             /* its row says why */
        }
        if (!now[KESTREL].on && !st_platform_weather().kestrel) {
            st_platform_set_weather_source(true);
        }
        st_platform_set_kestrel_wanted(!now[KESTREL].on);
        break;
    case GNSS:
        st_platform_set_gnss(!now[GNSS].on);
        break;
    case RESTART:
        st_platform_restart();
        return;
    case SWITCH_OFF:
        st_sheet_close();
        st_ask("Switch off?", NULL, "Switch off", switch_off, NULL);
        return;
    default:
        st_sheet_close();
        return;
    }
    make();
}

static void ring(void) {
    for (int i = 0; i < PLACES; i++) {
        if (s.place[i]) {
            lv_obj_set_style_outline_width(s.place[i], i == s.at ? 4 : 0, 0);
        }
    }
}

static void make(void) {
    static const char *const NAMES[ROWS] = {"Wi-Fi", "Bluetooth", "Kestrel", "GNSS"};
    static const char *const BUTTONS[] = {"Close", "Restart", "Switch off"};
    state_t now[ROWS];
    read(now);
    s.shown = hash_of(now);
    st_empty(s.body);
    memset(s.place, 0, sizeof s.place);
    const int n = rows();
    for (int i = 0; i < PLACES; i++) {
        lv_obj_t *o;
        if (i >= n && i < ROWS) {
            continue;
        }
        if (i < ROWS) {
            o = st_switch_row(s.body, PAD, PAD + i * (ROW_H + PAD), ROW_W, NAMES[i], now[i].sub, now[i].on);
        } else {
            const bool red = i == SWITCH_OFF;
            o = st_card(s.body, PAD + (i - ROWS) * (BUTTON_W + PAD), PAD + n * (ROW_H + PAD), BUTTON_W, ROW_H,
                        red ? st_c->danger : st_c->card, true);
            st_centred(o, BUTTONS[i - ROWS], ST_BODY, red ? st_c->on : st_c->ink, NULL, st_c->ink, ST_CAP);
        }
        lv_obj_set_style_outline_pad(o, 4, 0);
        lv_obj_set_style_outline_color(o, st_c->accent, 0);
        lv_obj_set_style_outline_opa(o, LV_OPA_COVER, 0);
        st_on_tap(o, press, (void *)(intptr_t)i);
        s.place[i] = o;
    }
    ring();
}

static void look(lv_timer_t *t) {
    (void)t;
    state_t now[ROWS];
    read(now);
    if (hash_of(now) != s.shown) {
        make();
    }
}

static void step(int way) {
    do {
        s.at = (s.at + PLACES + way) % PLACES;
    } while (!s.place[s.at]);
    ring();
}

static void key(uint32_t k) {
    if (k == LV_KEY_ESC || k == LV_KEY_BACKSPACE) {
        st_sheet_close();
    } else if (k == LV_KEY_ENTER && s.at >= 0) {
        press((void *)(intptr_t)s.at);
    } else if (k == LV_KEY_UP || k == LV_KEY_LEFT || k == LV_KEY_PREV) {
        s.at = s.at < 0 ? 1 : s.at;
        step(-1);
    } else if (k == LV_KEY_DOWN || k == LV_KEY_RIGHT || k == LV_KEY_NEXT || k == LV_KEY_ENTER) {
        step(1);                                    /* the first key shows where the focus is */
    }
}

void st_corner_open(void) {
    const int h = PAD + (rows() + 1) * (ROW_H + PAD);
    lv_obj_t *sheet = st_sheet(h, key);
    s.body = st_box(sheet, 0, 0, ST_SHEET_W, h);
    s.at = -1;
    make();
    st_timer(s.body, look, LOOK_MS, NULL);
}
