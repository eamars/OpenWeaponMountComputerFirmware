/*
 * Settings (35.12), in 35.18's frame: the station's own settings, a group a row, the open group beside the list. Of
 * the proposal only the Skin row is approved (2026-12-20); the station's housekeeping groups (Sound, Power, Motion
 * sensor, This station, The card) are built to the proposal's form for the owner to try on a Tab5; Wi-Fi is 35.25's
 * (st_wifi_page.c). A setting is changed where it is, a tap at a time, and kept at once; only Switch off asks first.
 * The links come with them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_backdrop.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_nav.h"
#include "st_platform.h"
#include "st_views.h"

static const char *const SKIN_KEYS[ST_SKINS] = {"standard", "claude", "deepseek"};
static const char *const SKIN_NAMES[ST_SKINS] = {"Standard", "Claude", "DeepSeek"};

enum { G_SCREEN, G_NETWORK, G_SOUND, G_POWER, G_MOTION, G_STATION, G_CARD, G_APPS, G_COUNT };
static const char *const GROUPS[G_COUNT] = {"Screen", "Wi-Fi", "Sound", "Power", "Motion sensor",
                                            "This station", "The card", "Applications"};
static int s_open = G_SCREEN;

static int setting_int(const char *name, int otherwise) {
    char v[16];
    return st_platform_setting(name, v, sizeof v) ? atoi(v) : otherwise;
}

/* The next of a set of steps, after the one set (the first when it is none of them) */
static int next_of(const int *steps, int n, int now) {
    for (int i = 0; i < n; i++) {
        if (steps[i] == now) {
            return steps[(i + 1) % n];
        }
    }
    return steps[0];
}

/* ---- the groups' taps ------------------------------------------------------------------------------------------- */

static void next_skin(void *arg) {
    (void)arg;
    const char *next = SKIN_KEYS[(st_theme_skin() + 1) % ST_SKINS];
    st_platform_set_setting("skin", next);
    st_theme_use(next);
    st_backdrop_make();
    st_nav_refresh();
}

static const int BRIGHT[] = {20, 40, 60, 80, 100};
static void next_brightness(void *arg) {
    (void)arg;
    st_platform_set_brightness(next_of(BRIGHT, 5, setting_int("brightness", 80)));
    st_nav_refresh();
}

static const int SLEEP_MIN[] = {0, 2, 5, 10};
static void next_sleep(void *arg) {
    (void)arg;
    char v[8];
    snprintf(v, sizeof v, "%d", next_of(SLEEP_MIN, 4, setting_int("sleep_min", 5)));
    st_platform_set_setting("sleep_min", v);
    st_nav_refresh();
}

static const int VOLUME[] = {0, 25, 50, 75, 100};
static void next_volume(void *arg) {
    (void)arg;
    st_platform_set_volume(next_of(VOLUME, 5, setting_int("volume", 50)));
    st_platform_beep(2000, 150);                    /* heard at the new volume */
    st_nav_refresh();
}

static void next_charge(void *arg) {
    (void)arg;
    st_platform_set_fast_charge(!st_platform_power().fast_charge);
    st_nav_refresh();
}

static void next_usb(void *arg) {
    (void)arg;
    st_platform_set_usb_out(!st_platform_power().usb_out);
    st_nav_refresh();
}

static void switch_off(void *arg) {
    (void)arg;
    st_platform_switch_off();
}

static void switch_off_tap(void *arg) {
    (void)arg;
    st_ask("Switch the station off?", "It starts again with its power button. Everything is kept.", "Switch off",
           switch_off, NULL);
}

/* The update row's tap: what the state offers next */
static void update_tap(void *arg) {
    (void)arg;
    st_update_t u = st_platform_update();
    if (strcmp(u.state, "offered") == 0) {
        st_platform_update_install();
    } else if (strcmp(u.state, "installed") == 0) {
        st_platform_restart();
    } else if (strcmp(u.state, "installing") != 0 && strcmp(u.state, "checking") != 0) {
        st_platform_update_check();
    }
    st_nav_refresh();
}

