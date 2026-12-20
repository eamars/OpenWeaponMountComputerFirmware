#include "skin_pictures.h"

#include <stdint.h>

#include "esp_heap_caps.h"
#include "esp_log.h"

#include "ui_theme.h"
#include "misc/cache/instance/lv_image_cache.h"  // lv_image_cache_drop (not in lvgl.h)

#define TAG "SkinPictures"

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

// The levelled screen as it is drawn: one for the boot, rebuilt when the picture or the field changes
static lv_image_dsc_t screen;
static uint16_t * screen_pixels;
static size_t screen_size;
static const lv_image_dsc_t * screen_source;
static uint32_t screen_field;
static uint32_t screen_band;


static uint8_t channel_on(uint8_t value, uint8_t field, uint8_t alpha) {
    return (uint8_t) ((value * alpha + field * (255 - alpha) + 127) / 255);
}


// The RGB565A8 picture `source` laid on `field` over the top rows of `out`, `band` below it
static void lay_on_field(const lv_image_dsc_t * source, lv_color_t field, lv_color_t band, uint16_t * out,
                         uint32_t screen_count) {
    const uint32_t count = (uint32_t) source->header.w * source->header.h;
    const uint16_t * colours = (const uint16_t *) source->data;
    const uint8_t * alphas = source->data + count * 2;
    for (uint32_t i = 0; i < count; i++) {
        const uint16_t c = colours[i];
        const uint8_t r = (uint8_t) (((c >> 11) & 0x1F) << 3 | ((c >> 11) & 0x1F) >> 2);
        const uint8_t g = (uint8_t) (((c >> 5) & 0x3F) << 2 | ((c >> 5) & 0x3F) >> 4);
        const uint8_t b = (uint8_t) ((c & 0x1F) << 3 | (c & 0x1F) >> 2);
        const uint8_t a = alphas[i];
        out[i] = (uint16_t) ((channel_on(r, field.red, a) >> 3) << 11 | (channel_on(g, field.green, a) >> 2) << 5 |
                             channel_on(b, field.blue, a) >> 3);
    }
    const uint16_t plain = lv_color_to_u16(band);
    for (uint32_t i = count; i < screen_count; i++) {
        out[i] = plain;
    }
}


const lv_image_dsc_t * skin_levelled_screen(int skin, bool portrait, lv_color_t field, lv_color_t band) {
    if (skin < 0 || skin >= UI_SKIN_COUNT) {
        return NULL;
    }
    const lv_image_dsc_t * source = &pictures[skin][portrait ? 0 : 1];
    if (source->data == NULL) {
        return NULL;
    }
    const uint32_t colour = lv_color_to_u32(field);
    const uint32_t band_colour = lv_color_to_u32(band);
    if (screen_source == source && screen_field == colour && screen_band == band_colour) {
        return &screen;
    }

    const uint32_t w = source->header.w;
    const uint32_t h = source->header.h * 2;        // she is its top half
    const size_t size = (size_t) w * h * sizeof(uint16_t);
    lv_image_cache_drop(&screen);
    screen_source = NULL;
    if (screen_size < size) {
        heap_caps_free(screen_pixels);
        screen_size = 0;
        screen_pixels = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
        if (screen_pixels == NULL) {
            ESP_LOGE(TAG, "No PSRAM for her levelled screen (%u bytes): the level shows without her", (unsigned) size);
            return NULL;
        }
        screen_size = size;
    }
    lay_on_field(source, field, band, screen_pixels, w * h);
    screen = (lv_image_dsc_t) {
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = w, .h = h,
                   .stride = w * sizeof(uint16_t)},
        .data_size = size,
        .data = (const uint8_t *) screen_pixels,
    };
    screen_source = source;
    screen_field = colour;
    screen_band = band_colour;
    return &screen;
}
