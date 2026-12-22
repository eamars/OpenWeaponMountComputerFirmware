/*
 * The station's own stages (35.13), beside the matches on the card (own/practice, own/dope): each is loaded in the
 * match's place while its page is open, so its holds, its sending and its aiming are the match's own. In the screens'
 * task.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#define ST_PRACTICE_MAX 10      /* targets: every rifle's card has a row for each */

/* One of them in use (st_data.h's names), made as new when the card has none; false when the card does not take it */
bool st_own_open(const char *name);

/* The match in use before it, or none */
void st_own_leave(void);

/* Whether there is a match, whichever is in use now */
bool st_own_match(void);

/* Practice: a target more, the i-th taken away, its plate's width (0: none given) */
bool st_own_add(void);
bool st_own_remove(int i);
bool st_own_size(int i, double mm);

/* The dope card: from and to a range by a step, in metres, for a wind across, m/s */
typedef struct {
    double from_m, to_m, step_m, wind_ms;
} st_own_card_t;
st_own_card_t st_own_card(void);

/* How many ranges it has; why it can't be made, in `why`, when they are too many or none */
int st_own_card_ranges(const st_own_card_t *c, char *why, size_t len);
bool st_own_set_card(const st_own_card_t *c);

/* The dope card written on the SD card as a page to print; its file's name in `name` */
bool st_own_print(char *name, size_t len);
extern const double st_own_winds[4];        /* the winds across its columns are for, m/s */