static void calibrate_tap(void *arg) {
    (void)arg;
    st_platform_motion_calibrate();
    st_nav_refresh();
}

static void open_tap(void *arg) {
    s_open = (int)(intptr_t)arg;
    st_wifi_opened();
    st_nav_refresh();
}

/* ---- the page --------------------------------------------------------------------------------------------------- */

/* What a group holds now, under its name in the list */
static void group_line(int g, char *out, size_t len) {
    st_power_t p;
    char from[24];
    double free_gb, total_gb;
    switch (g) {
    case G_SCREEN:
        snprintf(out, len, "%s \xe2\x80\xa2 %d%%", SKIN_NAMES[st_theme_skin()], setting_int("brightness", 80));
        break;
    case G_NETWORK: {
        st_wifi_t w = st_platform_wifi();
        snprintf(out, len, "%s", strcmp(w.state, "connected") == 0 && w.name[0] ? w.name : w.state);
        break;
    }
    case G_SOUND:
        snprintf(out, len, setting_int("volume", 50) ? "volume %d%%" : "silent", setting_int("volume", 50));
        break;
    case G_POWER:
        p = st_platform_power();
        if (p.known) {
            snprintf(out, len, "%d%%%s", p.percent, p.charging ? " \xe2\x80\xa2 charging" : "");
        } else {
            snprintf(out, len, "battery not read");
        }
        break;
    case G_MOTION:
        st_platform_motion_source(from);
        snprintf(out, len, from[0] ? "from %s" : "no sensor", from);
        break;
    case G_STATION: {
        st_update_t u = st_platform_update();
        char ver[40];
        st_platform_version(ver);
        if (strcmp(u.state, "offered") == 0) {
            snprintf(out, len, "%s found", u.version);
        } else {
            const bool newest = strcmp(u.state, "none") == 0;
            snprintf(out, len, "%.30s%s", ver, newest ? " \xe2\x80\xa2 up to date" : "");
        }
        break;
    }
    case G_APPS:
        snprintf(out, len, "%d on the card", st_platform_apps(NULL, 0));
        break;
    default:
        if (st_platform_card_space(&free_gb, &total_gb)) {
            snprintf(out, len, "%.1f GB free", free_gb);
        } else {
            snprintf(out, len, "no card");
        }
        break;
    }
}

#define ROW_Y(i) (ST_BODY_Y + (i) * (96 + ST_GAP))

static void field(lv_obj_t *scr, int i, const char *caption, const char *value, const char *sub,
                  void (*tap)(void *arg), bool first) {
    lv_obj_t *r = st_field_row(scr, ST_DETAIL_X, ROW_Y(i), ST_DETAIL_W, 96, caption, value, sub);
    st_on_tap(r, tap, NULL);
    st_focus_add(r, first);
}

/* On or off: a tap anywhere on its row */
static void on_off(lv_obj_t *scr, int i, const char *words, const char *sub, bool on, void (*tap)(void *arg)) {
    lv_obj_t *r = st_switch_row(scr, ST_DETAIL_X, ROW_Y(i), ST_DETAIL_W, words, sub, on);
    st_on_tap(r, tap, NULL);
    st_focus_add(r, false);
}

/* Read, not touched: its name over it, and after the name where it is from, or more of it */
static void value(lv_obj_t *scr, int i, const char *caption, const char *words, const char *mark) {
    char name[96];
    snprintf(name, sizeof name, "%s%s%s", caption, mark ? " \xe2\x80\xa2 " : "", mark ? mark : "");
    st_value_box(scr, ST_DETAIL_X, ROW_Y(i), ST_DETAIL_W, name, words);
}

static void build_screen(lv_obj_t *scr) {
    char b[16], s[16];
    snprintf(b, sizeof b, "%d%%", setting_int("brightness", 80));
    int sleep_min = setting_int("sleep_min", 5);
    snprintf(s, sizeof s, sleep_min ? "%d min" : "never", sleep_min);
    field(scr, 0, "Skin", SKIN_NAMES[st_theme_skin()], NULL, next_skin, true);
    field(scr, 1, "Brightness", b, NULL, next_brightness, false);
    field(scr, 2, "Sleep after", s, "untouched; a touch wakes it", next_sleep, false);
}

