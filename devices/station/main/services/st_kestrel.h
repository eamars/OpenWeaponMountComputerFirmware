/*
 * The station's Kestrel (35.5): the guns of a Kestrel 5700, read as the phone app reads them, and the guns Kestrel
 * LiNK sends, the station answering it as a Kestrel. On the Tab5 through the Kestrel service the unit uses
 * (components/kestrel_service); a gun kept becomes a rifle (st_rifles_keep). Everything here answers at once: the
 * work runs on the service's task, and the status says how it goes.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "st_rifles.h"

#define ST_KESTREL_FOUND_MAX 6
#define ST_KESTREL_GUNS_MAX 30

typedef enum {
    ST_K_IDLE,
    ST_K_SEARCHING,         /* for Kestrels near: found[] fills */
    ST_K_READING,           /* the picked Kestrel's guns: guns read so far */
    ST_K_RECEIVING,         /* waiting as a Kestrel for Kestrel LiNK */
    ST_K_DONE,              /* the last job finished: message says how */
    ST_K_FAILED,            /* the last job failed: message says why */
} st_kestrel_state_t;

typedef struct {
    st_kestrel_state_t state;
    uint32_t seq;                       /* changes whenever anything below does */
    char message[64];                   /* what is going on, in words for the page */
    char kestrel[24];                   /* the Kestrel 5700 picked to read; "" none */
    int found;                          /* the last search's Kestrels */
    char found_names[ST_KESTREL_FOUND_MAX][24];
    int guns, read;                     /* guns known on the Kestrel, read whole */
    int selected;                       /* the slot selected on the Kestrel; -1 not known */
    bool all;                           /* every gun was read */
    char receive_name[24];              /* what Kestrel LiNK is to connect to: "ELITE - 7654321" */
    uint32_t received;                  /* guns received from Kestrel LiNK since the station started */
    char received_name[24];             /* the last one's */
} st_kestrel_status_t;

/* A gun read from the Kestrel: its slot, and its values as read (st_holds_decode); `known` false while it is not
 * read whole or its record does not read */
typedef struct {
    int slot;
    bool known;
    st_rifle_values_t v;
} st_gun_t;

/* The Tab5: the Kestrel service started, with the station's listeners (app_main) */
void st_kestrel_start(void);

void st_kestrel_status(st_kestrel_status_t *out);

/* Search for the Kestrels near, then pick the one to read (it is kept as the station's Kestrel) */
bool st_kestrel_search(void);
bool st_kestrel_pick(int found);

/* The station has no Kestrel any more: its weather and its guns wait for another */
void st_kestrel_forget(void);

/* Read the picked Kestrel's guns; the selected one first */
bool st_kestrel_read_guns(void);

/* The guns read: a slot's, false when it is not known yet */
bool st_kestrel_gun(int slot, st_gun_t *out);

/* Keep the guns in `slots` (a bit each) as rifles, `in_use` the one put in use; false when it can't start */
bool st_kestrel_keep(uint32_t slots, int in_use);

/* Wait for Kestrel LiNK as a Kestrel 5700, until Stop or five minutes with no phone */
bool st_kestrel_receive(void);

/* Stop a search, a read or a wait */
void st_kestrel_stop(void);
