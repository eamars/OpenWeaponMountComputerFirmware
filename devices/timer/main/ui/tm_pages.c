/*
 * The pages over the timer's face (tm_pages.h), as boards 36.2 to 36.5 draw them.
 */
#include "tm_pages.h"

#include <stdio.h>
#include <string.h>

#include "plex_fonts.h"
#include "tm_platform.h"
#include "tm_run.h"
#include "tm_settings.h"
#include "tm_ui.h"

#define SHOT_ROW_Y      228             /* a shot's page: its one target under the time */

static lv_obj_t *s_value;               /* the editor's number, changed in place while a sign is held */

/* ---- a list --------------------------------------------------------------------------------------------------------- */

typedef struct {
    const char *label;
    const char *value;          /* NULL: the label alone */
    lv_event_cb_t cb;
    intptr_t user;
} item_t;

/* A list of settings: whole rows, three on the screen, the rest a scroll away */
static void rows(const item_t *items, int n, int from) {
    for (int i = 0; i < n; i++) {
        tk_list_row(from + i, items[i].label, items[i].value, items[i].cb, items[i].user);
    }
}

static void list(tk_page_t *page, const item_t *items, int n) {
    tk_list_begin(page, n);
    rows(items, n, 0);
    tk_list_end();
}

static const struct {
    const char *name, *sub;
} GUNS[TM_GUNS] = {
    {"Unsuppressed", "but not a .22 rifle"},
    {"Suppressed", "or a .22 rifle"},
    {"Suppressed .22", "a quiet range only"},
};

/* ---- the menu ------------------------------------------------------------------------------------------------------- */

static const char *start_value(const tm_run_t *r) {
    const tm_settings_t *st = tm_settings();
    tm_start_t s = (tm_start_t)(r->timer == TM_TIMER_PRS ? st->prs_start : st->ipsc_start);
    if (s == TM_START_BUTTON) {
        return "On the button";
    }
    if (s == TM_START_FIXED) {
        return "Fixed, 3 s";
    }
    return r->timer == TM_TIMER_PRS ? "Random, 1 to 3 s" : "Random, 1 to 4 s";
}

static void par_words(char *out, size_t size, int ms) {
    if (ms) {
        snprintf(out, size, "%d.%d s", ms / 1000, ms % 1000 / 100);
    } else {
        snprintf(out, size, "Off");
    }
}

static const char *warn_value(void) {
    switch ((tm_warn_t)tm_settings()->prs_warnings) {
    case TM_WARN_10: return "10 s left";
    case TM_WARN_NONE: return "None";
    default: return "30 s and 10 s left";
    }
}

static void open_cb(lv_event_t *e) {
    tk_open((tk_page_id_t)(intptr_t)lv_event_get_user_data(e), 0);
}

