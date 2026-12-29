#include "st_ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_api.h"
#include "st_backdrop.h"
#include "st_busy.h"
#include "st_data.h"
#include "st_frame.h"
#include "st_own.h"
#include "st_platform.h"
#include "st_theme.h"
#include "st_views.h"

/* The wind in use changed: the pages that show holds made again, the numbers changing in place (35.11). Not the
 * pages where something is typed: nothing moves while typing. */
static void wind_watch(lv_timer_t *t) {
    (void)t;
    static st_wind_t last;
    static bool seen;
    st_wind_t w = st_platform_wind();
    bool moved = seen && (w.known != last.known || w.speed_ms != last.speed_ms || w.gust_ms != last.gust_ms ||
                          w.from_deg != last.from_deg);
    last = w;
    seen = true;
    const st_page_t *p = st_nav_current(NULL);
    if (moved && (p == &st_page_stage || p == &st_page_match || p == &st_page_plan || p == &st_page_list ||
                  p == &st_page_resolver)) {
        st_nav_changed();
    }
    /* the targets page while Read asks the Kestrel, and as its answer comes */
    static st_read_t read;
    st_read_t r = st_platform_read_wind_state();
    if (r != read && p == &st_page_ranges) {
        st_nav_changed();
    }
    read = r;
    /* the weather page as its values, its wind or the Kestrel's state change, and as time moves its readings along */
    static st_weather_t shown;
    static int seconds;
    st_weather_t wx = st_platform_weather();
    bool other = wx.kestrel != shown.kestrel || strcmp(wx.state, shown.state) != 0;
    for (int i = 0; i < ST_W_N; i++) {
        other |= wx.known[i] != shown.known[i] || fabs(wx.value[i] - shown.value[i]) >= 0.05;
    }
    if (p == &st_page_weather && (moved || other || (wx.kestrel && ++seconds >= 10))) {
        st_nav_changed();
        shown = wx;
        seconds = 0;
    }
}

/* Sleep after (Settings, Screen): untouched that long, the screen fades to dark; the touch that wakes it, or stops it
 * fading, does nothing else, caught by a cover over everything until it lifts */
static lv_obj_t *s_sleep_cover;

static void wake(lv_event_t *e) {
    (void)e;
    st_platform_screen_on(true);
    lv_obj_delete_async(s_sleep_cover);
    s_sleep_cover = NULL;
    lv_display_trigger_activity(NULL);
}

/* Lit as the finger lands, not as it lifts */
static void touched(lv_event_t *e) {
    (void)e;
    st_platform_screen_on(true);
}

void st_ui_sleep(void) {
    if (s_sleep_cover) {
        return;
    }
    s_sleep_cover = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_sleep_cover);
    lv_obj_set_size(s_sleep_cover, LV_PCT(100), LV_PCT(100));
    lv_obj_set_clickable(s_sleep_cover, true);
    lv_obj_add_event_cb(s_sleep_cover, touched, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_sleep_cover, wake, LV_EVENT_RELEASED, NULL);
    st_platform_screen_on(false);
}

/* The battery nearly empty, or the station left untouched: it switches itself off cleanly rather than run until the
 * battery cuts out (35.26). Plugged in, never */
#define EMPTY_PERCENT 5
#define EMPTY_FOR_S 10                          /* read as empty this long: a dip under load is not an empty battery */
#define EMPTY_LEFT_S 60

static void switch_off(void *arg) {
    (void)arg;
    st_platform_switch_off(ST_OFF_BATTERY);
}

