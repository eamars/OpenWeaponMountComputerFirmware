/*
 * A list of targets made by hand (35.30): a name, each target's range and its plate's width. It is kept as a match is, in
 * matches/<date>_targets/, a match file of one stage marked by_hand, so all that is done with a match on the card is done
 * with it; an agent may make a match of it. The one changed is the one in use. In the screens' task.
 */
#pragma once

#include <stdbool.h>

#define ST_LIST_TARGETS_MAX 10      /* every rifle's card has a row for each */

/* A new one, named by its date, with one target, in use from now on; false when the card does not take it */
bool st_lists_new(void);

/* A target more, the i-th taken away, its plate's width (0: none given) */
bool st_lists_add(void);
bool st_lists_remove(int i);
bool st_lists_size(int i, double mm);

/* Another name for the list in this folder, in use or not */
bool st_lists_rename(const char *folder, const char *name);
