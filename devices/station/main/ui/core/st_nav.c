#include "st_nav.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_frame.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_platform.h"

#define STACK_MAX 12
#define PAGES_MAX 48
#define FOCUS_MAX 64

typedef struct {
    const st_page_t *page;
    int arg;
    bool built;                 /* it has been on the screen: built again, it is one come back to */
} entry_t;

static entry_t s_stack[STACK_MAX];
static int s_depth;
static lv_obj_t *s_base;                    /* under everything: the screen's colour, and a touch on nothing */
static lv_obj_t *s_scr;                     /* over the frame: the page's own objects */
static const st_page_t *s_pages[PAGES_MAX];
static int s_n_pages;
static const st_page_t *s_home;             /* the first page: the root of every path */

static lv_obj_t *s_focus[FOCUS_MAX];
static uint32_t s_focus_key[FOCUS_MAX];     /* its place in reading order: (stamp << 8) | its place in its part */
static int s_n_focus, s_at;
static bool s_keys_in_use;
static void (*s_modal)(uint32_t key);         /* what is open over the page takes the keys */
static bool s_on_row;                           /* Tab put the keys on the actions: the arrows move between them */
static bool s_again;                         /* the page being built is made again in its place, not opened */
static bool s_returned;                      /* the page being built is come back to, from one opened over it */
static bool s_page_moved;                   /* the page's own key moved what is picked: the focus goes with it */

/* A page's parts (st_nav_part): each made by its own function, and made again on its own */
#define PARTS_MAX 16
static struct {
    lv_obj_t *box;
    void (*make)(lv_obj_t *box, int arg);
    int arg;
    uint32_t stamp;
} s_parts[PARTS_MAX];
static int s_n_parts;
static int s_making = -1;                   /* the part being made, or -1: the page */
static uint32_t s_stamp;                    /* reading order: one for each thing the page adds, one for each part */
static uint32_t s_part_sub;                 /* the place within the part being made */
static uint32_t s_gen;                      /* the page made anew: parts of the one before are gone */
static uint32_t s_dirty;                    /* parts to make again */
static bool s_remaking;                     /* a part made again: the focus stays where it was */

#define LISTS_MAX 4
static struct {
    lv_obj_t *list;
    int part;                   /* the part it is in, or -1 */
    lv_obj_t *shown;            /* the row that must be in view, or NULL */
    int32_t x, y;               /* where it was scrolled, kept across the page made again in place */
} s_lists[LISTS_MAX];
static int s_n_lists;

/* ---- the focus ring ----------------------------------------------------------------------------------------------- */

/* The ring is the page's own object, drawn around the thing in focus, so no list's edge cuts it: the thing in focus is
 * always whole in view (the keys scroll a list to it, a touch puts the ring away) */
static lv_obj_t *s_ring;

static void ring(bool on) {
    if (!s_ring) {
        return;
    }
    if (s_at >= 0 && s_at < s_n_focus && st_input_is(s_focus[s_at])) {
        lv_obj_set_hidden(s_ring, true);            /* an input box shows the keys are on it by opening */
        if (on) {
            lv_obj_scroll_to_view(s_focus[s_at], LV_ANIM_OFF);
        }
        st_input_keys(s_focus[s_at], on);
        return;
    }
    if (!on || s_at < 0 || s_at >= s_n_focus) {
        lv_obj_set_hidden(s_ring, true);
        return;
    }
    lv_obj_t *o = s_focus[s_at];
    lv_obj_scroll_to_view(o, LV_ANIM_OFF);          /* the keys' place is always seen: a list scrolls to it */
    lv_area_t a, page;
    lv_obj_get_coords(o, &a);
    lv_obj_get_coords(s_scr, &page);
    lv_obj_set_pos(s_ring, a.x1 - page.x1, a.y1 - page.y1);
    lv_obj_set_size(s_ring, lv_area_get_width(&a), lv_area_get_height(&a));
    lv_obj_set_style_radius(s_ring, lv_obj_get_style_radius(o, 0), 0);
    lv_obj_set_hidden(s_ring, false);
}

static void ring_make(void) {
    s_ring = st_box(s_scr, 0, 0, 1, 1);             /* over the page, taking no touch */
    lv_obj_set_style_outline_width(s_ring, 4, 0);   /* 4 px, a gap of 4 outside the edge */
    lv_obj_set_style_outline_pad(s_ring, 4, 0);
    lv_obj_set_style_outline_color(s_ring, st_c->accent, 0);
    lv_obj_set_style_outline_opa(s_ring, LV_OPA_COVER, 0);
    lv_obj_set_hidden(s_ring, true);
}