static void supply_watch(lv_timer_t *t) {
    (void)t;
    static int empty_s;                         /* how long it has read empty; the warning after EMPTY_FOR_S */
    static bool said;
    const st_power_t p = st_platform_power();
    const bool battery = p.known && p.on_battery;
    empty_s = battery && p.percent <= EMPTY_PERCENT ? empty_s + 1 : 0;
    if (said && (!battery || p.percent > EMPTY_PERCENT + 2)) {
        said = false;
        st_tell_end();
    }
    const int left = EMPTY_FOR_S + EMPTY_LEFT_S - empty_s;
    if (said || empty_s >= EMPTY_FOR_S) {
        char words[96];
        snprintf(words, sizeof words, "The station switches off in %d s, its files kept. Plug it in to go on.",
                 left > 0 ? left : 0);
        if (said) {
            st_tell_words(words);
        } else {
            st_tell("Battery empty", words, "Switch off now", switch_off);
        }
        said = true;
        if (left == 0) {
            st_platform_switch_off(ST_OFF_BATTERY);
        }
    }
    char v[8];
    const int hours = st_platform_setting("off_after_h", v, sizeof v) ? atoi(v) : ST_OFF_AFTER_H;
    if (battery && hours > 0 && lv_display_get_inactive_time(NULL) >= (uint32_t)hours * 3600000u) {
        lv_display_trigger_activity(NULL);      /* asked once */
        st_platform_switch_off(ST_OFF_UNUSED);
    }
}

/* Wi-Fi on the battery, as the rifle's unit has it: without a network it goes off by itself after ten minutes (the
 * shared service's); with one, and nothing using it that long, the station asks, once until it is plugged in again.
 * Plugged in, a Wi-Fi that went off comes back */
#define WIFI_UNUSED_S 600

static int s_wifi_unused_s;

void st_ui_wifi_unused(int seconds) {
    s_wifi_unused_s = seconds;
}

static void wifi_rest(void *arg) {
    (void)arg;
    st_platform_wifi_rest(true);
}

static void wifi_watch(lv_timer_t *t) {
    (void)t;
    static bool asked, was_battery;
    static unsigned requests;
    const st_power_t p = st_platform_power();
    const bool battery = p.known && p.on_battery;
    if (was_battery && !battery) {
        st_platform_wifi_rest(false);
        asked = false;
    }
    was_battery = battery;
    const bool used = st_api_requests() != requests || strcmp(st_platform_update().state, "installing") == 0;
    requests = st_api_requests();
    s_wifi_unused_s = battery && !used && strcmp(st_platform_wifi().state, "connected") == 0 ? s_wifi_unused_s + 1 : 0;
    if (s_wifi_unused_s >= WIFI_UNUSED_S && !asked && !s_sleep_cover && !st_dialog_open()) {
        asked = true;
        st_offer("Switch Wi-Fi off?", "Unused for ten minutes.", "Keep it on", "Switch off", wifi_rest, NULL);
    }
}

static void sleep_watch(lv_timer_t *t) {
    (void)t;
    if (st_busy()) {
        lv_display_trigger_activity(NULL);      /* in use, for Switch off after too */
    }
    char v[8];
    int minutes = st_platform_setting("sleep_min", v, sizeof v) ? atoi(v) : 5;
    if (minutes > 0 && lv_display_get_inactive_time(NULL) >= (uint32_t)minutes * 60000u) {
        st_ui_sleep();
    }
}

/* A change the card did not take: said once, wherever it was made */
static void card_watch(lv_timer_t *t) {
    (void)t;
    if (!st_dialog_open() && st_data_unsaved()) {
        st_tell("Not saved", "The card did not take the last change. Is it in, and has it room?", "OK", NULL);
    }
}

/* The keyboard's first light in the skin's colour, dark with the screen */
static void light_watch(lv_timer_t *t) {
    (void)t;
    st_platform_keyboard_light(s_sleep_cover ? 0 : st_c->led);
}

/* The keyboard's keys, taken in the LVGL task. The key that wakes the screen does nothing else, as the touch that
 * does; the keyboard plugged in or taken off redraws the page, the screen's keypad going or coming */
static void key_watch(lv_timer_t *t) {
    (void)t;
    static bool had = true;
    uint32_t key;
    while (st_platform_key(&key)) {
        if (s_sleep_cover) {
            wake(NULL);
            continue;
        }
        lv_display_trigger_activity(NULL);
        st_nav_key(key);
    }
    bool has = st_platform_keyboard();
    if (has != had) {
        had = has;
        st_nav_changed();
    }
}

