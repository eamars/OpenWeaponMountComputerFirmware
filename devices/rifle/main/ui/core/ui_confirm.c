#include "ui_confirm.h"

#include "esp_heap_caps.h"
#include "app_cfg.h"
#include "display_shape.h"

struct ui_confirm {
    lv_obj_t * screen;
    lv_obj_t * question;
    lv_obj_t * action;
    lv_obj_t * action_label;
    lv_obj_t * cancel;
    lv_obj_t * cancel_label;
    void (*answered)(bool confirmed, void * ctx);
    void * ctx;
};


static void answer(ui_confirm_t * confirm, bool confirmed) {
    void (*answered)(bool, void *) = confirm->answered;
    confirm->answered = NULL;
    lv_obj_set_hidden(confirm->screen, true);
    if (answered != NULL) {
        answered(confirmed, confirm->ctx);
    }
}


static void action_clicked_cb(lv_event_t * e) {
    answer(lv_event_get_user_data(e), true);
}


static void cancel_clicked_cb(lv_event_t * e) {
    answer(lv_event_get_user_data(e), false);
}


ui_confirm_t * ui_confirm_create(lv_obj_t * parent) {
    ui_confirm_t * confirm = heap_caps_calloc(1, sizeof(ui_confirm_t), HEAPS_CAPS_ALLOC_DEFAULT_FLAGS);
    if (confirm == NULL) {
        return NULL;
    }
    confirm->screen = lv_obj_create(parent);
    lv_obj_t * screen = confirm->screen;
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(screen, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(screen, UI_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(screen, UI_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_scroll_chain_hor(screen, false);     // a drag on it does not swipe the tile away
    lv_obj_set_scroll_chain_ver(screen, false);
    lv_obj_set_clickable(screen, true);             // nothing behind it takes a tap
    lv_obj_set_hidden(screen, true);

    confirm->question = ui_label_create(screen, &lv_font_montserrat_24);
    lv_label_set_long_mode(confirm->question, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(confirm->question, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    // As the boards draw it: 8 px in from the margins, lines 30 px apart (the font's 27 and 3)
    lv_obj_set_style_pad_hor(confirm->question, 8, LV_PART_MAIN);
    lv_obj_set_style_text_line_space(confirm->question, 3, LV_PART_MAIN);

    confirm->action = ui_button_create(screen, UI_LOOK_DANGER);
    lv_obj_set_press_lock(confirm->action, false);  // a finger slid off the action does nothing
    confirm->action_label = ui_label_create(confirm->action, &lv_font_montserrat_32);
    lv_obj_add_event_cb(confirm->action, action_clicked_cb, LV_EVENT_SHORT_CLICKED, confirm);

    confirm->cancel = ui_button_create(screen, UI_LOOK_NEUTRAL);
    confirm->cancel_label = ui_label_create(confirm->cancel, &lv_font_montserrat_32);
    lv_obj_add_event_cb(confirm->cancel, cancel_clicked_cb, LV_EVENT_SHORT_CLICKED, confirm);

    ui_confirm_set_rotation(confirm, true);
    return confirm;
}


void ui_confirm_open(ui_confirm_t * confirm, const char * question, const char * action, ui_look_t look,
                     void (*answered)(bool confirmed, void * ctx), void * ctx) {
    confirm->answered = answered;
    confirm->ctx = ctx;
    lv_label_set_text(confirm->question, question);
    lv_label_set_text(confirm->action_label, action);
    lv_label_set_text(confirm->cancel_label, "Cancel");
    ui_button_set_look(confirm->action, look);
    lv_obj_set_hidden(confirm->screen, false);
    lv_obj_move_foreground(confirm->screen);
}


void ui_confirm_set_cancel(ui_confirm_t * confirm, const char * cancel) {
    lv_label_set_text(confirm->cancel_label, cancel);
}


void ui_confirm_close(ui_confirm_t * confirm) {
    confirm->answered = NULL;
    lv_obj_set_hidden(confirm->screen, true);
}


bool ui_confirm_is_open(const ui_confirm_t * confirm) {
    return !lv_obj_is_hidden(confirm->screen);
}


void ui_confirm_set_rotation(ui_confirm_t * confirm, bool portrait) {
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};

    if (portrait) {
        lv_obj_set_grid_dsc_array(confirm->screen, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(confirm->question, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(confirm->action, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(confirm->cancel, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(confirm->screen, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(confirm->question, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(confirm->cancel, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(confirm->action, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }
}
