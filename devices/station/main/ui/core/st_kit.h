/*
 * The station's parts, as the boards' kit draws them (station_boards.py: box, card, centred, action, stacked, tag,
 * key_strip, back, page_title, say_line): each made at the board's position and size, so a page is written as its
 * board is.
 */
#pragma once

#include <stdbool.h>

#include "lvgl.h"
#include "st_theme.h"

/* A plain area at a place: no fill, no scroll. A parent's child objects are placed in it by x and y */
lv_obj_t *st_box(lv_obj_t *parent, int x, int y, int w, int h);

/* A filled shape, the boards' card: a button when tap, else a row read, not pressed */
lv_obj_t *st_card(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, bool tap);

/* Parts side by side, gap apart, each in the middle of the height: as wide as they are, taking no touch of their own */
lv_obj_t *st_run(lv_obj_t *parent, int gap);

/* At the end of any words: work under way (35.11). They are followed by three dots, one lit at a time, 400 ms each; the
 * only thing that loops */
#define ST_DOTS "\x01"

/* One line of words: cut with "…" in w (w 0: as wide as the words) */
lv_obj_t *st_line(lv_obj_t *parent, const char *words, int size, lv_color_t colour, int w);

/* Words wrapped in w at a place, lines lh apart (0: the size's own) */
lv_obj_t *st_text(lv_obj_t *parent, int x, int y, int w, const char *words, int size, lv_color_t colour,
                  lv_text_align_t align, int lh);

/* A column centred in its parent: the label and under it the sub (the boards' centred) */
void st_centred(lv_obj_t *parent, const char *label, int size, lv_color_t colour, const char *sub,
                lv_color_t sub_colour, int sub_size);

/* A column, centred in the height, its lines from the left, `pad` in from the sides (the boards' stacked) */
lv_obj_t *st_stacked(lv_obj_t *parent, int pad);

/* A value under its name, in a box w wide and 96 high at a place: the name a caption, the value large, each cut in
 * the box */
lv_obj_t *st_value_box(lv_obj_t *parent, int x, int y, int w, const char *name, const char *value);

/* A grey button with its label and a caption under it */
lv_obj_t *st_button(lv_obj_t *parent, int x, int y, int w, int h, const char *label, const char *sub);

/* Look here: a filled yellow tag, never under BODY. Placed by its parent's layout, or moved after */
lv_obj_t *st_tag(lv_obj_t *parent, const char *words, int size);

/* A keypad's OK, the one key that keeps what is typed: filled in the main colour, her trim in its corner in her skin */
lv_obj_t *st_main(lv_obj_t *parent, int x, int y, int w, int h);

/* Something that lands once (35.11): faded in over 200 ms, eased */
void st_fade_in(lv_obj_t *obj, int ms);

/* A tag cut tighter, 6 px each side, for a narrow card */
lv_obj_t *st_tag_tight(lv_obj_t *parent, const char *words, int size);

/* The back button, 96 x 96 */
lv_obj_t *st_back(lv_obj_t *parent, int x, int y);

/* A page's title, its sub line under it, in 96 px */
void st_page_title(lv_obj_t *parent, int x, int y, int w, const char *words, const char *sub, int size);

/* An icon in a colour */
lv_obj_t *st_icon(lv_obj_t *parent, const lv_image_dsc_t *icon, lv_color_t colour);

/* On or off: where its knob stands, and its colour. In a row the whole row is touched, not only the switch */
lv_obj_t *st_switch(lv_obj_t *parent, bool on);
lv_obj_t *st_switch_row(lv_obj_t *parent, int x, int y, int w, const char *words, const char *sub, bool on);

/* A stepper: minus, the value in value_w between, plus. A tap on either calls step with -1 or 1; keys, when not NULL, is
 * given the two, for the keys to reach */
void st_stepper(lv_obj_t *parent, int x, int y, int value_w, const char *value, int size, void (*step)(void *arg),
                lv_obj_t *keys[2]);

/* A timer that lives as long as obj: one of the objects it changes, never the page (scr), which is kept and filled anew */
lv_timer_t *st_timer(lv_obj_t *obj, lv_timer_cb_t cb, uint32_t ms, void *data);

/* A tap on an object calls cb with the object's user data */
void st_on_tap(lv_obj_t *obj, void (*cb)(void *arg), void *arg);

