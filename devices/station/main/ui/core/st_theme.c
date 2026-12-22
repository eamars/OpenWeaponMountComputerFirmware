#include "st_theme.h"

#include <string.h>

LV_FONT_DECLARE(plex_24)
LV_FONT_DECLARE(plex_28)
LV_FONT_DECLARE(plex_30)
LV_FONT_DECLARE(plex_32)
LV_FONT_DECLARE(plex_36)
LV_FONT_DECLARE(plex_40)
LV_FONT_DECLARE(plex_48)
LV_FONT_DECLARE(plex_140)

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
    .led = 0xff5000,
};

/* Her colours, each the light theme's by its role (station_boards.py, SKINS); the tag, green and amber stay */
#define HEX(v) LV_COLOR_MAKE(((v) >> 16) & 0xff, ((v) >> 8) & 0xff, (v) & 0xff)
static const st_colours_t LIGHT_CLAUDE = {
    .screen = HEX(0xfffaf2), .card = HEX(0xf3e3cb), .current = HEX(0xffd2a3), .main = HEX(0xc4603f),
    .accent = HEX(0xc8611e), .ink = HEX(0x2a2024), .caption = HEX(0x6e5a52), .soft = HEX(0x3d2f2c),
    .on = HEX(0xfffdf8), .on_soft = HEX(0xffe9d9), .tag = HEX(0xffcf4d), .live = HEX(0x2e7d32), .line = HEX(0xa8907e),
    .panel = HEX(0xfffdf8), .frame = HEX(0xe0c9a8), .danger = HEX(0xd9465f), .amber = HEX(0x8f5600),
    .led = 0xff4818,
};
static const st_colours_t LIGHT_DEEPSEEK = {
    .screen = HEX(0xf5f9ff), .card = HEX(0xcbd9f3), .current = HEX(0xa9beff), .main = HEX(0x4361f0),
    .accent = HEX(0x3651d6), .ink = HEX(0x1b2550), .caption = HEX(0x414e78), .soft = HEX(0x24305e),
    .on = HEX(0xffffff), .on_soft = HEX(0xdfe8ff), .tag = HEX(0xffcf4d), .live = HEX(0x2e7d32), .line = HEX(0x8fa2d8),
    .panel = HEX(0xffffff), .frame = HEX(0xb9c8f5), .danger = HEX(0xd9435f), .amber = HEX(0x8f5600),
    .led = 0x1838ff,
};

const st_colours_t *st_c = &LIGHT_STANDARD;
static st_skin_t s_skin = ST_SKIN_STANDARD;

void st_theme_use(const char *skin) {
    static const char *const NAMES[ST_SKINS] = {"standard", "claude", "deepseek"};
    static const st_colours_t *const COLOURS[ST_SKINS] = {&LIGHT_STANDARD, &LIGHT_CLAUDE, &LIGHT_DEEPSEEK};
    s_skin = ST_SKIN_STANDARD;
    for (int i = 0; i < ST_SKINS && skin; i++) {
        s_skin = strcmp(skin, NAMES[i]) == 0 ? (st_skin_t)i : s_skin;
    }
    st_c = COLOURS[s_skin];
}

st_skin_t st_theme_skin(void) {
    return s_skin;
}

const lv_font_t *st_font(int size) {
    static const struct {
        int size;
        const lv_font_t *font;
    } FONTS[] = {
#ifndef ST_FEW_FONTS                            /* the loader's build: only the sizes its pages use, for its room */
        {140, &plex_140}, {48, &plex_48},                   /* 140: a running clock's digits (35.15) */
#endif
        {40, &plex_40}, {36, &plex_36}, {32, &plex_32},
#ifndef ST_FEW_FONTS
        {30, &plex_30}, {28, &plex_28},
#endif
        {24, &plex_24},
    };
    for (size_t i = 0; i < sizeof FONTS / sizeof FONTS[0]; i++) {
        if (size >= FONTS[i].size) {
            return FONTS[i].font;
        }
    }
    return &plex_24;
}
