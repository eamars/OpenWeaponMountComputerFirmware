/*
 * 35.27 The station's links: in Settings the rifle, the Kestrel and the chronograph, each a row that opens its page. A
 * rifle is linked once: picked here from those with their Station page open, and a yes pressed on the rifle. The Kestrel
 * (35.26) is picked from those near, for the weather and the rifles' records. The chronograph's pages are st_xero_page.c's.
 */
#include <stdio.h>
#include <string.h>

#include "st_frame.h"
#include "st_kestrel.h"
#include "st_kit.h"
#include "st_nav.h"
#include "st_platform.h"
#include "st_views.h"
#include "st_xero.h"

#define HALF ((ST_CONTENT_W - ST_GAP) / 2)
#define ROW_Y(i) (ST_BODY_Y + (i) * (96 + ST_GAP))

/* ---- Settings, Links ----------------------------------------------------------------------------------------------- */

static const char *rifle_words(const st_rifle_link_t *r) {
    return r->forgotten ? "forgot this station" : r->needs_update ? "needs an update" : r->connected ? "connected" :
           "not connected";
}

static const char *kestrel_words(void) {
    switch (st_platform_link(ST_LINK_KESTREL)) {
    case ST_LINK_LIVE: return "readings now";
    case ST_LINK_QUIET: return "connected";
    default: return "not connected";
    }
}

static void rifle_tap(void *arg) {
    (void)arg;
    const st_rifle_link_t r = st_platform_rifle();
    st_nav_go(r.linked && !r.forgotten ? &st_page_rifle : &st_page_rifle_link, 0);
}

static void kestrel_tap(void *arg) {
    (void)arg;
    st_nav_go(&st_page_kestrel, 0);
}

static void xero_tap(void *arg) {
    st_nav_go(arg ? &st_page_xero : &st_page_xero_pair, 0);
}

void st_links_line(char *out, size_t len) {
    st_kestrel_status_t k;
    st_xero_status_t x;
    st_kestrel_status(&k);
    st_xero_status(&x);
    const char *const all[] = {st_platform_rifle().linked ? "rifle" : NULL, k.kestrel[0] ? "Kestrel" : NULL, x.paired ? "Xero" : NULL};
    size_t n = 0;
    out[0] = 0;
    for (int i = 0; i < 3; i++) {
        if (all[i] && n < len) {
            n += (size_t)snprintf(out + n, len - n, "%s%s", n ? ", " : "", all[i]);
        }
    }
    if (n == 0) {
        st_copy(out, len, "none yet");
    }
}

uint32_t st_links_now(void) {
    st_kestrel_status_t k;
    st_xero_status_t x;
    st_kestrel_status(&k);
    st_xero_status(&x);
    return st_words_hash(st_words_hash(st_platform_rifle_news() + 1, k.kestrel), kestrel_words()) + x.paired;
}

void st_links_group(lv_obj_t *scr) {
    const st_rifle_link_t r = st_platform_rifle();
    st_kestrel_status_t k;
    st_kestrel_status(&k);
    lv_obj_t *row = st_field_row(scr, ST_DETAIL_X, ROW_Y(0), ST_DETAIL_W, 96, "Rifle", r.linked ? r.name : "None",
                                 r.linked ? rifle_words(&r) : "tap to link one");
    st_on_tap(row, rifle_tap, NULL);
    st_focus_add(row, true);
    row = st_field_row(scr, ST_DETAIL_X, ROW_Y(1), ST_DETAIL_W, 96, "Kestrel", k.kestrel[0] ? k.kestrel : "None",
                       k.kestrel[0] ? kestrel_words() : "tap to pick one");
    st_on_tap(row, kestrel_tap, NULL);
    st_focus_add(row, false);
    st_xero_status_t x;
    st_xero_status(&x);
    row = st_field_row(scr, ST_DETAIL_X, ROW_Y(2), ST_DETAIL_W, 96, "Chronograph", x.paired ? ST_XERO_NAME : "None",
                       x.paired ? "paired" : "tap to pair one");
    st_on_tap(row, xero_tap, x.paired ? (void *)1 : NULL);
    st_focus_add(row, false);
}

/* ---- linking a rifle ----------------------------------------------------------------------------------------------- */

static bool s_done;                             /* linked here: the page is left once */

static void near_tap(void *arg) {
    st_platform_rifle_ask(arg);
    st_nav_refresh();
}

static void leave_link(void) {
    st_platform_rifles_look(false);
}

