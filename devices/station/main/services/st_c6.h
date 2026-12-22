/*
 * The C6, the station's radio (ADR-035 step 2), through ESP-Hosted. Powered and brought up after the screen, on a task
 * of its own: a C6 that does not answer costs the station its links and nothing else.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* Powers the C6 and brings ESP-Hosted up, in the background */
void st_c6_start(void (*network_up)(void));         /* called once, when Wi-Fi has started */

/* Where it stands, in a few words for the log and the remote control: "off", "starting", "up 2.12.12", or what
 * failed ("no answer -5") */
void st_c6_status(char *out, size_t len);

/* A radio this firmware brings and the C6 does not have yet: how far it is, 0 to 100, from the station's start until it
 * is on (the station then restarts) or is given up; -1 when there is none to put on. Known once st_c6_look has run */
int st_c6_radio_at(void);
void st_c6_look(void);

/* True once the C6 answers: its radio can be used */
bool st_c6_up(void);
