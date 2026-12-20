/*
 * The holds for one target (ADR-023's resolver, through components/resolver), with the rifle and weather in use. A
 * station built without the resolver has none: it plans everything but the holds.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "st_rifles.h"

typedef struct {
    double drop;                /* mil, up */
    double wind, gust;          /* mil, for the wind and the gust across the line */
    bool right;                 /* the wind hold is to the right */
} st_hold_t;

/* True in a build that works out holds (the resolver), whether or not a rifle is chosen */
bool st_holds_resolver(void);

/* True where holds can be worked out (a resolver and a rifle in use) */
bool st_holds_present(void);

/* The holds at a range, the wind from `from_deg` against the target's line (0 head, 90 from the right) */
bool st_holds_for(double range_m, double wind_ms, double gust_ms, double from_deg, st_hold_t *out);

/* A rifle's values read from the Kestrel's record, by the resolver; false without one, or when it does not read */
bool st_holds_decode(const uint8_t *record, size_t len, st_rifle_values_t *out);

/* The rifle in use: its name and its line ("319 m/s • zero 50 m"); false with none */
bool st_holds_rifle(char *name, int name_len, char *line, int line_len);
