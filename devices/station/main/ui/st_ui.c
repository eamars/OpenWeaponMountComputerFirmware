#include "st_ui.h"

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
        st_nav_refresh();
    }
}

static void data_changed(void) {
    st_nav_refresh();
}

void st_ui_start(void) {
    char skin[16];
    st_theme_use(st_platform_setting("skin", skin, sizeof skin) ? skin : "standard");
    st_nav_register(&st_page_home);
    st_nav_register(&st_page_match);
    st_nav_register(&st_page_weather);
    st_nav_register(&st_page_rifles);
    st_nav_register(&st_page_settings);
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
    char name[96];
    if (st_platform_setting("match", name, sizeof name)) {
        char problem[160];
        st_data_load(name, problem, sizeof problem);
    }
    /* the first page, and the match over it when one is loaded (35.0) */
    st_nav_start(&st_page_home, st_data_match() ? &st_page_match : NULL, 0);
}
