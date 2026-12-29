/* The loader on Wi-Fi: the C6's radio started, a network the Tab5 knows joined, the loader found by its name. Only while
 * the list is up: a Tab5 switched on goes to its application without it */
#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    NET_STARTING,
    NET_JOINING,
    NET_ON,
    NET_NONE_KNOWN,                     /* no network was ever given to an application */
    NET_NO_RADIO,                       /* the C6 does not answer */
    NET_OTHER_RADIO,                    /* its radio is not the station's: the station puts it on */
} net_state_t;

/* Starts it, on a task of its own; served (web.c) from the first network joined */
void net_start(void);

/* How it stands */
net_state_t net_state(void);

/* In words, for the page: "Wi-Fi: owmc-loader-1234567.local" */
void net_words(char *out, size_t size);

/* Its name on the network, "owmc-loader-1234567", its number alone, and its address, "" while it has none */
const char *net_name(void);
const char *net_number(void);
void net_address(char out[16]);

/* Before an application starts: the network joined is left on the radio's chip, where an application looks that keeps no
 * list of its own */
void net_leave(void);
