/*
 * The station's record of a match, plan.json beside its match file: what the shooter added, the change at the match, how a
 * stage is shot, and what was sent and shot. The screens (st_data) and the agent's interface (st_api) both change it, and
 * both read and write it here.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "cJSON.h"

/* The path of a match's file on the card; a stage of the station's own is a folder "own/<name>" beside matches/ */
void st_plan_path(char *path, size_t len, const char *match, const char *file);

/* The record: {} with none yet; NULL when it is there and can't be read, and then nothing is to be written over it */
cJSON *st_plan_read(const char *match);
bool st_plan_write(const char *match, const cJSON *plan);

/* Whether two states of a stage in it give the rifle something else: the ranges and places, the change at the match, how
 * it is shot. The shooter's words and what was shot do not */
bool st_plan_rifle_differs(const cJSON *was, const cJSON *stage);

/* What the rifle was sent of this stage is not how it stands any more, until it is sent again */
void st_plan_touch(cJSON *stage);
