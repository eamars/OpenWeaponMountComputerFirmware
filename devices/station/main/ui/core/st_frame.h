/*
 * The frame every page is built in (35.18, without the rail since 35.21). The top row: Back, the page's name from it
 * to the status, and the status lines at the row's right end, two to a column, the battery first; the first page has
 * no Back and no title. The content under it, the whole width; a page's actions in a row at its foot, from the right
 * end. Under all of it, one picture; in a girl's skin her band behind the top row.
 */
#pragma once

#include <stdbool.h>

#include "lvgl.h"
#include "st_list.h"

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

/* The agent at work over Wi-Fi, by the name it gave; NULL while there is none */
const char *st_agent_here(void);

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

/* In the place of action i of n, where something stands (Waiting, Joining): read, not pressed. Empty: the page puts its
 * words in it; Tab reaches it as it does an action */
lv_obj_t *st_standing(lv_obj_t *scr, int i, int n);

/* Where a list at the content's left ends with a page's n actions: above them where they reach under it, else at the
 * body's foot */
int st_list_foot(int n);

/* Glass over the page (a dialog, a keypad, a list): the page faint under it, a light edge */
lv_obj_t *st_glass(lv_obj_t *parent, int x, int y, int w, int h);

/* A picture's surface (a stage drawn from above, the wind's ring): a lighter shade of the page, never a white box */
void st_raised(lv_obj_t *obj);


/* The numpad (35.18), over the content at the right while the keyboard is missing: at its top what is typed, its
 * name and its value so far; then the keys, each sent to key() as the keyboard's would be: the digits, '-', '.',
 * Backspace for Delete, Esc for Cancel, Enter for OK. `sign`: what '-' is called for this value; NULL for a minus */
void st_numpad(lv_obj_t *scr, const char *what, const char *value, const char *unit, const char *sign,
               void (*key)(uint32_t key));

/* The numpad's value as it now stands, after a key typed, and its unit where that changes (else NULL): only its top
 * is drawn again */
void st_numpad_typed(const char *value, const char *unit, bool kept);

/* The screen's keyboard (35.18), for words: over the page, most of the screen, so its top names what is typed and
 * shows its words so far; then the keys, each sent to key() as the keyboard's would be: the digits and letters (Aa
 * shows them as capitals until pressed again), the point, the dash, ' ' for Space, Backspace for Delete, Esc for
 * Cancel, Enter for its main key, `done` (OK, or what the words are for: Join). #+= turns the letters into the
 * symbols, and abc back: with them, every character of the keyboard's */
void st_keyboard(lv_obj_t *scr, const char *what, const char *words, const char *done, void (*key)(uint32_t key));

/* The keyboard's words as they now stand, after a key typed: only its top is drawn again */
void st_keyboard_typed(const char *words);

/* What can't be undone asks first (35.18): a dialog in the middle of the screen over the page, blurred and taking
 * no touch; what will be done, what is lost if that is not plain (else NULL), then Cancel and a red Confirm of one size. Confirm calls yes(arg); Cancel
 * and Esc leave everything as it was. The keys stay in the dialog until it closes; its focus starts on Cancel. */
void st_ask(const char *title, const char *lost, const char *confirm, void (*yes)(void *arg), void *arg);

/* What a tap on the status corner, at the top right of every page, does; and the same from a key. NULL: nothing */
void st_frame_on_corner(void (*tap)(void));
void st_frame_corner(void);

/* A sheet in the dialog's place, h high and ST_SHEET_W wide, its content the caller's, and its keys */
#define ST_SHEET_W 640
lv_obj_t *st_sheet(int h, void (*key)(uint32_t key));
void st_sheet_close(void);

/* A question or a sheet that is open, gone unanswered; what is only said (st_tell) stays */
void st_dialog_close(void);

/* An offer, in the same dialog: nothing is lost either way. `no` (and Esc) leaves everything as it was */
void st_offer(const char *title, const char *words, const char *no, const char *action, void (*yes)(void *arg), void *arg);

/* Whether a dialog is open */
bool st_dialog_open(void);

/* Something said over the page, in the same dialog (35.26): it stays until its one button is pressed or st_tell_end();
 * its words may change meanwhile, as a count of seconds does */
void st_tell(const char *title, const char *words, const char *action, void (*act)(void *arg));
void st_tell_words(const char *words);
void st_tell_end(void);
