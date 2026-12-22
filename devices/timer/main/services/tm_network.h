/*
 * The timer on the network (ADR-036): the shared Wi-Fi service (components/wifi_service), set up from a phone as the
 * unit is, under the timer's own names: OWMC_TIMER_<n> while it is set up, owmc-timer-<n> on the network.
 */
#pragma once

#include <stdbool.h>

#include "esp_err.h"

typedef struct {
    const char *state;      /* off, setting up, connecting, connected, not connected */
    bool on;                /* the radio on; it goes off by itself when not set up, or not joined, for ten minutes */
    bool known;             /* it has a network */
    bool ran_out;           /* off by itself, so */
    char host[32];          /* its name on the network, without ".local" */
    char address[16];       /* while connected */
    char setup_name[24];    /* while it is set up: the network the phone joins, and its code */
    char pop[9];
    char qr[112];           /* while it is set up: the provisioning app's QR code, as the unit shows it */
} tm_network_t;

/* Starts the Wi-Fi service: the radio on, joining the network it knows or offering its own to be set up. Needs NVS and
 * the default event loop */
esp_err_t tm_network_start(void);

/* Where Wi-Fi stands, from any task */
tm_network_t tm_network(void);

/* The radio on or off (the Wi-Fi service's own setting, kept); forget the network and offer to be set up again */
void tm_network_radio(bool on);
void tm_network_forget(void);

/* The remote control over Wi-Fi: anyone on the network can then send commands, so it is off at first. Kept */
bool tm_network_remote(void);
esp_err_t tm_network_set_remote(bool on);
