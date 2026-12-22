/*
 * The rifle's link on the Tab5 (ADR-035, link.md): the shared link service (components/link_service) with the station's
 * stage and the rifle's card. The pages read and ask through st_platform.h.
 */
#pragma once

#include <stddef.h>

/* What was sent and what the rifle holds, read from the settings: before the first page, which asks for it */
void st_link_init(void);

/* Started once the Kestrel service is: both are users of one Bluetooth host */
void st_link_start(void);

/* One line for the remote control */
void st_link_state(char *out, size_t len);
