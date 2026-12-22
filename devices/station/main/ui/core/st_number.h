/*
 * A number typed on a page, one field of it at a time: by the keyboard, or on the numpad over the page while the
 * keyboard is missing (35.18). The page keeps one of these, gives it the keys, and draws each field from it with
 * st_input. The page is made of its body (a part, made again as a number is typed) and the numpad over it.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

typedef struct {
    int field;                  /* the one typed into; -1 none */
    char typed[8];              /* what is typed; "" for nothing yet */
    bool hundredths;            /* two digits after the point; else one */
    char refused[32];           /* why what was typed was not taken; "" */
    bool pad;                   /* the numpad wanted while the keyboard is missing: until Cancel, and at the next field */
    bool pad_up;                /* the numpad as the page was made */
    int body;                   /* the page's body (st_nav_part) */
} st_number_t;

/* Another field opened, or none (-1): nothing typed yet */
void st_number_open(st_number_t *n, int field);

/* Whether this field is typed into now */
bool st_number_typing(const st_number_t *n, int field);

/* What a field shows: what is typed, else its value as kept */
const char *st_number_shown(const st_number_t *n, int field, const char *kept);

/* A key: a digit, the point (where `point`) or Backspace is taken, and the body made again; false for any other */
bool st_number_key(st_number_t *n, uint32_t key, bool point);

/* While the page is made: the frame before it, then its body, then the numpad where it is wanted, `what` it types named
 * at its top with its value and unit; key: the page's own, as from the keyboard */
void st_number_body(lv_obj_t *scr, st_number_t *n, void (*make)(lv_obj_t *box, int arg), int arg);
void st_number_pad(lv_obj_t *scr, st_number_t *n, const char *what, const char *value, const char *unit,
                   void (*key)(uint32_t key));

/* In the body, last: the numpad's top follows what is typed */
void st_number_pad_typed(const st_number_t *n, const char *kept);
