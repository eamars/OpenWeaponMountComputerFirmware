/*
 * The station's interface for an agent over Wi-Fi (ADR-035, agent.md): each request answered from the card and the
 * station's reading, as the stand-in rehearsed it (tools/station_api). No ESP-IDF call here: the Tab5 serves it over
 * HTTP (st_api_esp.c), and a PC answers the stand-in's requests with this same code (tools/sim, --api). The paths, the
 * guide and the match file's format are compiled in (devices/station/cmake/st_texts.cmake).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* What the screen must do after a request: nothing, make its page again, or start again from the match in use */
typedef enum { ST_API_SCREEN_SAME, ST_API_SCREEN_REFRESH, ST_API_SCREEN_RESTART } st_api_screen_t;

typedef struct {
    int status;                 /* HTTP's */
    const char *type;           /* "application/json", "text/plain", ... */
    char *body;                 /* free() it */
    size_t len;
    int wait_s;                 /* the events asked for are not there yet: ask again until this many seconds pass */
    st_api_screen_t screen;     /* for the caller to pass on with st_data_tell(), in the screens' task */
} st_api_reply_t;

/* Once the card is there: the station's starts counted, the guide and the format written to the card's root where
 * they differ from its own */
void st_api_start(void);

/* One request: its method, its path with any query ("/api/v1/events?after=3"), the Host it was sent to, and its
 * body. Not reentrant: one request at a time, in step with the screens (the LVGL lock held on the Tab5) */
st_api_reply_t st_api_handle(const char *method, const char *target, const char *host, const char *body, size_t len);

/* Served over HTTP on the Tab5 (st_api_esp.c), after st_api_start(): while Wi-Fi has a network. Stopped, its port is
 * free on return: Wi-Fi's set-up from the phone needs the same. Each may be called again */
void st_api_serve(void);
void st_api_stop(void);

/* The agent that said hello ("" for none), and how many requests came since the start: for the screen to say one is at
 * work */
const char *st_api_agent(void);
unsigned st_api_requests(void);

/* Something that happened, for /api/v1/events: by "screen", "api" or "station"; match and stage may be NULL */
void st_api_event(const char *kind, const char *by, const char *match, const char *stage);

/* A match or a list removed on the screen, as an agent removes one: its folder kept whole under matches/removed/, for an
 * agent to put back; in use no longer. False when the card did not take it. In the screens' task */
bool st_api_remove_match(const char *name);

/* A number that changes when a match was stored, removed or put back, for a page that lists them */
uint32_t st_api_match_news(void);
