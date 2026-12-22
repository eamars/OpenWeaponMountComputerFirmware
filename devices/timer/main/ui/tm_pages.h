/*
 * The pages over the timer's face (ADR-036, boards 36.2, 36.3, 36.5): each timer's menu and its choices, the stage
 * time's editor, which timer, the settings, and the review of a run and of one shot. Lists of whole rows, three on the
 * screen, scrolled by a finger.
 */
#pragma once

#include "lvgl.h"
#include "tm_kit.h"

/* Draw the page (in the run's task) */
void tm_pages_build(tk_page_t *page);

/* The page drawn again when what it shows has changed by itself (the network, the update, the battery) */
void tm_pages_follow(void);

/* The Microphone page's bar moved on, every 50 ms or so while it is open */
void tm_pages_tick(void);

/* The page's parts are about to be deleted */
void tm_pages_gone(void);

/* Blue's Done on an editor: its number kept */
void tm_pages_done(tk_page_t *page);

/* Yellow's Back on a page: what it showed for trial put back */
void tm_pages_left(tk_page_t *page);
