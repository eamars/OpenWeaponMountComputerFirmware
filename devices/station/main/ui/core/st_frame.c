#include "st_frame.h"

#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_api.h"
#include "st_backdrop.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_nav.h"
#include "st_platform.h"

#define LINE_H 36                               /* a status line's words in its 44 px row */
#define LINE_W (ST_STATUS_COL - ST_GAP)

/* The frame's parts are kept from page to page, each made again only when what it shows changes, so LVGL draws
 * again only the part that changed: a page made again redraws its body, and of the frame only what differs. Each part
 * is a layer, in the order they are drawn: one made again stays under the parts above it. */
enum { L_PICTURE, L_BAND, L_STATUS, L_TITLE, L_ACTIONS, LAYERS };
static lv_obj_t *s_layers[LAYERS];
static unsigned s_flags;                        /* the page's, for the status lines kept live between pages */
static bool s_framed;
static const char *s_title;                     /* the page's, for its width as the status lines change */

static lv_color_t edge_colour(void) {
    uint32_t e = st_backdrop_art[st_theme_skin()].edge;
    return lv_color_hex(e);
}

/* In her skin her paper behind words that lie on her band, so they read on her picture; Standard needs none */
static void veil(lv_obj_t *parent, int x, int y, int w, int h) {
    if (st_theme_skin() == ST_SKIN_STANDARD) {
        return;
    }
    lv_obj_t *v = st_box(parent, x, y, w, h);
    lv_obj_set_style_radius(v, ST_RADIUS, 0);
    lv_obj_set_style_bg_color(v, st_c->screen, 0);
    lv_obj_set_style_bg_opa(v, (lv_opa_t)(0.82 * 255), 0);
}

/* ---- the status lines ---------------------------------------------------------------------------------------------- */

static lv_obj_t *status_row(lv_obj_t *scr, int x, int y) {
    lv_obj_t *row = st_box(scr, x, y, LINE_W, LINE_H);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 4, 0);
    return row;
}

static void gap(lv_obj_t *row) {
    lv_obj_t *g = lv_obj_create(row);
    lv_obj_remove_style_all(g);
    lv_obj_set_size(g, 14, 26);
    lv_obj_set_clickable(g, false);
}

static void words(lv_obj_t *row, lv_obj_t *l) {
    (void)row;
    lv_obj_set_style_margin_left(l, 4, 0);
}

/* A link: its icon's colour and shape (grey with a slash, not connected; orange, connected; green with two waves,
 * messages flowing), never colour alone */
static lv_obj_t *state_line(lv_obj_t *scr, int x, int y, const char *name, st_link_t state, const lv_image_dsc_t *icon,
                            const lv_image_dsc_t *icon_off) {
    lv_obj_t *row = status_row(scr, x, y);
    lv_color_t c = state == ST_LINK_OFF ? st_c->caption : state == ST_LINK_LIVE ? st_c->live : st_c->accent;
    st_icon(row, state == ST_LINK_OFF ? icon_off : icon, c);
    if (state == ST_LINK_LIVE) {
        st_icon(row, &st_icon_waves, c);
    } else {
        gap(row);
    }
    words(row, st_line(row, name, ST_CAP, state == ST_LINK_OFF ? st_c->caption : st_c->ink, 0));
    return row;
}

static lv_obj_t *link_line(lv_obj_t *scr, int x, int y, const char *name, st_link_t state) {
    return state_line(scr, x, y, name, state, &st_icon_bluetooth, &st_icon_bluetooth_off);
}

/* The satellite receiver, as a link (35.35): off, searching, and with a position how good it is in its name's place */
static int gnss_value(void) {
    const st_gnss_t g = st_platform_gnss();
    return g.state == ST_GNSS_FIX ? 1 + (int)ceil(g.error_m) : g.state == ST_GNSS_SEARCHING ? 0 : -1;
}

static lv_obj_t *gnss_line(lv_obj_t *scr, int x, int y, int value) {
    char t[16] = "GNSS";
    if (value > 0) {
        snprintf(t, sizeof t, "\xc2\xb1%d m", value - 1);
    }
    return state_line(scr, x, y, t, value > 0 ? ST_LINK_LIVE : value == 0 ? ST_LINK_QUIET : ST_LINK_OFF, &st_icon_gnss,
                      &st_icon_gnss_off);
}

static lv_obj_t *plain_line(lv_obj_t *scr, int x, int y, const lv_image_dsc_t *icon, lv_color_t ic, const char *name,
                            lv_color_t wc) {
    lv_obj_t *row = status_row(scr, x, y);
    st_icon(row, icon, ic);
    gap(row);
    words(row, st_line(row, name, ST_CAP, wc, LINE_W - 52));      /* an agent's own name may be long */
    return row;
}

/* The battery as full as it is: its case, what is in it, its pole */
#define CELL_W 38
#define CELL_H 22
#define CELL_LINE 3
#define CELL_POLE 4
#define CELL_ROOM (CELL_W - CELL_POLE - 4 * CELL_LINE)

