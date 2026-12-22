#ifndef HER_VIEW_H
#define HER_VIEW_H

/* Her face alive behind the timer's screens (ADR-036, 36.10): composed from her pack in the `her` partition
 * (face_pack, face_layers, copied from XiaomanHID) and moved by XiaomanHID's clock: she blinks, glances about, and
 * eases from one expression to the next. On the LVGL task only, but her_pack_start. */

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

/* Look which girls are in the flash, and copy the one a skin wears (tm_skin_t) into PSRAM; none for Standard. Flash
 * work: call on a task whose stack is in internal RAM (app_main) */
void her_pack_start(uint8_t skin);

/* Whether that skin's girl is in the flash, as her_pack_start found it */
bool her_pack_in_flash(uint8_t skin);

/* Whether a pack of hers is in flash */
bool her_present(void);

/* Her face as the bottom of `parent`, at the round's place, composed and moving; `dim` 0 (none) to 255 (black) */
void her_view_create(lv_obj_t *parent, uint8_t dim);

/* Her face taken away (its timer stopped); her frame is kept for the next */
void her_view_delete(void);

bool her_view_shown(void);

/* Her clock stopped while the screen is dark, and on again */
void her_view_pause(bool pause);

/* An expression of her pack's ("calm", "happy", "laugh"...); false when she has none of that name */
bool her_view_express(const char *name);

/* How she is on this screen, until told otherwise: `first` for ms (NULL: not), then `rest` */
void her_view_be(const char *first, uint32_t ms, const char *rest);

/* She looks aside for ms: "left", "right", "up" or "down" */
void her_view_look(const char *where, uint32_t ms);

/* Dimmed: 0 (as she is) to 255 (black); composed again only when it changes */
void her_view_dim(uint8_t dim);

/* The dark closed in from the rim to `radius` px of the middle; 0: none */
void her_view_dark(uint16_t radius);

/* A touch on her at (x, y) of the round: she reacts by where it is (scripted). Returns the place in words ("your
 * nose"), NULL when she is not shown */
const char *her_view_touch(int32_t x, int32_t y);

/* Her name, and what composing her has cost since the last call: frames, their mean and longest time, the share of
 * the round composed */
const char *her_name(void);
void her_view_stats(uint32_t *frames, uint32_t *mean_us, uint32_t *max_us, uint32_t *area_pct);

#endif
