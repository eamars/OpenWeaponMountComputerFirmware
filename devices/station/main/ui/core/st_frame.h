/*
 * The frame every page is built in (35.18, without the rail since 35.21). The top row: Back, the page's name from it
 * to the status, and the status lines at the row's right end, two to a column, the battery first; the first page has
 * no Back and no title. The content under it, the whole width; a page's actions in a row at its foot, from the right
 * end. Under all of it, one picture; in a girl's skin her band behind the top row.
 */
#pragma once

#include <stdbool.h>

#include "lvgl.h"

enum {
    ST_FRAME_BACK = 1 << 0,     /* Back and the page's name: every page but the first */
    ST_FRAME_WIFI = 1 << 1,     /* a status line for Wi-Fi, while the page uses it (loading a match) */
    ST_FRAME_SENT = 1 << 2,     /* her band glad: the stage is on the rifle (35.20) */
    ST_FRAME_WORRIED = 1 << 3,  /* her band worried: something needs the shooter (35.20) */
};

/* What marks an object as one of a page's actions, LVGL's user flag 0: Tab moves the keys between them and the
 * content */
#define ST_ACTION_FLAG 0

/* Starts a page in its frame: the picture, her band, the status lines, the top row. The frame keeps them from page to
 * page under the page's own objects (scr), and makes a part again only when what it shows changes; the status lines
 * follow their state between pages too, and the title the room they leave it. */
void st_frame(lv_obj_t *scr, const char *title, unsigned flags);

/* Around a page's making, by st_nav: the frame's parts in base (under the page) and its actions claimed afresh;
 * after it, the actions the page did not ask for taken away */
void st_frame_begin(lv_obj_t *base);
void st_frame_end(int part);

/* Around one part of the page made again (st_nav_part): the actions it asked for claimed afresh, and after it, those
 * it did not ask for again taken away; part -1 at st_frame_end: the whole page's */
void st_frame_begin_part(int part);

/* Action i of a page's n, from the left, in the row at the content's foot (35.21): its verb, and under it a second
 * line (or NULL). No action is the main one; next: the page's next step, where the keys' ring starts, so Enter alone
 * walks the normal path. A page gives its actions in the order it is worked, the next step usually last. */
lv_obj_t *st_action(lv_obj_t *scr, int i, int n, const char *label, const char *sub, bool next);

/* Where action i of n stands, from the left: for a state shown in an action's place (Waiting) */
int st_action_x(int i, int n);

/* Where a list at the content's left ends with a page's n actions: above them where they reach under it, else at the
 * body's foot */
int st_list_foot(int n);

/* Glass over the page (a dialog, a keypad, a list): the page faint under it, a light edge */
lv_obj_t *st_glass(lv_obj_t *parent, int x, int y, int w, int h);

/* A picture's surface (a stage drawn from above, the wind's ring): a lighter shade of the page, never a white box */
void st_raised(lv_obj_t *obj);

/* A list or a grid that scrolls up and down (35.18): its rows are its children, placed by x and y. Beside it, at
 * bar_x, where it stands: shown only while its rows don't fit. Give it to st_nav_list once its rows are in. */
lv_obj_t *st_scroller(lv_obj_t *parent, int x, int y, int w, int h, int bar_x);

/* A list beside its open row's detail (35.18), from top to bottom (the body's foot, or above the page's actions where
 * they reach under it): its rows by st_list_row */
lv_obj_t *st_list(lv_obj_t *scr, int top, int bottom);

/* Row i of a list: its words and a second line (or NULL), a tick when chosen or in use, filled when open */
lv_obj_t *st_list_row(lv_obj_t *list, int i, const char *words, const char *sub, bool ticked, bool open);

/* A label in the detail, 72 px high: its words at a size (a tag when tag), and under them a second line (or NULL) */
lv_obj_t *st_label(lv_obj_t *parent, int x, int y, int w, const char *words, int size, const char *sub, bool tag);

/* The numpad (35.18), over the content at the right while the keyboard is missing: at its top what is typed, its
 * name and its value so far; then the keys, each sent to key() as the keyboard's would be: the digits, '-', '.',
 * Backspace for Delete, Esc for Cancel, Enter for OK. `sign`: what '-' is called for this value; NULL for a minus */
void st_numpad(lv_obj_t *scr, const char *what, const char *value, const char *unit, const char *sign,
               void (*key)(uint32_t key));

/* The numpad's value as it now stands, after a key typed, and its unit where that changes (else NULL): only its top
 * is drawn again */
void st_numpad_typed(const char *value, const char *unit);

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
