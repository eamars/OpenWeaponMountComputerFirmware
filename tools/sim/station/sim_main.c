/*
 * The station on a PC (ADR-035): its own screens, in a 1280 x 720 window or drawn to PNG files.
 *
 *   station_sim [--card DIR] [--world FILE]                       a window: the mouse is a finger, the keys the Tab5's
 *   station_sim [--card DIR] [--world FILE] --snap OUT PAGE...    each page ("match", "stage/3") to OUT/<page>.png
 *   --api: the agent's interface, its requests on stdin and its replies on stdout (see api()), for its stand-in
 *   (tools/station_api); before it --no-resolver for a station without the resolver, --match NAME the match in use,
 *   --setting NAME=VALUE one of the station's settings
 *   --settle MS before --snap: how long each page and its keys run before the picture (450: its motion done)
 *   keys after '+' also take {wind} (the wind rises 1 m/s), {pull} (the rifle's Pull), {tap:X,Y} (a finger
 *   on the screen at X,Y: a press and a release, as a touch, not a key), {turn:DEG} (the station turned right) and
 *   {restart:DEG} (its motion sensor started again, pointing that far right of its new zero), {cal:STEP,PERCENT}
 *   (the compass's routine there, st_cal_step_t) and {xero:MOMENT} (the Xero at a moment of its work, sim_xero)
 *   each page snapped names on stderr any part inside a button that would take its touch ("dead touch"), and any
 *   pixels the redraws left as they were though the page changed them ("stale"); with SIM_DRAWN set, how much of the
 *   screen its last redraw took ("drawn"), so a change drawn in part shows as one
 *   --skin NAME before --snap: wear that skin (standard, claude, deepseek) in place of the world's
 *   --match NAME before --snap: that match folder in use in place of the world's (the world file is not changed)
 *
 * "start" is the screen before the first page (35.23), "start/45" an application loading, at 45 percent. "loader" is the
 * Tab5's loader (35.24), "loader/alone", no_card, nothing, unsaved, many and not_loaded its other cases (loader_sim.c).
 *
 * A page may be followed by keys pressed once it is open, after a '+': "ranges/8+{down}135" opens stage 9's
 * ranges, presses the down arrow, then types 135. Keys by name: {up} {down} {left} {right} {enter} {esc} {tab}
 * {back}. Its picture is named by the page in view once the keys are pressed: OUT/<name>_<arg>.png.
 *
 * The keys: arrows, Enter, Esc, Tab and letters, as on the Tab5's keyboard.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include <SDL.h>

#include "libs/lodepng/lodepng.h"
#include "lvgl.h"
#include "sim_station.h"
#include "cJSON.h"
#include "match_model.h"
#include "st_data.h"
#include "st_api.h"
#include "st_platform.h"
#include "st_nav.h"
#include "st_start.h"
#include "st_ui.h"

/* In snaps, what LVGL's redraws of changed parts leave on the screen, as a panel would keep it */
#define FB_W 1280
#define FB_H 720
static uint8_t s_fb[FB_W * FB_H * 4];
static const char *s_snap_dir;
static long s_drawn_px, s_last_drawn_px;     /* drawn in the refresh going on, and in the last that drew */

static void refr_ready(lv_event_t *e) {
    (void)e;
    if (s_drawn_px) {
        s_last_drawn_px = s_drawn_px;
        s_drawn_px = 0;
    }
}

static void flush_fb(lv_display_t *d, const lv_area_t *area, uint8_t *px) {
    int32_t w = lv_area_get_width(area);
    uint32_t stride = lv_draw_buf_width_to_stride((uint32_t)w, LV_COLOR_FORMAT_XRGB8888);
    for (int32_t y = area->y1; y <= area->y2; y++) {
        memcpy(s_fb + ((size_t)y * FB_W + (size_t)area->x1) * 4, px + (size_t)(y - area->y1) * stride, (size_t)w * 4);
    }
    s_drawn_px += (long)w * lv_area_get_height(area);
    lv_display_flush_ready(d);
}

static uint32_t ticks(void) {
    return SDL_GetTicks();
}

/* ---- the keys -------------------------------------------------------------------------------------------------- */

/* Two objects take the keyboard, so Tab (which LVGL keeps for moving between them) is seen too */
static void key_event(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_KEY) {
        st_nav_key(lv_event_get_key(e));
    } else if (lv_event_get_code(e) == LV_EVENT_FOCUSED) {
        lv_indev_t *indev = lv_indev_active();
        if (indev && lv_indev_get_type(indev) == LV_INDEV_TYPE_KEYPAD) {
            st_nav_key(lv_indev_get_key(indev) == LV_KEY_PREV ? LV_KEY_PREV : LV_KEY_NEXT);
        }
    }
}

