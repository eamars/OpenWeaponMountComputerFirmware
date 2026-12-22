#ifndef LINK_SERVICE_H_
#define LINK_SERVICE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "owmc_link.h"

// The OWMC link (ADR-035, link.md) on a device: who it is linked with, once, by a person at both ends; connected with
// them whenever both are awake; what is told passed on. Its own task; every function here may be called from any other.

/** @brief At start-up, once the settings can be read. The radio is used only once there is a use for it */
esp_err_t link_service_start(void);

/** @brief The device idles (false) or wakes. Idle: returns once the radio is let go; the link is open only while awake */
void link_service_awake(bool awake);

/** @brief One of this device's things changed: whoever wants it is told */
void link_service_changed(ol_thing_t thing);

// ---- Who it is linked with: one of each kind -----------------------------------------------------------------------

typedef struct {
    bool linked;
    bool connected;
    bool forgotten;                 // the other forgot this device while they were apart: to be linked again
    bool other_link;                // connected, and it speaks another version of the link: one of the two needs an update
    uint32_t number;
    char version[24];               // its firmware, once met; else empty
} link_peer_t;
link_peer_t link_service_peer(ol_kind_t kind);

/** @brief Counts what changed: a peer, a found device, how linking goes. For a page to know when to draw again */
uint32_t link_service_news(void);

/** @brief Ends the link with a kind for good, at both ends when they are connected */
void link_service_forget(ol_kind_t kind);

// ---- Linking, on the device reached: its linking page ----------------------------------------------------------------

/** @brief While its linking page is open it can be found and asked; else a stranger is told it is busy */
void link_service_ready(bool ready);
void link_service_answer(bool link);

// ---- Linking, on the device that reaches out ---------------------------------------------------------------------------

/** @brief While its page is open: listens for devices of a kind, the nearest first; OL_KIND_NONE: no more */
void link_service_look(ol_kind_t kind);

#define LINK_FOUND_MAX 6
typedef struct {
    uint32_t number;
    int8_t rssi;
} link_found_t;
int link_service_found(link_found_t * out, int max);

typedef enum {
    LINK_ASK_NONE,
    LINK_ASK_WAITING,               // connecting, or its owner is asked
    LINK_ASK_BUSY,                  // its linking page is not open, or it is in use: asked again by itself
    LINK_ASK_REFUSED,               // its owner said not now
    LINK_ASK_FAILED,                // it did not answer
    LINK_ASK_DONE,
} link_ask_t;
/** @brief Asks one of the found to be linked; how that goes is link_service_asking's */
void link_service_ask(uint32_t number);
link_ask_t link_service_asking(uint32_t * number);

/** @brief One line for the remote control: the peers, the connections, the task's and the memory's margins */
void link_service_state(char * out, size_t size);

#endif  // LINK_SERVICE_H_
