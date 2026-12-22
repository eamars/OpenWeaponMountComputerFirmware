/*
 * The shot timer's screens on a PC (ADR-036 step 4): its own run and face (devices/timer/main/services/tm_run.c and
 * main/ui/tm_ui.c), against tools/sim/timer's stand-ins for the StopWatch.
 *
 *   timer_sim                         a window the frame's size (tm_screen.h), the round in it; the mouse is a finger, and the keys:
 *                                       b  the blue button (held 1 s or more: a hold)    y  the yellow button
 *                                       s  a shot heard                                  t  the timer: IPSC, PRS
 *   timer_sim --snap OUT NAME=SCRIPT...  each script played from a fresh start, then drawn to OUT/NAME.png
 *
 * A script is steps by commas: b (blue), B (blue held), y (yellow), ipsc, prs (the timer), w<ms> (time passes),
 * beep (time passes to the beep), @<ms> (time passes to ms after the beep, then a shot is heard), s (a shot now).
 * Example: ipsc_running=b,beep,@1380,@1610,@1840 is three shots of a string.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "her_view.h"
#include "tm_kit.h"
#include "libs/lodepng/lodepng.h"
#include "lvgl.h"
#include "sim_timer.h"
#include "tm_platform.h"
#include "tm_run.h"
#include "tm_settings.h"
#include "tm_ui.h"


static void flush_none(lv_display_t *d, const lv_area_t *area, uint8_t *px) {
    (void)area;
    (void)px;
    lv_display_flush_ready(d);
}

/* In a window the clock is the window's; in a snap, the script's */
static bool s_script_clock;

static uint32_t ticks(void) {
    return s_script_clock ? (uint32_t)sim_timer_ms() : SDL_GetTicks();
}

/* ---- snaps ---------------------------------------------------------------------------------------------------------- */

static int save_png(const char *path) {
    lv_obj_update_layout(lv_screen_active());
    lv_draw_buf_t *buf = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB888);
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

/* The skin OWMC_HER names */
static uint8_t skin(void) {
    const char *girl = getenv("OWMC_HER");
    return !girl ? TM_SKIN_STANDARD : strcmp(girl, "claude") == 0 ? TM_SKIN_CLAUDE
                 : strcmp(girl, "deepseek") == 0 ? TM_SKIN_DEEPSEEK : TM_SKIN_STANDARD;
}

static void wear(void) {
    tm_settings_t st = *tm_settings();
    st.skin = skin();
    tm_settings_set(&st);
}

/* Time passes in 10 ms steps, the run's clock ticking and LVGL drawing as on the device */
static void pass(uint64_t ms) {
    uint64_t end = sim_timer_ms() + ms;
    while (sim_timer_ms() < end) {
        uint64_t step = end - sim_timer_ms() < 10 ? end - sim_timer_ms() : 10;
        sim_timer_set_ms(sim_timer_ms() + step);
        tm_run_tick();
        lv_timer_handler();
    }
}

/* A finger put down and lifted, through LVGL as on the device */
static lv_point_t s_finger;
static bool s_down;