static void keys_start(void) {
    lv_group_t *g = lv_group_create();
    for (int i = 0; i < 2; i++) {
        lv_obj_t *catcher = lv_obj_create(lv_layer_sys());
        lv_obj_remove_style_all(catcher);
        lv_obj_set_size(catcher, 0, 0);
        lv_obj_add_event_cb(catcher, key_event, LV_EVENT_KEY, NULL);
        lv_obj_add_event_cb(catcher, key_event, LV_EVENT_FOCUSED, NULL);
        lv_group_add_obj(g, catcher);
    }
    lv_indev_set_group(lv_sdl_keyboard_create(), g);
}

/* ---- snaps ------------------------------------------------------------------------------------------------------ */

/* The whole screen drawn afresh. What is open over the page (a dialog) is on the top layer, which a snapshot of the
 * screen leaves out: it is moved onto the screen for the picture, and back */
static lv_draw_buf_t *screen_drawn(lv_color_format_t cf) {
    lv_obj_t *over[8];
    uint32_t n_over = lv_obj_get_child_count(lv_layer_top());
    n_over = n_over > 8 ? 8 : n_over;
    for (uint32_t i = 0; i < n_over; i++) {
        over[i] = lv_obj_get_child(lv_layer_top(), 0);
        lv_obj_set_parent(over[i], lv_screen_active());
    }
    lv_obj_update_layout(lv_screen_active());
    lv_draw_buf_t *buf = lv_snapshot_take(lv_screen_active(), cf);
    for (uint32_t i = 0; i < n_over; i++) {
        lv_obj_set_parent(over[i], lv_layer_top());
    }
    return buf;
}

/* A part drawn alone may round a pixel by a level or two; anything more is a part left as it was, or one whose look
 * depends on where the parts meet (LVGL's own blur did, and it showed on the Tab5) */
#define STALE_LEVELS 3

/* A part that changed and was not drawn again (35.18's frame keeps its parts between pages): the screen as the
 * redraws left it against the screen drawn afresh; the pixels that differ, named on stderr */
static int stale(const char *name) {
    lv_refr_now(NULL);
    lv_draw_buf_t *buf = screen_drawn(LV_COLOR_FORMAT_XRGB8888);
    if (!buf) {
        return 1;
    }
    long n = 0;
    int x1 = FB_W, y1 = FB_H, x2 = -1, y2 = -1;
    for (int y = 0; y < FB_H; y++) {
        const uint8_t *row = buf->data + (size_t)y * buf->header.stride;
        for (int x = 0; x < FB_W; x++) {
            const uint8_t *a = row + x * 4, *b = s_fb + ((size_t)y * FB_W + (size_t)x) * 4;
            if (abs(a[0] - b[0]) > STALE_LEVELS || abs(a[1] - b[1]) > STALE_LEVELS || abs(a[2] - b[2]) > STALE_LEVELS) {
                n++;
                x1 = x < x1 ? x : x1;
                x2 = x > x2 ? x : x2;
                y1 = y < y1 ? y : y1;
                y2 = y > y2 ? y : y2;
            }
        }
    }
    lv_draw_buf_destroy(buf);
    if (n) {
        fprintf(stderr, "stale %s: %ld pixels not drawn again, in %d,%d to %d,%d\n", name, n, x1, y1, x2, y2);
        if (s_snap_dir) {                       /* the screen as the redraws left it, beside the snap */
            char path[600];
            snprintf(path, sizeof path, "%s/%s_screen.png", s_snap_dir, name);
            unsigned char *rgb = malloc((size_t)FB_W * FB_H * 3);
            for (size_t i = 0; i < (size_t)FB_W * FB_H; i++) {
                rgb[i * 3 + 0] = s_fb[i * 4 + 2];
                rgb[i * 3 + 1] = s_fb[i * 4 + 1];
                rgb[i * 3 + 2] = s_fb[i * 4 + 0];
            }
            unsigned char *png = NULL;
            size_t len = 0;
            FILE *f = lodepng_encode24(&png, &len, rgb, FB_W, FB_H) ? NULL : fopen(path, "wb");
            if (f) {
                fwrite(png, 1, len, f);
                fclose(f);
            }
            lv_free(png);
            free(rgb);
        }
    }
    return n != 0;
}

