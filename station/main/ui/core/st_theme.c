#include "st_theme.h"

LV_FONT_DECLARE(plex_24)
LV_FONT_DECLARE(plex_28)
LV_FONT_DECLARE(plex_30)
LV_FONT_DECLARE(plex_32)
LV_FONT_DECLARE(plex_36)
LV_FONT_DECLARE(plex_40)
LV_FONT_DECLARE(plex_48)

/* The boards' light theme (station_boards.py, LIGHT): each dark colour's light pair */
static const st_colours_t LIGHT_STANDARD = {
    .screen = LV_COLOR_MAKE(0xf4, 0xf4, 0xf1),
    .card = LV_COLOR_MAKE(0xe2, 0xe2, 0xdf),
    .current = LV_COLOR_MAKE(0xfb, 0xd9, 0xbb),
    .main = LV_COLOR_MAKE(0xd8, 0x4f, 0x00),
    .accent = LV_COLOR_MAKE(0xb3, 0x4d, 0x00),
    .ink = LV_COLOR_MAKE(0x16, 0x16, 0x16),
    .caption = LV_COLOR_MAKE(0x5c, 0x5c, 0x5c),
    .soft = LV_COLOR_MAKE(0x2e, 0x2e, 0x2e),
    .on = LV_COLOR_MAKE(0xff, 0xff, 0xff),
    .on_soft = LV_COLOR_MAKE(0xff, 0xe9, 0xd9),
    .tag = LV_COLOR_MAKE(0xff, 0xcf, 0x4d),
    .live = LV_COLOR_MAKE(0x2e, 0x7d, 0x32),
    .line = LV_COLOR_MAKE(0x9a, 0x9a, 0x96),
    .panel = LV_COLOR_MAKE(0xff, 0xff, 0xff),
    .frame = LV_COLOR_MAKE(0xc4, 0xc4, 0xc0),
    .danger = LV_COLOR_MAKE(0xc6, 0x28, 0x28),
    .amber = LV_COLOR_MAKE(0x8f, 0x56, 0x00),
};

const st_colours_t *st_c = &LIGHT_STANDARD;

const lv_font_t *st_font(int size) {
    static const struct {
        int size;
        const lv_font_t *font;
    } FONTS[] = {
        {48, &plex_48}, {40, &plex_40}, {36, &plex_36}, {32, &plex_32}, {30, &plex_30}, {28, &plex_28}, {24, &plex_24},
    };
    for (size_t i = 0; i < sizeof FONTS / sizeof FONTS[0]; i++) {
        if (size >= FONTS[i].size) {
            return FONTS[i].font;
        }
    }
    return &plex_24;
}
