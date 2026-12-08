#include "skin_pictures.h"

#include <stdint.h>

#include "ui_theme.h"

extern const uint8_t claude_portrait[] asm("_binary_claude_level_portrait_bin_start");
extern const uint8_t claude_landscape[] asm("_binary_claude_level_landscape_bin_start");
extern const uint8_t deepseek_portrait[] asm("_binary_deepseek_level_portrait_bin_start");
extern const uint8_t deepseek_landscape[] asm("_binary_deepseek_level_landscape_bin_start");

// RGB565A8: the colours, two bytes a pixel, then one alpha byte a pixel
#define LEVEL_PICTURE(pixels, width, height) {                                                                      \
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565A8, .w = (width), .h = (height),         \
               .stride = (width) * 2},                                                                               \
    .data_size = (width) * (height) * 3,                                                                             \
    .data = (pixels),                                                                                                \
}

static const lv_image_dsc_t pictures[UI_SKIN_COUNT][2] = {
    [UI_SKIN_CLAUDE] = {LEVEL_PICTURE(claude_portrait, 280, 228), LEVEL_PICTURE(claude_landscape, 456, 140)},
    [UI_SKIN_DEEPSEEK] = {LEVEL_PICTURE(deepseek_portrait, 280, 228), LEVEL_PICTURE(deepseek_landscape, 456, 140)},
};


const lv_image_dsc_t * skin_level_picture(int skin, bool portrait) {
    if (skin < 0 || skin >= UI_SKIN_COUNT) {
        return NULL;
    }
    const lv_image_dsc_t * picture = &pictures[skin][portrait ? 0 : 1];
    return picture->data != NULL ? picture : NULL;
}
