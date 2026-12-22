/*
 * 35.25 Wi-Fi, as phones have it: in Settings a switch, then the networks the station hears; a tap joins one. One page
 * holds a network's password and its settings, whichever way it is come to: a new one, one joined before, a hidden one.
 * The phone's way is a page of its own, and the station opens its set-up network only while that page is shown.
 */
#include <stdio.h>
#include <string.h>

#include "st_frame.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_nav.h"
#include "st_platform.h"
#include "st_views.h"

#define HALF ((ST_CONTENT_W - ST_GAP) / 2)
#define THIRD ((ST_CONTENT_W - 2 * ST_GAP) / 3)
#define SHORTEST 8                              /* a password's length, as Wi-Fi has it: 8 to 63 */
#define KEPT "\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2"

static st_network_t s_nets[ST_NETWORKS_MAX];
static int s_n;

static void networks_read(void) {
    s_n = st_platform_networks(s_nets, ST_NETWORKS_MAX);
}

static const st_network_t *network(const char *name) {
    for (int i = 0; i < s_n; i++) {
        if (strcmp(s_nets[i].name, name) == 0) {
            return &s_nets[i];
        }
    }
    return NULL;
}

/* How the last join asked for went, when it was for this network */
static st_join_t joining(const char *name) {
    char of[33];
    const st_join_t j = st_platform_network_joining(of);
    return strcmp(of, name) == 0 ? j : ST_JOIN_NONE;
}

uint32_t st_words_hash(uint32_t from, const char *words) {
    uint32_t h = from ? from : 2166136261u;     /* FNV-1a */
    for (; *words; words++) {
        h = (h ^ (uint8_t)*words) * 16777619u;
    }
    return (h ^ 0xFF) * 16777619u;              /* where one ends and the next begins */
}

static uint32_t wifi_shown(void) {
    const st_wifi_t w = st_platform_wifi();
    char line[24], of[33];
    uint32_t h = st_words_hash(0, w.state);
    h = st_words_hash(h, w.name);
    h = st_words_hash(h, w.address);
    h = st_words_hash(h, w.setup_name);
    networks_read();
    for (int i = 0; i < s_n; i++) {
        const st_network_t *n = &s_nets[i];
        snprintf(line, sizeof line, "%d%d%d%d", n->strength, n->known, n->by_itself, n->joined);
        h = st_words_hash(st_words_hash(h, n->name), line);
    }
    const st_join_t j = st_platform_network_joining(of);
    snprintf(line, sizeof line, "%d%d", (int)j, w.on);
    return st_words_hash(st_words_hash(h, of), line);
}

uint32_t st_wifi_now(void) {
    st_platform_networks_hear();                /* the list is in view: kept as it is heard */
    return wifi_shown();
}

/* ---- one network -------------------------------------------------------------------------------------------------- */

typedef enum { F_NONE, F_NAME, F_PASSWORD } field_t;

static struct {
    char name[33];              /* the network's; typed, for one added */
    char password[64];          /* typed so far */
    char before[64];            /* what the open one held as the screen's keyboard opened: Cancel puts it back */
    bool adding;                /* a hidden network: its name is typed too */
    bool by_itself;
    bool asked;                 /* a join asked for here: its page says how it goes */
    bool seen;                  /* and that it was not let in: the password opened once, to be put right */
    bool short_password;        /* Join pressed with one no network takes */
    field_t field;              /* what is typed into */
    bool keyboard;              /* the screen's keyboard up */
} s_net;
static lv_obj_t *s_boxes[F_PASSWORD + 1];
static int s_body = -1;                         /* all but the screen's keyboard: made again as words are typed */

static char *typed_of(field_t f, size_t *room) {
    *room = f == F_NAME ? sizeof s_net.name : sizeof s_net.password;
    return f == F_NAME ? s_net.name : s_net.password;
}

/* What is typed goes to f: with the station's keyboard as it stands, else the screen's comes up */
static void type_into(field_t f) {
    size_t room;
    s_net.field = f;
    s_net.keyboard = f != F_NONE && !st_platform_keyboard();
    if (f != F_NONE) {
        st_copy(s_net.before, sizeof s_net.before, typed_of(f, &room));
    }
}

static void open_network(const char *name, bool adding, bool by_itself, field_t field) {
    memset(&s_net, 0, sizeof s_net);
    st_copy(s_net.name, sizeof s_net.name, name);
    s_net.adding = adding;
    s_net.by_itself = by_itself;
    type_into(field);
    st_nav_go(&st_page_network, 0);
}

