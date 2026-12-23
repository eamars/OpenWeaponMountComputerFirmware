/*
 * What the station writes down by itself (ADR-035, Storage), a file a day on the card, a line at a time:
 * log/<date>.txt, what happened. On the Tab5 one task writes it (st_record_esp.c), so a slow card holds up no page. A PC
 * writes none.
 */
#pragma once

/* A line for the day's log, its time put before it. Any task; returns at once. Kept in memory while there is no card
 * or the clock is not set, the newest of them */
void st_record_log(const char *line);

/* The Tab5's: starts the task; call once the card and the clock have started */
void st_record_start(void);
