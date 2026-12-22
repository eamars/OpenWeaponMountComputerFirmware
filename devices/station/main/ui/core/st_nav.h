/*
 * Moving between the station's pages, and the keys (ADR-035, 35.8). A page is built whole into a screen-sized
 * object each time it is shown; nothing on it is kept between visits but what the services hold. Every change of page
 * runs after the event that asked for it, so a button is never deleted inside its own event.
 *
 * The first page is the root: every place opens on top of it, and Back leads to it (35.0, 35.18).
 *
 * The keys (35.8): one focus, an orange ring outside the edge, shown only while keys are in use (a touch hides it).
 * The arrows move it to the nearest focusable thing that way; Enter presses it (a page starts on its next step);
 * Esc goes back; Tab from the content to the page's actions and back; a letter opens one of the first page's places (T, H, D,
 * W, R, S) and changes nothing.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

typedef struct {
    const char *name;                       /* for opening by path: "stage" in "stage/4" */
    void (*build)(lv_obj_t *scr, int arg);  /* makes the page in scr, 1280 x 720 */
    bool (*key)(uint32_t key, int arg);     /* a key the page takes itself; NULL for none */
    void (*left)(void);                     /* another page comes in its place, whichever way; NULL for nothing to end */
} st_page_t;

/* Starts on the first page, home, with first over it and second over that (NULL: none), in the display's active screen */
void st_nav_start(const st_page_t *home, const st_page_t *first, const st_page_t *second);

/* One of the first page's places, alone over it */
void st_nav_place(const st_page_t *page);

/* Opens a page on top of this one; back returns here */
void st_nav_go(const st_page_t *page, int arg);

/* Opens a page in this one's place: back returns to the page before this one */
void st_nav_instead(const st_page_t *page, int arg);

/* Back to the page before; on the first page, nothing */
void st_nav_back(void);

/* The page in view made again with another argument (a page of a long list), in its place */
void st_nav_replace(int arg);

/* The page made again from the services, for a tap or a key that changed something */
void st_nav_refresh(void);

/* As it, when the page changes by itself (new data, a second gone by): once no finger is down, as a button made again
 * under a finger would lose its tap, and no dialog is open over it, which shows the page as it was */
void st_nav_changed(void);

/* While a page is built, before it reads what it shows: it is made again when what now() returns has changed, looked at
 * every ms. One for each page */
void st_nav_watch(lv_obj_t *scr, uint32_t (*now)(void), uint32_t ms);

/* How long the last page took to build, before it was drawn (the remote control's `perf`) */
uint32_t st_nav_build_ms(void);

/* A key from the keyboard (LV_KEY_* or a character, ST_KEY_HELD with a repeat) */
void st_nav_key(uint32_t key);

/* While something is open over the page (a dialog), every key goes to it and none to the page; NULL when it closes */
void st_nav_modal(void (*key)(uint32_t key));

/* Opens a page by its path ("match", "stage/4"): for a PC's snaps and the remote control */
bool st_nav_open(const char *path);

/* Registers a page for st_nav_open */
void st_nav_register(const st_page_t *page);

/* The page in view and its argument; NULL before the first (st_start) */
const st_page_t *st_nav_current(int *arg);

/* While a page is built, once its rows are in it: a list that scrolls. Made again in place (a tap, a key, new data),
 * it stays where it was scrolled; `shown`, the row open or picked (or NULL), is then brought into view by as little
 * as it takes. Opened anew, it starts at its top. */
void st_nav_list(lv_obj_t *list, lv_obj_t *shown);

/* While a page is built: whether it is made again in its place (a tap, a key, new data) rather than opened. What a
 * touch changes changes in its place: a list keeps the order it opened with until the page is left. */
bool st_nav_again(void);

/* While a page is built: whether it is come back to from a page opened over it. It was never left, so what the shooter
 * set on it is still set. */
bool st_nav_returned(void);

/* While a page is built: a part of it made by its own function, make(box, arg), into a box the page's size (so its
 * objects are placed as on the page), in parent. Returns its handle for st_nav_part_again, or -1 when it could not be
 * a part (within another, or too many): then it is made as the page's own. */
int st_nav_part(lv_obj_t *parent, void (*make)(lv_obj_t *box, int arg), int arg);

/* The part made again, alone, once the tap or key that asks is done: only it is drawn again; its focus, its lists'
 * scroll and its actions stay where they were. A part of a page since made anew is left alone. */
void st_nav_part_again(int part);

/* The part being made, or -1: the page itself (for the frame's actions) */
int st_nav_making(void);

/* While a page is built: a thing the keys can reach, in reading order; `first` is where the focus starts */
void st_focus_add(lv_obj_t *obj, bool first);

/* The thing the keys are on, ringed or not yet; NULL for none */
lv_obj_t *st_focus_on(void);

