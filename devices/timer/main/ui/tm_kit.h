/*
 * The timer's screens in the Standard skin (ADR-036): the parts every screen is drawn with, as the boards draw them
 * (boards/timer_boards.py), and the pages open over the face. Each button's word on the rim and its job are set
 * together (tk_hints), so what a button says is what it does. Drawn only through LVGL: it builds on a PC too.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lvgl.h"
#include "tm_run.h"
#include "tm_screen.h"
#include "tm_skin.h"

/* The boards' type and places: captions 24, words acted on 32, a value 48, the number 140 */
#define TK_CAP_Y        124
#define TK_LINE_Y       298
#define TK_PILL_Y       348
#define TK_NUM          140
#define TK_ROWS         3               /* a page's rows on the screen at once */

/* The skin's colours by role (tm_skin.h) */
#define TK_WHITE        tk_colour(TK_ROLE_INK)
#define TK_CAPTION      tk_colour(TK_ROLE_CAPTION)
#define TK_GREY         tk_colour(TK_ROLE_TARGET)
#define TK_DANGER       tk_colour(TK_ROLE_DANGER)
#define TK_STRUCK       tk_colour(TK_ROLE_STRUCK)
#define TK_RING_BACK    tk_colour(TK_ROLE_TRACK)
#define TK_LEVEL        tk_colour(TK_ROLE_LEVEL)
#define TK_LINE         tk_colour(TK_ROLE_LINE)
#define TK_TAG          0x6B5000        /* look here: the same in every skin */

/* What a button does where its word is written */
typedef enum {
    TK_JOB_NONE = 0,
    TK_JOB_RUN,                 /* the run's own: Start, Stop, Cancel, Hit */
    TK_JOB_REVIEW,
    TK_JOB_BACK,                /* the page before; an editor's number left as it was */
    TK_JOB_START,               /* the pages closed, and the next string started */
    TK_JOB_DONE,                /* an editor's number kept, and back */
    TK_JOB_MICROPHONE,          /* no shot was heard: its page */
} tk_job_t;

/* The pages over the face; the face is no page */
typedef enum {
    TK_PAGE_MENU = 1,           /* the timer's menu, from its name at the foot */
    TK_PAGE_START,              /* the start's choice */
    TK_PAGE_WARNINGS,           /* PRS */
    TK_PAGE_STAGE,              /* PRS: the stage time's editor */
    TK_PAGE_TIMER,              /* which timer */
    TK_PAGE_SETTINGS,
    TK_PAGE_SOUND,
    TK_PAGE_LOUDNESS,
    TK_PAGE_TONE,               /* the finder; arg: what it is at, value: the tone found */
    TK_PAGE_PAR,                /* IPSC: the par's editor */
    TK_PAGE_SCREEN,
    TK_PAGE_SKIN,
    TK_PAGE_BRIGHTNESS,
    TK_PAGE_MICROPHONE,
    TK_PAGE_GUN,
    TK_PAGE_APART,              /* the least time between two shots */
    TK_PAGE_VERSION,
    TK_PAGE_REVIEW,
    TK_PAGE_SHOT,               /* arg: the shot */
    TK_PAGE_OFF_AFTER,
    TK_PAGE_GOING_OFF,          /* arg: 1 when it goes by itself, so a press calls it off */
    TK_PAGE_POWER,              /* the red button held: over any screen, a run's too */
    TK_PAGE_WIFI,
    TK_PAGE_WIFI_CODE,          /* what the phone scans */
    TK_PAGE_ASK,                /* arg: what is asked before it is done */
    TK_PAGE_POWER_SETTINGS,
    TK_PAGE_DARK_AFTER,
} tk_page_id_t;

typedef struct {
    tk_page_id_t id;
    int arg;
    int first;                  /* a list's first row on the screen */
    int value;                  /* an editor's number, until Done */
} tk_page_t;

