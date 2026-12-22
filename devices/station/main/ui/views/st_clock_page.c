/*
 * 35.26 The date and time set by hand, for a range with no Wi-Fi: five numbers, each typed where it stands, or on the
 * numpad while the keyboard is missing; Enter goes to the next. Set keeps them all at once, when they make a real date.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_frame.h"
#include "st_kit.h"
#include "st_nav.h"
#include "st_number.h"
#include "st_platform.h"
#include "st_views.h"

enum { DAY, MONTH, YEAR, HOUR, MINUTE, FIELDS };
static const struct {
    const char *name;
    int min, max;
} FIELD[FIELDS] = {{"Day", 1, 31}, {"Month", 1, 12}, {"Year", 2025, 2099}, {"Hour", 0, 23}, {"Minute", 0, 59}};

static struct {
    int value[FIELDS];
    int field;                  /* the one typed into; -1 none */
    char typed[5];              /* "" for nothing yet: the value as it is */
    bool emptied;               /* and the value taken away, by Backspace or Del */
    bool pad;                   /* the numpad wanted while the keyboard is missing */
    bool refused;               /* Set, and there is no such date */
} s;
static lv_obj_t *s_boxes[FIELDS];

static int days_in(int month, int year) {
    static const int DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 2 && year % 4 == 0 ? 29 : DAYS[month - 1];      /* 2025 to 2099: every fourth year is a leap year */
}

/* The open one as typed, or as it was */
static int value_of(int i) {
    return i == s.field && s.typed[0] ? atoi(s.typed) : s.value[i];
}

static bool fits(int i) {
    const int v = value_of(i);
    return v >= FIELD[i].min && v <= FIELD[i].max;
}

static bool keep_typed(void) {
    if (s.field >= 0 && !fits(s.field)) {
        return false;                           /* it stays open, its limits in its name's place */
    }
    if (s.field >= 0) {
        s.value[s.field] = value_of(s.field);
    }
    s.typed[0] = 0;
    s.emptied = false;
    return true;
}

static void field_tap(void *arg) {
    if (keep_typed()) {
        s.field = (int)(intptr_t)arg;
        s.pad = true;
    }
    s.refused = false;
    st_nav_refresh();
}

static void set_tap(void *arg) {
    (void)arg;
    if (keep_typed()) {
        s.refused = s.value[DAY] > days_in(s.value[MONTH], s.value[YEAR]) ||
                    !st_platform_set_time(s.value[YEAR], s.value[MONTH], s.value[DAY], s.value[HOUR], s.value[MINUTE], "typed");
        s.field = s.refused ? DAY : -1;
        if (!s.refused) {
            st_nav_back();
            return;
        }
    }
    st_nav_refresh();
}

static void type_key(uint32_t key) {
    const size_t n = strlen(s.typed);
    s.refused = false;
    if (key >= '0' && key <= '9' && n < (s.field == YEAR ? 4u : 2u)) {
        s.typed[n] = (char)key;
        s.typed[n + 1] = 0;
    } else if (st_key_deletes(key)) {
        st_typed_delete(s.typed, &s.emptied, key);
    } else if (key == LV_KEY_ESC) {
        s.typed[0] = 0;
        s.emptied = false;
        s.field = -1;
    } else if (key == LV_KEY_ENTER && keep_typed()) {
        s.field = s.field + 1 < FIELDS ? s.field + 1 : -1;
    }
    st_nav_refresh();
}

static void pad_key(uint32_t key) {
    s.pad = key != LV_KEY_ESC;
    type_key(key);
}

static void build(lv_obj_t *scr, int arg) {
    (void)arg;
    if (!st_nav_again()) {
        char date[11], clock[8];
        const int start[FIELDS] = {1, 1, 2026, 12, 0};
        memset(&s, 0, sizeof s);
        memcpy(s.value, start, sizeof start);
        st_platform_date(date);
        st_platform_clock(clock);
        if (sscanf(date, "%d-%d-%d", &s.value[YEAR], &s.value[MONTH], &s.value[DAY]) == 3) {
            sscanf(clock, "%d:%d", &s.value[HOUR], &s.value[MINUTE]);
        }
        s.field = st_platform_keyboard() ? DAY : -1;
    }
    st_frame(scr, "Date and time", ST_FRAME_BACK);
    const bool pad = s.field >= 0 && s.pad && !st_platform_keyboard();
    const int w = (ST_CONTENT_W - (FIELDS - 1) * ST_GAP) / FIELDS;
    for (int i = 0; i < FIELDS; i++) {
        const bool open = i == s.field && (pad || st_platform_keyboard());
        char v[12], limits[24];
        snprintf(v, sizeof v, i == HOUR || i == MINUTE ? "%02d" : "%d", s.value[i]);
        snprintf(limits, sizeof limits, "%d to %d", FIELD[i].min, FIELD[i].max);
        s_boxes[i] = st_input(scr, ST_CONTENT_X + i * (w + ST_GAP), ST_BODY_Y, w, 96, &(st_input_t){
            .caption = FIELD[i].name, .over = true, .value = open && (s.typed[0] || s.emptied) ? s.typed : v,
            .refused = i == DAY && s.refused ? "no such day" : open && s.typed[0] && !fits(i) &&
                       (i != YEAR || strlen(s.typed) == 4) ? limits : NULL,
            .open = open, .kept = !s.typed[0] && !s.emptied, .held = open});
        st_on_tap(s_boxes[i], field_tap, (void *)(intptr_t)i);
        st_focus_add(s_boxes[i], i == s.field);
    }
    st_text(scr, ST_CONTENT_X + 20, ST_BODY_Y + 120, ST_CONTENT_W - 40,
            "Wi-Fi sets it by itself. The station keeps it while it is off.", ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 0);
    st_on_tap(st_action(scr, 0, 1, "Set", NULL, s.field < 0), set_tap, NULL);
    if (pad) {
        char v[12];
        snprintf(v, sizeof v, "%d", s.value[s.field]);
        st_numpad(scr, FIELD[s.field].name, s.typed[0] || s.emptied ? s.typed : v, NULL, NULL, pad_key);
    }
}

static bool key(uint32_t k, int arg) {
    (void)arg;
    const bool typing = (k >= '0' && k <= '9') || st_key_deletes(k) || k == LV_KEY_ENTER;
    for (int i = 0; i < FIELDS && s.field < 0 && typing && k != LV_KEY_BACKSPACE; i++) {
        s.field = st_focus_on() == s_boxes[i] ? i : s.field;        /* the keys on a closed one open it */
    }
    if (s.field >= 0 && (typing || k == LV_KEY_ESC)) {
        type_key(k);
        return true;
    }
    if (s.field >= 0 && (k == LV_KEY_LEFT || k == LV_KEY_RIGHT || k == LV_KEY_UP || k == LV_KEY_DOWN || k == LV_KEY_NEXT)) {
        const bool kept = keep_typed();
        s.field = kept ? -1 : s.field;          /* outside its limits it stays open */
        st_nav_refresh();
        return !kept;
    }
    return false;
}

const st_page_t st_page_clock = {.name = "clock", .build = build, .key = key};
