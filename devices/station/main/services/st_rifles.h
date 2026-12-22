/*
 * The rifles (35.5): each the Kestrel's record, as on the unit (ADR-027), taken from a Kestrel 5700 or Kestrel LiNK.
 * Any number, one file each in the card's rifles/ (st_card), removed ones in rifles/removed/ until removed for good.
 * A rifle's values are read from its record when it is kept, for reading only. The one in use is named in the
 * station's settings.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ST_RIFLE_RECORD_SIZE 438    /* as the Kestrel gives a gun: GetGun's three parts joined */

typedef struct {
    char name[48];
    char calibre[24];           /* "" unless the file says: a Kestrel's record has none */
    char source[32];            /* where it came from: "the Kestrel 5700", "Kestrel LiNK" */
    char added[11], used[11];   /* "2026-12-02", "" when never */
    char removed[11];           /* in rifles/removed/: when */
    double velocity_ms, zero_m, sight_mm, twist_in, bc, bullet_gr, diameter_in;
    bool twist_right;
    char drag[8];               /* "G7", "G1", "Custom" */
    double trued_ms;            /* the velocity its hits gave (35.16), used in place of the Kestrel's; 0 for none */
    char trued_on[11];
} st_rifle_t;

/* A rifle's values as read from its record (st_holds_decode) */
typedef struct {
    char name[48];
    double velocity_ms, zero_m, sight_mm, twist_mm;     /* twist: barrel length a turn, > 0 right-hand */
    double bc, bullet_g, diameter_mm;
    char drag[8];
} st_rifle_values_t;

/* The rifles kept (or removed), the one in use first and then by when each was last used (or removed): an array the
 * service keeps, good until the next call for the same list, which the caller may reorder. `n` is how many */
st_rifle_t *st_rifles_list(bool removed, int *n);

/* Counts each change to the rifles kept and to which is in use: what was read of them before is old when it moved */
uint32_t st_rifles_changes(void);

/* The one in use; false when none is */
bool st_rifles_in_use(st_rifle_t *out);

/* A kept rifle's record; false when it has none */
bool st_rifles_record(const char *name, uint8_t record[ST_RIFLE_RECORD_SIZE]);

/* A rifle as shown, from a gun's values as read */
void st_rifles_from_values(const st_rifle_values_t *v, st_rifle_t *out);

/* A gun taken from a Kestrel (`source` as st_rifle_t's), read through st_holds_decode, kept and put in use. A kept
 * rifle of the same name goes to Removed rifles first, so it can be put back. False when its record does not read (or there is no resolver
 * to read it) or the card does not take it; `name` then says nothing */
bool st_rifles_keep(const uint8_t *record, size_t len, const char *source, char *name, size_t name_len);

bool st_rifles_use(const char *name);

/* The velocity a kept rifle's hits gave, kept beside its record, which stays the Kestrel's; 0 takes it away */
bool st_rifles_true(const char *name, double velocity_ms);
bool st_rifles_remove(const char *name);      /* to Removed rifles; never the one in use */
bool st_rifles_remove_all(void);              /* every kept rifle to Removed rifles, the one in use too; safe on
                                               * any task (it keeps no list) */
bool st_rifles_put_back(const char *name);
bool st_rifles_forget(const char *name);      /* a removed rifle, for good: its file deleted */

/* "2 Dec", "today", from "2026-12-02" */
void st_rifles_day(const char *iso, char *out, int len);
