#ifndef LINK_PORT_H_
#define LINK_PORT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "owmc_link.h"

// What the link takes from the device it runs on: each device defines these in its own main/. All are called on the
// link's task, and none may wait for another task that waits for the link.

typedef struct {
    ol_kind_t kind;
    const char * version;
    uint32_t tells, wants;          // sets of things (owmc_link.h)
    uint32_t reaches;               // the kinds this device reaches out to, bits 1 << kind; the others reach it
} link_self_t;
const link_self_t * link_port_self(void);

/** @brief The radio may not be used now: an update runs, Wi-Fi is being set up, the other chip's radio is not up */
bool link_port_blocked(void);

/** @brief One of this device's things as it is now, written as owmc_link's writers do; "null" when there is none */
size_t link_port_thing(ol_thing_t thing, char * out, size_t size);

/**
 * @brief A linked device told one of its things
 * @param is its JSON, as owmc_link's readers take it; len 0: it has none to tell
 * @param at_ms when it was told, on this device's clock
 */
void link_port_told(ol_kind_t from, uint32_t number, ol_thing_t thing, const char * is, size_t len, uint32_t at_ms);

/** @brief A device asks to be linked (open), or the question is over. Answered with link_service_answer */
void link_port_question(bool open, ol_kind_t from, uint32_t number);

#endif  // LINK_PORT_H_
