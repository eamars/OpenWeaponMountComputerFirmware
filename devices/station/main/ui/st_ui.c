#include "st_ui.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "st_backdrop.h"
#include "st_data.h"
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
    if (moved && (p == &st_page_stage || p == &st_page_match || p == &st_page_plan)) {
        st_nav_changed();
    }
    /* the targets page while Read asks the Kestrel, and as its answer comes */
    static st_read_t read;
    st_read_t r = st_platform_read_wind_state();
    if (r != read && p == &st_page_targets) {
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

static void sleep_watch(lv_timer_t *t) {
    (void)t;
    char v[8];
    int minutes = st_platform_setting("sleep_min", v, sizeof v) ? atoi(v) : 5;
    if (minutes > 0 && lv_display_get_inactive_time(NULL) >= (uint32_t)minutes * 60000u) {
        st_ui_sleep();
    }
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

static void data_changed(bool replaced) {
    if (replaced) {             /* another match, or none: the first page, and the match over it (35.0) */
        st_nav_start(&st_page_home, st_data_match() ? &st_page_match : NULL, 0);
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
    st_nav_register(&st_page_network);
    st_nav_register(&st_page_phone);
    st_nav_register(&st_page_stage);
    st_nav_register(&st_page_targets);
    st_nav_register(&st_page_aim);
    st_nav_register(&st_page_north);
    st_nav_register(&st_page_removed);
    st_nav_register(&st_page_add_rifle);
    st_nav_register(&st_page_kestrel_read);
    st_nav_register(&st_page_kestrel_link);
    st_nav_register(&st_page_load);
    st_nav_register(&st_page_change);
    st_nav_register(&st_page_plan);
    st_data_on_change(data_changed);
    lv_timer_create(wind_watch, 1000, NULL);
    lv_timer_create(sleep_watch, 1000, NULL);
    lv_timer_create(key_watch, 15, NULL);
    /* the first page, and the match over it when one is loaded (35.0) */
    st_nav_start(&st_page_home, st_data_match() ? &st_page_match : NULL, 0);
}
