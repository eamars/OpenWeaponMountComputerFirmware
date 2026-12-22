/*
 * The pages over the timer's face (tm_pages.h), as boards 36.2 to 36.5 draw them.
 */
#include "tm_pages.h"

#include <stdio.h>

#include "plex_fonts.h"
#include "tm_platform.h"
#include "tm_run.h"
#include "tm_settings.h"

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
static void list(tk_page_t *page, const item_t *items, int n) {
    tk_list_begin(page, n);
    for (int i = 0; i < n; i++) {
        tk_list_row(i, items[i].label, items[i].value, items[i].cb, items[i].user);
    }
    tk_list_end();
}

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
    char stage[16];
    tk_mmss(stage, sizeof stage, tm_settings()->prs_stage_ms, false);
    tk_title(prs ? "PRS" : "IPSC");
    const item_t ipsc_items[] = {
        {"Start", start_value(r), open_cb, TK_PAGE_START},
        {"Timer", "IPSC", open_cb, TK_PAGE_TIMER},
        {"Settings", NULL, open_cb, TK_PAGE_SETTINGS},
    };
    const item_t prs_items[] = {
        {"Stage time", stage, open_cb, TK_PAGE_STAGE},
        {"Start", start_value(r), open_cb, TK_PAGE_START},
        {"Warnings", warn_value(), open_cb, TK_PAGE_WARNINGS},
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

static const struct {
    int min, max, step;
} EDITOR_STAGE = {TM_STAGE_MIN_MS, TM_STAGE_MAX_MS, TM_STAGE_STEP_MS},
  EDITOR_BRIGHT = {TM_BRIGHT_MIN, TM_BRIGHT_MAX, TM_BRIGHT_STEP};

static void show_value(const tk_page_t *page) {
    char a[16];
    if (page->id == TK_PAGE_BRIGHTNESS) {
        snprintf(a, sizeof a, "%d", page->value);
    } else {
        tk_mmss(a, sizeof a, (uint32_t)page->value, false);
    }
    lv_label_set_text(s_value, a);
}

static void step_cb(lv_event_t *e) {
    tk_page_t *page = tk_page();
    if (!page || (page->id != TK_PAGE_STAGE && page->id != TK_PAGE_BRIGHTNESS)) {
        return;
    }
    bool bright = page->id == TK_PAGE_BRIGHTNESS;
    int step = bright ? EDITOR_BRIGHT.step : EDITOR_STAGE.step;
    int min = bright ? EDITOR_BRIGHT.min : EDITOR_STAGE.min, max = bright ? EDITOR_BRIGHT.max : EDITOR_STAGE.max;
    int v = page->value + (int)(intptr_t)lv_event_get_user_data(e) * step;
    page->value = v < min ? min : v > max ? max : v;
    show_value(page);
    if (bright) {
        tm_platform_brightness((uint8_t)page->value);      /* seen as it is set */
    }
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
    if (!page->value) {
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
    } else if (page && page->id == TK_PAGE_BRIGHTNESS) {
        tm_settings_t st = *tm_settings();
        st.brightness = (uint8_t)page->value;
        tm_settings_set(&st);
    }
}

void tm_pages_left(tk_page_t *page) {
    if (page && page->id == TK_PAGE_BRIGHTNESS) {
        tm_platform_brightness(tm_settings()->brightness);
    }
}

/* ---- settings ------------------------------------------------------------------------------------------------------- */

static void settings(tk_page_t *page) {
    tk_title("Settings");
    const item_t items[] = {
        {"Sound", NULL, open_cb, TK_PAGE_SOUND},
        {"Microphone", NULL, open_cb, TK_PAGE_MICROPHONE},
        {"Screen", NULL, open_cb, TK_PAGE_SCREEN},
        {"Version", NULL, open_cb, TK_PAGE_VERSION},
    };
    list(page, items, sizeof items / sizeof items[0]);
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

#define MIC_X           103             /* the bar: -60 dBFS at its left end, 0 at its right */
#define MIC_Y           108
#define MIC_W           260
#define MIC_H           40
#define MIC_FLOOR_DB    (-60.0f)
#define MIC_NOTICE_DB   (-40.0f)        /* a sound under the line is told of from here: a room is quieter */
#define MIC_FALL_DB     2.0f            /* the level falls this much a tick, so a short sound is seen */
#define MIC_SHOWN_MS    2000
#define MIC_WAIT_MS     200             /* a sound under the line is told of only once no louder part of it came */

static struct {
    lv_obj_t *fill;                     /* NULL: the page is not on the screen */
    lv_obj_t *mark;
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

static lv_obj_t *mic_part(int x, int y, int w, int h, int radius, uint32_t colour) {
    lv_obj_t *o = lv_obj_create(tk_round);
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

void tm_pages_gone(void) {
    s_mic.fill = NULL;
}

void tm_pages_tick(void) {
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
        lv_label_set_text(s_mic.words, "");
    }
}

static const struct {
    const char *name, *sub;
} GUNS[TM_GUNS] = {
    {"Unsuppressed", "but not a .22 rifle"},
    {"Suppressed", "or a .22 rifle"},
    {"Suppressed .22", "a quiet range only"},
};

static void microphone(void) {
    uint8_t gun = tm_settings()->gun;
    tk_title("Microphone");
    mic_part(MIC_X, MIC_Y, MIC_W, MIC_H, 10, TK_RING_BACK);
    lv_obj_t *fill = mic_part(MIC_X, MIC_Y, 0, MIC_H, 10, TK_LEVEL);
    s_mic.mark = mic_part(MIC_X, MIC_Y, 6, MIC_H, 0, TK_WHITE);
    lv_obj_set_hidden(s_mic.mark, true);
    mic_part(MIC_X + mic_x(tm_gun_line_db((tm_gun_t)gun)) - 2, MIC_Y - 12, 5, MIC_H + 24, 0, TK_LINE);
    s_mic.words = tk_caption(166, "");
    s_mic.level = MIC_FLOOR_DB;
    s_mic.heard = tm_run_heard()->n;    /* from now on */
    s_mic.told = false;
    s_mic.quiet = 0.0f;
    s_mic.quiet_at = lv_tick_get();
    tm_platform_level();
    s_mic.fill = fill;
    tk_list_row(1, "Gun", GUNS[gun].name, open_cb, TK_PAGE_GUN);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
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

static void sound(tk_page_t *page) {
    tk_title("Sound");
    const item_t items[] = {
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

static void version(void) {
    char name[32], ver[48];
    tm_platform_identity(name, sizeof name, ver, sizeof ver);
    tk_title("Version");
    tk_caption(150, "This timer");
    tk_body(184, name);
    tk_caption(250, "Its firmware");
    tk_body(284, ver);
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
    tm_platform_power_off();
}

static void power(void) {
    tk_title("Power");
    tk_list_row(0, "Reboot", NULL, reboot_cb, 0);
    lv_obj_t *off = tk_list_row(1, "Power off", NULL, power_off_cb, 0);
    lv_obj_set_style_bg_color(off, lv_color_hex(TK_DANGER), 0);
    tk_hints("Back", TK_JOB_BACK, NULL, TK_JOB_NONE);
}

void tm_pages_build(tk_page_t *page) {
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
    case TK_PAGE_MICROPHONE: microphone(); break;
    case TK_PAGE_GUN: gun_choice(); break;
    case TK_PAGE_VERSION: version(); break;
    case TK_PAGE_REVIEW: review(page); break;
    case TK_PAGE_SHOT: shot(page); break;
    case TK_PAGE_POWER: power(); break;
    }
}
