#include "st_nav.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_icons.h"
#include "st_kit.h"
#include "st_platform.h"

#define STACK_MAX 12
#define PAGES_MAX 32
#define FOCUS_MAX 64

typedef struct {
    const st_page_t *page;
    int arg;
    bool from_card;             /* opened from a card: where it grew from, to shrink home on Back */
    lv_area_t card;
} entry_t;

typedef enum { MOVE_NONE, MOVE_GROW, MOVE_SHRINK } move_t;
static move_t s_move;                       /* asked for by the last step, done by the next build */
static bool s_shape_grows;
static lv_area_t s_move_card;
static lv_obj_t *s_shape;                   /* the card's shape in motion, over the page; never in the way */

static entry_t s_stack[STACK_MAX];
static int s_depth;
static lv_obj_t *s_scr;
static const st_page_t *s_pages[PAGES_MAX];
static int s_n_pages;
static st_page_t s_parts[4];                /* the parts' first pages, set by the views */
static bool s_has_part[4];

static lv_obj_t *s_focus[FOCUS_MAX];
static int s_n_focus, s_at;
static bool s_keys_in_use;

/* ---- the focus ring ----------------------------------------------------------------------------------------------- */

static void ring(bool on) {
    if (s_at < 0 || s_at >= s_n_focus) {
        return;
    }
    lv_obj_t *o = s_focus[s_at];
    lv_obj_set_style_outline_width(o, on ? 4 : 0, 0);
    lv_obj_set_style_outline_pad(o, 4, 0);
    lv_obj_set_style_outline_color(o, st_c->accent, 0);
    lv_obj_set_style_outline_opa(o, LV_OPA_COVER, 0);
}

void st_focus_add(lv_obj_t *obj, bool first) {
    if (s_n_focus < FOCUS_MAX) {
        if (first) {
            s_at = s_n_focus;
        }
        s_focus[s_n_focus++] = obj;
    }
}

static void centre_of(lv_obj_t *o, int *x, int *y) {
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    *x = (a.x1 + a.x2) / 2;
    *y = (a.y1 + a.y2) / 2;
}

/* The nearest focusable thing in a direction: along it first, then across */
static void move(int dx, int dy) {
    if (s_at < 0 || s_n_focus == 0) {
        return;
    }
    int x0, y0, best = -1;
    long best_d = 0;
    centre_of(s_focus[s_at], &x0, &y0);
    for (int i = 0; i < s_n_focus; i++) {
        if (i == s_at) {
            continue;
        }
        int x, y;
        centre_of(s_focus[i], &x, &y);
        long along = (long)(x - x0) * dx + (long)(y - y0) * dy;
        long across = labs((long)(x - x0) * dy) + labs((long)(y - y0) * dx);
        if (along <= 0) {
            continue;
        }
        long d = along + 3 * across;
        if (best < 0 || d < best_d) {
            best = i;
            best_d = d;
        }
    }
    if (best >= 0) {
        ring(false);
        s_at = best;
        ring(true);
    }
}

static void touched(lv_event_t *e) {
    (void)e;
    if (s_keys_in_use) {
        s_keys_in_use = false;
        ring(false);
    }
}

/* ---- pages -------------------------------------------------------------------------------------------------------- */

/* ---- where a page came from (35.11): the card grows into the page, Back shrinks it home ---------------------------- */

static void shape_step(void *obj, int32_t v) {
    /* v from 0 to 1000: the card's place to the page's when growing, the reverse when shrinking */
    int32_t k = s_shape_grows ? v : 1000 - v;
    const lv_area_t page = {ST_X0, ST_EDGE, ST_X0 + ST_CW - 1, 640 - 1};
    lv_obj_set_pos(obj, s_move_card.x1 + (page.x1 - s_move_card.x1) * k / 1000,
                   s_move_card.y1 + (page.y1 - s_move_card.y1) * k / 1000);
    lv_obj_set_size(obj, lv_area_get_width(&s_move_card) + (lv_area_get_width(&page) - lv_area_get_width(&s_move_card)) * k / 1000,
                    lv_area_get_height(&s_move_card) + (lv_area_get_height(&page) - lv_area_get_height(&s_move_card)) * k / 1000);
    /* it gives way at the end, faded over its last part; shrinking, it also comes in faded, as the page it leaves
     * is already gone */
    int32_t opa = v >= 700 ? 255 * (1000 - v) / 300 : s_shape_grows ? 255 : 255 * v / 700;
    lv_obj_set_style_bg_opa(obj, (lv_opa_t)opa, 0);
}

static void shape_done(lv_anim_t *a) {
    lv_obj_delete(a->var);
    s_shape = NULL;
}

static void shape_stop(void) {
    if (s_shape) {
        lv_anim_delete(s_shape, NULL);
        lv_obj_delete(s_shape);
        s_shape = NULL;
    }
}

