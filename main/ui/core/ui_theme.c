#include "ui_theme.h"

#include "display_shape.h"

// One style per look, one for pressed and one for selected, shared by every button (as a page shares its CSS)
static lv_style_t look_styles[UI_LOOK_COUNT];
static lv_style_t base_style;
static lv_style_t pressed_style;
static lv_style_t checked_style;
static bool styles_ready;


static void init_styles(void) {
    if (styles_ready) {
        return;
    }
    lv_style_init(&base_style);
    lv_style_set_radius(&base_style, display_concentric_radius(DISPLAY_MARGIN_PX));
    lv_style_set_shadow_width(&base_style, 0);
    lv_style_set_bg_opa(&base_style, LV_OPA_COVER);

    const lv_color_t fills[UI_LOOK_COUNT] = {
        [UI_LOOK_ACTION] = UI_COLOUR_ACTION,
        [UI_LOOK_CONFIRM] = UI_COLOUR_CONFIRM,
        [UI_LOOK_DANGER] = UI_COLOUR_DANGER,
        [UI_LOOK_NEUTRAL] = UI_COLOUR_NEUTRAL,
    };
    for (int i = 0; i < UI_LOOK_COUNT; i++) {
        lv_style_init(&look_styles[i]);
        lv_style_set_bg_color(&look_styles[i], fills[i]);
    }

    lv_style_init(&checked_style);
    lv_style_set_bg_color(&checked_style, UI_COLOUR_ACTION);

    lv_style_init(&pressed_style);
    lv_style_set_bg_color(&pressed_style, UI_COLOUR_PRESSED);
    styles_ready = true;
}


lv_obj_t * ui_button_create(lv_obj_t * parent, ui_look_t look) {
    init_styles();
    lv_obj_t * button = lv_button_create(parent);
    lv_obj_add_style(button, &base_style, LV_PART_MAIN);
    lv_obj_add_style(button, &look_styles[look], LV_PART_MAIN);
    lv_obj_add_style(button, &checked_style, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_style(button, &pressed_style, LV_PART_MAIN | LV_STATE_PRESSED);
    return button;
}


void ui_button_set_look(lv_obj_t * button, ui_look_t look) {
    for (int i = 0; i < UI_LOOK_COUNT; i++) {
        lv_obj_remove_style(button, &look_styles[i], LV_PART_MAIN);
    }
    // The pressed and selected styles match a state, so they win over the look wherever it sits in the list
    lv_obj_add_style(button, &look_styles[look], LV_PART_MAIN);
}


void ui_button_set_working(lv_obj_t * button, bool working, ui_look_t look) {
    ui_button_set_look(button, working ? UI_LOOK_NEUTRAL : look);
    lv_obj_set_clickable(button, !working);
    uint32_t children = lv_obj_get_child_count(button);
    for (uint32_t i = 0; i < children; i++) {
        lv_obj_set_style_text_color(lv_obj_get_child(button, i), working ? UI_COLOUR_ACCENT : UI_COLOUR_TEXT,
                                    LV_PART_MAIN);
    }
}


lv_obj_t * ui_label_create(lv_obj_t * parent, const lv_font_t * font) {
    lv_obj_t * label = lv_label_create(parent);
    lv_obj_set_style_text_color(label, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_center(label);
    return label;
}
