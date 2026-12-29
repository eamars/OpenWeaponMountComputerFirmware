#include "st_busy.h"

#include <stdint.h>
#include <string.h>

#include "st_api.h"
#include "st_frame.h"
#include "st_kestrel.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_views.h"
#include "st_xero.h"

#define LEFT_MS (5 * 60 * 1000)

/* What the station is busy with, and in `news` a number that changes as it gets on */
static const char *busy_with(uint32_t *news) {
    st_kestrel_status_t k;
    st_kestrel_status(&k);
    if (k.state == ST_K_SEARCHING || k.state == ST_K_READING || k.state == ST_K_RECEIVING) {
        *news = k.seq;
        return "kestrel";
    }
    st_xero_status_t x;
    st_xero_status(&x);
    if (x.state == ST_X_LOOKING || x.state == ST_X_READING || x.state == ST_X_PAIRING || x.state == ST_X_NUMBER) {
        *news = x.seq;
        return "xero";
    }
    const st_update_t u = st_platform_update();
    if (strcmp(u.state, "checking") == 0 || strcmp(u.state, "installing") == 0) {
        *news = st_words_hash((uint32_t)u.read + 1, u.step);
        return "update";
    }
    char network[33];
    const st_join_t join = st_platform_network_joining(network);
    if (join == ST_JOIN_WORKING || strcmp(st_platform_wifi().state, "setting up") == 0) {
        *news = st_words_hash((uint32_t)join + 1, network);
        return "wifi";
    }
    const st_page_t *page = st_nav_current(NULL);
    if (page == &st_page_rifle_link) {
        *news = st_platform_rifle_news();
        return "rifle";
    }
    if (page == &st_page_squad_run) {
        *news = 0;
        return "clock";
    }
    if (st_agent_here()) {
        *news = st_api_requests();
        return "agent";
    }
    return NULL;
}

const char *st_busy(void) {
    static const char *was;
    static uint32_t last, since;
    uint32_t news = 0;
    const char *with = busy_with(&news);
    if (with != was || news != last) {
        was = with;
        last = news;
        since = lv_tick_get();
    }
    return with && lv_tick_elaps(since) < LEFT_MS ? with : NULL;
}