/* The rifle: what became of the stage sent to it, and the stage's step to it as it comes and goes */
static void rifle_watch(lv_timer_t *t) {
    (void)t;
    static uint32_t seen;
    st_took_t took;
    while ((took = st_platform_rifle_took()) != ST_TOOK_NOTHING) {
        if (took == ST_TOOK_OFFER) {
            st_data_pulled();
        } else {
            st_data_on_rifle(took == ST_TOOK_BACK);
        }
    }
    const uint32_t news = st_platform_rifle_news();
    const st_page_t *p = st_nav_current(NULL);
    if (news != seen && (p == &st_page_stage || p == &st_page_list || p == &st_page_dope)) {
        st_nav_changed();
    }
    seen = news;
}

static void data_changed(bool replaced) {
    if (replaced) {             /* another match, or none: the first page, and what is in use over it (35.0) */
        st_own_leave();
        st_dialog_close();      /* it asked about the match before */
        st_nav_start(&st_page_home, st_data_match() ? &st_page_targets : NULL, st_sets_page());
    } else {
        st_nav_changed();
    }
}

void st_ui_look(void) {
    char skin[16];
    st_theme_use(st_platform_setting("skin", skin, sizeof skin) ? skin : "standard");
}

void st_ui_prepare(void) {
    st_backdrop_make();
    char name[96], problem[160];
    if (st_platform_setting("match", name, sizeof name)) {
        st_data_load(name, problem, sizeof problem);
    }
}

void st_ui_start(void) {
    st_nav_register(&st_page_home);
    st_nav_register(&st_page_match);
    st_nav_register(&st_page_weather);
    st_nav_register(&st_page_rifles);
    st_nav_register(&st_page_settings);
    st_nav_register(&st_page_clock);
    st_nav_register(&st_page_compass);
    st_nav_register(&st_page_rifle);
    st_nav_register(&st_page_rifle_link);
    st_nav_register(&st_page_kestrel);
    st_nav_register(&st_page_xero);
    st_nav_register(&st_page_xero_pair);
    st_nav_register(&st_page_xero_read);
    st_nav_register(&st_page_network);
    st_nav_register(&st_page_phone);
    st_nav_register(&st_page_stage);
    st_nav_register(&st_page_run_plans);
    st_nav_register(&st_page_run_walk);
    st_nav_register(&st_page_run_own);
    st_nav_register(&st_page_squad);
    st_nav_register(&st_page_squad_run);
    st_nav_register(&st_page_squad_score);
    st_nav_register(&st_page_calls);
    st_nav_register(&st_page_truing);
    st_nav_register(&st_page_true);
    st_nav_register(&st_page_list);
    st_nav_register(&st_page_new);
    st_nav_register(&st_page_resolver);
    st_nav_register(&st_page_angle);
    st_nav_register(&st_page_dope);
    st_nav_register(&st_page_ranges);
    st_nav_register(&st_page_aim);
    st_nav_register(&st_page_north);
    st_nav_register(&st_page_add_rifle);
    st_nav_register(&st_page_kestrel_read);
    st_nav_register(&st_page_kestrel_link);
    st_nav_register(&st_page_targets);
    st_nav_register(&st_page_change);
    st_nav_register(&st_page_matchbook);
    st_nav_register(&st_page_plan);
    st_frame_on_corner(st_corner_open);
    st_data_on_change(data_changed);
    lv_timer_create(wind_watch, 1000, NULL);
    lv_timer_create(sleep_watch, 1000, NULL);
    lv_timer_create(supply_watch, 1000, NULL);
    lv_timer_create(wifi_watch, 1000, NULL);
    lv_timer_create(key_watch, 15, NULL);
    lv_timer_create(light_watch, 250, NULL);
    lv_timer_create(card_watch, 1000, NULL);
    lv_timer_create(rifle_watch, 250, NULL);
    st_nav_start(&st_page_home, NULL, NULL);
}
