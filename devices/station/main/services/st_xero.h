/*
 * The station's chronograph, a Garmin Xero C1 Pro (ADR-040, 35.34): paired once by a number on both screens, then its
 * sessions read when a page asks for them. Nothing on the Xero is changed. On the Tab5 over Bluetooth (st_xero_esp.c); on a
 * PC a stand-in. Everything here answers at once: the work runs on the service's task, and the status says how it goes.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "xero_session.h"

#define ST_XERO_NAME "Xero C1 Pro"

typedef enum {
    ST_X_IDLE,
    ST_X_LOOKING,               /* for the paired one, to read it */
    ST_X_READING,               /* its sessions arrive, the newest first */
    ST_X_PAIRING,               /* looks for one that offers to pair */
    ST_X_NUMBER,                /* both show a number: st_xero_answer */
    ST_X_DONE,
    ST_X_FAILED,
} st_xero_state_t;

typedef enum {
    ST_XF_NONE,
    ST_XF_SILENT,               /* not heard, or it does not answer */
    ST_XF_LOST,                 /* gone on the way: the sessions read so far stay */
    ST_XF_FORGOTTEN,            /* it does not know this station any more: to be paired again */
    ST_XF_REFUSED,              /* No on either screen, or no Yes in time */
    ST_XF_RADIO,                /* the station's Bluetooth is not to be had */
} st_xero_why_t;

typedef struct {
    st_xero_state_t state;
    st_xero_why_t why;          /* of ST_X_FAILED */
    uint32_t seq;               /* changes whenever anything here does */
    bool paired;
    char paired_on[11];         /* "2026-12-30", "" when the station did not know the date */
    uint32_t number;            /* ST_X_NUMBER: six digits */
    bool answered;              /* and Yes was said here: the Xero's own is waited for */
    int listed, read;           /* the sessions on the Xero, and how many of them have been read */
    int sessions;               /* to look at (st_xero_session): a damaged one, or one without a shot, is left out */
} st_xero_status_t;

void st_xero_status(st_xero_status_t *out);

/* Pairs with a Xero that offers it (on it: Settings, Connectivity, Pair phone), in the place of one paired before */
void st_xero_pair(void);
void st_xero_answer(bool same);

/* Reads the paired one's sessions. go_on: those read before stay, and only the others are read */
void st_xero_read(bool go_on);

/* The i-th of the sessions, the newest first */
bool st_xero_session(int i, xero_session_t *out);

/* Whatever it does is ended, its connection too: its page was left */
void st_xero_stop(void);

void st_xero_forget(void);