/* Objects made in parent between these two, without the marks LVGL makes where each starts (the parent's corner,
 * before it is placed): past 32 marks in one refresh LVGL draws the whole screen. Parent hidden meanwhile, unseen;
 * at the end each new child is marked once, where it is. Begin returns what end takes. */
uint32_t st_quiet_begin(lv_obj_t *parent);
void st_quiet_end(lv_obj_t *parent, uint32_t from);

/* obj's children deleted one by one: LVGL draws again only their own areas, not all of obj's */
void st_empty(lv_obj_t *obj);

/* As st_on_tap, and held it steps on as a held key does (ST_KEY_REPEAT_AFTER_MS, then every ST_KEY_REPEAT_MS): Delete */
void st_on_tap_held(lv_obj_t *obj, void (*cb)(void *arg), void *arg);

/* What a tap on obj does, taken away: obj kept for another use (the frame's action on the next page) */
void st_tap_clear(lv_obj_t *obj);

/* Words in several colours on one run of lines (a spangroup): made empty, then filled span by span */
lv_obj_t *st_spans(lv_obj_t *parent, int w, int size, int max_lines);
void st_span(lv_obj_t *group, const char *words, lv_color_t colour, int size);

/* A number that changes when words do, taken on from another's (0 for the first) */
uint32_t st_words_hash(uint32_t from, const char *words);
/* How wide words are at a size, in pixels */
int st_text_width(const char *words, int size);

/* Words longer than room show their end, where the cursor is: words themselves, or their end written to out */
const char *st_tail(const char *words, int size, int room, char *out, size_t len);

/* A row with a caption on the left and a value on the right, its source under it (the boards' field_row): a tap changes
 * it or opens it. One that is typed into is st_input */
lv_obj_t *st_field_row(lv_obj_t *parent, int x, int y, int w, int h, const char *caption, const char *value,
                       const char *sub);

/* The one input box, for every word and number typed on the station. Open, what is typed goes into it: it has a box round
 * it, its name in the box's colour, and a cursor that blinks after what is typed. Not open, it is a button like any other,
 * and nothing typed goes there. Open it only while there is something to type with */
typedef struct {
    const char *caption;        /* its name; NULL: words alone, from the left (Find) */
    bool over;                  /* its name over the value; else at the left, and the value at the right */
    const char *value;          /* what it holds, or what is typed so far; its end is shown when it is long */
    const char *unit;           /* after it, or NULL */
    const char *hint;           /* in its place while it is empty, or NULL */
    const char *sub;            /* under the value, its source, or at the right end of words alone; or NULL */
    const char *refused;        /* why what was typed is not taken, in its name's place (over); or NULL */
    bool open;                  /* what is typed goes into it */
    bool kept;                  /* the value is the one it held, nothing typed yet: marked whole, as the first key typed
                                 * replaces it */
    bool held;                  /* its page opened it: it stays open wherever the keys go (st_nav) */
} st_input_t;
lv_obj_t *st_input(lv_obj_t *parent, int x, int y, int w, int h, const st_input_t *in);

/* What marks an object as one: LVGL's user flag 1 */
#define ST_INPUT_FLAG 1
bool st_input_is(lv_obj_t *obj);

/* The keyboard's place come to it, or gone: it opens and closes with it (st_nav, in place of the ring) */
void st_input_keys(lv_obj_t *input, bool here);

/* Its parts, where it stands within something else (a list's row, the numpad's top): the box's look, and what is typed
 * with its cursor */
void st_input_look(lv_obj_t *obj, bool open);
typedef enum { ST_TYPED_CLOSED, ST_TYPED_OPEN, ST_TYPED_KEPT } st_typed_t;   /* read; typed into; and its value as kept */
lv_obj_t *st_typed(lv_obj_t *parent, const char *value, const char *after, const char *hint, int size, st_typed_t how);

/* A value typed where it stands in a line of words (a target's range in its row): boxed, open, and the words after it */
lv_obj_t *st_input_within(lv_obj_t *parent, const char *value, const char *unit, const char *after, int size, bool kept);

/* One of a set (the boards' choice): the chosen one has a tick, a shape and not only a colour; the fill stays grey */
lv_obj_t *st_choice(lv_obj_t *parent, int x, int y, int w, int h, const char *label, bool picked, int size);