static void join(void) {
    const size_t n = strlen(s_net.password);
    networks_read();
    const st_network_t *net = s_net.adding ? NULL : network(s_net.name);
    const bool kept = net && net->known, needed = net && net->locked && !kept;
    s_net.short_password = (n > 0 && n < SHORTEST) || (n == 0 && needed);
    if (!s_net.name[0]) {
        type_into(F_NAME);
    } else if (s_net.short_password) {
        s_net.field = st_platform_keyboard() ? F_PASSWORD : F_NONE;     /* seen first: the screen's keyboard hides it */
        s_net.keyboard = false;
    } else {
        s_net.asked = true;
        s_net.seen = false;
        s_net.field = F_NONE;
        s_net.keyboard = false;
        st_platform_network_join(s_net.name, n > 0 ? s_net.password : NULL, s_net.by_itself, s_net.adding);
    }
    st_nav_refresh();
}

static void join_tap(void *arg) {
    (void)arg;
    join();
}

static void box_tap(void *arg) {
    type_into((field_t)(intptr_t)arg);
    st_nav_refresh();
}

static void by_itself_tap(void *arg) {
    (void)arg;
    s_net.by_itself = !s_net.by_itself;
    networks_read();
    const st_network_t *net = s_net.adding ? NULL : network(s_net.name);
    if (net && net->known) {
        st_platform_network_by_itself(s_net.name, s_net.by_itself);
    }
    st_nav_refresh();
}

static void forget(void *arg) {
    (void)arg;
    st_platform_network_forget(s_net.name);
    st_nav_back();
}

static void forget_tap(void *arg) {
    (void)arg;
    char title[64];
    snprintf(title, sizeof title, "Forget %s?", s_net.name);
    st_ask(title, "Its password is deleted from the station. To join it again, it is typed again.", "Forget", forget, NULL);
}

/* A key typed into the open box; what was wrong with it before is not said any more */
static void type_key(uint32_t k) {
    size_t room;
    char *t = typed_of(s_net.field, &room);
    const size_t n = strlen(t);
    if (k == LV_KEY_BACKSPACE) {
        if (n > 0) {
            t[n - 1] = 0;
        }
    } else if (k >= 0x20 && k < 0x7F && n + 1 < room) {
        t[n] = (char)k;
        t[n + 1] = 0;
    }
    s_net.asked = s_net.short_password = false;
    st_nav_part_again(s_body);
    if (s_net.keyboard) {
        st_keyboard_typed(t);
    }
}

/* Enter: from the name to the password, from the password to joining */
static void entered(void) {
    if (s_net.field == F_NAME && s_net.name[0]) {
        type_into(F_PASSWORD);
        st_nav_refresh();
    } else if (s_net.field == F_PASSWORD) {
        join();
    }
}

static void screen_key(uint32_t k) {
    if (k == LV_KEY_ENTER) {
        entered();
    } else if (k == LV_KEY_ESC) {
        size_t room;
        char *t = typed_of(s_net.field, &room);
        st_copy(t, room, s_net.before);
        type_into(F_NONE);
        st_nav_refresh();
    } else {
        type_key(k);
    }
}

static bool network_key(uint32_t k, int arg) {
    (void)arg;
    const bool types = (k >= 0x20 && k < 0x7F) || k == LV_KEY_BACKSPACE;
    if (s_net.field == F_NONE && types) {       /* a box the keys are on is typed into at once */
        for (field_t f = F_NAME; f <= F_PASSWORD; f++) {
            if (s_boxes[f] && st_focus_on() == s_boxes[f]) {
                type_into(f);
                st_nav_refresh();
            }
        }
    }
    if (s_net.field == F_NONE) {
        return false;
    }
    if (types) {
        type_key(k);
        return true;
    }
    if (k == LV_KEY_ENTER) {
        entered();
        return true;
    }
    if (k == LV_KEY_NEXT && s_net.field == F_NAME) {
        type_into(F_PASSWORD);
        st_nav_refresh();
        return true;
    }
    if (k != LV_KEY_ESC) {                      /* the arrows and Tab leave it, what is typed kept */
        type_into(F_NONE);
        st_nav_refresh();
    }
    return false;
}