static void finger_cb(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    data->point = s_finger;
    data->state = s_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void tap(int x, int y) {
    static lv_indev_t *finger;
    if (!finger) {
        finger = lv_indev_create();
        lv_indev_set_type(finger, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(finger, finger_cb);
    }
    s_finger = (lv_point_t){x, y};
    s_down = true;
    pass(100);
    s_down = false;
    pass(300);
}

/* Drawn from one height to another and held there: a list caught on its way */
static void drag(int from, int to) {
    tap(TM_ROUND_R, 20);                    /* the finger made, off the rows */
    s_finger = (lv_point_t){TM_ROUND_R, from};
    s_down = true;
    pass(60);
    for (int i = 1; i <= 20; i++) {
        s_finger.y = from + (to - from) * i / 20;
        pass(20);
    }
}

static int play(char *script) {
    for (char *step = strtok(script, ","); step; step = strtok(NULL, ",")) {
        if (strcmp(step, "b") == 0) {
            if (!tm_ui_wake()) {
                tm_ui_button(TM_BUTTON_BLUE, false);
            }
        } else if (strcmp(step, "B") == 0) {            /* a press held 1 s */
            tm_ui_button(TM_BUTTON_BLUE, false);
            pass(1000);
            tm_ui_button(TM_BUTTON_BLUE, true);
        } else if (strcmp(step, "y") == 0) {
            if (!tm_ui_wake()) {
                tm_ui_button(TM_BUTTON_YELLOW, false);
            }
        } else if (strcmp(step, "ipsc") == 0) {
            tm_run_set_timer(TM_TIMER_IPSC);
        } else if (strcmp(step, "prs") == 0) {
            tm_run_set_timer(TM_TIMER_PRS);
        } else if (strcmp(step, "beep") == 0) {
            for (int i = 0; i < 600 && tm_run_get()->state == TM_STATE_STANDBY; i++) {
                pass(10);
            }
        } else if (strncmp(step, "wifi=", 5) == 0) {    /* its state; .new: no network given to it; .gave: it gave up */
            sim_timer_wifi(atoi(step + 5), !strstr(step, ".new"), strstr(step, ".gave") != NULL);
        } else if (step[0] == 'w') {
            pass((uint64_t)atoll(step + 1));
        } else if (step[0] == '@') {
            const tm_run_t *r = tm_run_get();
            uint64_t at = r->beep_sample / (TM_SAMPLE_RATE / 1000) + (uint64_t)atoll(step + 1);
            if (r->state != TM_STATE_RUNNING || at < sim_timer_ms()) {
                fprintf(stderr, "step %s: not running, or that time has passed\n", step);
                return 1;
            }
            pass(at - sim_timer_ms());
            sim_timer_sound(-5.0f);
        } else if (step[0] == '~') {                    /* a sound of that level, dBFS: ~-17 */
            sim_timer_sound((float)atof(step + 1));
        } else if (strncmp(step, "page:", 5) == 0) {                    /* a page, straight to it */
            static const struct {
                const char *name;
                tk_page_id_t id;
            } PAGES[] = {{"menu", TK_PAGE_MENU}, {"settings", TK_PAGE_SETTINGS}, {"mic", TK_PAGE_MICROPHONE},
                         {"gun", TK_PAGE_GUN}, {"apart", TK_PAGE_APART}, {"screen", TK_PAGE_SCREEN}, {"skin", TK_PAGE_SKIN},
                         {"bright", TK_PAGE_BRIGHTNESS}, {"power", TK_PAGE_POWER}, {"offafter", TK_PAGE_OFF_AFTER},
                         {"version", TK_PAGE_VERSION}, {"sound", TK_PAGE_SOUND},
                         {"tone", TK_PAGE_TONE}, {"par", TK_PAGE_PAR}, {"goingoff", TK_PAGE_GOING_OFF}, {"stage", TK_PAGE_STAGE},
                         {"wifi", TK_PAGE_WIFI}, {"code", TK_PAGE_WIFI_CODE},
                         {"battery", TK_PAGE_POWER_SETTINGS}, {"darkafter", TK_PAGE_DARK_AFTER}};
            for (size_t i = 0; i < sizeof PAGES / sizeof PAGES[0]; i++) {
                if (strcmp(step + 5, PAGES[i].name) == 0) {
                    tk_open(PAGES[i].id, 0);
                }
            }
            pass(30);
        } else if (strncmp(step, "gun=", 4) == 0) {
            tm_settings_t st = *tm_settings();
            st.gun = (uint8_t)atoi(step + 4);
            tm_settings_set(&st);
            tm_platform_shot_line(tm_gun_line_db((tm_gun_t)st.gun));
        } else if (strncmp(step, "bat=", 4) == 0) {     /* the battery, percent: before what shows it */
            sim_timer_battery(atoi(step + 4));
            tk_rebuild_soon();
        } else if (strcmp(step, "hello") == 0) {        /* past her hello */
            pass(3600);
        } else if (strncmp(step, "clock+", 6) == 0) {   /* hours gone by while it was off */
            sim_timer_clock((uint32_t)atoi(step + 6) * 3600);
        } else if (strncmp(step, "par=", 4) == 0) {
            tm_settings_t st = *tm_settings();
            st.par_ms = (uint32_t)atoi(step + 4);
            tm_settings_set(&st);
            tk_rebuild_soon();
        } else if (strcmp(step, "usb") == 0) {
            sim_timer_usb(true);
        } else if (strcmp(step, "charge") == 0) {
            sim_timer_charging(true);
        } else if (strcmp(step, "fell") == 0) {         /* a firmware did not start */
            sim_timer_fell_back(true);
        } else if (strncmp(step, "tap=", 4) == 0) {     /* a finger, on the round: tap=233.150 */
            const char *dot = strchr(step, '.');
            tap(atoi(step + 4), dot ? atoi(dot + 1) : 0);
        } else if (strncmp(step, "drag=", 5) == 0) {    /* a finger drawn and held: drag=360.300 */
            const char *dot = strchr(step, '.');
            drag(atoi(step + 5), dot ? atoi(dot + 1) : 0);
        } else if (strncmp(step, "press=", 6) == 0) {   /* a finger put down and kept there: press=120.256, until lift */
            const char *dot = strchr(step, '.');
            tap(TM_ROUND_R, 20);
            s_finger = (lv_point_t){atoi(step + 6), dot ? atoi(dot + 1) : 0};
            s_down = true;
            pass(50);
        } else if (strcmp(step, "lift") == 0) {
            s_down = false;
            pass(900);
        } else if (strncmp(step, "off=", 4) == 0) {     /* the setting, tm_off_after_t */
            tm_settings_t st = *tm_settings();
            st.off_after = (uint8_t)atoi(step + 4);
            tm_settings_set(&st);
        } else if (strncmp(step, "apart=", 6) == 0) {   /* the setting, tm_apart_t */
            tm_settings_t st = *tm_settings();
            st.apart = (uint8_t)atoi(step + 6);
            tm_settings_set(&st);
        } else if (strncmp(step, "dark=", 5) == 0) {    /* the setting, tm_dark_after_t */
            tm_settings_t st = *tm_settings();
            st.dark_after = (uint8_t)atoi(step + 5);
            tm_settings_set(&st);
        } else if (strncmp(step, "upd=", 4) == 0) {     /* the update: its state, and the percent after a dot: upd=7.45 */
            const char *dot = strchr(step, '.');
            sim_timer_update(atoi(step + 4), dot ? atoi(dot + 1) : -1);
        } else if (strncmp(step, "idle=", 5) == 0) {    /* dark after that many ms */
            tm_ui_idle_after((uint32_t)atoi(step + 5));
        } else if (strcmp(step, "red") == 0) {          /* the red button held */
            tm_ui_power_menu();
        } else if (strcmp(step, "s") == 0) {
            sim_timer_sound(-5.0f);
        } else {
            fprintf(stderr, "unknown step %s\n", step);
            return 1;
        }
        lv_timer_handler();
    }
    pass(30);
    return 0;
}

static int snaps(const char *out, int n, char **items) {
    s_script_clock = true;
    lv_display_t *d = lv_display_create(TM_SCREEN_W, TM_SCREEN_H);
    static uint8_t buf[TM_SCREEN_W * 60 * 4];
    lv_display_set_buffers(d, buf, NULL, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(d, flush_none);
    her_pack_start(skin());
    int failed = 0;
    for (int i = 0; i < n; i++) {
        char item[2048];
        snprintf(item, sizeof item, "%s", items[i]);
        char *script = strchr(item, '=');
        if (script) {
            *script++ = '\0';
        }
        sim_timer_set_ms(1000);
        s_down = false;
        sim_timer_battery(82);
        sim_timer_charging(false);
        sim_timer_update(TM_UPDATE_NONE, -1);
        sim_timer_fell_back(false);
        sim_timer_wifi(TM_WIFI_JOINED, true, false);
        tm_platform_remote(false);
        tm_settings_load();
        wear();
        tm_run_init();
        tm_ui_start();
        if (script && *script && play(script)) {
            failed++;
            continue;
        }
        char path[600];
        snprintf(path, sizeof path, "%s/%s.png", out, item);
        failed += save_png(path);
        printf("%s\n", path);
    }
    return failed ? 1 : 0;
}

/* ---- the window ----------------------------------------------------------------------------------------------------- */

/* The keys, watched as LVGL's SDL driver reads its events (a poll here would take the mouse's from it) */
static int key_watch(void *ctx, SDL_Event *e) {
    (void)ctx;
    static uint32_t blue_down;
    if (e->type == SDL_KEYDOWN && !e->key.repeat) {
        switch (e->key.keysym.sym) {
        case SDLK_b:
            blue_down = SDL_GetTicks();
            tm_ui_button(TM_BUTTON_BLUE, false);
            break;
        case SDLK_y: tm_ui_button(TM_BUTTON_YELLOW, false); break;
        case SDLK_s: sim_timer_sound(-5.0f); break;
        case SDLK_t: tm_run_set_timer(tm_run_get()->timer == TM_TIMER_IPSC ? TM_TIMER_PRS : TM_TIMER_IPSC); break;
        default: break;
        }
    } else if (e->type == SDL_KEYUP && e->key.keysym.sym == SDLK_b && blue_down) {
        if (SDL_GetTicks() - blue_down >= 1000) {
            tm_ui_button(TM_BUTTON_BLUE, true);    /* the device sends it at the 1 s mark; here, on the release */
        }
        blue_down = 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    lv_init();
    lv_tick_set_cb(ticks);
    if (argc >= 3 && strcmp(argv[1], "--snap") == 0) {
        return snaps(argv[2], argc - 3, argv + 3);
    }
    lv_display_t *d = lv_sdl_window_create(TM_SCREEN_W, TM_SCREEN_H);
    lv_sdl_window_set_title(d, "OWMC timer: b blue (hold 1 s), y yellow, s a shot, t the timer");
    lv_sdl_mouse_create();
    her_pack_start(skin());
    tm_settings_load();
    wear();
    tm_run_init();
    tm_ui_start();
    SDL_AddEventWatch(key_watch, NULL);
    for (;;) {
        sim_timer_set_ms(SDL_GetTicks());
        tm_run_tick();
        uint32_t wait = lv_timer_handler();
        SDL_Delay(wait < 5 ? wait : 5);
    }
}