static void shape_start(void) {
    s_shape = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_shape);
    lv_obj_set_clickable(s_shape, false);           /* a tap during it acts at once, on the page under it */
    lv_obj_set_style_bg_color(s_shape, st_c->current, 0);
    lv_obj_set_style_radius(s_shape, ST_RADIUS, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_shape);
    lv_anim_set_values(&a, 0, 1000);
    lv_anim_set_duration(&a, 200);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, shape_step);
    lv_anim_set_completed_cb(&a, shape_done);
    shape_step(s_shape, 0);
    lv_anim_start(&a);
}

static void build_now(void) {
    entry_t *top = &s_stack[s_depth - 1];
    /* the page made again in its place keeps the keys' place: a change of data must not move it */
    static const st_page_t *last_page;
    static int last_arg;
    bool again = last_page == top->page && last_arg == top->arg;
    int keep = again ? s_at : -1;
    shape_stop();
    if (s_scr) {
        lv_obj_delete(s_scr);
    }
    s_n_focus = 0;
    s_at = -1;
    s_scr = st_box(lv_screen_active(), 0, 0, ST_W, ST_H);
    lv_obj_set_style_bg_color(s_scr, st_c->screen, 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    lv_obj_set_clickable(s_scr, true);
    lv_obj_add_event_cb(s_scr, touched, LV_EVENT_PRESSED, NULL);
    top->page->build(s_scr, top->arg);
    if (keep >= 0 && keep < s_n_focus) {
        s_at = keep;
    }
    if (s_at < 0 && s_n_focus > 0) {
        s_at = 0;
    }
    last_page = top->page;
    last_arg = top->arg;
    lv_obj_update_layout(s_scr);
    ring(s_keys_in_use);
    if (s_move != MOVE_NONE) {
        s_shape_grows = s_move == MOVE_GROW;
        s_move = MOVE_NONE;
        shape_start();
    }
}

static void build_later(void *unused) {
    (void)unused;
    build_now();
}

static void rebuild(void) {
    lv_async_call(build_later, NULL);
}

void st_nav_register(const st_page_t *page) {
    for (int i = 0; i < s_n_pages; i++) {
        if (s_pages[i] == page) {
            return;
        }
    }
    if (s_n_pages < PAGES_MAX) {
        s_pages[s_n_pages++] = page;
    }
    if (!s_has_part[page->part]) {
        s_parts[page->part] = *page;            /* the first page registered for a part is its first page */
        s_has_part[page->part] = true;
    }
}

void st_nav_start(const st_page_t *first, int arg) {
    s_depth = 1;
    s_stack[0] = (entry_t){.page = first, .arg = arg};
    build_now();
}

void st_nav_go(const st_page_t *page, int arg) {
    if (s_depth < STACK_MAX) {
        s_stack[s_depth++] = (entry_t){.page = page, .arg = arg};
    } else {
        s_stack[s_depth - 1] = (entry_t){.page = page, .arg = arg};
    }
    s_move = MOVE_NONE;
    rebuild();
}

void st_nav_go_from(const st_page_t *page, int arg, lv_obj_t *card) {
    st_nav_go(page, arg);
    entry_t *top = &s_stack[s_depth - 1];
    top->from_card = true;
    lv_obj_get_coords(card, &top->card);
    s_move = MOVE_GROW;
    s_move_card = top->card;
}

void st_nav_back(void) {
    if (s_depth > 1) {
        entry_t *gone = &s_stack[s_depth - 1];
        s_move = gone->from_card ? MOVE_SHRINK : MOVE_NONE;
        s_move_card = gone->card;
        s_depth--;
        rebuild();
    }
}

void st_nav_part(st_part_t part) {
    if (!s_has_part[part]) {
        return;
    }
    s_move = MOVE_NONE;
    s_depth = 1;
    s_stack[0] = (entry_t){.page = &s_parts[part], .arg = 0};
    rebuild();
}

void st_nav_refresh(void) {
    s_move = MOVE_NONE;
    rebuild();
}

void st_nav_replace(int arg) {
    s_stack[s_depth - 1].arg = arg;
    s_move = MOVE_NONE;
    rebuild();
}

const st_page_t *st_nav_current(int *arg) {
    if (arg) {
        *arg = s_stack[s_depth - 1].arg;
    }
    return s_stack[s_depth - 1].page;
}

bool st_nav_open(const char *path) {
    char name[32];
    const char *slash = strchr(path, '/');
    size_t n = slash ? (size_t)(slash - path) : strlen(path);
    if (n >= sizeof name) {
        return false;
    }
    memcpy(name, path, n);
    name[n] = 0;
    int arg = slash ? atoi(slash + 1) : 0;
    for (int i = 0; i < s_n_pages; i++) {
        if (strcmp(s_pages[i]->name, name) == 0) {
            const st_page_t *p = s_pages[i];
            s_depth = 1;
            s_stack[0] = (entry_t){.page = &s_parts[p->part], .arg = 0};
            if (p != &s_parts[p->part] && strcmp(p->name, s_parts[p->part].name) != 0) {
                s_stack[s_depth++] = (entry_t){.page = p, .arg = arg};
            } else {
                s_stack[0].arg = arg;
            }
            build_now();
            return true;
        }
    }
    return false;
}

void st_nav_key(uint32_t key) {
    entry_t *top = &s_stack[s_depth - 1];
    if (top->page->key && top->page->key(key, top->arg)) {
        return;                                 /* a page's own keys (digits typed, its rows) act at once */
    }
    if (!s_keys_in_use) {
        s_keys_in_use = true;
        ring(true);
        return;                                 /* the first key shows where the focus is */
    }
    switch (key) {
    case LV_KEY_UP:
        move(0, -1);
        break;
    case LV_KEY_DOWN:
        move(0, 1);
        break;
    case LV_KEY_LEFT:
        move(-1, 0);
        break;
    case LV_KEY_RIGHT:
        move(1, 0);
        break;
    case LV_KEY_NEXT:
        if (s_n_focus > 0) {
            ring(false);
            s_at = (s_at + 1) % s_n_focus;
            ring(true);
        }
        break;
    case LV_KEY_ENTER:
        if (s_at >= 0 && s_at < s_n_focus) {
            lv_obj_send_event(s_focus[s_at], LV_EVENT_CLICKED, NULL);
        }
        break;
    case LV_KEY_ESC:
        st_nav_back();
        break;
    case 'm': case 'M':
        st_nav_part(ST_PART_MATCH);
        break;
    case 'w': case 'W':
        st_nav_part(ST_PART_WEATHER);
        break;
    case 'r': case 'R':
        st_nav_part(ST_PART_RIFLES);
        break;
    case 's': case 'S':
        st_nav_part(ST_PART_SETTINGS);
        break;
    default:
        break;
    }
}

/* ---- the rail ----------------------------------------------------------------------------------------------------- */

static void part_tap(void *arg) {
    st_nav_part((st_part_t)(intptr_t)arg);
}

static void link_line(lv_obj_t *col, const char *name, st_link_t state) {
    lv_obj_t *row = lv_obj_create(col);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, 36);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 4, 0);
    lv_color_t c = state == ST_LINK_OFF ? st_c->caption : state == ST_LINK_LIVE ? st_c->live : st_c->accent;
    st_icon(row, state == ST_LINK_OFF ? &st_icon_bluetooth_off : &st_icon_bluetooth, c);
    if (state == ST_LINK_LIVE) {
        st_icon(row, &st_icon_waves, c);
    } else {
        lv_obj_t *gap = lv_obj_create(row);
        lv_obj_remove_style_all(gap);
        lv_obj_set_size(gap, 14, 26);
    }
    lv_obj_t *l = st_line(row, name, ST_CAP, state == ST_LINK_OFF ? st_c->caption : st_c->ink, 0);
    lv_obj_set_style_margin_left(l, 4, 0);
}

