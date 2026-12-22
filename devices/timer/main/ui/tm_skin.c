/*
 * The skins' colours (tm_skin.h).
 */
#include "tm_skin.h"

#include "tm_settings.h"

static const uint32_t COLOURS[TM_SKINS][TK_ROLES] = {
    /*                ground    ink       caption   target    pressed   track     mark      struck    danger    level     line      petal     light */
    [TM_SKIN_STANDARD] = {0x000000, 0xFFFFFF, 0xBDBDBD, 0x424242, 0x5C5C60, 0x2C2C30, 0x3A3A3E, 0x9A9A96, 0xC62828, 0x8A8A8E,
                          0xFF9800, 0xFF9800, 0xFFFFFF},
    [TM_SKIN_CLAUDE] = {0x120E10, 0xFFFAF2, 0xDCCAB0, 0x463B40, 0x6A5A5E, 0x2C2529, 0x3A2F33, 0x8F7F74, 0xF2627D, 0xB39A7A,
                        0xFFB36B, 0xFF9A52, 0xFFD2A8},
    [TM_SKIN_DEEPSEEK] = {0x060A18, 0xF5F9FF, 0xC4CDE6, 0x2B3150, 0x4A5278, 0x1E2340, 0x262C48, 0x7A86A8, 0xFF7F92, 0x8A94B8,
                          0x6FE8B4, 0x6FE8B4, 0xD6FFF0},
};

static uint8_t s_skin;

uint32_t tk_colour(tk_role_t role) {
    return COLOURS[s_skin][role];
}

void tk_skin_set(uint8_t skin) {
    s_skin = skin < TM_SKINS ? skin : TM_SKIN_STANDARD;
}
