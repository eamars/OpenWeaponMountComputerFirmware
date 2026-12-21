/*
 * The frame every page is built in (35.18). Two parts: the rail on the left, up to four actions from the top (the
 * first the page's main action, or none) and the status lines from its foot; and the content, a title line (Back and
 * the page's name) over a body of 1024 x 576. Under both, one picture; the rail glass on it, or her picture.
 */
#pragma once

#include <stdbool.h>

#include "lvgl.h"

enum {
    ST_FRAME_BACK = 1 << 0,     /* Back in the title line: every page but the first */
    ST_FRAME_WIFI = 1 << 1,     /* a status line for Wi-Fi, while the page uses it (loading a match) */
    ST_FRAME_SENT = 1 << 2,     /* her rail glad: the stage is on the rifle (35.20) */
    ST_FRAME_WORRIED = 1 << 3,  /* her rail worried: something needs the shooter (35.20) */
};

/* Starts a page in its frame: the picture, the rail and its status lines, the title line. The frame keeps them from
 * page to page under the page's own objects (scr), and makes a part again only when what it shows changes; the status
 * lines follow their state between pages too. */
void st_frame(lv_obj_t *scr, const char *title, unsigned flags);

/* Around a page's making, by st_nav: the frame's parts in base (under the page) and its rail actions claimed afresh;
 * after it, the actions the page did not ask for taken away */
void st_frame_begin(lv_obj_t *base);
void st_frame_end(int part);

/* Around one part of the page made again (st_nav_part): the rail actions it asked for claimed afresh, and after it,
 * those it did not ask for again taken away; part -1 at st_frame_end: the whole page's */
void st_frame_begin_part(int part);

/* The rail's action at place i (0 at the top): its verb, and under it a second line (or NULL). The main action is
 * filled in the main colour, her trim in its corner, and is where the keys start. */
lv_obj_t *st_rail_action(lv_obj_t *scr, int i, const char *label, const char *sub, bool main);

/* Glass over the page (a dialog, a keypad, a list): the page faint under it, a light edge */
lv_obj_t *st_glass(lv_obj_t *parent, int x, int y, int w, int h);

/* A picture's surface (a stage drawn from above, the wind's ring): a lighter shade of the page, never a white box */
void st_raised(lv_obj_t *obj);

/* A list or a grid that scrolls up and down (35.18): its rows are its children, placed by x and y. Beside it, at
 * bar_x, where it stands: shown only while its rows don't fit. Give it to st_nav_list once its rows are in. */
lv_obj_t *st_scroller(lv_obj_t *parent, int x, int y, int w, int h, int bar_x);

/* A list beside its open row's detail (35.18), from top to the body's foot: its rows by st_list_row */
lv_obj_t *st_list(lv_obj_t *scr, int top);

/* Row i of a list: its words and a second line (or NULL), a tick when chosen or in use, filled when open */
lv_obj_t *st_list_row(lv_obj_t *list, int i, const char *words, const char *sub, bool ticked, bool open);

/* A label in the detail, 72 px high: its words at a size (a tag when tag), and under them a second line (or NULL) */
lv_obj_t *st_label(lv_obj_t *parent, int x, int y, int w, const char *words, int size, const char *sub, bool tag);

/* The numpad (35.18), over the content at the right while the keyboard is missing: at its top what is typed, its
 * name and its value so far; then the keys, each sent to key() as the keyboard's would be: the digits, '-', '.',
 * Backspace for Delete, Esc for Cancel, Enter for OK */
void st_numpad(lv_obj_t *scr, const char *what, const char *value, const char *unit, void (*key)(uint32_t key));

/* The numpad's value as it now stands, after a key typed: only its top is drawn again */
void st_numpad_typed(const char *value);

/* The screen's keyboard (35.18), for words: over the page, most of the screen, so its top names what is typed and
 * shows its words so far; then the keys, each sent to key() as the keyboard's would be: the digits and letters (Aa
 * shows them as capitals until pressed again), the point, the dash, ' ' for Space, Backspace for Delete, Esc for
 * Cancel, Enter for OK */
void st_keyboard(lv_obj_t *scr, const char *what, const char *words, void (*key)(uint32_t key));

/* The keyboard's words as they now stand, after a key typed: only its top is drawn again */
void st_keyboard_typed(const char *words);

/* What can't be undone asks first (35.18): a dialog in the middle of the screen over the page, blurred and taking
 * no touch; what will be done, what is lost, then Cancel and a red Confirm of one size. Confirm calls yes(arg); Cancel
 * and Esc leave everything as it was. The keys stay in the dialog until it closes; its focus starts on Cancel. */
void st_ask(const char *title, const char *lost, const char *confirm, void (*yes)(void *arg), void *arg);