static void done_later(void *arg) {
    (void)arg;
    if (st_nav_current(NULL) == &st_page_rifle_link) {
        st_nav_back();
    }
}

static void build_link(lv_obj_t *scr, int arg) {
    (void)arg;
    static char names[ST_RIFLES_NEAR][16];      /* the rows' taps point at them */
    char asked[16];
    if (!st_nav_again()) {
        s_done = false;
        st_platform_rifles_look(true);
    }
    st_nav_watch(scr, st_platform_rifle_news, 250);
    st_frame(scr, "Link a rifle", ST_FRAME_BACK);
    const st_asking_t how = st_platform_rifle_asking(asked);
    if (how == ST_ASK_DONE && !s_done) {        /* back to where linking was wanted: Settings, or the stage to send */
        s_done = true;
        lv_async_call(done_later, NULL);
    }
    st_text(scr, ST_CONTENT_X + 20, ST_BODY_Y + 24, ST_CONTENT_W - 40, "On the rifle, open Settings, Station, and keep it open.",
            ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
    int n = st_platform_rifles_near(names), y = ST_BODY_Y + 96;
    for (int i = 0; i < n && i < 4; i++) {
        const bool its = how != ST_ASK_NONE && strcmp(asked, names[i]) == 0;
        const bool waits = its && (how == ST_ASK_WAITING || how == ST_ASK_BUSY);
        lv_obj_t *c = st_card(scr, ST_CONTENT_X, y, ST_CONTENT_W, 96, waits ? st_c->current : st_c->card, true);
        lv_obj_align(st_line(c, names[i], ST_BODY, st_c->ink, 0), LV_ALIGN_LEFT_MID, 24, 0);
        lv_obj_t *end = !its ? NULL : how == ST_ASK_WAITING ? st_line(c, "Answer on the rifle" ST_DOTS, ST_CAP, st_c->ink, 0) :
                        how == ST_ASK_BUSY ? st_line(c, "Open Settings, Station on it" ST_DOTS, ST_CAP, st_c->ink, 0) :
                        how == ST_ASK_REFUSED ? st_tag(c, "Not now, said the rifle", ST_CAP) :
                        how == ST_ASK_FAILED ? st_tag(c, "No answer: tap to try again", ST_CAP) : NULL;
        if (end) {
            lv_obj_align(end, LV_ALIGN_RIGHT_MID, -24, 0);
        }
        if (!waits) {
            st_on_tap(c, near_tap, names[i]);
        }
        st_focus_add(c, i == 0);
        y += 96 + ST_GAP;
    }
    if (how != ST_ASK_WAITING && how != ST_ASK_BUSY) {
        lv_obj_t *l = st_line(scr, n ? "Looking for others" ST_DOTS : "Looking for rifles" ST_DOTS, ST_CAP, st_c->caption, 0);
        lv_obj_set_pos(l, ST_CONTENT_X + 20, y + 16);
    }
}

const st_page_t st_page_rifle_link = {.name = "rifle_link", .build = build_link, .left = leave_link};

/* ---- the rifle linked ---------------------------------------------------------------------------------------------- */

static void forget_rifle(void *arg) {
    (void)arg;
    st_platform_rifle_forget();
    st_nav_back();
}

static void forget_rifle_tap(void *arg) {
    (void)arg;
    char title[40];
    snprintf(title, sizeof title, "Forget %s?", st_platform_rifle().name);
    st_ask(title, NULL, "Forget", forget_rifle, NULL);
}

static void build_rifle(lv_obj_t *scr, int arg) {
    (void)arg;
    const st_rifle_link_t r = st_platform_rifle();
    const st_card_size_t c = st_platform_rifle_card();
    char card[32], state[24];
    st_nav_watch(scr, st_platform_rifle_news, 250);
    st_frame(scr, r.linked ? r.name : "No rifle", ST_FRAME_BACK);
    if (!r.linked) {
        return;                                 /* forgotten on the rifle while this was open */
    }
    st_copy(state, sizeof state, rifle_words(&r));
    state[0] -= 'a' - 'A';
    snprintf(card, sizeof card, "%d rows \xe2\x80\xa2 %s", c.rows, c.letters ? "A, B, C" : "1, 2, 3");
    st_value_box(scr, ST_CONTENT_X, ROW_Y(0), HALF, "The link", state);
    st_value_box(scr, ST_CONTENT_X + HALF + ST_GAP, ROW_Y(0), HALF, "Its card", card);
    st_value_box(scr, ST_CONTENT_X, ROW_Y(1), HALF, "On its card", r.stage[0] ? r.stage : "Nothing from this station");
    if (r.stage[0] && r.taken_at[0]) {
        st_value_box(scr, ST_CONTENT_X + HALF + ST_GAP, ROW_Y(1), HALF, "Taken at", r.taken_at);
    }
    st_on_tap(st_action(scr, 0, 1, "Forget", NULL, false), forget_rifle_tap, NULL);
}

const st_page_t st_page_rifle = {.name = "rifle", .build = build_rifle};

/* ---- the Kestrel --------------------------------------------------------------------------------------------------- */

static bool s_picking;                          /* the Kestrels near are listed, to pick from */

static uint32_t kestrel_now(void) {
    st_kestrel_status_t k;
    st_kestrel_status(&k);
    return st_words_hash(k.seq + 1, kestrel_words());
}

static void search(void *arg) {
    (void)arg;
    s_picking = true;
    st_kestrel_search();
    st_nav_refresh();
}

static void pick(void *arg) {
    s_picking = !st_kestrel_pick((int)(intptr_t)arg);
    st_nav_refresh();
}

static void forget_kestrel(void *arg) {
    (void)arg;
    st_kestrel_forget();
    st_nav_back();
}

static void forget_kestrel_tap(void *arg) {
    (void)arg;
    st_kestrel_status_t k;
    char title[48];
    st_kestrel_status(&k);
    snprintf(title, sizeof title, "Forget %s?", k.kestrel);
    st_ask(title, NULL, "Forget", forget_kestrel, NULL);
}

static void leave_kestrel(void) {
    st_kestrel_status_t k;
    st_kestrel_status(&k);
    if (k.state == ST_K_SEARCHING) {
        st_kestrel_stop();
    }
}

static void build_kestrel(lv_obj_t *scr, int arg) {
    (void)arg;
    st_kestrel_status_t k;
    st_kestrel_status(&k);
    if (!st_nav_again()) {
        s_picking = !k.kestrel[0];
        if (s_picking && st_kestrel_search()) {
            st_kestrel_status(&k);
        }
    }
    st_nav_watch(scr, kestrel_now, 250);
    st_frame(scr, s_picking || !k.kestrel[0] ? "Pick your Kestrel" : k.kestrel, ST_FRAME_BACK);
    if (s_picking) {
        const bool searching = k.state == ST_K_SEARCHING;
        int y = ST_BODY_Y;
        for (int i = 0; i < k.found && i < 4; i++) {
            lv_obj_t *c = st_card(scr, ST_CONTENT_X, y, ST_CONTENT_W, 96, st_c->card, true);
            lv_obj_align(st_line(c, k.found_names[i], ST_BODY, st_c->ink, 0), LV_ALIGN_LEFT_MID, 24, 0);
            if (strcmp(k.found_names[i], k.kestrel) == 0) {
                lv_obj_align(st_line(c, "in use", ST_CAP, st_c->caption, 0), LV_ALIGN_RIGHT_MID, -24, 0);
            }
            st_on_tap(c, pick, (void *)(intptr_t)i);
            st_focus_add(c, i == 0);
            y += 96 + ST_GAP;
        }
        lv_obj_t *l = st_line(scr, searching ? "Looking for Kestrels" ST_DOTS : k.found ? "Tap yours" :
                              "None found: is it on, with the phone app closed?", ST_CAP, st_c->caption, 0);
        lv_obj_set_pos(l, ST_CONTENT_X + 20, y + 16);
        if (!searching) {
            st_on_tap(st_action(scr, 0, 1, "Search again", NULL, k.found == 0), search, NULL);
        }
        return;
    }
    char state[24];
    st_copy(state, sizeof state, kestrel_words());
    state[0] -= 'a' - 'A';
    st_value_box(scr, ST_CONTENT_X, ROW_Y(0), HALF, "The link", state);
    st_value_box(scr, ST_CONTENT_X + HALF + ST_GAP, ROW_Y(0), HALF, "The weather",
                 st_platform_weather().kestrel ? "From it" : "By hand");
    st_on_tap(st_action(scr, 0, 2, "Forget", NULL, false), forget_kestrel_tap, NULL);
    st_on_tap(st_action(scr, 1, 2, "Another", "Kestrel", false), search, NULL);
}

const st_page_t st_page_kestrel = {.name = "kestrel", .build = build_kestrel, .left = leave_kestrel};