void st_nav_list(lv_obj_t *list, lv_obj_t *shown) {
    if (s_n_lists < LISTS_MAX) {
        s_lists[s_n_lists].list = list;
        s_lists[s_n_lists].shown = shown;
        s_lists[s_n_lists].part = s_making;
        s_n_lists++;
    }
}

void st_focus_add(lv_obj_t *obj, bool first) {
    if (s_n_focus >= FOCUS_MAX) {
        return;
    }
    /* in reading order: a part made again puts its things where its things were */
    uint32_t key = s_making >= 0 ? (s_parts[s_making].stamp << 8) | (s_part_sub++ & 0xFF) : ++s_stamp << 8;
    int at = s_n_focus;
    while (at > 0 && s_focus_key[at - 1] > key) {
        at--;
    }
    memmove(&s_focus[at + 1], &s_focus[at], sizeof s_focus[0] * (size_t)(s_n_focus - at));
    memmove(&s_focus_key[at + 1], &s_focus_key[at], sizeof s_focus_key[0] * (size_t)(s_n_focus - at));
    s_focus[at] = obj;
    s_focus_key[at] = key;
    s_n_focus++;
    if (s_at >= at) {
        s_at++;
    }
    if (first && !s_remaking) {
        s_at = at;
    }
}

static void centre_of(lv_obj_t *o, int *x, int *y) {
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    *x = (a.x1 + a.x2) / 2;
    *y = (a.y1 + a.y2) / 2;
}

/* One of the page's actions, in the row at the content's foot (35.21) */
static bool in_row(lv_obj_t *o) {
    return lv_obj_get_user_flag(o, ST_ACTION_FLAG);
}

