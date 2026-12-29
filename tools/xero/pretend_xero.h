/*
 * A pretend Garmin Xero for the station's own code to talk to (ADR-040): the other side of xero_link's port, from the
 * interface document, and made-up session files. It answers only what the station may ask, and names anything else.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "xero_link.h"

#define MADE_MAX 100

/* How a made-up file is written: a C1 Pro's way, or another the FIT format allows */
typedef enum { AS_THE_XERO, BIG_ENDIAN, SHORT_HEADERS, MORE_FIELDS } writing_t;

typedef struct {
    size_t n;
    uint8_t d[16384];
} made_t;

/* A session of `shots` speeds in thousandths of a m/s, the first at `when` (seconds since 1970 UTC), 7 s apart. Its stored
 * spread is nonsense and its shots' numbers have gaps, as when one was deleted on a real Xero */
void make_file(made_t *f, writing_t how, int64_t when, const uint32_t *speeds, int shots);

/* The file's CRC put right again, after a change to its bytes */
void seal_file(made_t *f);

typedef struct {
    /* what it is like */
    size_t packet;
    const made_t *files;
    int n;
    int drops_at, silent_at;    /* after so many packets it is gone, or says no more; 0: neither */
    int refuses, spoils, cuts;  /* a file (from 1) it will not send; one it sends with a byte changed; one it sends short */
    bool stutters;              /* it sends a file's packets again now and then, and one ahead of its turn */
    /* what it saw */
    int listed, pulled, closed;
    char wrong[120];            /* the first thing the station must not do; "" none */
} pretend_t;

/* The port to it, just connected */
void pretend_start(pretend_t *p, xero_port_t *port);
