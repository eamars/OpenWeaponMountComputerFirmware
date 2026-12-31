/*
 * Settings (35.12), in 35.18's frame: the station's own settings, a group a row, the open group beside the list. Of
 * the proposal only the Skin row is approved (2026-12-20); the station's housekeeping groups (Sound, Motion sensor)
 * are built to the proposal's form for the owner to try on a Tab5; Screen, Power and This station are 35.26's,
 * Wi-Fi is 35.25's (st_wifi_page.c), Links 35.27's (st_links_page.c). A setting is changed where it is, a tap at a
 * time, and kept at once; only Switch off asks first.
 */
#include <math.h>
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

enum { G_SCREEN, G_NETWORK, G_LINKS, G_GNSS, G_SOUND, G_POWER, G_MOTION, G_STATION, G_APPS, G_COUNT };
static const char *const GROUPS[G_COUNT] = {"Screen", "Wi-Fi", "Links", "GNSS", "Sound", "Power", "Motion sensor",
                                            "This station", "Applications"};
static int s_open = G_SCREEN;

static int setting_int(const char *name, int otherwise) {
    char v[16];
    return st_platform_setting(name, v, sizeof v) ? atoi(v) : otherwise;
}

/* A step along a set, minus or plus, from the one set (or the nearest under it); at its ends it stays */
static int step_of(const int *steps, int n, int now, void *way) {
    int at = 0;
    for (int i = 0; i < n; i++) {
        at = steps[i] <= now ? i : at;
    }
    at += (int)(intptr_t)way;
    return steps[at < 0 ? 0 : at >= n ? n - 1 : at];
}