/* Where the update stands, in the row's second line, and what a tap does next */
static void update_line(const st_update_t *u, char *out, size_t len) {
    if (strcmp(u->state, "waiting") == 0) {
        snprintf(out, len, "waiting for Wi-Fi");
    } else if (strcmp(u->state, "checking") == 0) {
        snprintf(out, len, "checking" ST_DOTS);
    } else if (strcmp(u->state, "none") == 0) {
        snprintf(out, len, "up to date \xe2\x80\xa2 tap to check again");
    } else if (strcmp(u->state, "no answer") == 0) {
        snprintf(out, len, "no answer \xe2\x80\xa2 tap to try again");
    } else if (strcmp(u->state, "offered") == 0) {
        snprintf(out, len, "%s%s found \xe2\x80\xa2 tap to install", u->critical ? "important: " : "", u->version);
    } else if (strcmp(u->state, "installing") == 0 && u->size > 0) {
        snprintf(out, len, "%s %d%%", u->step, (int)((long long)u->read * 100 / u->size));
    } else if (strcmp(u->state, "installing") == 0) {
        snprintf(out, len, "%s", u->step);
    } else if (strcmp(u->state, "installed") == 0) {
        snprintf(out, len, "%s installed \xe2\x80\xa2 tap to restart", u->version);
    } else if (strcmp(u->state, "failed") == 0) {
        snprintf(out, len, "failed: %s \xe2\x80\xa2 tap to check again", u->error);
    } else {
        snprintf(out, len, "tap to check");
    }
}

static void build_sound(lv_obj_t *scr) {
    char v[16];
    int vol = setting_int("volume", 50);
    snprintf(v, sizeof v, vol ? "%d%%" : "off", vol);
    field(scr, 0, "Volume", v, "a beep at each change", next_volume, true);
}

static void build_power(lv_obj_t *scr) {
    st_power_t p = st_platform_power();
    char v[24], mark[48];
    if (p.known) {
        snprintf(v, sizeof v, "%d%%", p.percent);
        snprintf(mark, sizeof mark, "%.2f V \xe2\x80\xa2 %s %.2f A", p.pack_mv / 1000.0,
                 p.charging ? "charging" : p.current_ma < -10 ? "using" : "idle", abs(p.current_ma) / 1000.0);
    }
    value(scr, 0, "Battery", p.known ? v : "not read", p.known ? mark : NULL);
    field(scr, 1, "Charge at", p.fast_charge ? "1 A" : "0.5 A", "from the USB-C port", next_charge, true);
    on_off(scr, 2, "USB-A power", "for the keyboard", p.usb_out, next_usb);
    st_on_tap(st_action(scr, 0, 1, "Switch off", NULL, false), switch_off_tap, NULL);
}

static void build_motion(lv_obj_t *scr) {
    char from[24], incl[24], yaw[24];
    st_platform_motion_source(from);
    st_attitude_t a = st_platform_attitude();
    snprintf(incl, sizeof incl, "%+.1f\xc2\xb0", a.inclination_deg);
    snprintf(yaw, sizeof yaw, "%.0f\xc2\xb0", a.yaw_deg);
    value(scr, 0, "From", from[0] ? from : "none", NULL);
    value(scr, 1, "Its back's inclination", a.known ? incl : "\xe2\x80\x94", NULL);
    value(scr, 2, "Turned since it started", a.known ? yaw : "\xe2\x80\x94", "clockwise");
    if (from[0]) {
        st_on_tap(st_action(scr, 0, 1, "Calibrate", "held still, 2 s", false), calibrate_tap, NULL);
    }
}