/* The nearest focusable thing in a direction: along it first, then across */
static void move_in(int dx, int dy, bool row_only) {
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
        if (row_only && !in_row(s_focus[i])) {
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

static void move(int dx, int dy) {
    move_in(dx, dy, false);
}

static void touched(lv_event_t *e) {
    (void)e;
    s_on_row = false;
    if (s_keys_in_use) {
        s_keys_in_use = false;
        ring(false);
    }
}

/* ---- pages -------------------------------------------------------------------------------------------------------- */

/* A list's row in view, scrolled as little as it takes: a row already in view stays */
static void shown_in(lv_obj_t *list, lv_obj_t *row) {
    lv_area_t l, r;
    lv_obj_get_coords(list, &l);
    lv_obj_get_coords(row, &r);
    if (r.y1 >= l.y1 && r.y2 <= l.y2 && r.x1 >= l.x1 && r.x2 <= l.x2) {
        return;
    }
    lv_obj_scroll_to_view(row, LV_ANIM_OFF);
}

static void build_page(void) {
    entry_t *top = &s_stack[s_depth - 1];
    /* the page made again in its place keeps the keys' place: a change of data, a tap or Enter must not move it;
     * when the page's own key moved what is picked (the next rifle), the focus goes where the page puts it */
    static const st_page_t *last_page;
    static int last_arg;
    bool again = last_page == top->page && last_arg == top->arg;
    if (last_page && last_page != top->page && last_page->left) {
        last_page->left();
    }
    int keep = again && !s_page_moved ? s_at : -1;
    s_on_row = s_on_row && keep >= 0;               /* a new page starts with the arrows on its content */
    s_page_moved = false;
    /* and its lists where they were scrolled: a tap, a key or new data must not move what is read */
    int kept = again ? s_n_lists : 0;
    for (int i = 0; i < kept; i++) {
        s_lists[i].x = lv_obj_get_scroll_x(s_lists[i].list);
        s_lists[i].y = lv_obj_get_scroll_y(s_lists[i].list);
    }
    s_n_lists = 0;
    /* the page's objects deleted one by one, so LVGL draws again only where they were; the frame under them stays
     * (st_frame), and a part of it is drawn again only when it changes */
    if (!s_base) {
        s_base = st_box(lv_screen_active(), 0, 0, ST_W, ST_H);
        lv_obj_set_style_bg_opa(s_base, LV_OPA_COVER, 0);
        lv_obj_set_clickable(s_base, true);
        lv_obj_add_event_cb(s_base, touched, LV_EVENT_PRESSED, NULL);
        s_scr = st_box(lv_screen_active(), 0, 0, ST_W, ST_H);
    }
    if (!lv_color_eq(lv_obj_get_style_bg_color(s_base, 0), st_c->screen)) {
        lv_obj_set_style_bg_color(s_base, st_c->screen, 0);     /* a new skin's: set only then, as it redraws all */
    }
    /* a part's box is the page's size: its own objects go first, and it after, unseen, so only they are drawn again */
    for (int p = 0; p < s_n_parts; p++) {
        st_empty(s_parts[p].box);
        lv_display_enable_invalidation(lv_display_get_default(), false);
        lv_obj_delete(s_parts[p].box);
        lv_display_enable_invalidation(lv_display_get_default(), true);
    }
    s_n_parts = 0;
    s_dirty = 0;
    s_gen++;
    s_stamp = 0;
    st_empty(s_scr);
    s_ring = NULL;
    s_n_focus = 0;
    s_at = -1;
    s_again = again;
    s_returned = top->built && !again;
    top->built = true;
    st_frame_begin(s_base);
    uint32_t from = st_quiet_begin(s_scr);      /* its objects marked once each, where they are */
    top->page->build(s_scr, top->arg);
    st_frame_end(-1);
    st_quiet_end(s_scr, from);
    ring_make();
    if (keep >= 0 && keep < s_n_focus) {
        s_at = keep;
    }
    if (s_at < 0 && s_n_focus > 0) {
        s_at = 0;
    }
    last_page = top->page;
    last_arg = top->arg;
    lv_obj_update_layout(s_scr);
    for (int i = 0; i < s_n_lists; i++) {
        if (i < kept) {
            lv_obj_scroll_to(s_lists[i].list, s_lists[i].x, s_lists[i].y, LV_ANIM_OFF);
        }
        if (s_lists[i].shown) {
            shown_in(s_lists[i].list, s_lists[i].shown);
        }
    }
    ring(s_keys_in_use);
}

static uint32_t s_build_ms;
static void rebuild(void);

/* ---- a page's parts ----------------------------------------------------------------------------------------------- */

int st_nav_part(lv_obj_t *parent, void (*make)(lv_obj_t *box, int arg), int arg) {
    if (s_making >= 0 || s_n_parts >= PARTS_MAX) {
        make(parent, arg);                      /* within a part, or past the most: made with what holds it */
        return -1;
    }
    /* its box, the page's size, so its objects are placed as on the page; made unseen, as it shows nothing */
    lv_display_enable_invalidation(lv_display_get_default(), false);
    lv_obj_t *box = st_box(parent, 0, 0, ST_W, ST_H);
    lv_display_enable_invalidation(lv_display_get_default(), true);
    int p = s_n_parts++;
    s_parts[p].box = box;
    s_parts[p].make = make;
    s_parts[p].arg = arg;
    s_parts[p].stamp = ++s_stamp;
    s_making = p;
    s_part_sub = 0;
    make(box, arg);
    s_making = -1;
    return (int)((s_gen & 0xFFFFFF) << 4) | p;
}

static void part_make(int p) {
    uint32_t stamp = s_parts[p].stamp;
    /* where the focus stood in it, by its place there */
    int first = -1, off = -1;
    for (int i = 0; i < s_n_focus; i++) {
        if ((s_focus_key[i] >> 8) == stamp) {
            first = first < 0 ? i : first;
            off = i == s_at ? i - first : off;
        }
    }
    int n = 0, at = -1;
    for (int i = 0; i < s_n_focus; i++) {
        if ((s_focus_key[i] >> 8) == stamp) {
            continue;
        }
        at = i == s_at ? n : at;                /* the focus outside the part: where it is once the part is out */
        s_focus[n] = s_focus[i];
        s_focus_key[n++] = s_focus_key[i];
    }
    s_n_focus = n;
    s_at = at;
    /* its lists, where they were scrolled */
    int32_t sx[LISTS_MAX], sy[LISTS_MAX];
    int saved = 0, kept = 0;
    for (int i = 0; i < s_n_lists; i++) {
        if (s_lists[i].part == p) {
            sx[saved] = lv_obj_get_scroll_x(s_lists[i].list);
            sy[saved++] = lv_obj_get_scroll_y(s_lists[i].list);
            continue;
        }
        s_lists[kept++] = s_lists[i];
    }
    s_n_lists = kept;

    st_frame_begin_part(p);
    st_empty(s_parts[p].box);
    /* made quietly (st_quiet_begin): its objects marked once each, where they are */
    lv_obj_t *box = s_parts[p].box;
    uint32_t from = st_quiet_begin(box);
    s_making = p;
    s_part_sub = 0;
    s_again = true;
    s_remaking = true;
    s_parts[p].make(box, s_parts[p].arg);
    s_remaking = false;
    s_making = -1;
    st_frame_end(p);
    st_quiet_end(box, from);

    if (off >= 0) {
        int start = -1, count = 0;
        for (int i = 0; i < s_n_focus; i++) {
            if ((s_focus_key[i] >> 8) == stamp) {
                start = start < 0 ? i : start;
                count++;
            }
        }
        s_at = count > 0 ? start + (off < count ? off : count - 1) : (s_n_focus > 0 ? 0 : -1);
    }
    lv_obj_update_layout(s_scr);
    for (int i = 0, k = 0; i < s_n_lists; i++) {
        if (s_lists[i].part != p) {
            continue;
        }
        if (k < saved) {
            lv_obj_scroll_to(s_lists[i].list, sx[k], sy[k], LV_ANIM_OFF);
        }
        k++;
        if (s_lists[i].shown) {
            shown_in(s_lists[i].list, s_lists[i].shown);
        }
    }
}

static void parts_later(void *unused) {
    (void)unused;
    uint32_t t = lv_tick_get();
    uint32_t dirty = s_dirty;
    s_dirty = 0;
    for (int p = 0; p < s_n_parts; p++) {
        if (dirty & (1u << p)) {
            part_make(p);
        }
    }
    ring(s_keys_in_use);
    s_build_ms = lv_tick_elaps(t);
}

void st_nav_part_again(int part) {
    if (part < 0 || (uint32_t)part >> 4 != (s_gen & 0xFFFFFF) || (part & 0xF) >= s_n_parts) {
        return;                                 /* a part of a page made anew since, or none */
    }
    if (!s_dirty) {
        lv_async_call(parts_later, NULL);       /* after the tap that asks: its object may be in the part */
    }
    s_dirty |= 1u << (part & 0xF);
}

static void build_now(void) {
    uint32_t t = lv_tick_get();
    build_page();
    s_build_ms = lv_tick_elaps(t);
}

static void build_later(void *unused) {
    (void)unused;
    if (s_depth) {                              /* not before the first page (st_start) */
        build_now();
    }
}

/* A finger down, or a dialog open: not the time to make the page again by itself */
static bool in_use(void) {
    if (s_modal) {
        return true;
    }
    for (lv_indev_t *i = lv_indev_get_next(NULL); i; i = lv_indev_get_next(i)) {
        if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) {
            return true;
        }
    }
    return false;
}

static lv_timer_t *s_waits;                 /* for that to end */

static void waits_step(lv_timer_t *t) {
    if (!in_use()) {
        s_waits = NULL;
        lv_timer_delete(t);
        rebuild();
    }
}

void st_nav_changed(void) {
    if (!in_use()) {
        rebuild();
    } else if (!s_waits) {
        s_waits = lv_timer_create(waits_step, 30, NULL);
    }
}

static uint32_t (*s_now)(void);              /* what the page is made again for (st_nav_watch), and as it was made */
static uint32_t s_was;

static void watch_step(lv_timer_t *t) {
    (void)t;
    const uint32_t now = s_now();
    if (now != s_was) {
        s_was = now;
        st_nav_changed();
    }
}

void st_nav_watch(lv_obj_t *scr, uint32_t (*now)(void), uint32_t ms) {
    s_now = now;
    s_was = now();
    st_timer(st_box(scr, 0, 0, 1, 1), watch_step, ms, NULL);
}

uint32_t st_nav_build_ms(void) {
    return s_build_ms;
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
    } else {
        LV_LOG_ERROR("no room for the page %s: it opens by a tap, not by its name", page->name);
    }
}

