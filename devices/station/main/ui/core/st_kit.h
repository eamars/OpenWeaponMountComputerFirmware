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

/* The one main action: solid orange, its words white */
lv_obj_t *st_action(lv_obj_t *parent, int x, int y, int w, int h, const char *label, const char *sub);

/* Look here: a filled yellow tag, never under BODY. Placed by its parent's layout, or moved after */
lv_obj_t *st_tag(lv_obj_t *parent, const char *words, int size);

/* The one main action of a screen: filled in the main colour, her trim in its corner in her skin */
lv_obj_t *st_main(lv_obj_t *parent, int x, int y, int w, int h);

/* Work under way (35.11): three dots after words, one lit at a time, 400 ms each; the only thing that loops */
lv_obj_t *st_dots(lv_obj_t *parent, int size, lv_color_t colour);

/* Something that lands once (35.11): faded in over 200 ms, eased */
void st_fade_in(lv_obj_t *obj, int ms);

/* A tag cut tighter, 6 px each side, for a narrow card */
lv_obj_t *st_tag_tight(lv_obj_t *parent, const char *words, int size);

/* The back button, 96 x 96 */
lv_obj_t *st_back(lv_obj_t *parent, int x, int y);

/* A page's title, its sub line under it, in 96 px */
void st_page_title(lv_obj_t *parent, int x, int y, int w, const char *words, const char *sub, int size);

/* A value: its caption left, the value right, marked (a second line) where its source differs (the boards'
 * value_row); a card, 96 px high */
lv_obj_t *st_value_row(lv_obj_t *parent, int x, int y, int w, const char *caption, const char *value,
                       const char *mark);

/* An icon in a colour */
lv_obj_t *st_icon(lv_obj_t *parent, const lv_image_dsc_t *icon, lv_color_t colour);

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

/* What a tap on obj does, taken away: obj kept for another use (the frame's rail action on the next page) */
void st_tap_clear(lv_obj_t *obj);

/* Whether the tap being answered is a touch, not Enter on the keys: a field touched types on the numpad (35.18) */
bool st_tap_by_touch(void);

/* Words in several colours on one run of lines (a spangroup): made empty, then filled span by span */
lv_obj_t *st_spans(lv_obj_t *parent, int w, int size, int max_lines);
void st_span(lv_obj_t *group, const char *words, lv_color_t colour, int size);

/* How wide words are at a size, in pixels */
int st_text_width(const char *words, int size);

/* A row with a caption on the left and a value on the right, its source under it (the boards' field_row); the
 * value's words may carry an orange cursor where typing goes ("135|") */
lv_obj_t *st_field_row(lv_obj_t *parent, int x, int y, int w, int h, const char *caption, const char *value,
                       const char *sub, bool current, bool typing);

/* A value with an orange cursor after it, at a size, in a column */
lv_obj_t *st_typed(lv_obj_t *parent, const char *value, const char *after, int size, bool cursor);

/* One of a set (the boards' choice): the chosen one has a tick, a shape and not only a colour; the fill stays grey */
lv_obj_t *st_choice(lv_obj_t *parent, int x, int y, int w, int h, const char *label, bool picked, int size);
