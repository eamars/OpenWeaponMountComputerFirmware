#include "radio_image.h"

extern const uint8_t radio_start[] asm("_binary_owmc_station_radio_bin_start");
extern const uint8_t radio_end[] asm("_binary_owmc_station_radio_bin_end");

const uint8_t *radio_image(size_t *len) {
    *len = (size_t)(radio_end - radio_start);
    return radio_start;
}