/* The screen's round, which every part is drawn in */
extern lv_obj_t *tk_round;

/* ---- parts ---- */
lv_obj_t *tk_text(int y, const char *words, const lv_font_t *font, uint32_t colour, int lh);
lv_obj_t *tk_caption(int y, const char *words);
lv_obj_t *tk_body(int y, const char *words);
void tk_number(const char *figures, uint32_t colour);
void tk_middle(const char *words);
void tk_working(int y, const char *words);
void tk_battery(void);
void tk_battery_words(char *out, size_t size);  /* "82%", and a bolt while it is charged; "" when not known */
uint32_t tk_battery_key(void);                  /* what they say, so a change is seen */
const lv_font_t *tk_caption_font(void);         /* 24, with the bolt */
bool tk_battery_low(void);                      /* under 10%: a tag to look at */
void tk_pill(const char *name);
void tk_name_tag(const char *name);             /* the same way in, at the top: the girls' skins */
lv_obj_t *tk_arc(int r, int width, int from, int to, uint32_t colour, bool rounded);
void tk_figures_tag(void);
lv_obj_t *tk_tag_words(int y, const char *words);
void tk_caption_tag(int y, const char *words, const char *tag);     /* a caption and a tag beside it, centred */
void tk_hints(const char *yellow, tk_job_t yellow_job, const char *blue, tk_job_t blue_job);
tk_job_t tk_job(tm_button_t button);
void tk_mmss(char *out, size_t size, uint32_t ms, bool tenths);
void tk_seconds(char *out, size_t size, uint32_t ms);

/* ---- a page's parts ---- */
void tk_title(const char *words);
/* A list longer than the screen: its rows scroll by a finger and snap to whole rows, three on the screen, the first
 * shown kept in page->first. Rows made between tk_list_begin and tk_list_end are its rows, i counted from its top */
void tk_list_begin(tk_page_t *page, int total);
void tk_list_end(void);

/* A target of the boards' rows, row i (of the screen, or of a list): as wide as the round allows there. cb gets user */
lv_obj_t *tk_row(int i, lv_event_cb_t cb, intptr_t user);
/* A setting: what it is, its value under it (NULL: the label alone, at 32) */
lv_obj_t *tk_list_row(int i, const char *label, const char *value, lv_event_cb_t cb, intptr_t user);
/* The screen's one main action (orange in Standard), and what cannot be undone or can do harm (red): the unit's looks */
lv_obj_t *tk_action_row(int i, const char *label, const char *value, lv_event_cb_t cb, intptr_t user);
lv_obj_t *tk_danger_row(int i, const char *label, lv_event_cb_t cb, intptr_t user);
lv_obj_t *tk_danger_target(int y, const char *label, lv_event_cb_t cb, intptr_t user);     /* the same, at y */
/* On or off, the whole row the target; value: how it stands (NULL: none). careful: marked, a change can do harm */
lv_obj_t *tk_switch_row(int i, const char *label, const char *value, bool on, bool careful, lv_event_cb_t cb);
/* An option: its name, ticked when in use, a line under it */
lv_obj_t *tk_choice_row(int i, const char *words, const char *sub, bool tick, lv_event_cb_t cb, intptr_t user);
/* A target anywhere: x, y, w, h */
lv_obj_t *tk_target(int x, int y, int w, int h, int radius, lv_event_cb_t cb, intptr_t user);
/* The row's x and width at y (the round, clear of the button words above the middle) */
void tk_fit(int y, int h, int *x, int *w);

/* ---- the pages open over the face ---- */
tk_page_t *tk_page(void);                       /* the page on top, or NULL on the face */
void tk_open(tk_page_id_t id, int arg);
void tk_back(void);
void tk_close_all(void);
void tk_rebuild(void);                          /* the screen drawn again, now (tm_ui) */
void tk_rebuild_soon(void);                     /* on LVGL's next pass: from a target's own event, or the run's */
