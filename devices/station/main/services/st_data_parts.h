/*
 * What the matches' data is made of, for its own files only (st_data.h is what the station calls): st_data.c has the match
 * in use and the shooter's record of it; st_data_card.c the matches on the card and their checks; st_data_shoot.c a stage
 * changed at the match, how it is shot and what the rifle is offered.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "cJSON.h"
#include "st_data.h"

/* The match in use: NULL and "" with none */
extern match_t *data_match;
extern char data_name[96];              /* its folder under the card's matches/ */
extern cJSON *data_plan;                /* the station's record of it (st_plan.h) */

/* ---- st_data.c ---- */

const cJSON *data_plan_stage(const char *id);

double data_num(const cJSON *o, const char *key, double fallback);

/* Now as the record keeps it, "2027-03-06T08:42"; "" while the clock is not set, and the record then has no time */
void data_stamp(char out[20]);

/* A record's time as the screens show it, "08:42"; "" when it has none */
void data_time_of(const cJSON *at, char *out, size_t len);

/* A stage's number for ordering: its id read as a number, a stage with none after every other */
double data_stage_number(const match_stage_t *st);

int data_order_of(const match_t *m, int *out, int max);

cJSON *data_child(cJSON *o, const char *key);

void data_set_num(cJSON *o, const char *key, double v);

bool data_save(void);

/* ---- st_data_shoot.c ---- */

/* What Send gives the rifle: each row of its card once, in their order; with a plan the plan's numbers (the owner,
 * 2026-12-17), else the dope. False when they don't fit, or there are none */
bool data_offer_of(int stage, st_offer_t *o);
