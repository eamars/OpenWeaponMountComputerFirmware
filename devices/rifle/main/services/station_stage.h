#ifndef STATION_STAGE_H_
#define STATION_STAGE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "owmc_link.h"

// The stage a planning station sent (ADR-035, link.md): it waits here until Pull puts it on the dope card. What the card
// holds of it is kept across a restart: the station is told, and the timer has the stage's time.

/** @brief At start-up, before the link and the UI */
void station_stage_init(void);

typedef enum {
    STATION_SENT_NONE,              // the station has sent none, or was not met since this start
    STATION_SENT_NEW,               // never pulled: it comes before a Kestrel
    STATION_SENT_AGAIN,             // as new, and the stage pulled last is this one as it was before
    STATION_SENT_PULLED,            // pulled once; the card holds something else since
    STATION_SENT_ON_CARD,
} station_sent_t;
/** @brief The stage last told by the station, and what became of it */
station_sent_t station_stage_sent(ol_stage_t * stage);

typedef struct {
    int number;                     // -1: none
    int time_s;                     // -1: none
    char name[48];
    uint32_t from, rev;
} station_stage_t;
/** @brief The stage the card holds as it was pulled; false when it holds something else */
bool station_stage_on_card(station_stage_t * stage);

/** @brief Pull put `stage` on the card */
void station_stage_pulled(const ol_stage_t * stage);

/** @brief The card was changed another way: by hand, from a Kestrel, by the unit's own resolver */
void station_stage_off_card(void);

/** @brief The card's size and how its rows are named, at start-up and when they change: the station fits its stages */
void station_stage_card_is(int rows, bool letters);

/** @brief A station asks to be linked: its number, or 0 while none does. Answered with link_service_answer */
uint32_t station_stage_asking(void);

/** @brief Counts the changes, for the screens that show any of it */
uint32_t station_stage_changes(void);

/** @brief "Stage 4, Port holes", or as much of it as there is */
void station_stage_title(char * out, size_t size, int number, const char * name);

/** @brief The station is forgotten: what it sent goes; what the card holds stays */
void station_stage_forget(void);

#endif  // STATION_STAGE_H_