static int save_png(const char *path) {
    lv_draw_buf_t *buf = screen_drawn(LV_COLOR_FORMAT_RGB888);
    if (!buf) {
        return 1;
    }
    unsigned w = buf->header.w, h = buf->header.h;
    unsigned char *rgb = malloc((size_t)w * h * 3);
    for (unsigned y = 0; y < h; y++) {
        const uint8_t *row = buf->data + (size_t)y * buf->header.stride;
        for (unsigned x = 0; x < w; x++) {          /* LVGL's RGB888 is blue, green, red in memory */
            rgb[(y * w + x) * 3 + 0] = row[x * 3 + 2];
            rgb[(y * w + x) * 3 + 1] = row[x * 3 + 1];
            rgb[(y * w + x) * 3 + 2] = row[x * 3 + 0];
        }
    }
    unsigned char *png = NULL;
    size_t len = 0;
    unsigned err = lodepng_encode24(&png, &len, rgb, w, h);
    free(rgb);
    lv_draw_buf_destroy(buf);
    FILE *f = err ? NULL : fopen(path, "wb");
    if (!f) {
        lv_free(png);
        return 1;
    }
    fwrite(png, 1, len, f);
    fclose(f);
    lv_free(png);
    return 0;
}

/* A part inside something tapped that takes the touch itself, with nothing to do with it, leaves a dead patch on
 * the button (a stage card's name did): each such part is named on stderr for every page snapped */
static const char *kind(const lv_obj_t *obj) {
    const lv_obj_class_t *c = lv_obj_get_class(obj);
    return c == &lv_spangroup_class ? "span group" : c == &lv_label_class ? "label" : c == &lv_image_class ? "image"
         : c == &lv_line_class ? "line" : c == &lv_obj_class ? "box" : "widget";
}

static int dead_touch(lv_obj_t *obj, bool in_tap, const char *page) {
    int dead = 0;
    bool clickable = lv_obj_has_flag(obj, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN);
    bool handled = lv_obj_get_event_count(obj) > 0 || lv_obj_has_flag(obj, LV_OBJ_FLAG_EVENT_BUBBLE);
    if (in_tap && clickable && !handled) {
        lv_area_t a;
        lv_obj_get_coords(obj, &a);
        fprintf(stderr, "dead touch on %s: a %s at %d,%d, %d x %d\n", page, kind(obj), (int)a.x1,
                (int)a.y1, (int)lv_area_get_width(&a), (int)lv_area_get_height(&a));
        dead++;
    }
    bool tap = in_tap || (clickable && handled && obj != lv_screen_active());   /* the screen hears every touch */
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); i++) {
        dead += dead_touch(lv_obj_get_child(obj, (int32_t)i), tap, page);
    }
    return dead;
}

/* A finger for the snaps: {tap:X,Y} presses and lets go through a pointer of its own, so a page sees a touch */
static lv_indev_t *s_finger;
static lv_point_t s_finger_at;
static bool s_finger_down;

