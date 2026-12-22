#ifndef UI_CONFIRM_H_
#define UI_CONFIRM_H_

#include <stdbool.h>

#include "lvgl.h"
#include "ui_theme.h"

#ifdef __cplusplus
extern "C" {
#endif

// A question on its own screen before something that cannot be undone, in the one layout every confirmation has
// (the user manual's board 00 and 07): the question, then the action and Cancel, each an action's height. Portrait:
// the action over Cancel, Cancel at the bottom; landscape: Cancel on the left. All calls with the LVGL lock held.

typedef struct ui_confirm ui_confirm_t;

/**
 * @brief Creates the screen, hidden, over everything in `parent` made before it.
 */
ui_confirm_t * ui_confirm_create(lv_obj_t * parent);

/**
 * @brief Shows the question. `answered` is called once, after the screen has closed: confirmed true for the action,
 * false for Cancel.
 */
void ui_confirm_open(ui_confirm_t * confirm, const char * question, const char * action, ui_look_t look,
                     void (*answered)(bool confirmed, void * ctx), void * ctx);

/**
 * @brief Another word for Cancel in the question now open ("Not now"); the next one opened has Cancel again.
 */
void ui_confirm_set_cancel(ui_confirm_t * confirm, const char * cancel);

/**
 * @brief Closes it without an answer (the owner went away).
 */
void ui_confirm_close(ui_confirm_t * confirm);

/**
 * @brief Whether the question is showing.
 */
bool ui_confirm_is_open(const ui_confirm_t * confirm);

void ui_confirm_set_rotation(ui_confirm_t * confirm, bool portrait);

#ifdef __cplusplus
}
#endif

#endif  // UI_CONFIRM_H_
