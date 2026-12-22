/*
 * What is typed: the keys that every field takes the same way, and a number.
 *
 * Backspace takes the last character away; on the value a field held, nothing typed yet, it empties the field, as the
 * first digit replaces it. Del empties it whatever is typed. A field left empty gets its value back: nothing is lost
 * by a key.
 *
 * A number typed on a page, one field of it at a time: by the keyboard, or on the numpad over the page while the
 * keyboard is missing (35.18). The page keeps one of these, gives it the keys, and draws each field from it with
 * st_input. The page is made of its body (a part, made again as a number is typed) and the numpad over it.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

/* Backspace or Del, on what is typed so far. emptied: the held value is not shown any more, nothing typed yet */
static inline bool st_key_deletes(uint32_t key) {
    return key == LV_KEY_BACKSPACE || key == LV_KEY_DEL;
}
void st_typed_delete(char *typed, bool *emptied, uint32_t key);

/* Words: a character added, or Backspace, or Del; false for any other key */
bool st_words_key(char *words, size_t size, uint32_t key);

typedef struct {
    int field;                  /* the one typed into; -1 none */
    char typed[8];              /* what is typed; "" for nothing yet */
    bool emptied;               /* and the value it held taken away, by Backspace or Del */
    bool hundredths;            /* two digits after the point; else one */
    char refused[32];           /* why what was typed was not taken; "" */
    bool pad;                   /* the numpad wanted while the keyboard is missing: until Cancel, and at the next field */
    bool pad_up;                /* the numpad as the page was made */
    int body;                   /* the page's body (st_nav_part) */
} st_number_t;

/* Another field opened, or none (-1): nothing typed yet */
void st_number_open(st_number_t *n, int field);

/* What is typed, forgotten: the field stays open on its value */
void st_number_clear(st_number_t *n);

/* Whether the value shown is the one the field held: nothing typed, nothing taken away */
bool st_number_kept(const st_number_t *n);

/* A key a number is typed with: a digit, the point, Backspace, Del */
bool st_number_types(uint32_t key);

/* Whether this field is typed into now */
bool st_number_typing(const st_number_t *n, int field);

/* What a field shows: what is typed, else its value as kept */
const char *st_number_shown(const st_number_t *n, int field, const char *kept);

/* A key: a digit, the point (where `point`), Backspace or Del is taken, and the body made again; false for any other */
bool st_number_key(st_number_t *n, uint32_t key, bool point);

/* While the page is made: the frame before it, then its body, then the numpad where it is wanted, `what` it types named
 * at its top with its value and unit; key: the page's own, as from the keyboard */
void st_number_body(lv_obj_t *scr, st_number_t *n, void (*make)(lv_obj_t *box, int arg), int arg);
void st_number_pad(lv_obj_t *scr, st_number_t *n, const char *what, const char *value, const char *unit,
                   void (*key)(uint32_t key));

/* In the body, last: the numpad's top follows what is typed */
void st_number_pad_typed(const st_number_t *n, const char *kept);
