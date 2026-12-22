#pragma once

#include <stddef.h>
#include <stdint.h>

/* The station's radio, as built with this firmware: the C6's application image, whole */
const uint8_t *radio_image(size_t *len);

/* Its identity, in hex: the same for every build of the same sources (radio_id.py) */
extern const char radio_id[17];
