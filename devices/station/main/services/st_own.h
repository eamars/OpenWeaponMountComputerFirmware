/*
 * The dope card (35.13): the holds for many ranges, a match of one stage of the station's own beside the matches on the
 * card (own/dope). It is loaded in the place of what is in use while its page is open, so its holds and its sending are a
 * match's own. In the screens' task.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* Loaded, made as new when the card has none; false when the card does not take it */
bool st_own_open(void);

/* What was in use before it loaded again, or nothing */
void st_own_leave(void);

/* From and to a range by a step, in metres, for a wind across, m/s */
typedef struct {
    double from_m, to_m, step_m, wind_ms;
} st_own_card_t;
st_own_card_t st_own_card(void);

/* How many ranges it has; why it can't be made, in `why`, when they are too many or none */
int st_own_card_ranges(const st_own_card_t *c, char *why, size_t len);
bool st_own_set_card(const st_own_card_t *c);

/* Written on the SD card as a page to print; its file's name in `name` */
bool st_own_print(char *name, size_t len);
extern const double st_own_winds[4];        /* the winds across its columns are for, m/s */
