/*
 * What the matchbook prints wrong (35.32), as the agent that wrote the match file found it (its `errors`), and which of
 * them the shooter has settled: kept beside the match (plan.json "matchbook_checked") by their stage and their words, so
 * a corrected match file keeps the ticks of what still reads the same. Of the match in use, or the one borrowed
 * (st_data_borrow). In the screens' task.
 */
#pragma once

#include <stdbool.h>

#include "cJSON.h"
#include "st_data.h"

#define ST_MISTAKES_MAX 256

typedef struct {
    int stage;                  /* -1: the match as a whole */
    const match_error_t *e;     /* the match's own, until it is let go */
    bool ticked;
} st_mistake_t;

/* The match's as a whole first, then each stage's in the order shown; how many there are, past `max` too */
int st_mistakes(st_mistake_t *out, int max);

/* Settled, or not after all: the i-th of st_mistakes(). False when it could not be kept */
bool st_mistakes_tick(int i, bool ticked);

/* How many of a match's are not settled, and in `all` how many it has; `plan` its record, or NULL */
int st_mistakes_left(const match_t *m, const cJSON *plan, int *all);
