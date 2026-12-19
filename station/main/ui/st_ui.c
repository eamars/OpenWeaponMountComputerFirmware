#include "st_ui.h"

#include "st_data.h"
#include "st_platform.h"
#include "st_views.h"

void st_ui_start(void) {
    /* the parts' first pages first: each part opens on the first page registered for it */
    st_nav_register(&st_page_match);
    st_nav_register(&st_page_weather);
    st_nav_register(&st_page_rifles);
    st_nav_register(&st_page_settings);
    st_nav_register(&st_page_stage);
    st_nav_register(&st_page_brief);
    st_nav_register(&st_page_targets);
    st_nav_register(&st_page_aim);
    st_nav_register(&st_page_wind);
    st_nav_register(&st_page_north);
    st_nav_register(&st_page_removed);
    st_nav_register(&st_page_load);
    st_nav_register(&st_page_change);
    st_nav_register(&st_page_plan);
    char name[96];
    if (st_platform_setting("match", name, sizeof name)) {
        char problem[160];
        st_data_load(name, problem, sizeof problem);
    }
    st_nav_start(&st_page_match, 0);
}
