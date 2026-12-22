#include "st_number.h"

#include <stdio.h>
#include <string.h>

#include "st_frame.h"
#include "st_nav.h"
#include "st_platform.h"

void st_typed_delete(char *typed, bool *emptied, uint32_t key) {
    size_t len = strlen(typed);
    if (len > 0 && key == LV_KEY_BACKSPACE) {
        while (--len > 0 && (typed[len] & 0xC0) == 0x80) {      /* a letter whole: an agent's words may have any */
        }
        typed[len] = 0;
    } else {
        typed[0] = 0;
    }
    *emptied = !typed[0];
}

bool st_words_key(char *words, size_t size, uint32_t key) {
    const size_t len = strlen(words);
    if (st_key_deletes(key)) {
        bool emptied;
        st_typed_delete(words, &emptied, key);
        return true;
    }
    if (key < 0x20 || key >= 0x7F) {
        return false;
    }
    if (len + 1 < size) {
        words[len] = (char)key;
        words[len + 1] = 0;
    }
    return true;
}

void st_number_clear(st_number_t *n) {
    n->typed[0] = n->refused[0] = 0;
    n->emptied = false;
}

bool st_number_kept(const st_number_t *n) {
    return !n->typed[0] && !n->emptied;
}

bool st_number_types(uint32_t key) {
    return (key >= '0' && key <= '9') || key == '.' || st_key_deletes(key);
}

void st_number_open(st_number_t *n, int field) {
    n->field = field;
    st_number_clear(n);
    n->pad = field >= 0;
}

static bool pad_wanted(const st_number_t *n) {
    return n->field >= 0 && n->pad && !st_platform_keyboard();
}

bool st_number_typing(const st_number_t *n, int field) {
    return n->field == field && (n->pad_up || st_platform_keyboard());
}

const char *st_number_shown(const st_number_t *n, int field, const char *kept) {
    return n->field == field && !st_number_kept(n) ? n->typed : kept;
}

bool st_number_key(st_number_t *n, uint32_t key, bool point) {
    const size_t len = strlen(n->typed);
    const char *at = strchr(n->typed, '.');
    if (n->field < 0) {
        return false;
    }
    if (key >= '0' && key <= '9') {
        if (len + 1 < sizeof n->typed && !(at && at[1] && (!n->hundredths || at[2]))) {
            n->typed[len] = (char)key;
            n->typed[len + 1] = 0;
        }
    } else if (key == '.') {
        if (point && !at && len + 1 < sizeof n->typed) {
            n->typed[len] = '.';
            n->typed[len + 1] = 0;
        }
    } else if (st_key_deletes(key)) {
        st_typed_delete(n->typed, &n->emptied, key);
    } else {
        return false;
    }
    const bool said = n->refused[0] != 0;
    n->refused[0] = 0;
    n->pad = true;
    if (!said && pad_wanted(n) == n->pad_up) {
        st_nav_part_again(n->body);
    } else {
        st_nav_refresh();
    }
    return true;
}

void st_number_body(lv_obj_t *scr, st_number_t *n, void (*make)(lv_obj_t *box, int arg), int arg) {
    n->pad_up = pad_wanted(n);
    n->body = st_nav_part(scr, make, arg);
}

void st_number_pad(lv_obj_t *scr, st_number_t *n, const char *what, const char *value, const char *unit,
                   void (*key)(uint32_t key)) {
    if (n->pad_up) {
        char words[96];
        snprintf(words, sizeof words, "%s%s%s", what, n->refused[0] ? " \xe2\x80\xa2 " : "", n->refused);
        st_numpad(scr, words, st_number_shown(n, n->field, value), unit, NULL, key);
    }
}

void st_number_pad_typed(const st_number_t *n, const char *kept) {
    if (n->pad_up) {
        st_numpad_typed(st_number_shown(n, n->field, kept), NULL, st_number_kept(n));
    }
}
