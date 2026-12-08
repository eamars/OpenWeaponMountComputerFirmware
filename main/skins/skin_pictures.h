#ifndef SKIN_PICTURES_H_
#define SKIN_PICTURES_H_

#include <stdbool.h>

#include "lvgl.h"

// A skin's picture on the levelled screen (ADR-026): its top half, the width of the screen in that rotation.
// NULL for a skin without one (Standard). The data is tools/skins/make_level_pictures.py's, embedded in the app
const lv_image_dsc_t * skin_level_picture(int skin, bool portrait);

#endif  // SKIN_PICTURES_H_
