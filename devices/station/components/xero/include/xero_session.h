/*
 * A session of a Garmin Xero from its file (ADR-040), and what its shots say about the rifle's velocity.
 *
 * The file is a FIT file, Garmin's public format, whose messages chrono_shot_data (388) are the shots. Only the shots' own
 * speeds and times are used: the spread the file has stored is not that of its shots once one was deleted, their numbers
 * have gaps, and the file's own time is not the first shot's. Its serial number is not read. No ESP-IDF API is used.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define XERO_SHOTS_KEPT 250     /* a session's shots to draw; the average and the rest are of all of them */

typedef struct {
    int64_t when;               /* the first shot's, in seconds since 1970 UTC: what a session is known by */
    int shots;
    float average, sd;          /* m/s. The SD as the Xero's own screen has it: divided by the number of shots */
    float slowest, fastest;
    float sure;                 /* what the average is sure to, 19 times in 20, by chance alone and never under the Xero's own
                                   0.1%; 0: not known, from one shot */
    float speed[XERO_SHOTS_KEPT];
} xero_session_t;

typedef enum { XERO_FILE_OK, XERO_FILE_EMPTY, XERO_FILE_DAMAGED } xero_file_state_t;

/* EMPTY: a whole file with no shot in it */
xero_file_state_t xero_session_read(const uint8_t *file, size_t n, xero_session_t *s);

#ifdef __cplusplus
}
#endif
