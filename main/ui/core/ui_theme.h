#ifndef UI_THEME_H_
#define UI_THEME_H_

#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

// The unit's colours and buttons, one name per meaning, as the user manual's board 00 draws them
// (docs/user_manual/tools/guide00.py). A view names what a colour means and never picks one itself; the level's
// own colours (its backgrounds and the colours the owner picks in its settings) are the level's.

// Buttons: one look per meaning
#define UI_COLOUR_ACTION        lv_color_hex(0xf57c00)  // the main action, and the one selected
#define UI_COLOUR_CONFIRM       lv_color_hex(0x0288d1)  // keeps the value just set
#define UI_COLOUR_DANGER        lv_color_hex(0xc62828)  // cannot be undone; it always asks first
#define UI_COLOUR_NEUTRAL       lv_color_hex(0x424242)  // every other button and row
#define UI_COLOUR_PRESSED       lv_color_hex(0x212121)  // any button while a finger is on it

// Everything else on screen
#define UI_COLOUR_BACKGROUND    lv_color_hex(0x000000)  // pure black: the AMOLED's pixels off
#define UI_COLOUR_TEXT          lv_color_hex(0xffffff)
#define UI_COLOUR_TEXT_SOFT     lv_color_hex(0xe0e0e0)  // a unit or a second line beside a value
#define UI_COLOUR_CAPTION       lv_color_hex(0xbdbdbd)  // a status line, a caption, a hint
#define UI_COLOUR_DIM           lv_color_hex(0x9e9e9e)  // paused, stale, or a drawing's outline
#define UI_COLOUR_ACCENT        lv_color_hex(0xff9800)  // a value, an icon, a title, a switch on, work under way
#define UI_COLOUR_ALERT         lv_color_hex(0xf44336)  // time running out, a failure
#define UI_COLOUR_PASS          lv_color_hex(0x8bc34a)  // a routine passed
#define UI_COLOUR_FAIL          lv_color_hex(0xff5722)  // a routine failed
#define UI_COLOUR_TRACK         lv_color_hex(0x424242)  // the empty part of a ring or a bar
#define UI_COLOUR_SWITCH_OFF    lv_color_hex(0x616161)  // a switch's track when off, on a neutral row
#define UI_COLOUR_SURFACE       lv_color_hex(0x1a1a1a)  // a panel that is not a button

// Sizes: the same job has the same size on every screen
#define UI_ACTION_PX            (122)   // an action's height (its width in landscape, side by side)
#define UI_ROW_PX               (96)    // a row, and what starts something that cannot be undone (portrait)
#define UI_GAP_PX               (20)    // between two buttons

typedef enum {
    UI_LOOK_ACTION,     // orange: what the screen is for
    UI_LOOK_CONFIRM,    // blue: keeps the value just set and goes back
    UI_LOOK_DANGER,     // red: cannot be undone
    UI_LOOK_NEUTRAL,    // grey: everything else; orange with LV_STATE_CHECKED (the one selected)
    UI_LOOK_COUNT,
} ui_look_t;

/**
 * @brief A button in one of the looks: its fill, dark grey while pressed, the corner that runs with the screen's.
 * The looks are shared styles, so a view sets a look and never a button's colour. All calls with the LVGL lock held.
 */
lv_obj_t * ui_button_create(lv_obj_t * parent, ui_look_t look);

/**
 * @brief Gives a button another look.
 */
void ui_button_set_look(lv_obj_t * button, ui_look_t look);

/**
 * @brief While what a button started is under way: grey, its words in orange, and a tap does nothing. Off again,
 * the button takes `look`.
 */
void ui_button_set_working(lv_obj_t * button, bool working, ui_look_t look);

/**
 * @brief A label in white, centred in its parent.
 */
lv_obj_t * ui_label_create(lv_obj_t * parent, const lv_font_t * font);

#ifdef __cplusplus
}
#endif

#endif  // UI_THEME_H_
