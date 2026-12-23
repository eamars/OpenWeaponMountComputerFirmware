/* A list, the open one of its rows beside it, and where a page's actions stand (35.18): the station's and its loader's */
#pragma once

#include <stdbool.h>

#include "lvgl.h"

/* Where action i of n stands, from the left: for a state shown in an action's place (Waiting) */
int st_action_x(int i, int n);

/* A list or a grid that scrolls up and down (35.18): its rows are its children, placed by x and y. Beside it, at
 * bar_x, where it stands: shown only while its rows don't fit. Give it to st_nav_list once its rows are in. */
lv_obj_t *st_scroller(lv_obj_t *parent, int x, int y, int w, int h, int bar_x);

/* A list beside its open row's detail (35.18), from top to bottom (the body's foot, or above the page's actions where
 * they reach under it): its rows by st_list_row */
lv_obj_t *st_list(lv_obj_t *scr, int top, int bottom);

/* Row i of a list: its words and a second line (or NULL), a tick when chosen or in use, filled when open */
lv_obj_t *st_list_row(lv_obj_t *list, int i, const char *words, const char *sub, bool ticked, bool open);

/* As it, with a tag at its right end: something about it to see before it is opened */
lv_obj_t *st_list_row_marked(lv_obj_t *list, int i, const char *words, const char *sub, const char *mark, bool open);

/* A row's taps, the same on every list: one opens it (`pick`); one on the open row takes the page's next step with it
 * (`step`, NULL while it has none) */
void st_list_on_tap(lv_obj_t *row, bool open, void (*pick)(void *arg), void *arg, void (*step)(void *arg), void *step_arg);

/* A label in the detail, 72 px high: its words at a size (a tag when tag), and under them a second line (or NULL) */
lv_obj_t *st_label(lv_obj_t *parent, int x, int y, int w, const char *words, int size, const char *sub, bool tag);