static void input(lv_obj_t *scr, field_t f, int x, const char *caption, const char *value, const char *refused) {
    const bool open = s_net.field == f && (s_net.keyboard || st_platform_keyboard());
    size_t room;
    lv_obj_t *box = st_input(scr, x, ST_BODY_Y, HALF, 96, &(st_input_t){
        .caption = caption, .over = true, .value = value, .hint = NULL, .refused = refused, .open = open,
        .kept = value[0] && !typed_of(f, &room)[0], .held = open});
    st_on_tap(box, box_tap, (void *)(intptr_t)f);
    st_focus_add(box, open);
    s_boxes[f] = box;
}

static void network_body(lv_obj_t *scr, int arg) {
    (void)arg;
    networks_read();
    const st_network_t *net = s_net.adding ? NULL : network(s_net.name);
    const bool known = net && net->known, here = net && net->joined, asks = !net || net->locked || !net->strength;
    const st_join_t how = s_net.asked ? joining(s_net.name) : ST_JOIN_NONE;
    const char *bullets = "\xe2\x80\xa2";
    char shown[64 * 3 + 1] = "";
    memset(s_boxes, 0, sizeof s_boxes);

    /* the password: seen while it is typed, to be put right; closed, only that there is one */
    if (s_net.field == F_PASSWORD) {
        st_copy(shown, sizeof shown, s_net.password);
    } else {
        for (size_t i = 0; i < strlen(s_net.password); i++) {
            memcpy(shown + strlen(shown), bullets, 4);
        }
    }
    if (!s_net.password[0] && known) {
        st_copy(shown, sizeof shown, KEPT);
    }
    const char *refused = s_net.short_password ? "8 to 63 characters" : NULL;
    int x = ST_CONTENT_X, y = ST_BODY_Y;
    if (s_net.adding) {
        input(scr, F_NAME, x, "Name", s_net.name, NULL);
        x += HALF + ST_GAP;
    }
    if (asks) {
        input(scr, F_PASSWORD, x, "Password", shown, refused);
    } else {
        st_value_box(scr, x, y, HALF, "Password", "None asked for");
    }
    if (s_net.adding) {
        y += 96 + ST_GAP;
        x = ST_CONTENT_X;
    } else {
        x += HALF + ST_GAP;
    }
    lv_obj_t *own = st_switch_row(scr, x, y, HALF, "Join by itself", "whenever the station hears it", s_net.by_itself);
    st_on_tap(own, by_itself_tap, NULL);
    st_focus_add(own, false);
    y += 96 + ST_GAP;

    if (net) {
        static const char *const STRENGTHS[4] = {"Not heard now", "Weak", "Fair", "Strong"};
        st_value_box(scr, ST_CONTENT_X, y, THIRD, "Signal", STRENGTHS[net->strength & 3]);
        if (net->security[0]) {
            st_value_box(scr, ST_CONTENT_X + THIRD + ST_GAP, y, THIRD, "Security", net->security);
        }
        const st_wifi_t w = st_platform_wifi();
        if (here && w.address[0]) {
            st_value_box(scr, ST_CONTENT_X + 2 * (THIRD + ST_GAP), y, THIRD, "Address", w.address);
        }
        y += 96 + ST_GAP;
    }
    static const char *const WHY[] = {[ST_JOIN_PASSWORD] = "Not let in: check the password",
                                      [ST_JOIN_NOT_HEARD] = "Not heard: check its name, or go nearer",
                                      [ST_JOIN_FAILED] = "No answer from it: try again"};
    if (how >= ST_JOIN_PASSWORD) {
        lv_obj_set_pos(st_tag(scr, WHY[how], ST_BODY), ST_CONTENT_X + 20, y + ST_GAP);
        y += 48 + 2 * ST_GAP;
    }
    if (s_net.adding) {
        st_text(scr, ST_CONTENT_X + 20, y + ST_GAP, ST_CONTENT_W - 40,
                "For a hidden network. The station hears 2.4 GHz only: a network or a phone's hotspot on 5 GHz can't be "
                "joined.", ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
    }

    /* the actions: Forget for one joined before; Join unless it is joined, or once another password is typed */
    const bool can_join = !here || s_net.password[0] || how == ST_JOIN_WORKING;
    const int n = known + can_join;
    if (known) {
        st_on_tap(st_action(scr, 0, n, "Forget", NULL, false), forget_tap, NULL);
    }
    if (how == ST_JOIN_WORKING) {
        st_centred(st_standing(scr, n - 1, n), "Joining" ST_DOTS, ST_BODY, st_c->ink, NULL, st_c->caption, ST_CAP);
    } else if (can_join) {
        st_on_tap(st_action(scr, n - 1, n, "Join", NULL, s_net.field == F_NONE), join_tap, NULL);
    }
}

static void build_network(lv_obj_t *scr, int arg) {
    if (!s_net.name[0] && !st_nav_again() && !s_net.adding) {       /* opened by its path */
        s_net.adding = s_net.by_itself = true;
        type_into(F_NAME);
    }
    st_nav_watch(scr, wifi_shown, 250);
    st_frame(scr, s_net.adding ? "Add a network" : s_net.name, ST_FRAME_BACK);
    if (s_net.asked && joining(s_net.name) == ST_JOIN_DONE) {
        s_net.asked = false;
        st_nav_back();                          /* joined: the list, where it is ticked */
        return;
    }
    if (s_net.asked && !s_net.seen && joining(s_net.name) == ST_JOIN_PASSWORD) {
        s_net.seen = true;
        if (st_platform_keyboard()) {           /* the screen's keyboard would hide why: a tap brings it */
            type_into(F_PASSWORD);
        }
    }
    s_net.keyboard = s_net.keyboard && !st_platform_keyboard();
    s_body = st_nav_part(scr, network_body, arg);
    if (s_net.keyboard) {
        size_t room;
        const bool name = s_net.field == F_NAME;
        st_keyboard(scr, name ? "Name" : "Password", typed_of(s_net.field, &room), name ? "Next" : "Join", screen_key);
    }
}

static void network_left(void) {
    memset(&s_net, 0, sizeof s_net);            /* a password typed is not kept by the page */
}

const st_page_t st_page_network = {.name = "network", .build = build_network, .key = network_key, .left = network_left};

/* ---- with a phone ------------------------------------------------------------------------------------------------- */

#define CODE 432
#define CODE_PAD 16
#define OPENS_MS 8000                           /* the station's set-up network opens within this */

static uint32_t s_phone_at;

/* It opens; it waits; or it waits no more (the Wi-Fi window ran out) */
static bool phone_opening(void) {
    return lv_tick_elaps(s_phone_at) < OPENS_MS;
}

static uint32_t phone_now(void) {
    return st_words_hash(wifi_shown(), phone_opening() ? "opening" : "");
}

static void phone_again(void *arg) {
    (void)arg;
    s_phone_at = lv_tick_get();
    st_platform_wifi_phone(true);
    st_nav_refresh();
}

/* One of what the phone does, its number in a disc */
static void step(lv_obj_t *scr, int i, const char *words, const char *sub) {
    const int x = ST_CONTENT_X + CODE + 2 * CODE_PAD + 48, y = ST_BODY_Y + i * 96, disc = 56;
    char n[4];
    snprintf(n, sizeof n, "%d", i + 1);
    lv_obj_t *d = st_card(scr, x, y + (96 - disc) / 2, disc, disc, st_c->card, false);
    lv_obj_set_style_radius(d, disc / 2, 0);
    st_centred(d, n, ST_BODY, st_c->ink, NULL, st_c->ink, ST_CAP);
    const int w = ST_CONTENT_X + ST_CONTENT_W - x - disc - 20;
    st_label(scr, x + disc + 20, y + (96 - ST_LABEL_H) / 2, w, words, ST_BODY, sub, false);
}

static void build_phone(lv_obj_t *scr, int arg) {
    (void)arg;
    if (!st_nav_again()) {
        s_phone_at = lv_tick_get();
        st_platform_wifi_phone(true);
    }
    st_nav_watch(scr, phone_now, 250);
    st_frame(scr, "Set up with a phone", ST_FRAME_BACK);
    const st_wifi_t w = st_platform_wifi();
    char of[33], words[64], hand[64] = "";
    const st_join_t j = st_platform_network_joining(of);
    if (j == ST_JOIN_DONE && strcmp(w.state, "connected") == 0) {
        st_nav_back();                          /* joined: the list, where it is ticked */
        return;
    }
    const bool waits = w.setup_name[0] != 0;
    lv_obj_t *c = st_card(scr, ST_CONTENT_X, ST_BODY_Y, CODE + 2 * CODE_PAD, CODE + 2 * CODE_PAD, st_c->card, false);
    if (waits) {
        char payload[160];
        snprintf(payload, sizeof payload, "{\"ver\":\"v1\",\"name\":\"%s\",\"pop\":\"%s\",\"transport\":\"softap\"}",
                 w.setup_name, w.pop);
        lv_obj_t *qr = lv_qrcode_create(c);
        lv_qrcode_set_size(qr, CODE);
        lv_qrcode_set_dark_color(qr, lv_color_black());
        lv_qrcode_set_light_color(qr, lv_color_white());
        lv_qrcode_set_quiet_zone(qr, true);
        lv_qrcode_update(qr, payload, strlen(payload));
        lv_obj_set_pos(qr, CODE_PAD, CODE_PAD);
        snprintf(hand, sizeof hand, "or join %s there, code %s", w.setup_name, w.pop);
    }
    step(scr, 0, "On the phone, open the app ESP SoftAP Prov", NULL);
    step(scr, 1, "Read this code with it", hand);
    step(scr, 2, "Pick the network there and type its password", NULL);
    if (j == ST_JOIN_WORKING) {
        snprintf(words, sizeof words, "Joining %s" ST_DOTS, of);
    } else if (waits && j == ST_JOIN_PASSWORD) {
        snprintf(words, sizeof words, "Not let in: type the password again");
    } else if (waits && j >= ST_JOIN_NOT_HEARD) {
        snprintf(words, sizeof words, "Not joined: try again");
    } else if (waits) {
        snprintf(words, sizeof words, "Waiting for it" ST_DOTS);
    } else if (phone_opening()) {
        snprintf(words, sizeof words, "Opening" ST_DOTS);
    } else {
        snprintf(words, sizeof words, "Not waiting any more");
        st_on_tap(st_action(scr, 0, 1, "Wait again", NULL, true), phone_again, NULL);
    }
    const int x = ST_CONTENT_X + CODE + 2 * CODE_PAD + 28;
    st_value_box(scr, x, ST_BODY_Y + 336, ST_CONTENT_X + ST_CONTENT_W - x, "The phone", words);
}

static void phone_left(void) {
    st_platform_wifi_phone(false);
}

const st_page_t st_page_phone = {.name = "phone", .build = build_phone, .left = phone_left};

/* ---- the list, in Settings ----------------------------------------------------------------------------------------- */

#define LIST_Y (ST_BODY_Y + 96 + ST_GAP)
#define LIST_H (ST_ACT_Y - ST_GAP - LIST_Y)
#define ROW_W (ST_DETAIL_W - ST_SCROLL_W - ST_GAP)
#define TICK_W 44

/* The rows keep the order the group opened with, new ones after them: what is heard changes each few seconds, and a row
 * must not move from under a finger */
static char s_order[ST_NETWORKS_MAX][33];
static int s_n_order;
static bool s_tapped;                           /* joined from here with a kept password: refused, its page opens */

void st_wifi_opened(void) {
    s_n_order = 0;
    s_tapped = false;
}

static void order_keep(void) {
    int kept = 0;
    for (int i = 0; i < s_n_order; i++) {
        if (network(s_order[i])) {
            memmove(s_order[kept++], s_order[i], sizeof s_order[0]);
        }
    }
    s_n_order = kept;
    for (int i = 0; i < s_n; i++) {
        bool in = false;
        for (int k = 0; k < kept; k++) {
            in |= strcmp(s_order[k], s_nets[i].name) == 0;
        }
        if (!in && s_n_order < ST_NETWORKS_MAX) {
            st_copy(s_order[s_n_order++], sizeof s_order[0], s_nets[i].name);
        }
    }
}

static void wifi_tap(void *arg) {
    (void)arg;
    st_platform_wifi_on(!st_platform_wifi().on);
    st_nav_refresh();
}

static void page_tap(void *arg) {
    const char *name = s_order[(intptr_t)arg];
    networks_read();
    const st_network_t *n = network(name);
    if (n) {
        open_network(name, false, n->by_itself, F_NONE);
    }
}

static void network_tap(void *arg) {
    const char *name = s_order[(intptr_t)arg];
    networks_read();
    const st_network_t *n = network(name);
    if (!n) {
        return;
    }
    if (n->joined) {
        page_tap(arg);
    } else if (n->known || !n->locked) {
        s_tapped = n->known;
        st_platform_network_join(name, NULL, n->known ? n->by_itself : true, false);
        st_nav_refresh();
    } else {
        open_network(name, false, true, F_PASSWORD);
    }
}

static void phone_tap(void *arg) {
    (void)arg;
    st_nav_go(&st_page_phone, 0);
}

static void add_tap(void *arg) {
    (void)arg;
    open_network("", true, true, F_NAME);
}

static void network_row(lv_obj_t *list, int i, const st_network_t *n) {
    static const lv_image_dsc_t *const SIGNAL[4] = {&st_icon_signal_0, &st_icon_signal_1, &st_icon_signal_2,
                                                    &st_icon_signal_3};
    const int y = i * (96 + ST_GAP), w = ROW_W - (n->known ? 96 + ST_GAP : 0);
    lv_obj_t *r = st_card(list, 0, y, w, 96, st_c->card, true);
    if (n->joined) {
        lv_obj_align(st_icon(r, &st_icon_check, st_c->ink), LV_ALIGN_LEFT_MID, 20, 0);
    }
    lv_obj_t *right = st_run(r, 16);
    if (n->locked) {
        st_icon(right, &st_icon_lock, st_c->ink);
    }
    st_icon(right, SIGNAL[n->strength & 3], st_c->ink);
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -20, 0);
    const st_join_t j = n->joined ? ST_JOIN_NONE : joining(n->name);
    const char *sub = n->joined ? "connected" : j == ST_JOIN_WORKING ? "joining" ST_DOTS :
                      j == ST_JOIN_PASSWORD ? "not let in" : j == ST_JOIN_FAILED ? "no answer" :
                      n->known && !n->strength ? "joined before \xe2\x80\xa2 not heard now" :
                      n->known ? "joined before" : NULL;
    const int x = 20 + TICK_W, room = w - x - 20 - 26 - 16 - 40 - 20;
    st_label(r, x, (96 - ST_LABEL_H) / 2, room, n->name, ST_BODY, sub, false);
    st_on_tap(r, network_tap, (void *)(intptr_t)i);
    st_focus_add(r, false);
    if (n->known) {
        lv_obj_t *page = st_card(list, w + ST_GAP, y, 96, 96, st_c->card, true);
        lv_obj_center(st_icon(page, &st_icon_info, st_c->accent));
        st_on_tap(page, page_tap, (void *)(intptr_t)i);
        st_focus_add(page, false);
    }
}

