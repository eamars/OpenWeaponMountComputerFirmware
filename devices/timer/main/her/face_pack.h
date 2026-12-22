#ifndef FACE_PACK_H
#define FACE_PACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "lvgl.h"

// The character's face as baked by tools/face_bake/bake_board.py, read in place from the `face` partition: the base
// picture of each layout and each part's states, each at its place on the (rotated) panel

typedef struct {
    lv_image_dsc_t dsc;             // for a text entry: its bytes in data and data_size
    int16_t x, y;                   // may be off the panel: a layer reaches past it by what a turn moves
    int16_t depth;                  // how far a head turn moves the layer, in thousandths of a full turn
    bool runs;                      // stored as runs of each row, not as whole rows (face_layers.c reads it)
} face_image_t;

// Map the partition and check it. Fails (and every lookup returns NULL) when no face has been written
bool face_pack_there(const char *partition);            // the timer's: whether a pack is in it
esp_err_t face_pack_init(const char *partition);     // the timer's: each girl has her own partition

// Any entry by its name, e.g. "face/eyelash_calm_L" or "expressions"; NULL if it is not in the pack
const face_image_t *face_pack_find(const char *name);

// What is in PSRAM (ADR-013): at start all of her but her wardrobe; then only the layouts of her orientation, and of
// her wardrobe ("<layout>/body@<item>", "<layout>/headwear@<item>") only what she wears. face_pack_find finds only
// what is in PSRAM (or all of her, when there was no room at start and she is read from flash). The functions that
// copy read flash: never on a task whose stack is in PSRAM (the screen's). ESP_ERR_NO_MEM when PSRAM would keep less
// than keep_free, and nothing is changed. What is let go must no longer be in what the screen composes.
//
// face_pack_load: these layouts too ("face", "talk"; her texts always). face_pack_keep_only: only these, the others
// let go (no flash: any task)
esp_err_t face_pack_load(const char *const *layouts, int n, size_t keep_free);
void face_pack_keep_only(const char *const *layouts, int n);

// Her wardrobe: an item's images, of the layouts loaded, copied in; each face_pack_wear is matched by one
// face_pack_unwear (no flash: any task), and an item's images go when the last is let go. ESP_ERR_NOT_FOUND when the
// pack has no such item
esp_err_t face_pack_wear(const char *item, size_t keep_free);
void face_pack_unwear(const char *item);

// A text entry of the pack ("faces"), as a string of ours (kept for the pack's life); NULL if the pack has none
const char *face_pack_text(const char *name);

#endif  // FACE_PACK_H
