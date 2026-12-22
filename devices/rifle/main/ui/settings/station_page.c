#include "station_page.h"

#include <inttypes.h>
#include <stdio.h>

#include "kestrel_service.h"
#include "link_service.h"
#include "station_stage.h"
#include "ui_theme.h"

#define STATION_PAGE_REFRESH_MS 300

static settings_page_t * page = NULL;
static int built_linked = -1;               // whether the page was built for a linked station; -1: not yet
static uint32_t asked_by = 0;               // the station the open question is about; 0: none open


static void state_text(char * buf, size_t size, void * ctx) {
    const link_peer_t p = link_service_peer(OL_STATION);
    snprintf(buf, size, "Station-%07" PRIu32 "\n%s", p.number,
             p.other_link ? "Needs an update" : p.connected ? "Connected" : "Not in reach");
}


static void forget(void * ctx) {
    link_service_forget(OL_STATION);
    station_stage_forget();
}


static void build(bool linked) {
    built_linked = linked;
    if (linked) {
        settings_page_clear(page);
        settings_row_status(page, state_text, NULL);
        settings_row_reset(page, "Forget", "Forget the station? Its stages come here again only once it is linked anew.",
                           forget, NULL);
        settings_page_rows(page);
        settings_page_relayout(page);
    }
    else {
        settings_page_body(page);
    }
}


static void answered(bool yes, void * ctx) {
    asked_by = 0;
    link_service_answer(yes);
}


// LVGL timer: the page follows the link, and the unit can be found while the page is in view
static void refresh_cb(lv_timer_t * timer) {
    const bool linked = link_service_peer(OL_STATION).linked;
    if (linked != (built_linked == 1)) {
        build(linked);
    }
    const bool shown = settings_ui_is_top(page) && settings_ui_in_view();
    static bool ready = false;
    if (shown != ready) {
        ready = shown;
        link_service_ready(shown);
    }
    const uint32_t asks = station_stage_asking();
    if (asks != 0 && asked_by == 0 && shown) {
        char question[96];
        snprintf(question, sizeof(question), "Link to\nStation-%07" PRIu32 "?\nPull puts its stages on your card.", asks);
        asked_by = asks;
        settings_ui_ask(question, "Link", "Not now", UI_LOOK_ACTION, answered, NULL);
    }
    else if (asks == 0 && asked_by != 0) {
        asked_by = 0;                       // it went away, or nobody answered
        settings_ui_ask_end();
    }
}


void station_settings_summary(char * buf, size_t size, void * ctx) {
    const link_peer_t p = link_service_peer(OL_STATION);
    if (p.linked) {
        snprintf(buf, size, "Station-%07" PRIu32, p.number);
    }
    else {
        snprintf(buf, size, "Not linked");
    }
}


settings_page_t * create_station_settings_page(void) {
    char name[16];
    kestrel_hud_name(name, sizeof(name));   // one name for the unit, wherever another device lists it
    page = settings_page_create("Station");
    lv_obj_t * body = settings_page_body(page);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 18, LV_PART_MAIN);
    for (int i = 0; i < 2; i++) {
        lv_obj_t * label = ui_label_create(body, &lv_font_montserrat_20);
        lv_obj_set_width(label, lv_pct(100));
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_line_space(label, 5, LV_PART_MAIN);
        if (i == 0) {
            lv_label_set_text(label, "Ready to link");
            lv_obj_set_style_text_color(label, UI_COLOUR_ACCENT, LV_PART_MAIN);
        }
        else {
            lv_label_set_text_fmt(label, "On the station: Settings, Links, Rifle, then pick\n%s.\n\nKeep this page open.",
                                  name);
        }
    }
    build(link_service_peer(OL_STATION).linked);
    lv_timer_create(refresh_cb, STATION_PAGE_REFRESH_MS, NULL);
    return page;
}
