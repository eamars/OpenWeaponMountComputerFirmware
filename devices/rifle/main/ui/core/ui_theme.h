#ifndef UI_THEME_H_
#define UI_THEME_H_

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

// The unit's colours and buttons, one name per meaning, as the user manual's board 00 draws them
// (docs/user_manual/tools/guide00.py). A view names what a colour means and never picks one itself; the level's
// own colours (its backgrounds and the colours the owner picks in its settings) are the level's.
//
// Each meaning's colour comes from the skin the unit wears (ADR-026): Standard, Claude or DeepSeek, one palette each,
// chosen in Settings › Screen and read once at start, before any screen is built.

// A button's colours: its fill from top to bottom (the same twice for a flat one) and the words on it
typedef struct {
    uint32_t top;
    uint32_t bottom;
    uint32_t ink;
} ui_button_colours_t;

typedef struct {
    // Buttons: one look per meaning
    ui_button_colours_t action;     // the main action, and the one selected
    ui_button_colours_t confirm;    // keeps the value just set
    ui_button_colours_t danger;     // cannot be undone or can do harm; it always asks first
    ui_button_colours_t neutral;    // every other button and row
    uint32_t neutral_edge;          // a ring just inside a neutral button's edge
    uint8_t neutral_edge_opa;       // LV_OPA_TRANSP: none
    uint8_t neutral_glow_opa;       // a wider, fainter ring of the same colour inside it; LV_OPA_TRANSP: none
    bool glossed;                   // a light lip along the top and a shade along the bottom, and her trims
    uint32_t pressed;               // any button while a finger is on it
    // Everything else on screen
    uint32_t background;    // near black: the AMOLED's pixels off, or nearly
    uint32_t text;
    uint32_t text_soft;     // a unit or a second line beside a value
    uint32_t caption;       // a status line, a caption, a hint
    uint32_t dim;           // paused, stale, or a drawing's outline
    uint32_t accent;        // a value, an icon, a title, a switch on, work under way
    uint32_t alert;         // time running out, a failure
    uint32_t warn;          // the mark of a careful row: a change can do harm, so it asks
    uint32_t pass;          // a routine passed
    uint32_t fail;          // a routine failed
    uint32_t track;         // the empty part of a ring or a bar
    uint32_t switch_off;    // a switch's track when off, on a neutral row
    uint32_t surface;       // a panel that is not a button
    uint32_t scrollbar;     // a list's scroll bar
} ui_palette_t;

typedef enum {
    UI_SKIN_STANDARD,
    UI_SKIN_CLAUDE,
    UI_SKIN_DEEPSEEK,
    UI_SKIN_COUNT,
} ui_skin_t;

/** @brief The palette of the skin worn; set by ui_theme_use_skin() */
extern const ui_palette_t * ui_palette;

/** @brief Wear a skin (an unknown one wears Standard). At start, before any screen or button is built */
void ui_theme_use_skin(int skin);

/** @brief The skin worn (ui_skin_t) */
int ui_theme_skin(void);

/** @brief The skins' names, as Settings › Screen lists them */
extern const char * const ui_skin_names[UI_SKIN_COUNT];

#define UI_COLOUR_ACTION_INK    lv_color_hex(ui_palette->action.ink)  // words on the action's look, and the one selected
#define UI_COLOUR_PRESSED       lv_color_hex(ui_palette->pressed)
#define UI_COLOUR_BACKGROUND    lv_color_hex(ui_palette->background)
#define UI_COLOUR_TEXT          lv_color_hex(ui_palette->text)
#define UI_COLOUR_TEXT_SOFT     lv_color_hex(ui_palette->text_soft)
#define UI_COLOUR_CAPTION       lv_color_hex(ui_palette->caption)
#define UI_COLOUR_DIM           lv_color_hex(ui_palette->dim)
#define UI_COLOUR_ACCENT        lv_color_hex(ui_palette->accent)
#define UI_COLOUR_ALERT         lv_color_hex(ui_palette->alert)
#define UI_COLOUR_WARN          lv_color_hex(ui_palette->warn)
#define UI_COLOUR_PASS          lv_color_hex(ui_palette->pass)
#define UI_COLOUR_FAIL          lv_color_hex(ui_palette->fail)
#define UI_COLOUR_TRACK         lv_color_hex(ui_palette->track)
#define UI_COLOUR_SWITCH_OFF    lv_color_hex(ui_palette->switch_off)
#define UI_COLOUR_SURFACE       lv_color_hex(ui_palette->surface)
#define UI_COLOUR_SCROLLBAR     lv_color_hex(ui_palette->scrollbar)

// Sizes: the same job has the same size on every screen
#define UI_ACTION_PX            (122)   // an action's height (its width in landscape, side by side)
#define UI_ROW_PX               (96)    // a row, and what starts something that cannot be undone (portrait)
#define UI_GAP_PX               (20)    // between two buttons
#define UI_TRIM_INSET_PX        (14)    // the farthest a skin's trim reaches into a button from its top or bottom (the
                                        // DeepSeek lace, 5 to 14 px up): words keep out of it in every skin (ADR-028)

typedef enum {
    UI_LOOK_ACTION,     // orange: what the screen is for
    UI_LOOK_CONFIRM,    // blue: keeps the value just set and goes back
    UI_LOOK_DANGER,     // red: cannot be undone or can do harm; it always asks first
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
