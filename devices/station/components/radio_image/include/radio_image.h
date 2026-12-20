#pragma once

#include <stddef.h>
#include <stdint.h>

/* The station's radio, as built with this firmware: the C6's application image, whole */
const uint8_t *radio_image(size_t *len);
