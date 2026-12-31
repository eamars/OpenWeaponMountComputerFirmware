/*
 * The satellite receiver of M5Stack's GNSS module, a u-blox NEO-M9N, in its own binary messages (UBX): what is sent to
 * it, and what it says read out of the bytes as they come. No ESP-IDF call: a PC runs it on made-up streams.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GNSS_BAUD 38400                     /* as it starts */
#define GNSS_STRONGEST 6

typedef struct {
    unsigned bytes, messages, bad;          /* heard; whole messages; those whose checksum did not hold */
    char version[31];                       /* its firmware, "EXT CORE 4.04 (7f89f7)" */
    unsigned fixes;                         /* NAV-PVT messages: one a second while it is on */
    int fix;                                /* 0 none, 2 without height, 3 whole, 5 the time alone */
    bool fix_ok;                            /* the receiver holds its own fix good */
    int used, seen;                         /* satellites in the fix; heard at all */
    int strongest[GNSS_STRONGEST];          /* the best signals, dBHz: 40 and more is open sky, under 25 hardly heard */
    double latitude_deg, longitude_deg;     /* never to the card, a log or the network but rounded */
    double height_m;                        /* above the sea */
    double error_m;                         /* its own estimate, across the ground */
    bool time_known;                        /* the date and time, UTC, resolved to the second */
    int year, month, day, hour, minute, second;
    int jamming;                            /* 0 not known, 1 none, 2 a warning, 3 critical */
    int spoofing;                           /* 0 not known, 1 none, 2 or 3 signs of it */
    int antenna;                            /* 0 starting, 1 not known, 2 good, 3 short, 4 open */
    int noise, gain;                        /* its radio's: the noise it hears, its amplifier 0 to 8191 */
} gnss_receiver_t;

/* The bytes as they come; what they say goes into *now. True at each fix message */
bool gnss_receiver_take(gnss_receiver_t *now, const uint8_t *data, size_t n);

/* A position to go by: whole, its own error under GNSS_GOOD_M, from enough satellites, nothing jamming or faking them. A
 * receiver indoors has given a steady wrong one from five (ADR-039) */
#define GNSS_GOOD_M 50
#define GNSS_GOOD_USED 6
bool gnss_receiver_good(const gnss_receiver_t *now);

/* Its time as seconds since 1970 UTC; only while time_known */
int64_t gnss_receiver_utc(const gnss_receiver_t *now);

/* What is sent: each fills out (at most GNSS_SEND bytes) and returns its length. Its setting is asked for after every
 * start and every wake: it is kept in its RAM only, and nothing in its own memory is changed */
#define GNSS_SEND 64
size_t gnss_receiver_ask_version(uint8_t *out);
size_t gnss_receiver_set_up(uint8_t *out);  /* its binary messages in place of its text: the fix, the satellites, its radio */
size_t gnss_receiver_sleep(uint8_t *out);   /* off until a byte is sent to it, its clock and the sky remembered */
