/*
 * The station's reading of a match file, for an agent (ADR-035, agent.md "The station's reading"): what it did not
 * read, what it can't plan, what is wrong with the match as a whole, then the match and each stage as the station
 * will use it. And one stage's four parts' station side (`worked_out`). Made from the match loaded by st_data, so the
 * agent reads what the screens show.
 */
#pragma once

#include "cJSON.h"

/* The reading of the match st_data has loaded; NULL with none */
cJSON *st_reading(void);

/* A refusal: the error body for a file that is not a match file the station can use (`problem` from match_read) */
cJSON *st_reading_refusal(const char *problem);

/* One stage's `worked_out`: the ranges in use and where each came from, the rows on the rifle's card, the holds */
cJSON *st_reading_worked_out(int stage);

/* A stage's state as the interface names it: "needs_ranges", "ready"... */
const char *st_reading_state(int state);

/* The station's own: the rifle in use ({"rifle": name or null}) */
cJSON *st_reading_station(void);
