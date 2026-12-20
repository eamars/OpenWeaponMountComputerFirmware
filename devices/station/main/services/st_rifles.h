/*
 * The rifles (35.5): any number, one file each in the card's rifles/, removed ones in rifles/removed/ until removed
 * for good. The one in use is named in the station's settings.
 */
#pragma once

#include <stdbool.h>

typedef struct {
    char name[48];
    char calibre[24];
    char source[32];            /* where it came from: "the Kestrel 5700", "typed" */
    char added[11], used[11];   /* "2026-12-02", "" when never */
    char removed[11];           /* in rifles/removed/: when */
    double velocity_ms, zero_m, sight_mm, twist_in, bc, bullet_gr, diameter_in;
    bool twist_right;
    char drag[4];               /* "G7", "G1" */
} st_rifle_t;

/* The rifles kept (or removed), the one in use first and then by when each was last used (or removed) */
int st_rifles_list(st_rifle_t *out, int max, bool removed);

/* The one in use; false when none is */
bool st_rifles_in_use(st_rifle_t *out);

bool st_rifles_use(const char *name);
bool st_rifles_duplicate(const char *name);   /* "<name> copy", for a new load or barrel */
bool st_rifles_remove(const char *name);      /* to Removed rifles; never the one in use */
bool st_rifles_put_back(const char *name);
bool st_rifles_forget(const char *name);      /* a removed rifle, for good: its file deleted */

/* "2 Dec", "today", from "2026-12-02" */
void st_rifles_day(const char *iso, char *out, int len);