static const st_page_t *by_name(const char *name) {
    for (int i = 0; i < s_n_pages; i++) {
        if (strcmp(s_pages[i]->name, name) == 0) {
            return s_pages[i];
        }
    }
    return NULL;
}

void st_nav_start(const st_page_t *home, const st_page_t *first, const st_page_t *second) {
    s_home = home;
    s_depth = 1;
    s_stack[0] = (entry_t){.page = home, .arg = 0};
    if (first) {
        s_stack[s_depth++] = (entry_t){.page = first, .arg = 0};
    }
    if (first && second) {
        s_stack[s_depth++] = (entry_t){.page = second, .arg = 0};
    }
    build_now();
}

void st_nav_go(const st_page_t *page, int arg) {
    if (s_depth < STACK_MAX) {
        s_stack[s_depth++] = (entry_t){.page = page, .arg = arg};
    } else {
        s_stack[s_depth - 1] = (entry_t){.page = page, .arg = arg};
    }
    rebuild();
}

void st_nav_instead(const st_page_t *page, int arg) {
    s_stack[s_depth - 1] = (entry_t){.page = page, .arg = arg};
    rebuild();
}

void st_nav_back(void) {
    if (s_depth > 1) {
        s_depth--;
        rebuild();
    }
}

void st_nav_place(const st_page_t *page) {
    if (!page || !s_home) {
        return;
    }
    s_depth = 1;
    if (page != s_home) {
        s_stack[s_depth++] = (entry_t){.page = page, .arg = 0};
    }
    rebuild();
}

