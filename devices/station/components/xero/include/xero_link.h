/*
 * What a Garmin Xero C1 Pro and the station say to each other once they are connected, encrypted and the station hears its
 * notifications (ADR-040): the opening, the list of its sessions, and a session's file. Written from the owner's own
 * interface document (garmin_connect_library, docs/ICD.md, revision 0.8, sections 3 to 9).
 *
 * It only reads. Of all the Xero understands, it sends the answers the opening needs, "list" and "pull": nothing that
 * deletes, marks, starts a session or sets its clock.
 *
 * Each call waits until it is done; the port brings the packets. No ESP-IDF API is used.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define XERO_PACKET_MAX 244     /* the longest packet either way */
#define XERO_FILES_MAX 100      /* a C1 Pro keeps about 50, and lists them on one page */

typedef struct {
    bool (*send)(void *ctx, const uint8_t *data, size_t n);                         /* false: the connection is gone */
    int (*receive)(void *ctx, uint8_t data[XERO_PACKET_MAX], uint32_t ms);          /* the next packet's length; 0: none
                                                                                       came; -1: gone, or told to stop */
    uint32_t (*now_ms)(void *ctx);
    size_t packet;              /* the longest packet the connection takes: its MTU less 3 */
    void *ctx;
} xero_port_t;

typedef enum {
    XERO_OK,
    XERO_LOST,                  /* the port said so: gone, or told to stop */
    XERO_SILENT,                /* connected, but no answer in its time: nothing more is to be asked on this connection */
    XERO_REFUSED,               /* the others may still be read */
    XERO_DAMAGED,               /* the same */
} xero_result_t;

typedef struct {
    uint64_t most, least;       /* its id. Its time is not to be trusted: it moves by an hour when the Xero restarts */
    uint32_t size;
} xero_file_t;

typedef struct {
    const xero_port_t *port;
    int talk, pipe;             /* the messages' channel and a file's; -1 none */
    bool gone;
    /* the opening */
    bool compact, open;
    uint8_t transaction;
    /* a question, and its answer */
    uint16_t request;
    bool taken, answered;
    int refused;
    /* a file on its way */
    uint8_t next;               /* the number its next packet has */
    bool piped, begun, ended, failed;
    size_t in_frame, in_answer, in_theirs, in_file;
    uint8_t frame[1400], packet[1400], theirs[1400], answer[8192], file[16384];
} xero_link_t;                  /* its own: only made room for */

/* The opening exchange, the Xero's side of it first */
xero_result_t xero_open(xero_link_t *x, const xero_port_t *port);

/* Its sessions, the newest first; how many in *n */
xero_result_t xero_list(xero_link_t *x, xero_file_t files[XERO_FILES_MAX], int *n);

/* One session's file: in x->file, x->in_file bytes, until the next. Whole, but not looked into (xero_session.h) */
xero_result_t xero_read(xero_link_t *x, const xero_file_t *file);

/* Its channels closed, before the connection is ended */
void xero_close(xero_link_t *x);

#ifdef __cplusplus
}
#endif