void st_wifi_group(lv_obj_t *scr) {
    const st_wifi_t w = st_platform_wifi();
    const bool radio = strcmp(w.state, "no radio") != 0;
    lv_obj_t *on = st_switch_row(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, "Wi-Fi", NULL, w.on && radio);
    st_focus_add(on, false);
    if (radio) {
        st_on_tap(on, wifi_tap, NULL);
    }
    if (!radio || !w.on) {
        st_text(scr, ST_DETAIL_X + 20, LIST_Y + 8, ST_DETAIL_W - 40,
                radio ? "Match files, the time and updates over Wi-Fi wait until it is on." :
                "The station's radio does not answer. Switch the station off and on again.", ST_CAP, st_c->caption,
                LV_TEXT_ALIGN_LEFT, 0);
        return;
    }
    networks_read();
    order_keep();
    if (s_n_order == 0) {
        st_label(scr, ST_DETAIL_X + 20, LIST_Y + 8, ST_DETAIL_W - 40, "Looking for networks" ST_DOTS, ST_BODY, NULL, false);
    }
    lv_obj_t *list = st_scroller(scr, ST_DETAIL_X, LIST_Y, ROW_W, LIST_H, ST_DETAIL_X + ST_DETAIL_W - ST_SCROLL_W);
    for (int i = 0; i < s_n_order; i++) {
        network_row(list, i, network(s_order[i]));
        if (s_tapped && joining(s_order[i]) == ST_JOIN_PASSWORD) {      /* the password kept is not its any more */
            s_tapped = false;
            open_network(s_order[i], false, network(s_order[i])->by_itself, F_NONE);
            s_net.asked = true;
        }
    }
    st_nav_list(list, NULL);
    st_on_tap(st_action(scr, 0, 2, "Set up with a phone", NULL, false), phone_tap, NULL);
    st_on_tap(st_action(scr, 1, 2, "Add a network", NULL, false), add_tap, NULL);
}