int st_nav_making(void) {
    return s_making;
}

bool st_nav_again(void) {
    return s_again;
}

bool st_nav_returned(void) {
    return s_returned;
}

void st_nav_refresh(void) {
    rebuild();
}

void st_nav_replace(int arg) {
    s_stack[s_depth - 1].arg = arg;
    s_stack[s_depth - 1].built = false;
    rebuild();
}

const st_page_t *st_nav_current(int *arg) {
    if (!s_depth) {
        return NULL;
    }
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
    const st_page_t *p = by_name(name);
    if (!p || !s_home) {
        return false;
    }
    s_depth = 1;                                /* the path from the first page: Back leads there */
    s_stack[0] = (entry_t){.page = s_home, .arg = 0};
    if (p != s_home) {
        s_stack[s_depth++] = (entry_t){.page = p, .arg = arg};
    }
    build_now();
    return true;
}

/* Tab: the keys from the content to the actions and back. On the actions the arrows move between them; in the
 * content they work the page. Where the focus starts on an action (the page's next step) with the keys on the
 * content, the first Tab only gives the actions the keys. */
static void across(void) {
    if (s_at < 0 || s_n_focus == 0) {
        return;
    }
    bool at_row = in_row(s_focus[s_at]);
    if (at_row && !s_on_row) {
        s_on_row = true;
        return;
    }
    for (int i = 0; i < s_n_focus; i++) {
        if (in_row(s_focus[i]) != at_row) {
            ring(false);
            s_at = i;
            ring(true);
            break;
        }
    }
    s_on_row = !at_row;
}

/* The focus on one of the page's actions */
static bool on_row(void) {
    return s_at >= 0 && s_at < s_n_focus && in_row(s_focus[s_at]);
}

void st_nav_modal(void (*key)(uint32_t key)) {
    s_modal = key;
}

lv_obj_t *st_focus_on(void) {
    return s_at >= 0 && s_at < s_n_focus ? s_focus[s_at] : NULL;
}

void st_nav_key(uint32_t key) {
    const bool held = key & ST_KEY_HELD;
    key &= ~ST_KEY_HELD;
    if (s_modal) {
        s_modal(key);
        return;
    }
    if (!s_depth) {
        return;
    }
    entry_t *top = &s_stack[s_depth - 1];
    /* the arrows move within the part that has the focus: on the actions, between them, not the page's rows */
    bool arrow = key == LV_KEY_UP || key == LV_KEY_DOWN || key == LV_KEY_LEFT || key == LV_KEY_RIGHT;
    if (arrow && s_on_row && on_row()) {
        move_in(key == LV_KEY_LEFT ? -1 : key == LV_KEY_RIGHT ? 1 : 0, key == LV_KEY_UP ? -1 : key == LV_KEY_DOWN ? 1 : 0,
                true);
        return;
    }
    if (top->page->key && top->page->key(key, top->arg)) {
        s_page_moved = true;
        return;                                 /* a page's own keys (digits typed, its rows) act at once */
    }
    if (key == LV_KEY_BACKSPACE && !held) {     /* nothing is typed into: Back, as Esc, a page a press */
        st_nav_key(LV_KEY_ESC);
        return;
    }
    if (!s_keys_in_use && (arrow || key == LV_KEY_NEXT || key == LV_KEY_ENTER)) {
        s_keys_in_use = true;
        ring(true);
        return;                                 /* the first of the ring's keys shows where it is */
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
        across();
        break;
    case LV_KEY_ENTER:
        if (s_at >= 0 && s_at < s_n_focus) {
            lv_obj_send_event(s_focus[s_at], LV_EVENT_CLICKED, NULL);
        }
        break;
    case LV_KEY_ESC:
        st_nav_back();
        break;
    case 't': case 'T':                         /* the first page's places, from anywhere (35.8) */
        st_nav_place(by_name("targets"));
        break;
    case 'w': case 'W':
        st_nav_place(by_name("weather"));
        break;
    case 'r': case 'R':
        st_nav_place(by_name("rifles"));
        break;
    case 's': case 'S':
        st_nav_place(by_name("settings"));
        break;
    case 'h': case 'H':
        st_nav_place(by_name("resolver"));
        break;
    case 'd': case 'D':
        st_nav_place(by_name("dope"));
        break;
    case 'o': case 'O':                         /* the status corner's: on, off */
        st_frame_corner();
        break;
    default:
        break;
    }
}