void st_rail(lv_obj_t *scr, st_part_t current) {
    static const struct {
        const lv_image_dsc_t *icon;
        const char *label;
    } PARTS[] = {
        {&st_icon_match, "Match"}, {&st_icon_weather, "Weather"}, {&st_icon_rifles, "Rifles"},
        {&st_icon_settings, "Settings"},
    };
    for (int i = 0; i < 4; i++) {
        lv_obj_t *c = st_card(scr, ST_EDGE, ST_EDGE + i * (122 + ST_GAP), ST_RAIL_W, 122,
                              i == (int)current ? st_c->current : st_c->card, true);
        lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(c, 10, 0);
        st_icon(c, PARTS[i].icon, st_c->accent);
        st_line(c, PARTS[i].label, ST_BODY, st_c->ink, 0);
        st_on_tap(c, part_tap, (void *)(intptr_t)i);
    }
    /* the links and the battery: information, not buttons */
    lv_obj_t *col = st_box(scr, ST_EDGE + 4, 590, ST_RAIL_W - 4, 704 - 590);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    link_line(col, "Rifle", st_platform_link(ST_LINK_RIFLE));
    link_line(col, "Kestrel", st_platform_link(ST_LINK_KESTREL));
    int battery = st_platform_battery();
    if (battery >= 0) {
        lv_obj_t *row = lv_obj_create(col);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_SIZE_CONTENT, 36);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 4, 0);
        st_icon(row, &st_icon_battery, st_c->ink);
        lv_obj_t *gap = lv_obj_create(row);
        lv_obj_remove_style_all(gap);
        lv_obj_set_size(gap, 14, 26);
        char t[16];
        snprintf(t, sizeof t, "%d%%", battery);
        lv_obj_t *l = battery <= 15 ? st_tag(row, t, ST_CAP) : st_line(row, t, ST_CAP, st_c->ink, 0);
        lv_obj_set_style_margin_left(l, 4, 0);
    }
}