static void build_station(lv_obj_t *scr) {
    char date[11], clock[8], from[16], when[32], ver[40], mark[32];
    st_platform_date(date);
    st_platform_clock(clock);
    st_platform_time_source(from);
    snprintf(when, sizeof when, "%s %s", date, clock);
    snprintf(mark, sizeof mark, "from %s", from);
    st_platform_version(ver);
    value(scr, 0, "Date and time", date[0] ? when : "not set", date[0] && from[0] ? mark : NULL);
    st_update_t u = st_platform_update();
    char line[80], host[48];
    update_line(&u, line, sizeof line);
    field(scr, 1, "Firmware", ver, line, update_tap, true);
    snprintf(host, sizeof host, "%s.local", st_platform_wifi().host);
    value(scr, 2, "Its name on the network", host, NULL);
}

static void build_card(lv_obj_t *scr) {
    double free_gb, total_gb;
    char v[32];
    if (st_platform_card_space(&free_gb, &total_gb)) {
        snprintf(v, sizeof v, "%.1f of %.1f GB", free_gb, total_gb);
        value(scr, 0, "Free", v, NULL);
    } else {
        value(scr, 0, "Card", "none", "a FAT32 microSD card in its slot");
    }
}

static void open_apps_tap(void *arg) {
    (void)arg;
    st_platform_open_apps();
}

/* The station is one of the applications the Tab5 can run; the others are picked in the loader's list (35.24) */
static void build_apps(lv_obj_t *scr) {
    char names[160];
    const int n = st_platform_apps(names, sizeof names);
    st_value_box(scr, ST_DETAIL_X, ROW_Y(0), ST_DETAIL_W, "In use", "Planning station");
    st_value_box(scr, ST_DETAIL_X, ROW_Y(1), ST_DETAIL_W, "On the card", n > 0 ? names : "None");
    st_text(scr, ST_DETAIL_X + 20, ST_BODY_Y + 240, ST_DETAIL_W - 40,
            "The station closes, and the list of applications opens in its place.", ST_CAP, st_c->caption,
            LV_TEXT_ALIGN_LEFT, 0);
    st_on_tap(st_action(scr, 0, 1, "Open the list", NULL, false), open_apps_tap, NULL);
}

/* What the open group is made again for: Power and the motion sensor change as they are read, each second; the update
 * and Wi-Fi when what they show does */
static uint32_t settings_now(void) {
    if (s_open == G_POWER || s_open == G_MOTION) {
        return lv_tick_get() / 1000;
    }
    if (s_open == G_NETWORK) {
        return st_wifi_now();
    }
    if (s_open == G_STATION) {
        st_update_t u = st_platform_update();
        char line[80];
        update_line(&u, line, sizeof line);
        return st_words_hash(0, line);
    }
    return 0;
}

static void build_settings(lv_obj_t *scr, int arg) {
    (void)arg;
    if (!st_nav_again()) {
        st_wifi_opened();
    }
    st_nav_watch(scr, settings_now, 250);
    st_frame(scr, "Settings", ST_FRAME_BACK | (s_open == G_NETWORK && strcmp(st_platform_wifi().state, "connected") == 0 ?
                                               ST_FRAME_WIFI : 0));
    lv_obj_t *list = st_list(scr, ST_BODY_Y, st_list_foot(2));     /* two actions at most, right of it */
    lv_obj_t *open_row = NULL;
    const int groups = st_platform_apps(NULL, 0) < 0 ? G_APPS : G_COUNT;       /* the last only with a loader to open */
    for (int g = 0; g < groups; g++) {
        char line[48];
        group_line(g, line, sizeof line);
        lv_obj_t *r = st_list_row(list, g, GROUPS[g], line, false, g == s_open);
        st_on_tap(r, open_tap, (void *)(intptr_t)g);
        open_row = g == s_open ? r : open_row;
    }
    st_nav_list(list, open_row);
    switch (s_open) {
    case G_SCREEN: build_screen(scr); break;
    case G_NETWORK: st_wifi_group(scr); break;
    case G_SOUND: build_sound(scr); break;
    case G_POWER: build_power(scr); break;
    case G_MOTION: build_motion(scr); break;
    case G_STATION: build_station(scr); break;
    case G_APPS: build_apps(scr); break;
    default: build_card(scr); break;
    }
}

const st_page_t st_page_settings = {.name = "settings", .build = build_settings};
