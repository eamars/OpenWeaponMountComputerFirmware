/*
 * The way through a stage shot on the move (35.14): where the shooter stands, in order, what they shoot from each
 * place, and where the magazine runs out. An agent may give a stage a few to pick from (added.runs, agent.md), the
 * matchbook's own course of fire may be one, and the shooter can make their own. In the screens' task.
 */
#pragma once

#include <stdbool.h>

#include "match_view.h"
#include "st_data.h"

#define ST_RUN_PLACES MATCH_ROUTE_MAX
#define ST_RUNS_MAX 5           /* an agent's three, the shooter's own, the matchbook's */

typedef struct {
    char name[32];
    match_point_t at;           /* in the stage's frame; not set: not drawn */
    int n;
    uint8_t t[ST_TARGETS_MAX];  /* what is shot from it, in order: the match file's targets, by index */
    bool reload;                /* the plan has a reload on the way to it, whatever is left */
} st_run_place_t;

typedef enum { ST_RUN_AGENT, ST_RUN_OWN, ST_RUN_PRINTED } st_run_from_t;

typedef struct {
    st_run_from_t from;
    char title[48];             /* "A Left first", "My own", "As printed" */
    char why[200];              /* the agent's reason, "" for none */
    double time_s;              /* the agent's guess of the time, 0 for none */
    int n;
    st_run_place_t p[ST_RUN_PLACES];
} st_run_t;

/* Whether the stage is one shot on the move: it has a plan for it, or no ranges but a drawing with paper or an area to
 * shoot from */
bool st_run_stage(int stage);

/* Its plans, and the one in use (*used, -1 with none) */
int st_run_list(int stage, st_run_t *out, int max, int *used);
bool st_run_use(int stage, const st_run_t *plan);

/* The shooter's own, kept and in use */
bool st_run_own(int stage, const st_run_t *plan);

/* The rounds a target takes: as the course of fire says, else two on paper and one on steel (a rack or a star, one a
 * plate) */
int st_run_rounds(const match_stage_t *s, int target);

/* How many rounds the magazine takes, as the shooter typed it; 0 until then */
int st_run_magazine(void);
void st_run_set_magazine(int rounds);

/* What a plan asks of the magazine: for each place the rounds shot there, a reload on the way to it, and what is left
 * after it; how many reloads in all. With no magazine known, only the rounds */
typedef struct {
    int rounds[ST_RUN_PLACES], left[ST_RUN_PLACES];
    bool reload[ST_RUN_PLACES];
    int total, reloads;
} st_run_load_t;
st_run_load_t st_run_load(const match_stage_t *s, const st_run_t *plan, int magazine);

/* The targets to be shot that no place takes, a bit each by index; and the plan as the stage's picture draws it */
uint64_t st_run_missing(const match_stage_t *s, const st_run_t *plan);
match_route_t st_run_route(const match_stage_t *s, const st_run_t *plan, int here, bool missing);
