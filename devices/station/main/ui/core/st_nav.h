/*
 * Moving between the station's pages, and the keys (ADR-035, 35.8). A page is built whole into a screen-sized
 * object each time it is shown; nothing on it is kept between visits but what the services hold. Every change of page
 * runs after the event that asked for it, so a button is never deleted inside its own event.
 *
 * The first page is the root: every place opens on top of it, and Back leads to it (35.0, 35.18).
 *
 * The keys (35.8): one focus, an orange ring outside the edge, shown only while keys are in use (a touch hides it).
 * The arrows move it to the nearest focusable thing that way; Enter presses it (a page starts on its main action);
 * Esc goes back; Tab from the rail to the content and back; a letter opens one of the first page's places (M, W, R,
 * S) and changes nothing.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

typedef enum { ST_PART_MATCH, ST_PART_WEATHER, ST_PART_RIFLES, ST_PART_SETTINGS } st_part_t;

typedef struct {
    const char *name;                       /* for opening by path: "stage" in "stage/4" */
    st_part_t part;                         /* the rail's part it belongs to */
    void (*build)(lv_obj_t *scr, int arg);  /* makes the page in scr, 1280 x 720 */
    bool (*key)(uint32_t key, int arg);     /* a key the page takes itself; NULL for none */
} st_page_t;

/* Starts on the first page, home, and on first over it (NULL: home alone), in the display's active screen */
void st_nav_start(const st_page_t *home, const st_page_t *first, int arg);

/* One of the first page's places, alone over it */
void st_nav_place(const st_page_t *page);

/* Opens a page on top of this one; back returns here */
void st_nav_go(const st_page_t *page, int arg);

/* Back to the page before; on the part's first page, nothing */
void st_nav_back(void);

/* A part of the rail: its first page, alone */
void st_nav_part(st_part_t part);

/* The page in view made again with another argument (a page of a long list), in its place */
void st_nav_replace(int arg);

/* The page made again from the services (after a change of data) */
void st_nav_refresh(void);

/* A key from the keyboard (LV_KEY_* or a character) */
void st_nav_key(uint32_t key);

/* While something is open over the page (a dialog), every key goes to it and none to the page; NULL when it closes */
void st_nav_modal(void (*key)(uint32_t key));

/* Opens a page by its path ("match", "stage/4"): for a PC's snaps and the remote control */
bool st_nav_open(const char *path);

/* Registers a page for st_nav_open */
void st_nav_register(const st_page_t *page);

/* The page in view and its argument */
const st_page_t *st_nav_current(int *arg);

/* While a page is built, once its rows are in it: a list that scrolls. Made again in place (a tap, a key, new data),
 * it stays where it was scrolled; `shown`, the row open or picked (or NULL), is then brought into view by as little
 * as it takes. Opened anew, it starts at its top. */
void st_nav_list(lv_obj_t *list, lv_obj_t *shown);

/* While a page is built: a thing the keys can reach, in reading order; `first` is where the focus starts */
void st_focus_add(lv_obj_t *obj, bool first);

/* The rail's part to open for a page part (used by the rail) */
void st_rail(lv_obj_t *scr, st_part_t current);