static void keep_int(const char *name, int value) {
    char v[8];
    snprintf(v, sizeof v, "%d", value);
    st_platform_set_setting(name, v);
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
static void step_brightness(void *way) {
    st_platform_set_brightness(step_of(BRIGHT, 5, setting_int("brightness", 80), way));
    st_nav_refresh();
}

/* Never, kept as 0, is the longest */
#define NEVER 9999
static int never_last(int kept) {
    return kept ? kept : NEVER;
}

static const int SLEEP_MIN[] = {2, 5, 10, NEVER};
static void step_sleep(void *way) {
    const int m = step_of(SLEEP_MIN, 4, never_last(setting_int("sleep_min", 5)), way);
    keep_int("sleep_min", m == NEVER ? 0 : m);
    st_nav_refresh();
}

static const int OFF_H[] = {1, 2, 5, NEVER};
static void step_off(void *way) {
    const int h = step_of(OFF_H, 4, never_last(setting_int("off_after_h", ST_OFF_AFTER_H)), way);
    keep_int("off_after_h", h == NEVER ? 0 : h);
    st_nav_refresh();
}

static void turn_over(void *arg) {
    (void)arg;
    st_platform_set_upside_down(!st_platform_upside_down());
    st_nav_refresh();
}

static void agents_tap(void *arg) {
    (void)arg;
    st_platform_set_agents(!st_platform_agents());
    st_nav_refresh();
}

static void remote_on(void *arg) {
    (void)arg;
    st_platform_set_remote(true);
    st_nav_refresh();
}

static void remote_tap(void *arg) {
    (void)arg;
    if (st_platform_remote()) {
        st_platform_set_remote(false);
        st_nav_refresh();
    } else {
        st_offer("Turn the remote control on?", "Anyone on this Wi-Fi can then press the station's buttons and see its "
                 "screen. It is for tests: turn it off after.", "Cancel", "Turn on", remote_on, NULL);
    }
}

static void clock_tap(void *arg) {
    (void)arg;
    st_nav_go(&st_page_clock, 0);
}

static const int VOLUME[] = {0, 25, 50, 75, 100};
static void step_volume(void *way) {
    st_platform_set_volume(step_of(VOLUME, 5, setting_int("volume", 50), way));
    st_platform_beep(2000, 150);                    /* heard at the new volume */
    st_nav_refresh();
}

static void step_charge(void *way) {
    st_platform_set_fast_charge((intptr_t)way > 0);
    st_nav_refresh();
}

static void next_usb(void *arg) {
    (void)arg;
    st_platform_set_usb_out(!st_platform_power().usb_out);
    st_nav_refresh();
}

static void switch_off(void *arg) {
    (void)arg;
    st_platform_switch_off(ST_OFF_SETTINGS);
}

static void switch_off_tap(void *arg) {
    (void)arg;
    st_ask("Switch the station off?", NULL, "Switch off", switch_off, NULL);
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

/* The compass's routine takes the gyroscope's zero too */
static void calibrate_tap(void *arg) {
    (void)arg;
    if (st_platform_compass().fitted) {
        st_nav_go(&st_page_compass, 0);
    } else {
        st_platform_motion_calibrate();
        st_nav_refresh();
    }
}

static void open_tap(void *arg) {
    s_open = (int)(intptr_t)arg;
    st_wifi_opened();
    st_nav_refresh();
}

/* ---- the GNSS module's receiver (35.35) ------------------------------------------------------------------------- */

void st_gnss_line(char *out, size_t len) {
    const st_gnss_t g = st_platform_gnss();
    switch (g.state) {
    case ST_GNSS_FIX:
        snprintf(out, len, "\xc2\xb1%.0f m, %d satellites", ceil(g.error_m), g.used);
        break;
    case ST_GNSS_SEARCHING:
        snprintf(out, len, g.seen ? "searching, %d satellite%s" : "searching", g.seen, g.seen == 1 ? "" : "s");
        break;
    default:
        st_copy(out, len, g.state == ST_GNSS_SILENT ? "set its switches TX 1 and RX 1 to ON" : "off");
        break;
    }
}

static void gnss_tap(void *arg) {
    (void)arg;
    st_platform_set_gnss(!st_platform_gnss().on);
    st_nav_refresh();
}

/* ---- the page --------------------------------------------------------------------------------------------------- */

/* What a group holds now, under its name in the list */
static void group_line(int g, char *out, size_t len) {
    st_power_t p;
    char from[24];
    switch (g) {
    case G_SCREEN:
        snprintf(out, len, "%s \xe2\x80\xa2 %d%%", SKIN_NAMES[st_theme_skin()], setting_int("brightness", 80));
        break;
    case G_NETWORK: {
        st_wifi_t w = st_platform_wifi();
        snprintf(out, len, "%s", strcmp(w.state, "connected") == 0 && w.name[0] ? w.name : w.state);
        break;
    }
    case G_LINKS:
        st_links_line(out, len);
        break;
    case G_GNSS:
        st_gnss_line(out, len);
        break;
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
    default:
        snprintf(out, len, "%d on the card", st_platform_apps(NULL, 0));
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

/* One of a few values in order: minus, plus (35.18) */
#define STEP_VALUE_W 240
static void stepper(lv_obj_t *scr, int i, const char *caption, const char *words, void (*step)(void *arg), bool first) {
    const int w = 2 * ST_BUTTON + STEP_VALUE_W;
    lv_obj_t *keys[2];
    st_line(st_stacked(st_box(scr, ST_DETAIL_X, ROW_Y(i), ST_DETAIL_W - w, 96), 20), caption, ST_BODY, st_c->ink,
            ST_DETAIL_W - w - 40);
    st_stepper(scr, ST_DETAIL_X + ST_DETAIL_W - w, ROW_Y(i), STEP_VALUE_W, words, ST_VALUE, step, keys);
    st_focus_add(keys[0], false);
    st_focus_add(keys[1], first);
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
    snprintf(s, sizeof s, sleep_min ? "%d min" : "Never", sleep_min);
    field(scr, 0, "Skin", SKIN_NAMES[st_theme_skin()], NULL, next_skin, true);
    stepper(scr, 1, "Brightness", b, step_brightness, false);
    stepper(scr, 2, "Sleep after", s, step_sleep, false);
    on_off(scr, 3, "Upside down", NULL, st_platform_upside_down(), turn_over);
}

/* Where the update stands, in the row's second line, and what a tap does next */
static void update_line(const st_update_t *u, char *out, size_t len) {
    if (u->fell_back[0] && (strcmp(u->state, "none") == 0 || strcmp(u->state, "waiting") == 0)) {
        snprintf(out, len, "%s did not start", u->fell_back);       /* the station came back to this one by itself */
        return;
    }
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
    snprintf(v, sizeof v, vol ? "%d%%" : "Off", vol);
    stepper(scr, 0, "Volume", v, step_volume, true);
}

static void build_power(lv_obj_t *scr) {
    st_power_t p = st_platform_power();
    char v[24], mark[48], off[16];
    const int hours = setting_int("off_after_h", ST_OFF_AFTER_H);
    snprintf(off, sizeof off, hours ? "%d h" : "Never", hours);
    if (p.known) {
        snprintf(v, sizeof v, "%d%%", p.percent);
        snprintf(mark, sizeof mark, "%.2f V \xe2\x80\xa2 %s %.2f A", p.pack_mv / 1000.0,
                 p.charging ? "charging" : p.current_ma < -10 ? "using" : "idle", abs(p.current_ma) / 1000.0);
    }
    value(scr, 0, "Battery", p.known ? v : "not read", p.known ? mark : NULL);
    stepper(scr, 1, "Charge at", p.fast_charge ? "1 A" : "0.5 A", step_charge, true);
    on_off(scr, 2, "USB-A power", "for the keyboard", p.usb_out, next_usb);
    stepper(scr, 3, "Switch off after", off, step_off, false);
    st_on_tap(st_action(scr, 0, 1, "Switch off", NULL, false), switch_off_tap, NULL);
}

#define FIELD_OFF_UT 15                     /* the unit's: a field this far from the recorded one is worth calibrating again */

static void build_motion(lv_obj_t *scr) {
    char from[24], incl[24], yaw[24], problem[32], words[32], field_words[32], accuracy[32];
    st_platform_motion_source(from);
    st_platform_motion_problem(problem);
    const st_compass_t c = st_platform_compass();
    st_attitude_t a = st_platform_attitude();
    snprintf(incl, sizeof incl, "%+.1f\xc2\xb0", a.inclination_deg);
    snprintf(yaw, sizeof yaw, "%.0f\xc2\xb0", a.yaw_deg);
    value(scr, 0, "From", from[0] ? from : "none", NULL);
    value(scr, 1, "Its back's inclination", a.known ? incl : "\xe2\x80\x94", NULL);
    value(scr, 2, "Turned since it started", a.known ? yaw : "\xe2\x80\x94", "clockwise");
    if (c.fitted) {                         /* as the unit's Compass page */
        const int half = (ST_DETAIL_W - ST_GAP) / 2;
        const bool off = c.calibrated && fabs(c.field_ut - c.calibrated_ut) > FIELD_OFF_UT;
        snprintf(words, sizeof words, "Calibrated, %.0f \xc2\xb5T", c.calibrated_ut);
        snprintf(field_words, sizeof field_words, "%.0f \xc2\xb5T", c.field_ut);
        snprintf(accuracy, sizeof accuracy, "Compass \xe2\x80\xa2 accuracy %s", st_accuracy_name(c.accuracy));
        st_value_box(scr, ST_DETAIL_X, ROW_Y(3), half, c.calibrated ? accuracy : "Compass",
                     c.calibrated ? words : "Not calibrated");
        st_value_box(scr, ST_DETAIL_X + half + ST_GAP, ROW_Y(3), half, off ? "Field off the recorded" : "Field now",
                     field_words);
    } else if (problem[0]) {
        value(scr, 3, "GNSS module", problem, NULL);
    }
    if (from[0]) {
        st_on_tap(st_action(scr, 0, 1, "Calibrate", c.fitted ? "about a minute" : "held still, 2 s", false),
                  calibrate_tap, NULL);
    }
}

#define CARD_W 232
static void half_value(lv_obj_t *scr, int i, bool right, const char *caption, const char *words) {
    const int half = (ST_DETAIL_W - ST_GAP) / 2;
    st_value_box(scr, ST_DETAIL_X + (right ? half + ST_GAP : 0), ROW_Y(i), half, caption, words);
}

static void build_gnss(lv_obj_t *scr) {
    const st_gnss_t g = st_platform_gnss();
    char line[48], where[64], height[16], error[16], sats[24];
    st_gnss_line(line, sizeof line);
    on_off(scr, 0, "GNSS", line, g.on, gnss_tap);
    snprintf(sats, sizeof sats, "%d of %d", g.used, g.seen);
    if (g.state == ST_GNSS_SEARCHING) {
        value(scr, 1, "Position", "No position yet", NULL);
        half_value(scr, 2, false, "Satellites", sats);
    } else if (g.state == ST_GNSS_FIX) {
        snprintf(where, sizeof where, "%.5f\xc2\xb0 %s, %.5f\xc2\xb0 %s", fabs(g.latitude_deg), g.latitude_deg < 0 ? "S" : "N",
                 fabs(g.longitude_deg), g.longitude_deg < 0 ? "W" : "E");
        snprintf(height, sizeof height, "%.0f m", g.height_m);
        snprintf(error, sizeof error, "\xc2\xb1%.0f m", ceil(g.error_m));
        value(scr, 1, "Position", where, NULL);
        half_value(scr, 2, false, "Height above the sea", height);
        half_value(scr, 2, true, "Accuracy", error);
        half_value(scr, 3, false, "Satellites", sats);
        half_value(scr, 3, true, "Time", g.time[0] ? g.time : "\xe2\x80\x94");
    }
}

static void build_station(lv_obj_t *scr) {
    char date[11], clock[8], from[16], when[32], ver[40], mark[32];
    st_platform_date(date);
    st_platform_clock(clock);
    st_platform_time_source(from);
    snprintf(when, sizeof when, "%s %s", date, clock);
    snprintf(mark, sizeof mark, strcmp(from, "typed") == 0 ? "set by hand" : "from %s", from);
    st_platform_version(ver);
    field(scr, 0, "Date and time", date[0] ? when : "Not set", date[0] && from[0] ? mark : NULL, clock_tap, false);
    st_update_t u = st_platform_update();
    char line[80], host[48];
    update_line(&u, line, sizeof line);
    field(scr, 1, "Firmware", ver, line, update_tap, true);
    snprintf(host, sizeof host, "%s.local", st_platform_wifi().host);
    double free_gb, total_gb;
    char space[24] = "none";
    if (st_platform_card_space(&free_gb, &total_gb)) {
        snprintf(space, sizeof space, "%.1f GB free", free_gb);
    }
    st_value_box(scr, ST_DETAIL_X, ROW_Y(2), ST_DETAIL_W - CARD_W - ST_GAP, "Its name on the network", host);
    st_value_box(scr, ST_DETAIL_X + ST_DETAIL_W - CARD_W, ROW_Y(2), CARD_W, "The card", space);
    on_off(scr, 3, "Agents on the network", "may read and change matches at that name", st_platform_agents(), agents_tap);
    on_off(scr, 4, "Remote control", "for tests, over Wi-Fi", st_platform_remote(), remote_tap);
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
    st_on_tap(st_action(scr, 0, 1, "Open the list", NULL, false), open_apps_tap, NULL);
}

/* What the open group is made again for: Power and the motion sensor change as they are read, each second; the update
 * and Wi-Fi when what they show does */
static uint32_t settings_now(void) {
    if (s_open == G_POWER || s_open == G_MOTION || s_open == G_GNSS) {
        return lv_tick_get() / 1000;
    }
    if (s_open == G_NETWORK) {
        return st_wifi_now();
    }
    if (s_open == G_LINKS) {
        return st_links_now();
    }
    if (s_open == G_STATION) {
        st_update_t u = st_platform_update();
        char line[80];
        update_line(&u, line, sizeof line);
        return st_words_hash(0, line);
    }
    return 0;
}

/* arg: a group to open, for the remote control and a PC's snaps ("settings/6", This station); 0 the one open last */
static void build_settings(lv_obj_t *scr, int arg) {
    if (!st_nav_again()) {
        s_open = arg > 0 && arg < G_COUNT ? arg : s_open;
        st_wifi_opened();
    }
    st_nav_watch(scr, settings_now, 250);
    st_frame(scr, "Settings", ST_FRAME_BACK | (s_open == G_NETWORK && strcmp(st_platform_wifi().state, "connected") == 0 ?
                                               ST_FRAME_WIFI : 0));
    lv_obj_t *list = st_list(scr, ST_BODY_Y, st_list_foot(2));     /* two actions at most, right of it */
    lv_obj_t *open_row = NULL;
    const int groups = st_platform_apps(NULL, 0) < 0 ? G_APPS : G_COUNT;       /* the last only with a loader to open */
    const bool gnss = st_platform_gnss().fitted;
    for (int g = 0, at = 0; g < groups; g++) {
        char line[48];
        if (g == G_GNSS && !gnss) {
            continue;
        }
        group_line(g, line, sizeof line);
        lv_obj_t *r = st_list_row(list, at++, GROUPS[g], line, false, g == s_open);
        st_on_tap(r, open_tap, (void *)(intptr_t)g);
        open_row = g == s_open ? r : open_row;
    }
    st_nav_list(list, open_row);
    switch (s_open) {
    case G_SCREEN: build_screen(scr); break;
    case G_NETWORK: st_wifi_group(scr); break;
    case G_LINKS: st_links_group(scr); break;
    case G_GNSS: build_gnss(scr); break;
    case G_SOUND: build_sound(scr); break;
    case G_POWER: build_power(scr); break;
    case G_MOTION: build_motion(scr); break;
    case G_STATION: build_station(scr); break;
    default: build_apps(scr); break;
    }
}

const st_page_t st_page_settings = {.name = "settings", .build = build_settings};
