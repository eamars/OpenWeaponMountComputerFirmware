#ifndef SKIN_PICTURES_H_
#define SKIN_PICTURES_H_

#include <stdbool.h>

#include "lvgl.h"

// A skin's levelled screen (ADR-026): her picture over the top half, laid on `field` (the levelled colour), and the
// field below her, opaque and the size of the screen in that rotation, so it is drawn in place of the field, each pixel
// once. NULL for a skin without a picture (Standard) or with no PSRAM for it. The pictures are
// tools/skins/make_level_pictures.py's, embedded in the app. LVGL task only: the image returned is rebuilt by the
// next call with another rotation or field
const lv_image_dsc_t * skin_levelled_screen(int skin, bool portrait, lv_color_t field);

#endif  // SKIN_PICTURES_H_
