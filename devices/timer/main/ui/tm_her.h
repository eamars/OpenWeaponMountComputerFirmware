/*
 * The timer's face in a girl's skin (ADR-036, board 36.10): the same states, numbers and buttons as Standard's
 * (tm_ui.c), arranged around her: the timer's name a tag at the top, her words in bubbles, a string a dial, a stage's
 * time her wreath, the beep a ripple. What is read keeps Standard's place and size.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "tm_run.h"

/* She is on the screen: a girl's skin worn and her face in the flash */
bool tm_her_on(void);

/* The face as the run stands, in tk_round */
void tm_her_face(const tm_run_t *r);

/* Behind a page: at half, at rest */
void tm_her_page(void);

/* She grows sleepy and shuts her eyes, on whatever is shown; the next screen drawn, she is as it has her. And with
 * words: the timer going off */
void tm_her_sleep(void);
void tm_her_going_off(void);

/* What a stage's countdown shows of her wreath: drawn again when it changes */
int32_t tm_her_petals(uint32_t left_ms, uint32_t total_ms);

/* The screen's parts are about to be deleted */
void tm_her_gone(void);

/* The face shown: her clock; the first time since the start she says hello. And no longer shown */
void tm_her_start(void);
void tm_her_stop(void);

/* Half, for what is read over her: 0 as she is, 255 black (the remote control's) */
void tm_her_half(uint8_t dim);