static void finger_read(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    data->point = s_finger_at;
    data->state = s_finger_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void tap(int x, int y) {
    if (!s_finger) {
        s_finger = lv_indev_create();
        lv_indev_set_type(s_finger, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(s_finger, finger_read);
    }
    s_finger_at.x = x;
    s_finger_at.y = y;
    s_finger_down = true;
    lv_indev_read(s_finger);
    s_finger_down = false;
    lv_indev_read(s_finger);
}

/* Presses the keys after a page's '+', as the keyboard would */
static void press(const char *keys) {
    static const struct {
        const char *name;
        uint32_t key;
    } NAMED[] = {{"{up}", LV_KEY_UP}, {"{down}", LV_KEY_DOWN}, {"{left}", LV_KEY_LEFT}, {"{right}", LV_KEY_RIGHT},
                 {"{enter}", LV_KEY_ENTER}, {"{esc}", LV_KEY_ESC}, {"{tab}", LV_KEY_NEXT},
                 {"{back}", LV_KEY_BACKSPACE}, {"{del}", LV_KEY_DEL}};
    while (*keys) {
        if (strncmp(keys, "{wind}", 6) == 0) {         /* the wind rises by 1 m/s, as a reading would bring */
            sim_wind_rise(1);
            st_nav_refresh();
            for (int i = 0; i < 3; i++) {
                lv_timer_handler();
            }
            keys += 6;
            continue;
        }
        int tx, ty, used = 0;
        if (sscanf(keys, "{tap:%d,%d}%n", &tx, &ty, &used) == 2 && used > 0) {
            tap(tx, ty);
            for (int i = 0; i < 3; i++) {
                lv_timer_handler();
            }
            keys += used;
            continue;
        }
        double deg;
        int step, percent;
        used = 0;
        if (sscanf(keys, "{cal:%d,%d}%n", &step, &percent, &used) == 2 && used > 0) {
            sim_cal(step, percent);
            st_nav_refresh();
            for (int i = 0; i < 3; i++) {
                lv_timer_handler();
            }
            keys += used;
            continue;
        }
        if ((sscanf(keys, "{turn:%lf}%n", &deg, &used) == 1 || sscanf(keys, "{restart:%lf}%n", &deg, &used) == 1) && used > 0) {
            keys[1] == 't' ? sim_turn(deg) : sim_motion_restart(deg);
            st_nav_refresh();
            for (int i = 0; i < 3; i++) {
                lv_timer_handler();
            }
            keys += used;
            continue;
        }
        char moment[16];
        used = 0;
        if (sscanf(keys, "{xero:%15[a-z_]}%n", moment, &used) == 1 && used > 0) {
            sim_xero(moment);
            st_nav_refresh();
            for (int i = 0; i < 3; i++) {
                lv_timer_handler();
            }
            keys += used;
            continue;
        }
        if (strncmp(keys, "{pull}", 6) == 0) {         /* the rifle's Pull */
            st_data_pulled();
            for (int i = 0; i < 3; i++) {
                lv_timer_handler();
            }
            keys += 6;
            continue;
        }
        uint32_t key = (uint8_t)*keys;
        size_t len = 1;
        for (size_t i = 0; i < sizeof NAMED / sizeof NAMED[0]; i++) {
            if (strncmp(keys, NAMED[i].name, strlen(NAMED[i].name)) == 0) {
                key = NAMED[i].key;
                len = strlen(NAMED[i].name);
            }
        }
        st_nav_key(key);
        for (int i = 0; i < 3; i++) {
            lv_timer_handler();
        }
        keys += len;
    }
}

/* Long enough for a page's motion to finish (35.11: at most 400 ms), or --settle MS to catch it under way */
static uint32_t s_settle_ms = 450;

static void settle(void) {
    uint32_t start = lv_tick_get();
    while (lv_tick_elaps(start) < s_settle_ms) {
        lv_timer_handler();
        SDL_Delay(10);
    }
}

/* The screen before the first page, over the pages: turning, or loading at a percent */
static int start_snap(const char *dir, int percent) {
    lv_obj_t *s = st_start_make(lv_screen_active(), st_start_read(ST_START_PICTURE), percent < 0 ? "Starting" : "Loading",
                                percent < 0 ? NULL : "Planning station", "v1.6.0");
    if (percent >= 0) {
        st_start_percent(s, percent);
    }
    settle();
    char path[600];
    snprintf(path, sizeof path, percent < 0 ? "%s/start.png" : "%s/start_%d.png", dir, percent);
    int failed = save_png(path);
    lv_obj_delete(s);
    printf("%s\n", path);
    return failed;
}

/* One of the loader's pages, on a screen of its own */
static int loader_snap(const char *dir, const char *which, const char *keys) {
    lv_obj_t *station = lv_screen_active(), *s = lv_obj_create(NULL);
    lv_screen_load(s);
    sim_loader(which);
    settle();
    if (keys) {
        press(keys);
        settle();
    }
    char path[600], name[64];
    snprintf(name, sizeof name, "loader_%s%s", which, keys ? "_open" : "");
    snprintf(path, sizeof path, "%s/%s.png", dir, name);
    int failed = dead_touch(s, false, name) + save_png(path);
    lv_screen_load(station);
    lv_obj_delete(s);
    printf("%s\n", path);
    return failed;
}

/* ---- the agent's interface, for its stand-in (tools/station_api) ------------------------------------------------ */

/* --api: requests on stdin, each a line "METHOD TARGET HOST LENGTH" and its body; each answered on stdout by a line
 * "STATUS TYPE LENGTH WAIT_S SCREEN" and its body, through the firmware's own st_api. Ends with stdin. */
static int api(void) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    char problem[160], use[96];
    if (st_platform_setting("match", use, sizeof use) && use[0]) {
        st_data_load(use, problem, sizeof problem);         /* the match in use, as the station starts with it */
    }
    st_api_start();
    char line[700];
    while (fgets(line, sizeof line, stdin)) {
        char method[16], target[600], host[128];
        unsigned long len;
        if (sscanf(line, "%15s %599s %127s %lu", method, target, host, &len) != 4) {
            return 2;
        }
        char *body = malloc(len + 1);
        if (!body || fread(body, 1, len, stdin) != len) {
            return 2;
        }
        body[len] = 0;
        st_api_reply_t r = st_api_handle(method, target, strcmp(host, "-") ? host : NULL, body, len);
        free(body);
        printf("%d %s %lu %d\n", r.status, r.type, (unsigned long)r.len, (int)r.screen);
        fwrite(r.body, 1, r.len, stdout);
        fflush(stdout);
        free(r.body);
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *card = "tools/sim/card", *world = "tools/sim/world.json", *snap = NULL, *match = NULL, *skin = NULL;
    const char *setting = NULL;
    int first_page = argc;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--card") == 0 && i + 1 < argc) {
            card = argv[++i];
        } else if (strcmp(argv[i], "--world") == 0 && i + 1 < argc) {
            world = argv[++i];
        } else if (strcmp(argv[i], "--match") == 0 && i + 1 < argc) {
            match = argv[++i];
        } else if (strcmp(argv[i], "--no-resolver") == 0) {
            sim_no_resolver = true;
        } else if (strcmp(argv[i], "--setting") == 0 && i + 1 < argc) {
            setting = argv[++i];
        } else if (strcmp(argv[i], "--api") == 0) {
            sim_station_set(card, world);
            if (match) {
                st_platform_set_setting("match", match);
            }
            if (setting && strchr(setting, '=')) {
                char name[64];
                snprintf(name, sizeof name, "%.*s", (int)(strchr(setting, '=') - setting), setting);
                st_platform_set_setting(name, strchr(setting, '=') + 1);
            }
            return api();
        } else if (strcmp(argv[i], "--skin") == 0 && i + 1 < argc) {
            skin = argv[++i];
        } else if (strcmp(argv[i], "--settle") == 0 && i + 1 < argc) {
            s_settle_ms = (uint32_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "--snap") == 0 && i + 1 < argc) {
            snap = argv[++i];
            first_page = i + 1;
            break;
        }
    }
    sim_station_set(card, world);
    if (match) {
        st_platform_set_setting("match", match);
    }
    if (skin) {
        st_platform_set_setting("skin", skin);
    }
    lv_init();
    lv_tick_set_cb(ticks);

    if (snap) {
        lv_display_t *d = lv_display_create(1280, 720);
        static uint8_t buf[1280 * 56 * 4];              /* the parts the Tab5 draws a page in: their edges show here too */
        lv_display_set_buffers(d, buf, NULL, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
        lv_display_set_flush_cb(d, flush_fb);
        s_snap_dir = snap;
        lv_display_add_event_cb(d, refr_ready, LV_EVENT_REFR_READY, NULL);
        st_ui_look();
        st_ui_prepare();
        st_ui_start();
        int failed = 0;
        for (int i = first_page; i < argc; i++) {
            char page[512];
            st_copy(page, sizeof page, argv[i]);
            char *keys = strchr(page, '+');
            if (keys) {
                *keys++ = 0;
            }
            if (strncmp(page, "start", 5) == 0) {
                failed += start_snap(snap, page[5] ? atoi(page + 6) : -1);
                continue;
            }
            if (strncmp(page, "loader", 6) == 0) {
                failed += loader_snap(snap, page[6] ? page + 7 : "list", keys);
                continue;
            }
            if (!st_nav_open(page)) {
                fprintf(stderr, "no page %s\n", page);
                failed++;
                continue;
            }
            settle();
            if (keys) {
                press(keys);
                settle();
            }
            /* named by the page in view at the end: its keys may have opened another */
            int arg = 0;
            const st_page_t *now = st_nav_current(&arg);
            char path[600], name[64];
            snprintf(name, sizeof name, "%s/%d", now->name, arg);
            for (char *p = name; *p; p++) {
                *p = *p == '/' ? '_' : *p;
            }
            snprintf(path, sizeof path, "%s/%s.png", snap, name);
            failed += dead_touch(lv_screen_active(), false, name) + dead_touch(lv_layer_top(), false, name);
            failed += stale(name);
            if (getenv("SIM_DRAWN")) {          /* how much of the screen the last redraw took: a part, or all */
                fprintf(stderr, "drawn %s: %ld%%\n", name, s_last_drawn_px * 100 / (FB_W * FB_H));
            }
            failed += save_png(path);
            printf("%s\n", path);
        }
        return failed ? 1 : 0;
    }

    lv_display_t *d = lv_sdl_window_create(1280, 720);
    lv_sdl_window_set_title(d, "OWMC station");
    lv_sdl_mouse_create();
    keys_start();
    st_ui_look();
    st_ui_prepare();
    st_ui_start();
    for (;;) {
        uint32_t wait = lv_timer_handler();
        SDL_Delay(wait < 5 ? wait : 5);
    }
}
