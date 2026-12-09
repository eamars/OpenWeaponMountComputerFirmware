#include "skin_trims.h"

#include <math.h>
#include <stdint.h>

#include "ui_theme.h"

extern const uint8_t claude_action[] asm("_binary_claude_action_bin_start");
extern const uint8_t claude_confirm[] asm("_binary_claude_confirm_bin_start");
extern const uint8_t claude_pressed[] asm("_binary_claude_pressed_bin_start");
extern const uint8_t deepseek_action[] asm("_binary_deepseek_action_bin_start");
extern const uint8_t deepseek_confirm[] asm("_binary_deepseek_confirm_bin_start");
extern const uint8_t deepseek_neutral[] asm("_binary_deepseek_neutral_bin_start");
extern const uint8_t deepseek_pressed[] asm("_binary_deepseek_pressed_bin_start");

// Where a trim sits, as the boards' CSS places it: in the top right corner, or repeated along the bottom
typedef enum {
    TRIM_CORNER,
    TRIM_ALONG_BOTTOM,
} trim_place_t;

typedef struct {
    lv_image_dsc_t image;
    trim_place_t place;
    int16_t right;      // TRIM_CORNER: from the right edge
    int16_t top;        // TRIM_CORNER: from the top edge
    int16_t bottom;     // TRIM_ALONG_BOTTOM: from the bottom edge
} trim_t;

// RGB565A8: the colours, two bytes a pixel, then one alpha byte a pixel
#define TRIM_IMAGE(pixels, width, height) {                                                                         \
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565A8, .w = (width), .h = (height),         \
               .stride = (width) * 2},                                                                               \
    .data_size = (width) * (height) * 3,                                                                             \
    .data = (pixels),                                                                                                \
}
#define CORNER(pixels, width, height, from_right, from_top) \
    {.image = TRIM_IMAGE(pixels, width, height), .place = TRIM_CORNER, .right = (from_right), .top = (from_top)}
#define ALONG_BOTTOM(pixels, width, height, from_bottom) \
    {.image = TRIM_IMAGE(pixels, width, height), .place = TRIM_ALONG_BOTTOM, .bottom = (from_bottom)}

// Claude: a flower on gold, a heart on Done, the heart popping while pressed. DeepSeek: a whale on blue, a heart on
// Done, lace along the navy buttons, bubbles while pressed
static const trim_t trims[UI_SKIN_COUNT][UI_LOOK_COUNT + 1] = {
    [UI_SKIN_CLAUDE] = {
        [UI_LOOK_ACTION] = CORNER(claude_action, 24, 24, 10, 8),
        [UI_LOOK_CONFIRM] = CORNER(claude_confirm, 24, 24, 10, 8),
        [UI_LOOK_COUNT] = CORNER(claude_pressed, 24, 24, 10, 8),
    },
    [UI_SKIN_DEEPSEEK] = {
        [UI_LOOK_ACTION] = CORNER(deepseek_action, 34, 20, 10, 10),
        [UI_LOOK_CONFIRM] = CORNER(deepseek_confirm, 24, 24, 10, 8),
        [UI_LOOK_NEUTRAL] = ALONG_BOTTOM(deepseek_neutral, 20, 9, 5),
        [UI_LOOK_COUNT] = CORNER(deepseek_pressed, 24, 24, 10, 8),
    },
};


void skin_trim_draw(lv_layer_t * layer, int skin, int trim, const lv_area_t * button, int32_t radius) {
    if (skin < 0 || skin >= UI_SKIN_COUNT || trim < 0 || trim > UI_LOOK_COUNT) {
        return;
    }
    const trim_t * t = &trims[skin][trim];
    if (t->image.data == NULL) {
        return;
    }
    const int32_t w = t->image.header.w;
    const int32_t h = t->image.header.h;

    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = &t->image;
    lv_area_t area;
    if (t->place == TRIM_CORNER) {
        area.x2 = button->x2 - t->right;
        area.x1 = area.x2 - w + 1;
        area.y1 = button->y1 + t->top;
        area.y2 = area.y1 + h - 1;
    }
    else {
        // Repeated across, kept inside the rounded corners where they cut its lowest row
        const int32_t rise = radius - t->bottom;
        const int32_t inset = rise > 0 ? radius - (int32_t) sqrtf((float) (radius * radius - rise * rise)) : 0;
        area.x1 = button->x1 + inset;
        area.x2 = button->x2 - inset;
        area.y2 = button->y2 - t->bottom;
        area.y1 = area.y2 - h + 1;
        dsc.tile = 1;
    }
    if (area.x1 < button->x1 || area.x2 > button->x2 || area.y1 < button->y1 || area.y2 > button->y2) {
        return;     // a button too small for it
    }
    dsc.image_area = area;
    if (t->place == TRIM_CORNER) {
        lv_draw_image(layer, &dsc, &area);
    }
    else {
        dsc.image_area.x2 = area.x1 + w - 1;    // one tile; the area is filled with it
        lv_draw_image(layer, &dsc, &area);
    }
}