static void menu(tk_page_t *page) {
    const tm_run_t *r = tm_run_get();
    bool prs = r->timer == TM_TIMER_PRS;
    char stage[16], par[16];
    tk_mmss(stage, sizeof stage, tm_settings()->prs_stage_ms, false);
    par_words(par, sizeof par, (int)tm_settings()->par_ms);
    tk_title(prs ? "PRS" : "IPSC");
    const item_t ipsc_items[] = {
        {"Start", start_value(r), open_cb, TK_PAGE_START},
        {"Par", par, open_cb, TK_PAGE_PAR},
        {"Microphone", GUNS[tm_settings()->gun].name, open_cb, TK_PAGE_MICROPHONE},
        {"Timer", "IPSC", open_cb, TK_PAGE_TIMER},
        {"Settings", NULL, open_cb, TK_PAGE_SETTINGS},
    };
    const item_t prs_items[] = {
        {"Stage time", stage, open_cb, TK_PAGE_STAGE},
        {"Start", start_value(r), open_cb, TK_PAGE_START},
        {"Warnings", warn_value(), open_cb, TK_PAGE_WARNINGS},
        {"Microphone", GUNS[tm_settings()->gun].name, open_cb, TK_PAGE_MICROPHONE},
        {"Timer", "PRS", open_cb, TK_PAGE_TIMER},
        {"Settings", NULL, open_cb, TK_PAGE_SETTINGS},
    };
    if (prs) {
        list(page, prs_items, sizeof prs_items / sizeof prs_items[0]);
    } else {
        list(page, ipsc_items, sizeof ipsc_items / sizeof ipsc_items[0]);
    }
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* A choice longer than the screen, opened with the one in use on it */
static void long_choice(tk_page_t *page, const char *title, const char *const *names, const char *const *subs, int n,
                        int now, lv_event_cb_t cb) {
    if (!page->value) {
        page->value = 1;
        page->first = now - (TK_ROWS - 1);
    }
    tk_title(title);
    tk_list_begin(page, n);
    for (int i = 0; i < n; i++) {
        tk_choice_row(i, names[i], subs ? subs[i] : NULL, now == i, cb, i);
    }
    tk_list_end();
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- the choices: a tap picks and goes back ------------------------------------------------------------------------- */

static void start_cb(lv_event_t *e) {
    tm_settings_t st = *tm_settings();
    uint8_t v = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    if (tm_run_get()->timer == TM_TIMER_PRS) {
        st.prs_start = v;
    } else {
        st.ipsc_start = v;
    }
    tm_settings_set(&st);
    tk_back();
}

static void start_choice(void) {
    const tm_settings_t *st = tm_settings();
    tk_title("Start");
    if (tm_run_get()->timer == TM_TIMER_PRS) {
        tk_choice_row(0, "Random", "1 to 3 s after Start", st->prs_start != TM_START_BUTTON, start_cb,
                      TM_START_RANDOM);
        tk_choice_row(1, "On the button", "for practice", st->prs_start == TM_START_BUTTON, start_cb,
                      TM_START_BUTTON);
    } else {
        tk_choice_row(0, "Random", "1 to 4 s after Start", st->ipsc_start == TM_START_RANDOM, start_cb,
                      TM_START_RANDOM);
        tk_choice_row(1, "Fixed", "3 s after Start", st->ipsc_start == TM_START_FIXED, start_cb, TM_START_FIXED);
        tk_choice_row(2, "On the button", "for practice", st->ipsc_start == TM_START_BUTTON, start_cb,
                      TM_START_BUTTON);
    }
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

static void warn_cb(lv_event_t *e) {
    tm_settings_t st = *tm_settings();
    st.prs_warnings = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    tm_settings_set(&st);
    tk_back();
}

static void warn_choice(void) {
    uint8_t w = tm_settings()->prs_warnings;
    tk_title("Warnings");
    tk_choice_row(0, "30 s and 10 s left", NULL, w == TM_WARN_30_10, warn_cb, TM_WARN_30_10);
    tk_choice_row(1, "10 s left", NULL, w == TM_WARN_10, warn_cb, TM_WARN_10);
    tk_choice_row(2, "None", NULL, w == TM_WARN_NONE, warn_cb, TM_WARN_NONE);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

static void timer_cb(lv_event_t *e) {
    tm_run_set_timer((tm_timer_t)(intptr_t)lv_event_get_user_data(e));
    tk_close_all();                             /* that timer's Ready comes up */
}

static void timer_choice(void) {
    tm_timer_t t = tm_run_get()->timer;
    tk_title("Timer");
    tk_choice_row(0, "IPSC", "the officer's", t == TM_TIMER_IPSC, timer_cb, TM_TIMER_IPSC);
    tk_choice_row(1, "PRS", "the officer's, a stage time", t == TM_TIMER_PRS, timer_cb, TM_TIMER_PRS);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- a number's editor: Done keeps it, Back leaves it ----------------------------------------------------------------- */

static void show_value(const tk_page_t *page) {
    char a[16];
    if (page->id == TK_PAGE_BRIGHTNESS) {
        snprintf(a, sizeof a, "%d", page->value);
    } else if (page->id == TK_PAGE_PAR && page->value) {
        snprintf(a, sizeof a, "%d.%d", page->value / 1000, page->value % 1000 / 100);
    } else if (page->id == TK_PAGE_PAR) {
        snprintf(a, sizeof a, "Off");
    } else {
        tk_mmss(a, sizeof a, (uint32_t)page->value, false);
    }
    const bool word = page->id == TK_PAGE_PAR && !page->value;     /* the figures' size has no letters */
    lv_obj_set_style_text_font(s_value, word ? &plex_64 : &plex_84, 0);
    lv_obj_set_y(s_value, 104 + (100 - lv_font_get_line_height(word ? &plex_64 : &plex_84)) / 2);
    lv_label_set_text(s_value, a);
}

static int clamp(int v, int min, int max) {
    return v < min ? min : v > max ? max : v;
}

#define PAR_FIRST_MS    1000            /* from Off, the first step up */
#define PAR_FAST_AFTER  12              /* a sign held this many repeats steps by whole seconds */

static void step_cb(lv_event_t *e) {
    static int held;
    tk_page_t *page = tk_page();
    const int dir = (int)(intptr_t)lv_event_get_user_data(e);
    held = lv_event_get_code(e) == LV_EVENT_LONG_PRESSED_REPEAT ? held + 1 : 0;
    if (!page) {
        return;
    }
    if (page->id == TK_PAGE_STAGE) {
        page->value = clamp(page->value + dir * TM_STAGE_STEP_MS, TM_STAGE_MIN_MS, TM_STAGE_MAX_MS);
    } else if (page->id == TK_PAGE_BRIGHTNESS) {
        page->value = clamp(page->value + dir * TM_BRIGHT_STEP, TM_BRIGHT_MIN, TM_BRIGHT_MAX);
        tm_platform_brightness((uint8_t)page->value);      /* seen as it is set */
    } else if (page->id == TK_PAGE_PAR) {
        const int step = held > PAR_FAST_AFTER ? 1000 : TM_PAR_STEP_MS;
        if (page->value == 0) {
            page->value = dir > 0 ? PAR_FIRST_MS : 0;
        } else if (page->value + dir * step < TM_PAR_MIN_MS) {
            page->value = 0;                                /* below the least: Off */
        } else {
            page->value = clamp(page->value + dir * step, 0, TM_PAR_MAX_MS);
        }
    } else {
        return;
    }
    show_value(page);
}

static void sign(int x, const char *words, int dir) {
    lv_obj_t *t = tk_target(x, 214, 120, 104, 22, step_cb, dir);
    lv_obj_add_event_cb(t, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)dir);
    lv_obj_t *l = lv_label_create(t);
    lv_obj_set_style_text_font(l, &plex_56, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(TK_WHITE), 0);
    lv_label_set_text(l, words);
    lv_obj_center(l);
}

static void editor(tk_page_t *page, const char *title, const char *unit, int now) {
    if (!page->arg) {                       /* opened: from the setting, once */
        page->arg = 1;
        page->value = now;
    }
    tk_title(title);
    s_value = tk_text(104, "", &plex_84, TK_WHITE, 100);
    show_value(page);
    sign(TM_ROUND_R - 130, "\xE2\x88\x92", -1);
    sign(TM_ROUND_R + 10, "+", 1);
    tk_caption(334, unit);
    tk_hints("Back", TK_JOB_BACK, "Done", TK_JOB_DONE);
}

void tm_pages_done(tk_page_t *page) {
    if (page && page->id == TK_PAGE_STAGE) {
        tm_settings_t st = *tm_settings();
        st.prs_stage_ms = (uint32_t)page->value;
        tm_settings_set(&st);
    } else if (page && page->id == TK_PAGE_PAR) {
        tm_settings_t st = *tm_settings();
        st.par_ms = (uint32_t)page->value;
        tm_settings_set(&st);
    } else if (page && page->id == TK_PAGE_TONE && page->value) {
        tm_settings_t st = *tm_settings();
        st.tone_hz = (uint16_t)page->value;
        tm_settings_set(&st);
    } else if (page && page->id == TK_PAGE_BRIGHTNESS) {
        tm_settings_t st = *tm_settings();
        st.brightness = (uint8_t)page->value;
        tm_settings_set(&st);
    }
}

void tm_pages_left(tk_page_t *page) {
    if (page && page->id == TK_PAGE_BRIGHTNESS) {
        tm_platform_brightness(tm_settings()->brightness);
    } else if (page && page->id == TK_PAGE_TONE) {
        tm_platform_sweep(false);
    }
}

/* ---- settings ------------------------------------------------------------------------------------------------------- */

static void settings(tk_page_t *page) {
    static const item_t ITEMS[] = {
        {"Sound", NULL, open_cb, TK_PAGE_SOUND},
        {"Screen", NULL, open_cb, TK_PAGE_SCREEN},
        {"Wi-Fi", NULL, open_cb, TK_PAGE_WIFI},
        {"Power", NULL, open_cb, TK_PAGE_POWER_SETTINGS},
        {"Version", NULL, open_cb, TK_PAGE_VERSION},
    };
    const int n = sizeof ITEMS / sizeof ITEMS[0];
    const tm_update_t u = tm_platform_update();
    const int update = u.state == TM_UPDATE_OFFERED;
    tk_title("Settings");
    tk_list_begin(page, update + n);
    if (update) {
        tk_action_row(0, "Update available", u.version, open_cb, TK_PAGE_VERSION);
    }
    rows(ITEMS, n, update);
    tk_list_end();
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- the screen: the skin worn, the brightness ----------------------------------------------------------------------- */

static const char *const SKINS[TM_SKINS] = {"Standard", "Claude", "DeepSeek"};

static void screen(tk_page_t *page) {
    static char bright[8];
    snprintf(bright, sizeof bright, "%u%%", tm_settings()->brightness);
    tk_title("Screen");
    const item_t items[] = {
        {"Skin", SKINS[tm_settings()->skin], open_cb, TK_PAGE_SKIN},
        {"Brightness", bright, open_cb, TK_PAGE_BRIGHTNESS},
    };
    list(page, items, sizeof items / sizeof items[0]);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

static void skin_cb(lv_event_t *e) {
    uint8_t skin = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    if (skin == tm_settings()->skin) {
        tk_back();
        return;
    }
    tm_settings_t st = *tm_settings();
    st.skin = skin;
    tm_settings_set(&st);
    tm_platform_reboot();                       /* her face is read at the start, as on the unit */
}

static void skin_choice(void) {
    tk_title("Skin");
    int row = 0;
    for (int i = 0; i < TM_SKINS; i++) {
        bool worn = tm_settings()->skin == i;
        if (worn || tm_platform_has_skin((uint8_t)i)) {
            tk_choice_row(row++, SKINS[i], worn ? NULL : "the timer restarts", worn, skin_cb, i);
        }
    }
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- the microphone: what it hears now, and the line a shot must reach (board 36.4) ---------------------------------- */

#define MIC_W           260             /* the bar: -60 dBFS at its left end, 0 at its right */
#define MIC_X           4               /* its place in the page's first row, room for a mark at either end */
#define MIC_Y           14
#define MIC_WORDS_Y     64
#define MIC_H           40
#define MIC_FLOOR_DB    (-60.0f)
#define MIC_NOTICE_DB   (-40.0f)        /* a sound under the line is told of from here: a room is quieter */
#define MIC_FALL_DB     2.0f            /* the level falls this much a tick, so a short sound is seen */
#define MIC_SHOWN_MS    2000
#define MIC_WAIT_MS     200             /* a sound under the line is told of only once no louder part of it came */

static struct {
    lv_obj_t *fill;                     /* NULL: the page is not on the screen */
    lv_obj_t *mark;
    lv_obj_t *line;                     /* what a shot must reach, and its number */
    lv_obj_t *number;
    lv_obj_t *words;
    float level;
    uint32_t heard;                     /* tm_heard_t.n, as last told */
    uint32_t told_at;
    bool told;
    float quiet;                        /* a sound under the line, waiting to be told; 0: none */
    uint32_t quiet_at;
} s_mic;

static int mic_x(float db) {
    float d = db < MIC_FLOOR_DB ? MIC_FLOOR_DB : db > 0.0f ? 0.0f : db;
    return (int)((float)MIC_W * (1.0f - d / MIC_FLOOR_DB));
}

static lv_obj_t *mic_part(lv_obj_t *parent, int x, int y, int w, int h, int radius, uint32_t colour) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(colour), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_clickable(o, false);
    lv_obj_set_scrollable(o, false);
    return o;
}

/* The line where it is now, and its number; with nothing heard, what it is for, or the gun's own when this is another */
static void mic_line(void) {
    const tm_gun_t gun = (tm_gun_t)tm_settings()->gun;
    const float line = tm_gun_line_db(gun), own = tm_gun_own_line_db(gun);
    char a[40];
    lv_obj_set_x(s_mic.line, MIC_X + mic_x(line) - 2);
    snprintf(a, sizeof a, "\xE2\x88\x92%d dB", (int)-line);
    lv_label_set_text(s_mic.number, a);
    if (!s_mic.told) {
        if (line != own) {
            snprintf(a, sizeof a, "the gun's own is \xE2\x88\x92%d dB", (int)-own);
        } else {
            snprintf(a, sizeof a, "a shot goes over the line");
        }
        lv_obj_set_style_text_color(s_mic.words, lv_color_hex(TK_CAPTION), 0);
        lv_label_set_text(s_mic.words, a);
    }
}

static void mic_tell(float db, bool counts) {
    int w = counts ? 6 : 4, over = counts ? 12 : 8;
    lv_obj_set_size(s_mic.mark, w, MIC_H + 2 * over);
    lv_obj_set_pos(s_mic.mark, MIC_X + mic_x(db) - w / 2, MIC_Y - over);
    lv_obj_set_style_bg_color(s_mic.mark, lv_color_hex(counts ? TK_WHITE : TK_CAPTION), 0);
    lv_obj_set_hidden(s_mic.mark, false);
    lv_obj_set_style_text_color(s_mic.words, lv_color_hex(counts ? TK_WHITE : TK_CAPTION), 0);
    lv_label_set_text(s_mic.words, counts ? "Counts as a shot" : "Too quiet");
    s_mic.told = true;
    s_mic.told_at = lv_tick_get();
    s_mic.quiet = 0.0f;
}

static void tone_tick(void);
static void tone_gone(void);

void tm_pages_gone(void) {
    s_mic.fill = NULL;
    tone_gone();
}

void tm_pages_tick(void) {
    tone_tick();
    if (!s_mic.fill) {
        return;
    }
    float now = tm_platform_level(), line = tm_gun_line_db((tm_gun_t)tm_settings()->gun);
    s_mic.level = now > s_mic.level - MIC_FALL_DB ? now : s_mic.level - MIC_FALL_DB;
    int w = mic_x(s_mic.level);
    if (w != lv_obj_get_width(s_mic.fill)) {
        lv_obj_set_width(s_mic.fill, w);
    }
    const tm_heard_t *h = tm_run_heard();
    if (h->n != s_mic.heard) {          /* over the line: the run's own word on it */
        s_mic.heard = h->n;
        mic_tell(h->peak_db, h->counts);
    } else if (now >= line) {
        s_mic.quiet = 0.0f;             /* the run tells of it in a moment */
        s_mic.quiet_at = lv_tick_get() + MIC_WAIT_MS;
    } else if (now >= MIC_NOTICE_DB && (int32_t)(lv_tick_get() - s_mic.quiet_at) >= 0 &&
               (s_mic.quiet == 0.0f || now > s_mic.quiet)) {
        if (s_mic.quiet == 0.0f) {
            s_mic.quiet_at = lv_tick_get();
        }
        s_mic.quiet = now;
    }
    if (s_mic.quiet != 0.0f && lv_tick_elaps(s_mic.quiet_at) >= MIC_WAIT_MS) {
        mic_tell(s_mic.quiet, false);
    }
    if (s_mic.told && lv_tick_elaps(s_mic.told_at) >= MIC_SHOWN_MS) {
        s_mic.told = false;
        lv_obj_set_hidden(s_mic.mark, true);
        mic_line();
    }
}

/* The line by hand: it moves at once, so the next shot shows whether it is right; kept when the finger lifts */
static void line_cb(lv_event_t *e) {
    const lv_event_code_t code = lv_event_get_code(e);
    tm_settings_t st = *tm_settings();
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        tm_settings_set(&st);
        return;
    }
    const tm_gun_t gun = (tm_gun_t)st.gun;
    const int line = clamp((int)tm_gun_line_db(gun) + (int)(intptr_t)lv_event_get_user_data(e), TM_LINE_MIN_DB,
                           TM_LINE_MAX_DB);
    st.line_db[gun] = (int8_t)(line == (int)tm_gun_own_line_db(gun) ? 0 : line);
    if (code == LV_EVENT_SHORT_CLICKED) {
        tm_settings_set(&st);
    } else {
        tm_settings_try(&st);
    }
    tm_platform_shot_line(tm_gun_line_db(gun));
    mic_line();
}

static void line_sign(lv_obj_t *row, const char *words, int dir) {
    lv_obj_t *t = tk_target(0, 0, 96, 96, 22, NULL, 0);
    lv_obj_set_parent(t, row);
    lv_obj_align(t, dir < 0 ? LV_ALIGN_LEFT_MID : LV_ALIGN_RIGHT_MID, 0, 0);
    static const lv_event_code_t CODES[] = {LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED_REPEAT, LV_EVENT_RELEASED,
                                            LV_EVENT_PRESS_LOST};
    for (size_t i = 0; i < sizeof CODES / sizeof CODES[0]; i++) {
        lv_obj_add_event_cb(t, line_cb, CODES[i], (void *)(intptr_t)dir);
    }
    lv_obj_t *l = lv_label_create(t);
    lv_obj_set_style_text_font(l, &plex_56, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(TK_WHITE), 0);
    lv_label_set_text(l, words);
    lv_obj_center(l);
}

static lv_obj_t *row_words(lv_obj_t *parent, int y, const lv_font_t *font, uint32_t colour, const char *words) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_label_set_text(l, words);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

static const char *const APART[TM_APARTS] = {"0.05 s apart", "0.08 s apart", "0.12 s apart", "0.25 s apart"};

static void microphone(tk_page_t *page) {
    tk_title("Microphone");
    tk_list_begin(page, 4);
    lv_obj_t *top = tk_row(0, NULL, 0);
    lv_obj_set_style_bg_opa(top, LV_OPA_TRANSP, 0);
    lv_obj_t *bar = mic_part(top, 0, 0, MIC_W + 2 * MIC_X, 96, 0, TK_RING_BACK);
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, 0);
    lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 0);
    mic_part(bar, MIC_X, MIC_Y, MIC_W, MIC_H, 10, TK_RING_BACK);
    lv_obj_t *fill = mic_part(bar, MIC_X, MIC_Y, 0, MIC_H, 10, TK_LEVEL);
    s_mic.mark = mic_part(bar, MIC_X, MIC_Y, 6, MIC_H, 0, TK_WHITE);
    lv_obj_set_hidden(s_mic.mark, true);
    s_mic.line = mic_part(bar, MIC_X, MIC_Y - 12, 5, MIC_H + 24, 0, TK_LINE);
    s_mic.words = row_words(bar, MIC_WORDS_Y, tk_caption_font(), TK_CAPTION, "");
    lv_obj_t *step = tk_row(1, NULL, 0);
    lv_obj_set_style_bg_opa(step, LV_OPA_TRANSP, 0);
    line_sign(step, "\xE2\x88\x92", -1);
    line_sign(step, "+", 1);
    row_words(step, 14, tk_caption_font(), TK_CAPTION, "line");
    s_mic.number = row_words(step, 42, &plex_32, TK_WHITE, "");
    s_mic.level = MIC_FLOOR_DB;
    s_mic.heard = tm_run_heard()->n;    /* from now on */
    s_mic.told = false;
    s_mic.quiet = 0.0f;
    s_mic.quiet_at = lv_tick_get();
    mic_line();
    tk_list_row(2, "Gun", GUNS[tm_settings()->gun].name, open_cb, TK_PAGE_GUN);
    tk_list_row(3, "Shots at least", APART[tm_settings()->apart], open_cb, TK_PAGE_APART);
    tk_list_end();
    tm_platform_level();
    s_mic.fill = fill;
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

static void apart_cb(lv_event_t *e) {
    tm_settings_t st = *tm_settings();
    st.apart = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    tm_settings_set(&st);
    tk_back();
}

static void apart_choice(tk_page_t *page) {
    static const char *const SUBS[TM_APARTS] = {"tells every pair apart", NULL, NULL, "for echoes off walls"};
    long_choice(page, "Shots at least", APART, SUBS, TM_APARTS, tm_settings()->apart, apart_cb);
}

static void gun_cb(lv_event_t *e) {
    tm_settings_t st = *tm_settings();
    st.gun = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    tm_settings_set(&st);
    tm_platform_shot_line(tm_gun_line_db((tm_gun_t)st.gun));
    tk_back();
}

static void gun_choice(void) {
    tk_title("Gun");
    for (int i = 0; i < TM_GUNS; i++) {
        tk_choice_row(i, GUNS[i].name, GUNS[i].sub, tm_settings()->gun == i, gun_cb, i);
    }
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

static void test_cb(lv_event_t *e) {
    (void)e;
    tm_platform_test_beep();
}

/* ---- the tone finder: the curve drawn as the microphone hears it, weighed by an earmuff ------------------------------- */

#define PLOT_X0         96              /* the board's plot: 1 to 5 kHz across, 16 dB down */
#define PLOT_X1         370
#define PLOT_Y0         136
#define PLOT_Y1         300
#define PLOT_DB         16.0f

enum { TONE_OPENED, TONE_SWEEPS, TONE_FOUND, TONE_NOT_HEARD };

static struct {
    lv_obj_t *curve;                    /* NULL: the page is not on the screen */
    lv_point_precise_t at[TM_SWEEP_POINTS];
    int n;
} s_plot;

static int plot_x(uint32_t hz) {
    return PLOT_X0 + (int)((hz - TM_TONE_MIN_HZ) * (PLOT_X1 - PLOT_X0) / (TM_TONE_MAX_HZ - TM_TONE_MIN_HZ));
}

/* The curve so far, its loudest at the top; true while the sweep goes on */
static bool plot(tm_sweep_point_t *p, int *n) {
    bool running;
    *n = tm_platform_sweep_points(p, TM_SWEEP_POINTS, &running);
    float top = -1000.0f;
    for (int i = 0; i < *n; i++) {
        float v = tm_tone_at_ear(p[i]);
        top = v > top ? v : top;
    }
    for (int i = 0; i < *n; i++) {
        float down = (top - tm_tone_at_ear(p[i])) / PLOT_DB;
        s_plot.at[i].x = plot_x(p[i].hz);
        s_plot.at[i].y = PLOT_Y0 + (int)((down > 1.0f ? 1.0f : down) * (PLOT_Y1 - PLOT_Y0));
    }
    if (*n != s_plot.n || !running) {
        s_plot.n = *n;
        lv_line_set_points(s_plot.curve, s_plot.at, (uint32_t)*n);
    }
    return running;
}

static lv_obj_t *plot_line(const lv_point_precise_t *at, uint32_t n, int width, uint32_t colour) {
    lv_obj_t *l = lv_line_create(tk_round);
    lv_obj_set_pos(l, 0, 0);
    lv_obj_set_style_line_width(l, width, 0);
    lv_obj_set_style_line_color(l, lv_color_hex(colour), 0);
    lv_obj_set_style_line_rounded(l, true, 0);
    if (n) {
        lv_line_set_points(l, at, n);
    }
    return l;
}

static void axis_words(int x, const char *words) {
    lv_obj_t *l = tk_caption(PLOT_Y1 + 8, words);
    lv_obj_set_width(l, 120);
    lv_obj_set_x(l, x - 60);
}

static void tone(tk_page_t *page) {
    static const lv_point_precise_t BASE[] = {{PLOT_X0, PLOT_Y1}, {PLOT_X1, PLOT_Y1}};
    static lv_point_precise_t mark[2];
    static tm_sweep_point_t points[TM_SWEEP_POINTS];
    int n;
    if (page->arg == TONE_OPENED) {
        page->arg = TONE_SWEEPS;
        tm_platform_sweep(true);
    }
    if (page->arg == TONE_NOT_HEARD) {
        tk_title("Tone");
        tk_tag_words(TM_ROUND_R - 22, "The sweep was not heard");
        tk_caption(TK_LINE_Y, "the tone stays as it was");
        tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
        return;
    }
    plot_line(BASE, 2, 2, tk_colour(TK_ROLE_AXIS));
    axis_words(PLOT_X0, "1 kHz");
    axis_words(PLOT_X1, "5 kHz");
    s_plot.curve = plot_line(NULL, 0, 5, TK_WHITE);
    s_plot.n = -1;
    plot(points, &n);
    if (page->arg == TONE_SWEEPS) {
        tk_working(66, "Finding the tone");
        tk_hints(NULL, TK_JOB_NONE, "Cancel", TK_JOB_BACK);
        return;
    }
    char a[16];
    const int x = plot_x((uint32_t)page->value);
    int y = PLOT_Y0;
    for (int i = 1; i < n; i++) {
        if (points[i - 1].hz <= page->value && points[i].hz >= page->value) {
            y = (int)s_plot.at[i].y;
        }
    }
    mark[0] = (lv_point_precise_t){x, y};
    mark[1] = (lv_point_precise_t){x, PLOT_Y1};
    lv_obj_t *m = plot_line(mark, 2, 3, TK_LINE);
    lv_obj_set_style_line_dash_width(m, 6, 0);
    lv_obj_set_style_line_dash_gap(m, 6, 0);
    mic_part(tk_round, x - 9, y - 9, 18, 18, 9, TK_LINE);
    tk_title("Found");
    snprintf(a, sizeof a, "%d.%d kHz", page->value / 1000, page->value % 1000 / 100);
    tk_body(344, a);
    tk_caption(384, "the loudest through muffs");
    tk_hints("Back", TK_JOB_BACK, "Use it", TK_JOB_DONE);
}

static void tone_gone(void) {
    s_plot.curve = NULL;
}

static void tone_tick(void) {
    static tm_sweep_point_t points[TM_SWEEP_POINTS];
    tk_page_t *page = tk_page();
    int n;
    if (!s_plot.curve || !page || page->id != TK_PAGE_TONE || page->arg != TONE_SWEEPS || plot(points, &n)) {
        return;
    }
    page->value = (int)tm_tone_pick(points, n);
    page->arg = page->value ? TONE_FOUND : TONE_NOT_HEARD;
    tk_rebuild_soon();
}

static void sound(tk_page_t *page) {
    char hz[24];
    const uint32_t f = tm_beep_hz();
    snprintf(hz, sizeof hz, "%u.%u kHz%s", (unsigned)(f / 1000), (unsigned)(f % 1000 / 100),
             tm_settings()->tone_hz ? ", found" : "");
    tk_title("Sound");
    const item_t items[] = {
        {"Tone", hz, open_cb, TK_PAGE_TONE},
        {"Loudness", tm_settings()->loudness == TM_LOUD_HALF ? "Half" : "Full", open_cb, TK_PAGE_LOUDNESS},
        {"Test the beep", NULL, test_cb, 0},
    };
    list(page, items, sizeof items / sizeof items[0]);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

static void loud_cb(lv_event_t *e) {
    tm_settings_t st = *tm_settings();
    st.loudness = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    tm_settings_set(&st);
    tk_back();
}

static void loudness(void) {
    uint8_t v = tm_settings()->loudness;
    tk_title("Loudness");
    tk_choice_row(0, "Full", "the beep as loud as it goes", v != TM_LOUD_HALF, loud_cb, TM_LOUD_FULL);
    tk_choice_row(1, "Half", "for a quiet range", v == TM_LOUD_HALF, loud_cb, TM_LOUD_HALF);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

static void off_after_cb(lv_event_t *e) {
    tm_settings_t st = *tm_settings();
    st.off_after = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    tm_settings_set(&st);
    tk_back();
}

static void off_after(void) {
    uint8_t v = tm_settings()->off_after;
    tk_title("Off after");
    tk_choice_row(0, "10 min", "on battery", v == TM_OFF_10_MIN, off_after_cb, TM_OFF_10_MIN);
    tk_choice_row(1, "30 min", "on battery", v == TM_OFF_30_MIN, off_after_cb, TM_OFF_30_MIN);
    tk_choice_row(2, "Never", NULL, v == TM_OFF_NEVER, off_after_cb, TM_OFF_NEVER);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

static void dark_after_cb(lv_event_t *e) {
    tm_settings_t st = *tm_settings();
    st.dark_after = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    tm_settings_set(&st);
    tk_back();
}

static const char *const DARK_AFTER[] = {"1 min", "5 min", "10 min", "Never"};
#define DARK_AFTERS     4

static void dark_after(tk_page_t *page) {
    long_choice(page, "Dark after", DARK_AFTER, NULL, DARK_AFTERS, tm_settings()->dark_after, dark_after_cb);
}

#define POWER_WORDS_Y   326

static void power_settings(void) {
    static const char *const OFF_AFTER[] = {"10 min", "30 min", "Never"};
    const int pct = tm_platform_battery_pct();
    tk_title("Power");
    tk_list_row(0, "Dark after", DARK_AFTER[tm_settings()->dark_after], open_cb, TK_PAGE_DARK_AFTER);
    tk_list_row(1, "Off after", OFF_AFTER[tm_settings()->off_after], open_cb, TK_PAGE_OFF_AFTER);
    if (pct >= 0) {
        char a[40];
        snprintf(a, sizeof a, "Battery %d%%%s", pct, tm_platform_charging() ? ", charging" : "");
        tk_caption(POWER_WORDS_Y, a);
    }
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- asked before it is done (red) ---------------------------------------------------------------------------------- */

typedef enum {
    ASK_REMOTE,
    ASK_FORGET,
} ask_t;

static void ask_cb(lv_event_t *e) {
    if ((ask_t)(intptr_t)lv_event_get_user_data(e) == ASK_REMOTE) {
        tm_platform_remote(true);
    } else {
        tm_platform_wifi_forget();
    }
    tk_back();
}

static void ask(ask_t what) {
    static const struct {
        const char *title, *first, *second, *does;
    } WORDS[] = {
        [ASK_REMOTE] = {"Remote control", "Anyone on the network", "can then control the timer", "Turn on"},
        [ASK_FORGET] = {"Forget network", "The timer then waits", "to be set up again", "Forget"},
    };
    tk_title(WORDS[what].title);
    tk_body(128, WORDS[what].first);
    tk_body(166, WORDS[what].second);
    tk_danger_target(236, WORDS[what].does, ask_cb, what);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- Wi-Fi ---------------------------------------------------------------------------------------------------------- */

static void wifi_cb(lv_event_t *e) {
    (void)e;
    tm_platform_wifi_on(tm_platform_wifi().state == TM_WIFI_OFF);
}

static void remote_cb(lv_event_t *e) {
    (void)e;
    if (tm_platform_wifi().remote) {
        tm_platform_remote(false);
    } else {
        tk_open(TK_PAGE_ASK, ASK_REMOTE);
    }
}

static void forget_cb(lv_event_t *e) {
    (void)e;
    tk_open(TK_PAGE_ASK, ASK_FORGET);
}

static const char *wifi_words(const tm_wifi_t *w) {
    if (!w->known) {
        return "Not set up";
    }
    switch (w->state) {
    case TM_WIFI_JOINED: return "Connected";
    case TM_WIFI_JOINING: return "Connecting";
    default: return w->gave_up ? "No network" : NULL;
    }
}

static void wifi(void) {
    const tm_wifi_t w = tm_platform_wifi();
    tk_title("Wi-Fi");
    tk_switch_row(0, "Wi-Fi", wifi_words(&w), w.state != TM_WIFI_OFF, false, wifi_cb);
    if (w.known) {
        tk_switch_row(1, "Remote\ncontrol", NULL, w.remote, true, remote_cb);
        tk_danger_row(2, "Forget network", forget_cb, 0);
    } else if (w.state == TM_WIFI_SET_UP) {
        tk_list_row(1, "Set-up code", NULL, open_cb, TK_PAGE_WIFI_CODE);
    }
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

#define CODE_SIDE       236             /* white, and the code in it with its quiet edge: black on white in any skin */
#define CODE_EDGE       14
#define CODE_Y          78

static void wifi_code(void) {
    const tm_wifi_t w = tm_platform_wifi();
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
    if (w.state != TM_WIFI_SET_UP || !w.code[0]) {
        tk_title("Set-up code");
        tk_body(TM_ROUND_R - 42, "Set-up time is over");
        tk_caption(TM_ROUND_R + 6, "switch Wi-Fi on to set it up");
        return;
    }
    tk_caption(36, "Set-up code");
    lv_obj_t *paper = lv_obj_create(tk_round);
    lv_obj_remove_style_all(paper);
    lv_obj_set_size(paper, CODE_SIDE, CODE_SIDE);
    lv_obj_set_pos(paper, TM_ROUND_R - CODE_SIDE / 2, CODE_Y);
    lv_obj_set_style_radius(paper, 10, 0);
    lv_obj_set_style_bg_color(paper, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(paper, LV_OPA_COVER, 0);
    lv_obj_set_clickable(paper, false);
    lv_obj_t *code = lv_qrcode_create(paper);
    lv_qrcode_set_size(code, CODE_SIDE - 2 * CODE_EDGE);
    lv_qrcode_set_dark_color(code, lv_color_black());
    lv_qrcode_set_light_color(code, lv_color_white());
    lv_qrcode_update(code, w.code, (uint32_t)strlen(w.code));
    lv_obj_center(code);
    tk_caption(326, "scan it with the phone app");
    tk_text(358, "ESP SoftAP Provisioning", &plex_24, TK_WHITE, 30);
}

/* ---- the version, and the update ------------------------------------------------------------------------------------ */

static void check_cb(lv_event_t *e) {
    (void)e;
    tm_platform_update_check();
}

static void install_cb(lv_event_t *e) {
    (void)e;
    tm_platform_update_install();
}

static void restart_cb(lv_event_t *e) {
    (void)e;
    tm_platform_reboot();
}

static const char *update_words(tm_update_state_t s) {
    switch (s) {
    case TM_UPDATE_NONE: return "this is the newest";
    case TM_UPDATE_NO_ANSWER: return "no answer from the network";
    case TM_UPDATE_WIFI_OFF: return "Wi-Fi is off";
    case TM_UPDATE_FAILED: return "it did not install: this one stays";
    default: return "";
    }
}

#define UPDATE_ROW      1               /* its row, under the name and the version */
#define UPDATE_WORDS_Y  320
#define UNDER_TAG_Y     364             /* the same words, under what did not start */

static void version(void) {
    char name[40], ver[48], a[48];
    tm_platform_identity(name, sizeof name, ver, sizeof ver);
    tm_update_t u = tm_platform_update();
    char failed[32];
    const bool fell_back = tm_platform_fell_back(failed, sizeof failed) && u.state != TM_UPDATE_INSTALLING;
    const int words_y = fell_back ? UNDER_TAG_Y : UPDATE_WORDS_Y;
    tk_title("Version");
    tk_caption(104, name);
    tk_body(142, ver);
    switch (u.state) {
    case TM_UPDATE_CHECKING:
        tk_working(240, "Looking for an update");
        break;
    case TM_UPDATE_OFFERED:
        tk_action_row(UPDATE_ROW, "Install", u.version, install_cb, 0);
        tk_caption(words_y, "about a minute, then a restart");
        break;
    case TM_UPDATE_INSTALLING:              /* no way out: nothing is timed while the flash is written */
        if (u.percent >= 0) {
            snprintf(a, sizeof a, "Installing %d%%", u.percent);
        } else {
            snprintf(a, sizeof a, "Installing");
        }
        tk_body(236, a);
        tk_caption(UPDATE_WORDS_Y, "leave it on");
        tk_hints(NULL, TK_JOB_NONE, NULL, TK_JOB_NONE);
        return;
    case TM_UPDATE_INSTALLED:
        snprintf(a, sizeof a, "to run %s", u.version);
        tk_action_row(UPDATE_ROW, "Restart", a, restart_cb, 0);
        break;
    default:
        if (tm_platform_wifi().known) {
            tk_list_row(UPDATE_ROW, "Check for update", NULL, check_cb, 0);
            tk_caption(words_y, update_words(u.state));
        } else {
            tk_list_row(UPDATE_ROW, "Set up Wi-Fi", NULL, open_cb, TK_PAGE_WIFI);
            tk_caption(words_y, "an update comes over it");
        }
        break;
    }
    if (fell_back) {
        snprintf(a, sizeof a, "%s did not start", failed);
        tk_tag_words(UPDATE_WORDS_Y - 4, a);
    }
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- the review ----------------------------------------------------------------------------------------------------- */

static void shot_cb(lv_event_t *e) {
    tk_open(TK_PAGE_SHOT, (int)(intptr_t)lv_event_get_user_data(e));
}

/* Shot i's split: from the shot before it that counts */
static uint32_t split_of(const tm_run_t *r, uint32_t i) {
    for (uint32_t j = i; j > 0; j--) {
        if (!r->shot[j - 1].out) {
            return r->shot[i].at_ms - r->shot[j - 1].at_ms;
        }
    }
    return r->shot[i].at_ms;
}

static lv_obj_t *cell(lv_obj_t *row, const char *words, const lv_font_t *font, uint32_t colour, bool struck) {
    lv_obj_t *l = lv_label_create(row);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(struck ? TK_STRUCK : colour), 0);
    if (struck) {
        lv_obj_set_style_text_decor(l, LV_TEXT_DECOR_STRIKETHROUGH, 0);
    }
    lv_label_set_text(l, words);
    return l;
}

/* A shot's row: its number, its time, and its split (IPSC) or its call (PRS) */
static void shot_row(int i, const tm_run_t *r, uint32_t n) {
    const tm_shot_t *s = &r->shot[n];
    bool prs = r->timer == TM_TIMER_PRS;
    char num[8], t[16], right[24];
    snprintf(num, sizeof num, "%u", (unsigned)(n + 1));
    lv_obj_t *row = tk_row(i, shot_cb, (intptr_t)n);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(row, 26, 0);
    lv_obj_set_style_pad_column(row, prs ? 16 : 18, 0);
    lv_obj_t *c = cell(row, num, &plex_24, TK_CAPTION, s->out);
    lv_obj_set_width(c, 34);
    if (prs) {
        tk_mmss(t, sizeof t, s->at_ms, true);
        snprintf(right, sizeof right, "%s", s->late ? "late" : s->hit ? "Hit" : "Miss");
    } else {
        tk_seconds(t, sizeof t, s->at_ms);
        char b[16];
        tk_seconds(b, sizeof b, split_of(r, n));
        snprintf(right, sizeof right, "+%s", b);
    }
    c = cell(row, t, &plex_32, TK_WHITE, s->out);
    lv_obj_set_flex_grow(c, 1);
    cell(row, right, prs ? &plex_32 : &plex_24, prs && !s->late ? TK_WHITE : TK_CAPTION, s->out);
}

static void review(tk_page_t *page) {
    const tm_run_t *r = tm_run_get();
    char a[48], b[16];
    if (!page->value) {                         /* opened at the end: the newest shots */
        page->value = 1;
        page->first = (int)r->shots - TK_ROWS;
    }
    if (r->timer == TM_TIMER_PRS) {
        uint32_t hits = 0, in_time = 0;
        for (uint32_t i = 0; i < r->shots; i++) {
            const tm_shot_t *s = &r->shot[i];
            in_time += !s->out && !s->late;
            hits += !s->out && !s->late && s->hit;
        }
        snprintf(a, sizeof a, "%u hit%s of %u", (unsigned)hits, hits == 1 ? "" : "s", (unsigned)in_time);
    } else {
        uint32_t counted = tm_run_counted(r);
        tk_seconds(b, sizeof b, r->elapsed_ms);
        snprintf(a, sizeof a, "%u shot%s \xC2\xB7 %s", (unsigned)counted, counted == 1 ? "" : "s", b);
    }
    tk_title(a);
    tk_list_begin(page, (int)r->shots);
    for (uint32_t i = 0; i < r->shots; i++) {
        shot_row((int)i, r, i);
    }
    tk_list_end();
    tk_hints("Back", TK_JOB_BACK, "Ready", TK_JOB_START);
}

/* ---- a shot --------------------------------------------------------------------------------------------------------- */

static void out_cb(lv_event_t *e) {
    uint32_t n = (uint32_t)(intptr_t)lv_event_get_user_data(e);
    tm_run_set_out(n, !tm_run_get()->shot[n].out);
    tk_back();                                  /* nothing asks: it can be undone */
}

static void call_cb(lv_event_t *e) {
    intptr_t v = (intptr_t)lv_event_get_user_data(e);
    tm_run_set_hit((uint32_t)(v >> 1), v & 1);
}

static void shot(tk_page_t *page) {
    const tm_run_t *r = tm_run_get();
    uint32_t n = (uint32_t)page->arg;
    if (n >= r->shots) {
        tk_back();
        return;
    }
    const tm_shot_t *s = &r->shot[n];
    char a[48], b[16];
    if (r->timer == TM_TIMER_PRS) {
        tk_mmss(b, sizeof b, s->at_ms, true);
        snprintf(a, sizeof a, "Shot %u \xC2\xB7 %s", (unsigned)(n + 1), b);
        tk_title(a);
        tk_choice_row(0, "Hit", NULL, s->hit, call_cb, (intptr_t)((n << 1) | 1));
        tk_choice_row(1, "Miss", NULL, !s->hit, call_cb, (intptr_t)(n << 1));
        tk_list_row(2, s->out ? "Put back" : "Not a shot", NULL, out_cb, (intptr_t)n);
    } else {
        snprintf(a, sizeof a, "Shot %u", (unsigned)(n + 1));
        tk_title(a);
        tk_seconds(a, sizeof a, s->at_ms);
        tk_text(112, a, &plex_48, TK_WHITE, 60);
        tk_seconds(b, sizeof b, split_of(r, n));
        snprintf(a, sizeof a, "split %s", b);
        tk_caption(172, a);
        int x, w;
        tk_fit(SHOT_ROW_Y, 96, &x, &w);
        lv_obj_t *t = tk_target(x, SHOT_ROW_Y, w, 96, 22, out_cb, (intptr_t)n);
        lv_obj_set_flex_flow(t, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(t, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *l = lv_label_create(t);
        lv_obj_set_style_text_font(l, &plex_32, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(TK_WHITE), 0);
        lv_label_set_text(l, s->out ? "Put back" : "Not a shot");
        if (!s->out) {
            l = lv_label_create(t);
            lv_obj_set_style_text_font(l, &plex_24, 0);
            lv_obj_set_style_text_color(l, lv_color_hex(TK_CAPTION), 0);
            lv_label_set_text(l, "an echo, a neighbour");
        }
    }
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- the page ------------------------------------------------------------------------------------------------------- */

/* ---- the red button's menu, as the rifle unit's: it asks nothing more ----------------------------------------------- */

static void reboot_cb(lv_event_t *e) {
    (void)e;
    tm_platform_reboot();
}

static void power_off_cb(lv_event_t *e) {
    (void)e;
    tm_ui_go_off(false);
}

static void power(void) {
    tk_title("Power");
    tk_action_row(0, "Reboot", NULL, reboot_cb, 0);
    tk_danger_row(1, "Power off", power_off_cb, 0);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

/* ---- what changes by itself ----------------------------------------------------------------------------------------- */

static uint32_t s_shown_key;

/* What the page shows of the network, the update and the battery, as one number */
static uint32_t key_of(const tk_page_t *page) {
    uint32_t key = 0;
    switch (page->id) {
    case TK_PAGE_SETTINGS:
        return tm_platform_update().state == TM_UPDATE_OFFERED;
    case TK_PAGE_VERSION: {
        const tm_update_t u = tm_platform_update();
        return (uint32_t)u.state | (uint32_t)(u.percent + 1) << 4 | (uint32_t)tm_platform_wifi().known << 12;
    }
    case TK_PAGE_WIFI:
    case TK_PAGE_WIFI_CODE: {
        const tm_wifi_t w = tm_platform_wifi();
        for (const char *c = w.code; *c; c++) {
            key = key * 31 + (uint8_t)*c;
        }
        return key << 6 | (uint32_t)w.state | (uint32_t)w.known << 3 | (uint32_t)w.gave_up << 4 | (uint32_t)w.remote << 5;
    }
    case TK_PAGE_POWER_SETTINGS:
        return tk_battery_key();
    default:
        return 0;
    }
}

void tm_pages_follow(void) {
    const tk_page_t *page = tk_page();
    if (!page || key_of(page) == s_shown_key) {
        return;
    }
    if (page->id == TK_PAGE_WIFI_CODE && tm_platform_wifi().known) {
        tk_back();                          /* the phone has given it its network */
    } else {
        tk_rebuild_soon();
    }
}

void tm_pages_build(tk_page_t *page) {
    s_shown_key = key_of(page);
    switch (page->id) {
    case TK_PAGE_MENU: menu(page); break;
    case TK_PAGE_START: start_choice(); break;
    case TK_PAGE_WARNINGS: warn_choice(); break;
    case TK_PAGE_STAGE: editor(page, "Stage time", "in steps of 5 s", (int)tm_settings()->prs_stage_ms); break;
    case TK_PAGE_SCREEN: screen(page); break;
    case TK_PAGE_SKIN: skin_choice(); break;
    case TK_PAGE_BRIGHTNESS: editor(page, "Brightness", "percent", tm_settings()->brightness); break;
    case TK_PAGE_TIMER: timer_choice(); break;
    case TK_PAGE_SETTINGS: settings(page); break;
    case TK_PAGE_SOUND: sound(page); break;
    case TK_PAGE_LOUDNESS: loudness(); break;
    case TK_PAGE_TONE: tone(page); break;
    case TK_PAGE_PAR: editor(page, "Par", "seconds, then one more beep", (int)tm_settings()->par_ms); break;
    case TK_PAGE_MICROPHONE: microphone(page); break;
    case TK_PAGE_APART: apart_choice(page); break;
    case TK_PAGE_GUN: gun_choice(); break;
    case TK_PAGE_VERSION: version(); break;
    case TK_PAGE_REVIEW: review(page); break;
    case TK_PAGE_SHOT: shot(page); break;
    case TK_PAGE_POWER: power(); break;
    case TK_PAGE_OFF_AFTER: off_after(); break;
    case TK_PAGE_GOING_OFF: tm_ui_going_off_page(); break;
    case TK_PAGE_WIFI: wifi(); break;
    case TK_PAGE_WIFI_CODE: wifi_code(); break;
    case TK_PAGE_ASK: ask((ask_t)page->arg); break;
    case TK_PAGE_POWER_SETTINGS: power_settings(); break;
    case TK_PAGE_DARK_AFTER: dark_after(page); break;
    }
}
