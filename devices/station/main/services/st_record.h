/*
 * What the station writes down by itself (ADR-035, Storage), a file a day on the card, a line at a time:
 * log/<date>.txt, what happened, and weather/<date>.csv, the Kestrel's readings. On the Tab5 one task writes both
 * (st_record_esp.c), so a slow card holds up no page and no reading. A PC writes neither.
 */
#pragma once

/* A line for the day's log, its time put before it. Any task; returns at once. Kept in memory while there is no card
 * or the clock is not set, the newest of them */
void st_record_log(const char *line);

/* The Tab5's: starts the task; call once the card and the clock have started */
void st_record_start(void);