static void battery_icon(lv_obj_t *row, int percent) {
    lv_obj_t *icon = st_box(row, 0, 0, CELL_W + 6, CELL_H);      /* as wide as a link's icon and its waves */
    lv_obj_t *cell = st_box(icon, 0, 0, CELL_W - CELL_POLE, CELL_H);
    lv_obj_set_style_border_width(cell, CELL_LINE, 0);
    lv_obj_set_style_border_color(cell, st_c->ink, 0);
    lv_obj_set_style_border_opa(cell, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(cell, 6, 0);
    lv_obj_t *in[2] = {st_box(icon, 2 * CELL_LINE, 2 * CELL_LINE, LV_MAX(2, CELL_ROOM * LV_CLAMP(0, percent, 100) / 100),
                              CELL_H - 4 * CELL_LINE),
                       st_box(icon, CELL_W - CELL_POLE + 1, (CELL_H - 8) / 2, CELL_POLE - 1, 8)};
    for (int i = 0; i < 2; i++) {
        lv_obj_set_style_bg_color(in[i], st_c->ink, 0);
        lv_obj_set_style_bg_opa(in[i], LV_OPA_COVER, 0);
        lv_obj_set_style_radius(in[i], 1, 0);
    }
}

static lv_obj_t *battery_line(lv_obj_t *scr, int x, int y, int battery) {
    lv_obj_t *row = status_row(scr, x, y);
    battery_icon(row, battery);
    char t[16];
    snprintf(t, sizeof t, "%d%%", battery);
    words(row, battery <= 15 ? st_tag(row, t, ST_CAP) : st_line(row, t, ST_CAP, st_c->ink, 0));
    return row;
}

/* At the top row's right end, two to a column: the battery first, then the Kestrel, the rifle, the GNSS module's receiver
 * where there is one, a wind meter while it gives the wind, Wi-Fi while in use, and the keyboard only when it stops answering */
enum { BATTERY, KESTREL, RIFLE, GNSS, METER, WIFI, KEYS, LINES };

#define AGENT_MS 10000                          /* an agent's name stands so long after its last request (35.22) */

const char *st_agent_here(void) {
    static unsigned requests;
    static uint32_t last;
    static bool here;
    if (st_api_requests() != requests) {
        requests = st_api_requests();
        last = lv_tick_get();
        here = true;
    }
    here = here && lv_tick_elaps(last) < AGENT_MS;
    return here ? (st_api_agent()[0] ? st_api_agent() : "Agent") : NULL;
}

static void lines_shown(unsigned flags, bool shown[LINES]) {
    shown[KEYS] = !st_platform_keyboard();
    shown[WIFI] = (flags & ST_FRAME_WIFI) != 0 || st_agent_here() != NULL;
    shown[METER] = st_platform_weather().meter;          /* a wind meter is a link of its own, while it gives the wind */
    shown[GNSS] = st_platform_gnss().fitted;
    shown[RIFLE] = shown[KESTREL] = true;
    shown[BATTERY] = st_platform_battery() >= 0;
}

/* The status's columns, and so where the title must end */
static int status_cols(unsigned flags) {
    bool shown[LINES];
    lines_shown(flags, shown);
    int n = 0;
    for (int i = 0; i < LINES; i++) {
        n += shown[i];
    }
    return (n + 1) / 2;
}

static int status_x0(unsigned flags) {
    return ST_CONTENT_X + ST_CONTENT_W - status_cols(flags) * ST_STATUS_COL;
}

/* What a status line shows: a link's state, the battery's percent */
static int line_value(int which) {
    switch (which) {
    case RIFLE:
        return (int)st_platform_link(ST_LINK_RIFLE);
    case KESTREL:
        return (int)st_platform_link(ST_LINK_KESTREL);
    case GNSS:
        return gnss_value();
    case BATTERY:
        return st_platform_battery();
    case WIFI:
        return (int)st_words_hash(0, st_agent_here() ? st_agent_here() : "");
    default:
        return 0;
    }
}

static lv_obj_t *line_make(lv_obj_t *parent, int which, int x, int y, int value) {
    switch (which) {
    case KEYS:
        return plain_line(parent, x, y, &st_icon_keys_off, st_c->caption, "Keyboard", st_c->caption);
    case WIFI:
        return plain_line(parent, x, y, &st_icon_wifi, st_c->accent, st_agent_here() ? st_agent_here() : "Wi-Fi",
                          st_c->ink);
    case METER:
        return link_line(parent, x, y, "Wind meter", ST_LINK_LIVE);
    case RIFLE:
        return link_line(parent, x, y, "Rifle", (st_link_t)value);
    case KESTREL:
        return link_line(parent, x, y, "Kestrel", (st_link_t)value);
    case GNSS:
        return gnss_line(parent, x, y, value);
    default:
        return battery_line(parent, x, y, value);
    }
}

/* Each line made again only when it moves or what it shows changes; her veil behind them with their columns */
typedef struct {
    int which, n, value, skin;
} line_key_t;
static line_key_t s_line_keys[LINES];
static lv_obj_t *s_line_objs[LINES];
static lv_obj_t *s_status_veil;                 /* or, where a tap on the corner does something, its button */
static void (*s_on_corner)(void);
static int s_veil_key[2] = {-1, -1};            /* its columns, its skin */

void st_frame_on_corner(void (*tap)(void)) {
    s_on_corner = tap;
}

void st_frame_corner(void) {
    if (s_on_corner) {
        s_on_corner();
    }
}

static void corner_tap(void *arg) {
    (void)arg;
    st_frame_corner();
}

static void status_lines(unsigned flags) {
    bool shown[LINES];
    lines_shown(flags, shown);
    int cols = status_cols(flags), skin = (int)st_theme_skin();
    if (s_veil_key[0] != cols || s_veil_key[1] != skin) {
        if (s_status_veil) {
            lv_obj_delete(s_status_veil);
            s_status_veil = NULL;
        }
        const int x0 = status_x0(flags);
        if (s_on_corner) {
            s_status_veil = st_card(s_layers[L_STATUS], x0 + 4, ST_CONTENT_Y, cols * ST_STATUS_COL - 4, ST_TITLE_H,
                                    st_c->card, true);
            st_on_tap(s_status_veil, corner_tap, NULL);
            lv_obj_move_to_index(s_status_veil, 0);             /* under the lines, which take no touch */
        } else if (skin != ST_SKIN_STANDARD) {
            s_status_veil = st_box(s_layers[L_STATUS], 0, 0, ST_W, ST_BAND_H);
            veil(s_status_veil, x0 + 4, ST_CONTENT_Y, cols * ST_STATUS_COL - 4, ST_TITLE_H);
            lv_obj_move_to_index(s_status_veil, 0);             /* under the lines */
        }
        s_veil_key[0] = cols;
        s_veil_key[1] = skin;
    }
    int n = 0;
    for (int i = 0; i < LINES; i++) {
        if (!shown[i]) {
            continue;
        }
        line_key_t k = {.which = i, .n = n, .value = line_value(i), .skin = skin};
        if (!s_line_objs[n] || memcmp(&k, &s_line_keys[n], sizeof k) != 0) {
            if (s_line_objs[n]) {
                lv_obj_delete(s_line_objs[n]);
            }
            int x = ST_CONTENT_X + ST_CONTENT_W - (n / 2 + 1) * ST_STATUS_COL + ST_GAP;
            int y = ST_CONTENT_Y + 8 + (n % 2) * ST_STATUS_LINE;
            uint32_t from = st_quiet_begin(s_layers[L_STATUS]);
            s_line_objs[n] = line_make(s_layers[L_STATUS], i, x, y, k.value);
            st_quiet_end(s_layers[L_STATUS], from);
            s_line_keys[n] = k;
        }
        n++;
    }
    for (; n < LINES; n++) {
        if (s_line_objs[n]) {
            lv_obj_delete(s_line_objs[n]);
            s_line_objs[n] = NULL;
        }
    }
}

/* ---- the picture under the page, her band behind the top row ---------------------------------------------------- */

static void back_tap(void *arg) {
    (void)arg;
    st_nav_back();
}

static int s_picture_skin = -1;

static void picture(void) {
    if (s_picture_skin == (int)st_theme_skin()) {
        return;
    }
    st_empty(s_layers[L_PICTURE]);
    const lv_image_dsc_t *page = st_backdrop_page();
    if (page) {
        uint32_t from = st_quiet_begin(s_layers[L_PICTURE]);
        lv_obj_t *img = lv_image_create(s_layers[L_PICTURE]);
        lv_image_set_src(img, page);
        lv_obj_set_pos(img, 0, 0);
        lv_obj_set_clickable(img, false);
        st_quiet_end(s_layers[L_PICTURE], from);
    }
    s_picture_skin = (int)st_theme_skin();
}

static st_mood_t mood_of(unsigned flags) {
    return flags & ST_FRAME_WORRIED ? ST_MOOD_WORRIED : flags & ST_FRAME_SENT ? ST_MOOD_SENT : ST_MOOD_READY;
}

static int s_band_key[3] = {-1, -1, -1};        /* its skin, its mood, the title's end */

/* Where the title's words begin, and how wide they may be: to the status */
#define TITLE_WORDS_X (ST_TITLE_X + 8)

static int title_room(unsigned flags) {
    return status_x0(flags) - ST_GAP - TITLE_WORDS_X - 8;
}

/* Her world in landscape behind the top row (35.21), in her mood as the stage stands (35.20), coming in after the page's
 * title; Standard's row is plain */
static void band(const char *title, unsigned flags) {
    int end = 0;
    if (title && (flags & ST_FRAME_BACK) && st_theme_skin() != ST_SKIN_STANDARD) {
        const int w = st_text_width(title, ST_BODY), room = title_room(flags);
        end = TITLE_WORDS_X + (w < room ? w : room) + ST_GAP;
    }
    int k[3] = {(int)st_theme_skin(), (int)mood_of(flags), end};
    if (memcmp(k, s_band_key, sizeof k) == 0) {
        return;
    }
    st_empty(s_layers[L_BAND]);
    const lv_image_dsc_t *b = st_backdrop_band(mood_of(flags), end);
    if (b) {
        uint32_t from = st_quiet_begin(s_layers[L_BAND]);
        lv_obj_t *img = lv_image_create(s_layers[L_BAND]);
        lv_image_set_src(img, b);
        lv_obj_set_pos(img, 0, 0);
        lv_obj_set_clickable(img, false);
        st_quiet_end(s_layers[L_BAND], from);
    }
    memcpy(s_band_key, k, sizeof k);
}

/* ---- the title ---------------------------------------------------------------------------------------------------- */

typedef struct {
    int skin, end;                              /* where the status begins: the title flexes to it */
    bool back;
    char title[95];
} title_key_t;
static title_key_t s_title_key = {.skin = -1};
static lv_obj_t *s_back;

/* Back, then the page's name, from Back to the status; the first page has neither */
static void title_line(const char *title, bool back, unsigned flags) {
    title_key_t k;
    memset(&k, 0, sizeof k);
    k.skin = (int)st_theme_skin();
    k.back = back;
    k.end = status_x0(flags) - ST_GAP;
    bool fits = snprintf(k.title, sizeof k.title, "%s", back && title ? title : "") < (int)sizeof k.title;
    if (!fits || memcmp(&k, &s_title_key, sizeof k) != 0) {
        lv_obj_t *l = s_layers[L_TITLE];
        st_empty(l);
        uint32_t from = st_quiet_begin(l);
        s_back = NULL;
        if (back) {
            s_back = st_back(l, ST_CONTENT_X, ST_CONTENT_Y);
            st_on_tap(s_back, back_tap, NULL);
            st_page_title(l, TITLE_WORDS_X, ST_CONTENT_Y, title_room(flags), title, NULL, ST_BODY);   /* a long name cut short */
        }
        st_quiet_end(l, from);
        memcpy(&s_title_key, &k, sizeof k);
        if (!fits) {
            s_title_key.skin = -1;              /* too long to tell from another: made again each time */
        }
    }
    if (s_back) {
        st_focus_add(s_back, false);
    }
}

/* ---- the actions -------------------------------------------------------------------------------------------------- */

/* Each place kept while the next page has the same action there (its tap is the new page's) */
#define SLOTS 8
typedef struct {
    int skin, x;
    char label[40];
    char sub[40];
} slot_key_t;
static struct {
    lv_obj_t *obj;
    bool claimed;                               /* by the page being made */
    int owner;                                  /* the page's part that asked for it (st_nav_part), or -1 */
    slot_key_t key;
} s_slots[SLOTS];

int st_list_foot(int n) {
    bool under = n > 0 && st_action_x(0, n) < ST_CONTENT_X + ST_LIST_W;
    return ST_BODY_Y + (under ? ST_BODY_ACT_H : ST_BODY_H);
}

lv_obj_t *st_standing(lv_obj_t *scr, int i, int n) {
    lv_obj_t *b = st_card(scr, st_action_x(i, n), ST_ACT_Y, ST_ACT_W, ST_ACT_H, st_c->card, false);
    lv_obj_set_user_flag(b, ST_ACTION_FLAG, true);
    return b;
}

static lv_obj_t *action_make(lv_obj_t *parent, int x, const char *label, const char *sub) {
    lv_obj_t *b = st_card(parent, x, ST_ACT_Y, ST_ACT_W, ST_ACT_H, st_c->card, true);
    st_centred(b, label, ST_BODY, st_c->ink, sub, st_c->caption, ST_CAP);
    lv_obj_set_user_flag(b, ST_ACTION_FLAG, true);
    return b;
}

static void live(lv_timer_t *t) {
    (void)t;
    if (s_framed) {
        status_lines(s_flags);
        if (status_x0(s_flags) - ST_GAP != s_title_key.end) {
            title_line(s_title, (s_flags & ST_FRAME_BACK) != 0, s_flags);  /* a line came or went: the title follows */
        }
    }
}

void st_frame_begin(lv_obj_t *base) {
    if (!s_layers[0]) {
        for (int i = 0; i < LAYERS; i++) {
            s_layers[i] = st_box(base, 0, 0, ST_W, ST_H);   /* takes no touch: its parts do */
        }
        lv_timer_create(live, 1000, NULL);  /* the status lines as they stand, between pages too */
    }
    for (int i = 0; i < SLOTS; i++) {
        s_slots[i].claimed = false;
    }
}

void st_frame_begin_part(int part) {
    for (int i = 0; i < SLOTS; i++) {
        if (s_slots[i].owner == part) {
            s_slots[i].claimed = false;
        }
    }
}

void st_frame_end(int part) {
    for (int i = 0; i < SLOTS; i++) {
        if (s_slots[i].obj && !s_slots[i].claimed && (part < 0 || s_slots[i].owner == part)) {
            lv_obj_delete(s_slots[i].obj);
            s_slots[i].obj = NULL;
        }
    }
}

void st_frame(lv_obj_t *scr, const char *title, unsigned flags) {
    (void)scr;                                  /* the frame's parts are its own, under the page */
    s_flags = flags;
    s_title = title;
    s_framed = true;
    picture();
    band(title, flags);
    status_lines(flags);
    title_line(title, (flags & ST_FRAME_BACK) != 0, flags);
}

lv_obj_t *st_action(lv_obj_t *scr, int i, int n, const char *label, const char *sub, bool next) {
    slot_key_t k;
    memset(&k, 0, sizeof k);
    k.skin = (int)st_theme_skin();
    k.x = st_action_x(i, n);
    bool fits = snprintf(k.label, sizeof k.label, "%s", label ? label : "") < (int)sizeof k.label &&
                snprintf(k.sub, sizeof k.sub, "%s", sub ? sub : "") < (int)sizeof k.sub;
    lv_obj_t *b;
    if (i < 0 || i >= SLOTS || s_slots[i].claimed) {
        b = action_make(scr, k.x, label, sub);      /* a place the frame does not keep: the page's own */
    } else {
        if (s_slots[i].obj && fits && memcmp(&k, &s_slots[i].key, sizeof k) == 0) {
            b = s_slots[i].obj;
            st_tap_clear(b);
        } else {
            if (s_slots[i].obj) {
                lv_obj_delete(s_slots[i].obj);
            }
            uint32_t from = st_quiet_begin(s_layers[L_ACTIONS]);
            b = action_make(s_layers[L_ACTIONS], k.x, label, sub);
            st_quiet_end(s_layers[L_ACTIONS], from);
            s_slots[i].obj = b;
            memcpy(&s_slots[i].key, &k, sizeof k);
            if (!fits) {
                s_slots[i].key.skin = -1;
            }
        }
        s_slots[i].claimed = true;
        s_slots[i].owner = st_nav_making();
    }
    st_focus_add(b, next);
    return b;
}

lv_obj_t *st_glass(lv_obj_t *parent, int x, int y, int w, int h) {
    const st_backdrop_art_t *a = &st_backdrop_art[st_theme_skin()];
    lv_obj_t *g = st_box(parent, x, y, w, h);
    lv_obj_set_style_radius(g, ST_RADIUS, 0);
    lv_obj_set_style_bg_color(g, lv_color_make(250, 250, 247), 0);
    /* solid, not blurred: LVGL draws a blurred widget again whole for any change within it (a key on the screen's
     * keyboard, 225 ms on the Tab5), and without the blur the page's words read through it. Solid, what it covers
     * is not drawn at all. */
    lv_obj_set_style_bg_opa(g, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g, a->edge_w, 0);
    lv_obj_set_style_border_color(g, edge_colour(), 0);
    lv_obj_set_style_border_opa(g, a->edge_opa, 0);
    lv_obj_set_style_shadow_width(g, 40, 0);
    lv_obj_set_style_shadow_offset_y(g, 8, 0);
    lv_obj_set_style_shadow_color(g, lv_color_black(), 0);
    lv_obj_set_style_shadow_opa(g, (lv_opa_t)(0.2 * 255), 0);
    return g;
}

void st_raised(lv_obj_t *obj) {
    lv_obj_set_style_bg_color(obj, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(obj, (lv_opa_t)(0.35 * 255), 0);
    lv_obj_set_style_radius(obj, ST_RADIUS, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
}

/* ---- the numpad ------------------------------------------------------------------------------------------------- */

#define PAD_KEY 112
#define PAD_GAP 16
#define PAD_HEAD 96
#define PAD_W (2 * 16 + 4 * PAD_KEY + 3 * PAD_GAP)
#define PAD_H (16 + PAD_HEAD + 16 + 4 * PAD_KEY + 3 * PAD_GAP + 16)

static void (*s_pad_key)(uint32_t key);
static char s_pad_what[48], s_pad_unit[8], s_pad_value[16];
static bool s_pad_kept;                         /* the value as the field held it, nothing typed yet */
static int s_pad_head = -1;                     /* its part: what is typed (st_nav_part) */

static void part_again(int part);

static void pad_tap(void *arg) {
    if (s_pad_key) {
        s_pad_key((uint32_t)(uintptr_t)arg);
    }
}

/* Its head: the field's name, what is typed */
static void pad_head(lv_obj_t *pad, int arg) {
    (void)arg;
    lv_obj_t *head = st_input(pad, 16, 16, PAD_W - 32, PAD_HEAD, &(st_input_t){
        .caption = s_pad_what, .over = true, .value = s_pad_value, .unit = s_pad_unit, .open = true, .kept = s_pad_kept, .held = true});
    lv_obj_set_clickable(head, false);
}

void st_numpad(lv_obj_t *scr, const char *what, const char *value, const char *unit, const char *sign,
               void (*key)(uint32_t key)) {
    const struct {
        const char *label;
        uint32_t key;
    } KEYS[4][4] = {{{"1", '1'}, {"2", '2'}, {"3", '3'}, {"Delete", LV_KEY_BACKSPACE}},
                    {{"4", '4'}, {"5", '5'}, {"6", '6'}, {"Cancel", LV_KEY_ESC}},
                    {{"7", '7'}, {"8", '8'}, {"9", '9'}, {"OK", LV_KEY_ENTER}},
                    {{sign ? sign : "\xe2\x88\x92", '-'}, {"0", '0'}, {".", '.'}, {NULL, 0}}};
    s_pad_key = key;
    st_copy(s_pad_what, sizeof s_pad_what, what);
    st_copy(s_pad_unit, sizeof s_pad_unit, unit);
    st_copy(s_pad_value, sizeof s_pad_value, value);
    int px = ST_CONTENT_X + ST_CONTENT_W - PAD_W, py = (720 - PAD_H) / 2;
    lv_obj_t *pad = st_glass(scr, px, py, PAD_W, PAD_H);
    lv_obj_set_scrollable(pad, false);
    s_pad_head = st_nav_part(pad, pad_head, 0);
    int ky = 16 + PAD_HEAD + 16;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (!KEYS[r][c].label) {
                continue;
            }
            int x = 16 + c * (PAD_KEY + PAD_GAP), y = ky + r * (PAD_KEY + PAD_GAP);
            lv_obj_t *b;
            if (KEYS[r][c].key == LV_KEY_ENTER) {               /* OK, two keys high: the main action */
                b = st_main(pad, x, y, PAD_KEY, 2 * PAD_KEY + PAD_GAP);
                st_centred(b, "OK", ST_BODY, st_c->on, NULL, st_c->on, ST_CAP);
            } else {
                b = st_card(pad, x, y, PAD_KEY, PAD_KEY, st_c->card, true);
                bool word = strlen(KEYS[r][c].label) > 3;
                st_centred(b, KEYS[r][c].label, word ? ST_CAP : 40, st_c->ink, NULL, st_c->ink, ST_CAP);
            }
            if (KEYS[r][c].key == LV_KEY_BACKSPACE) {
                st_on_tap_held(b, pad_tap, (void *)(uintptr_t)KEYS[r][c].key);
            } else {
                st_on_tap(b, pad_tap, (void *)(uintptr_t)KEYS[r][c].key);
            }
        }
    }
}

void st_numpad_typed(const char *value, const char *unit, bool kept) {
    s_pad_kept = kept;
    st_copy(s_pad_value, sizeof s_pad_value, value);
    if (unit) {
        st_copy(s_pad_unit, sizeof s_pad_unit, unit);
    }
    part_again(s_pad_head);
}

/* ---- the keyboard ---------------------------------------------------------------------------------------------- */

#define KB_KEY_W 108
#define KB_KEY_H 96
#define KB_GAP 12
#define KB_HEAD 80
#define KB_W (2 * 16 + 10 * KB_KEY_W + 9 * KB_GAP)
#define KB_H (16 + KB_HEAD + 16 + 5 * KB_KEY_H + 4 * KB_GAP + 16)

#define KB_CAPS 1                                   /* Aa and #+=: the keyboard's own keys, never sent */
#define KB_SYMBOLS 2

typedef struct {
    const char *label;
    uint32_t key;
    int span;                                       /* keys wide */
} kb_key_t;

static void (*s_kb_key)(uint32_t key);
static bool s_kb_caps, s_kb_symbols;
static const char *s_kb_what, *s_kb_done;       /* what is typed, and what its main key says */
static char s_kb_words[256];                    /* the longest field's: a stage's notes */
static int s_kb_head = -1, s_kb_keys = -1;      /* its parts: what is typed, and the keys (st_nav_part) */
static lv_obj_t *s_kb_letters[26], *s_kb_aa;    /* Aa changes these in place: only they are drawn again */
static char s_kb_chars[26];
static int s_kb_n_letters;

/* A part made again; one that is not a part (the keyboard made within another) is made with the page */
static void part_again(int part) {
    if (part < 0) {
        st_nav_refresh();
    } else {
        st_nav_part_again(part);
    }
}

static void kb_tap(void *arg) {
    uint32_t k = (uint32_t)(uintptr_t)arg;
    if (k == KB_CAPS) {
        s_kb_caps = !s_kb_caps;
        for (int i = 0; i < s_kb_n_letters; i++) {
            char t[2] = {s_kb_caps ? (char)(s_kb_chars[i] - 'a' + 'A') : s_kb_chars[i], 0};
            lv_label_set_text(s_kb_letters[i], t);
        }
        lv_obj_set_style_bg_color(s_kb_aa, s_kb_caps ? st_c->current : st_c->card, 0);
        return;
    }
    if (k == KB_SYMBOLS) {
        s_kb_symbols = !s_kb_symbols;
        part_again(s_kb_keys);
        return;
    }
    if (k == LV_KEY_ESC || k == LV_KEY_ENTER) {
        s_kb_caps = s_kb_symbols = false;           /* the next keyboard opens in small letters */
    }
    if (s_kb_key) {
        s_kb_key(k >= 'a' && k <= 'z' && s_kb_caps ? k - 'a' + 'A' : k);
    }
}

/* Its top: what is typed, named */
static void kb_head(lv_obj_t *kb, int arg) {
    (void)arg;
    lv_obj_t *head = st_box(kb, 16, 16, KB_W - 32, KB_HEAD);
    st_input_look(head, true);
    lv_obj_set_style_radius(head, ST_RADIUS, 0);
    lv_obj_t *line = st_run(head, 20);              /* its name, then its words so far, on one line */
    lv_obj_align(line, LV_ALIGN_LEFT_MID, 16, 0);
    char cut[96];
    st_line(line, s_kb_what, ST_CAP, st_c->accent, 0);
    st_typed(line, st_tail(s_kb_words, ST_BODY, KB_W - 100 - st_text_width(s_kb_what, ST_CAP), cut, sizeof cut), NULL,
             NULL, ST_BODY, ST_TYPED_OPEN);
}

/* Its keys: the letters small or capitals, as Aa stands, or the symbols */
static void kb_keys(lv_obj_t *kb, int arg) {
    (void)arg;
    static const char *const LETTERS[4] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
    static const char *const SYMBOLS[4] = {"!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.?/~", "`<>"};
    const char *const *rows = s_kb_symbols ? SYMBOLS : LETTERS;
    s_kb_n_letters = 0;
    int y0 = 16 + KB_HEAD + 16;
    for (int r = 0; r < 5; r++) {
        int y = y0 + r * (KB_KEY_H + KB_GAP), x = 16;
        /* each row's keys: (label, key, span in keys) */
        kb_key_t keys[11];
        int n = 0;
        static char letters[4][10][2];
        if (r == 4) {
            keys[n++] = (kb_key_t){"Cancel", LV_KEY_ESC, 2};
            keys[n++] = (kb_key_t){s_kb_symbols ? "abc" : "#+=", KB_SYMBOLS, 1};
            keys[n++] = (kb_key_t){"Space", ' ', 5};
            keys[n++] = (kb_key_t){s_kb_done, LV_KEY_ENTER, 2};
        } else {
            if (r == 3 && !s_kb_symbols) {
                keys[n++] = (kb_key_t){"Aa", KB_CAPS, 1};
            }
            for (int i = 0; rows[r][i]; i++) {
                char c = rows[r][i];
                letters[r][i][0] = c >= 'a' && c <= 'z' && s_kb_caps ? (char)(c - 'a' + 'A') : c;
                letters[r][i][1] = 0;
                keys[n++] = (kb_key_t){letters[r][i], (uint32_t)c, 1};
            }
            if (r == 2) {
                keys[n++] = (kb_key_t){"Delete", LV_KEY_BACKSPACE, 1};
            } else if (r == 3 && !s_kb_symbols) {
                keys[n++] = (kb_key_t){".", '.', 1};
                keys[n++] = (kb_key_t){"\xe2\x88\x92", '-', 1};
            }
        }
        for (int k = 0; k < n; k++) {
            int w = keys[k].span * KB_KEY_W + (keys[k].span - 1) * KB_GAP;
            lv_obj_t *b;
            if (keys[k].key == LV_KEY_ENTER) {
                b = st_main(kb, x, y, w, KB_KEY_H);
                st_centred(b, keys[k].label, ST_BODY, st_c->on, NULL, st_c->on, ST_CAP);
            } else {
                bool on = keys[k].key == KB_CAPS && s_kb_caps;
                b = st_card(kb, x, y, w, KB_KEY_H, on ? st_c->current : st_c->card, true);
                bool word = strlen(keys[k].label) > 3;
                st_centred(b, keys[k].label, word ? ST_CAP : ST_BODY, st_c->ink, NULL, st_c->ink, ST_CAP);
                uint32_t c = keys[k].key;
                if (c >= 'a' && c <= 'z' && s_kb_n_letters < 26) {      /* its words: the card's column's first */
                    lv_obj_t *l = lv_obj_get_child(lv_obj_get_child(b, 0), 0);
                    /* the key's width, small or capital: Aa marks one area a key, not two (LVGL keeps 32, then
                     * draws the whole screen) */
                    lv_obj_set_width(l, w);
                    s_kb_chars[s_kb_n_letters] = (char)c;
                    s_kb_letters[s_kb_n_letters++] = l;
                } else if (c == KB_CAPS) {
                    s_kb_aa = b;
                }
            }
            if (keys[k].key == LV_KEY_BACKSPACE) {
                st_on_tap_held(b, kb_tap, (void *)(uintptr_t)keys[k].key);
            } else {
                st_on_tap(b, kb_tap, (void *)(uintptr_t)keys[k].key);
            }
            x += w + KB_GAP;
        }
    }
}

void st_keyboard(lv_obj_t *scr, const char *what, const char *words, const char *done, void (*key)(uint32_t key)) {
    s_kb_key = key;
    s_kb_done = done;
    s_kb_what = what;
    st_copy(s_kb_words, sizeof s_kb_words, words);
    int kx = (ST_W - KB_W) / 2, ky = ST_H - 16 - KB_H;
    lv_obj_t *kb = st_glass(scr, kx, ky, KB_W, KB_H);
    lv_obj_set_scrollable(kb, false);
    s_kb_head = st_nav_part(kb, kb_head, 0);
    s_kb_keys = st_nav_part(kb, kb_keys, 0);
}

void st_keyboard_typed(const char *words) {
    st_copy(s_kb_words, sizeof s_kb_words, words);
    part_again(s_kb_head);
}

/* ---- the dialog ------------------------------------------------------------------------------------------------- */

#define DIALOG_W ST_SHEET_W
#define DIALOG_H 400
#define D_PAD 16
#define D_TITLE_H 80
#define D_BUTTON_W ((DIALOG_W - 3 * D_PAD) / 2)
#define D_BUTTON_H 96
#define D_PLAIN_H (D_TITLE_H + D_BUTTON_H + 3 * D_PAD)      /* a question that is all in its title */

/* One dialog at a time: a question (Cancel, Confirm), something said, with one button (st_tell), or a sheet whose
 * content is a page's own (st_sheet) */
static struct {
    lv_obj_t *veil;
    lv_obj_t *said;                             /* its words */
    lv_obj_t *button[2];
    int buttons, at;                            /* the keys' place; -1 until a key moves it */
    void (*yes)(void *arg);                     /* the last button's */
    void *arg;
} s_ask;

/* The page has been drawn since the last dialog went: until then the screen still shows that dialog, and one opened in
 * its place at once, a question from the corner's sheet, stands on the picture already made */
static bool s_page_seen = true;

static void drawn(lv_event_t *e) {
    (void)e;
    s_page_seen |= !s_ask.veil;
}

static void ask_close(void) {
    st_nav_modal(NULL);
    if (s_ask.veil) {
        lv_obj_delete(s_ask.veil);
        s_page_seen = false;
    }
    memset(&s_ask, 0, sizeof s_ask);
}

static void ask_cancel(void *arg) {
    (void)arg;
    ask_close();
}

static void ask_confirm(void *arg) {
    (void)arg;
    void (*yes)(void *) = s_ask.yes;
    void *yes_arg = s_ask.arg;
    ask_close();
    if (yes) {
        yes(yes_arg);
    }
}

static void ask_ring(void) {
    for (int i = 0; i < s_ask.buttons; i++) {
        lv_obj_set_style_outline_width(s_ask.button[i], i == s_ask.at ? 4 : 0, 0);
    }
}

static void ask_key(uint32_t key) {
    if (s_ask.buttons == 1) {                   /* said, not asked: Enter presses its button once it is ringed */
        if (key == LV_KEY_ENTER && s_ask.at == 0) {
            ask_confirm(NULL);
        } else {
            s_ask.at = 0;
            ask_ring();
        }
    } else if (key == LV_KEY_ESC || key == LV_KEY_BACKSPACE) {
        ask_cancel(NULL);
    } else if (key == LV_KEY_ENTER) {
        if (s_ask.at == 1) {
            ask_confirm(NULL);
        } else {
            ask_cancel(NULL);
        }
    } else if (key == LV_KEY_LEFT || key == LV_KEY_RIGHT || key == LV_KEY_NEXT || key == LV_KEY_PREV ||
               key == LV_KEY_UP || key == LV_KEY_DOWN) {
        s_ask.at = s_ask.at < 0 ? 0 : 1 - s_ask.at;     /* the first key shows where the focus is */
        ask_ring();
    }
}

/* Its sheet, h high, over the page */
static lv_obj_t *dialog_open(int buttons, int h) {
    ask_close();
    s_ask.at = -1;
    s_ask.buttons = buttons;
    s_ask.said = NULL;
    /* the page behind, a picture of it blurred and dimmed, over the page on its own screen, so what it covers is not
     * drawn; it takes every touch, so nothing on the page reacts */
    static const lv_image_dsc_t *behind;
    static bool watched;
    if (!watched) {
        lv_display_add_event_cb(lv_display_get_default(), drawn, LV_EVENT_REFR_READY, NULL);
        watched = true;
    }
    behind = s_page_seen || !behind ? st_backdrop_behind() : behind;
    lv_obj_t *veil = st_box(lv_screen_active(), 0, 0, ST_W, ST_H);
    lv_obj_set_clickable(veil, true);
    if (behind) {
        lv_obj_t *picture = lv_image_create(veil);
        lv_image_set_src(picture, behind);
        lv_obj_set_clickable(picture, false);
    } else {
        lv_obj_set_style_bg_color(veil, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(veil, LV_OPA_50, 0);
    }
    s_ask.veil = veil;
    lv_obj_t *d = st_glass(veil, (ST_W - DIALOG_W) / 2, (ST_H - h) / 2, DIALOG_W, h);
    lv_obj_set_scrollable(d, false);
    st_nav_modal(ask_key);
    return d;
}

static void dialog_button(lv_obj_t *d, int i, int x, int y, int w, const char *words, bool red, void (*tap)(void *arg)) {
    lv_obj_t *b = st_card(d, x, y, w, D_BUTTON_H, red ? st_c->danger : st_c->card, true);
    st_centred(b, words, ST_BODY, red ? st_c->on : st_c->ink, NULL, st_c->ink, ST_CAP);
    lv_obj_set_style_outline_pad(b, 4, 0);
    lv_obj_set_style_outline_color(b, st_c->accent, 0);
    lv_obj_set_style_outline_opa(b, LV_OPA_COVER, 0);
    st_on_tap(b, tap, (void *)(intptr_t)i);
    s_ask.button[i] = b;
}

/* cancel NULL: one button, the whole width. danger: what it does can't be undone */
static void dialog(const char *title, const char *words, const char *cancel, const char *confirm, bool danger,
                   void (*yes)(void *arg), void *arg) {
    const bool plain = !words || !words[0];
    const int h = plain ? D_PLAIN_H : DIALOG_H;
    lv_obj_t *d = dialog_open(cancel ? 2 : 1, h);
    s_ask.yes = yes;
    s_ask.arg = arg;
    int w = DIALOG_W - 2 * D_PAD;
    lv_obj_t *t = st_text(d, D_PAD, D_PAD, w, title, ST_BODY, st_c->ink, LV_TEXT_ALIGN_LEFT, 40);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(t, D_TITLE_H);
    if (!plain) {
        s_ask.said = st_text(d, D_PAD, D_PAD + D_TITLE_H, w, words, cancel ? ST_CAP : ST_BODY, cancel ? st_c->soft : st_c->ink,
                             LV_TEXT_ALIGN_LEFT, cancel ? 32 : 40);
    }
    int by = h - D_PAD - D_BUTTON_H;
    for (int i = 0; i < s_ask.buttons; i++) {
        const bool last = i == s_ask.buttons - 1;
        dialog_button(d, i, D_PAD + i * (D_BUTTON_W + D_PAD), by, cancel ? D_BUTTON_W : w, last ? confirm : cancel,
                      last && danger, last ? ask_confirm : ask_cancel);
    }
}

lv_obj_t *st_sheet(int h, void (*key)(uint32_t key)) {
    lv_obj_t *d = dialog_open(0, h);
    st_nav_modal(key);
    return d;
}

void st_sheet_close(void) {
    ask_close();
}

void st_dialog_close(void) {
    if (s_ask.buttons != 1) {
        ask_close();
    }
}

void st_ask(const char *title, const char *lost, const char *confirm, void (*yes)(void *arg), void *arg) {
    dialog(title, lost, "Cancel", confirm, true, yes, arg);
}

void st_offer(const char *title, const char *words, const char *no, const char *action, void (*yes)(void *arg), void *arg) {
    dialog(title, words, no, action, false, yes, arg);
}

bool st_dialog_open(void) {
    return s_ask.veil != NULL;
}

void st_tell(const char *title, const char *words, const char *action, void (*act)(void *arg)) {
    dialog(title, words, NULL, action, false, act, NULL);
}

void st_tell_words(const char *words) {
    if (s_ask.said && s_ask.buttons == 1) {
        lv_label_set_text(s_ask.said, words);
    }
}

void st_tell_end(void) {
    if (s_ask.buttons == 1) {
        ask_close();
    }
}
