/*
 * The squad (35.15): who shoots together at this match, and what each did on a stage: the time, and the hits, or on a
 * stage shot on the move the score's zones. Kept beside the match (plan.json: "squad" its names in their order, and under
 * each stage "squad" by name). In the screens' task.
 */
#pragma once

#include <stdbool.h>

#include "st_data.h"

#define ST_SQUAD_MAX 14
#define ST_SQUAD_NAME 20
#define ST_SQUAD_ME "Me"        /* the station's own shooter: always in the squad */

typedef enum { ST_ZONE_A, ST_ZONE_C, ST_ZONE_D, ST_ZONE_MISS, ST_ZONE_NO_SHOOT, ST_ZONE_PROCEDURAL, ST_ZONES } st_zone_t;
extern const char *const st_zone_names[ST_ZONES];

typedef struct {
    char name[ST_SQUAD_NAME];
    double time_s;              /* 0: not timed on this stage */
    int hits;                   /* -1: not said */
    bool scored, major;         /* zones given; major power (C 4, D 2) or minor (C 3, D 1) */
    int zone[ST_ZONES];
} st_shooter_t;

/* The squad with what each did on a stage; how many */
int st_squad(int stage, st_shooter_t *out, int max);

/* False when the name is empty, in it already, or it is full */
bool st_squad_add(const char *name);
bool st_squad_remove(const char *name);

/* What a shooter did on a stage, kept by the name; with no time, hits or zones it is forgotten */
bool st_squad_set(int stage, const st_shooter_t *s);

/* The time the station's own shooter has on a stage; 0 for none */
double st_squad_my_time(int stage);

/* The rounds a stage takes, for "7 of 10"; 0 when the matchbook does not say */
int st_squad_rounds(int stage);

/* IPSC's points, never under none, and the hit factor, points a second */
int st_squad_points(const st_shooter_t *s);
double st_squad_hit_factor(const st_shooter_t *s);
