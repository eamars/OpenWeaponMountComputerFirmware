#include "ui_theme.h"

#include "display_shape.h"
#include "skin_trims.h"

// The skins' palettes (ADR-026). Standard is board 00's; Claude and DeepSeek are the user manual's editions
// (docs/user_manual/editions/girl_boards.py): their buttons as the editions draw them, the screens kept dark on the
// AMOLED
static const ui_palette_t palettes[UI_SKIN_COUNT] = {
    [UI_SKIN_STANDARD] = {
        .action = {0xf57c00, 0xf57c00, 0xffffff}, .confirm = {0x0288d1, 0x0288d1, 0xffffff},
        .danger = {0xc62828, 0xc62828, 0xffffff}, .neutral = {0x424242, 0x424242, 0xffffff},
        .neutral_edge = 0x000000, .neutral_edge_opa = LV_OPA_TRANSP, .pressed = 0x212121,
        .background = 0x000000, .text = 0xffffff, .text_soft = 0xe0e0e0, .caption = 0xbdbdbd, .dim = 0x9e9e9e,
        .accent = 0xff9800, .alert = 0xf44336, .warn = 0xffb300, .pass = 0x8bc34a, .fail = 0xff5722,
        .track = 0x424242, .switch_off = 0x616161, .surface = 0x1a1a1a, .scrollbar = 0x757575,
    },
    // Her gold acts, Claude's terracotta keeps, a rose asks first, her corset's ink for the rest; honey and cream
    [UI_SKIN_CLAUDE] = {
        .action = {0xf8d77e, 0xdcaa3e, 0x2a2024}, .confirm = {0xeb9f7f, 0xc4603f, 0xfffaf2},
        .danger = {0xff8b9c, 0xe04d66, 0xfffaf2}, .neutral = {0x463b40, 0x2c2529, 0xfffaf2},
        .neutral_edge = 0xd8a947, .neutral_edge_opa = LV_OPA_COVER, .neutral_glow_opa = 46, .glossed = true,
        .pressed = 0x1b1518,
        .background = 0x120e10, .text = 0xfffaf2, .text_soft = 0xf0e2cf, .caption = 0xdccab0, .dim = 0xa8968a,
        .accent = 0xffb36b, .alert = 0xf2627d, .warn = 0xffd36a, .pass = 0xb5d67a, .fail = 0xff8a5c,
        .track = 0x463b40, .switch_off = 0x6e5c64, .surface = 0x1b1518, .scrollbar = 0x8f7f74,
    },
    // DeepSeek's blue acts, mint keeps, coral asks first, the maid's navy for the rest; sea and foam
    [UI_SKIN_DEEPSEEK] = {
        .action = {0x7d96ff, 0x4361f0, 0xf5f9ff}, .confirm = {0x6fe8b4, 0x1aa872, 0xf5f9ff},
        .danger = {0xff8f8f, 0xe2506a, 0xf5f9ff}, .neutral = {0x33407a, 0x1e2752, 0xf5f9ff},
        .neutral_edge = 0xffffff, .neutral_edge_opa = LV_OPA_40, .glossed = true, .pressed = 0x0c1230,
        .background = 0x060a18, .text = 0xf5f9ff, .text_soft = 0xdfe8ff, .caption = 0xb8c6e8, .dim = 0x8f9cc0,
        .accent = 0x8fd3ff, .alert = 0xff7f92, .warn = 0xffe08a, .pass = 0x6fe8b4, .fail = 0xff8f8f,
        .track = 0x33407a, .switch_off = 0x55639e, .surface = 0x0c1230, .scrollbar = 0x7a86a8,
    },
};

const char * const ui_skin_names[UI_SKIN_COUNT] = {"Standard", "Claude", "DeepSeek"};

const ui_palette_t * ui_palette = &palettes[UI_SKIN_STANDARD];
static int worn = UI_SKIN_STANDARD;


void ui_theme_use_skin(int skin) {
    worn = skin >= 0 && skin < UI_SKIN_COUNT ? skin : UI_SKIN_STANDARD;
    ui_palette = &palettes[worn];
}


int ui_theme_skin(void) {
    return worn;
}

// One style per look, one for pressed and one for selected, shared by every button (as a page shares its CSS)
static lv_style_t look_styles[UI_LOOK_COUNT];
static lv_style_t base_style;
static lv_style_t pressed_style;
static lv_style_t checked_style;
static bool styles_ready;


// A look's fill and words; a gradient only where the skin draws one
static void set_colours(lv_style_t * style, const ui_button_colours_t * c) {
    lv_style_set_bg_color(style, lv_color_hex(c->top));
    lv_style_set_bg_grad_color(style, lv_color_hex(c->bottom));
    lv_style_set_bg_grad_dir(style, c->top == c->bottom ? LV_GRAD_DIR_NONE : LV_GRAD_DIR_VER);
    lv_style_set_text_color(style, lv_color_hex(c->ink));
}


static void init_styles(void) {
    if (styles_ready) {
        return;
    }
    lv_style_init(&base_style);
    lv_style_set_radius(&base_style, display_concentric_radius(DISPLAY_MARGIN_PX));
    lv_style_set_shadow_width(&base_style, 0);
    lv_style_set_bg_opa(&base_style, LV_OPA_COVER);

    const ui_button_colours_t * looks[UI_LOOK_COUNT] = {
        [UI_LOOK_ACTION] = &ui_palette->action,
        [UI_LOOK_CONFIRM] = &ui_palette->confirm,
        [UI_LOOK_DANGER] = &ui_palette->danger,
        [UI_LOOK_NEUTRAL] = &ui_palette->neutral,
    };
    for (int i = 0; i < UI_LOOK_COUNT; i++) {
        lv_style_init(&look_styles[i]);
        set_colours(&look_styles[i], looks[i]);
    }
    // The neutral's ring, drawn inside its edge so no layout moves
    lv_style_set_outline_width(&look_styles[UI_LOOK_NEUTRAL], 2);
    lv_style_set_outline_pad(&look_styles[UI_LOOK_NEUTRAL], -2);
    lv_style_set_outline_color(&look_styles[UI_LOOK_NEUTRAL], lv_color_hex(ui_palette->neutral_edge));
    lv_style_set_outline_opa(&look_styles[UI_LOOK_NEUTRAL], ui_palette->neutral_edge_opa);
    lv_style_init(&checked_style);
    set_colours(&checked_style, &ui_palette->action);
    lv_style_init(&pressed_style);
    const ui_button_colours_t pressed = {ui_palette->pressed, ui_palette->pressed, ui_palette->text};
    set_colours(&pressed_style, &pressed);
    styles_ready = true;
}


// One inset band of a button's edge, as the boards' inset box-shadows draw it
static void draw_edge(lv_layer_t * layer, const lv_area_t * coords, int32_t radius, lv_border_side_t side,
                      int32_t width, uint32_t colour, lv_opa_t opa) {
    lv_draw_border_dsc_t dsc;
    lv_draw_border_dsc_init(&dsc);
    dsc.radius = radius;
    dsc.side = side;
    dsc.width = width;
    dsc.color = lv_color_hex(colour);
    dsc.opa = opa;
    lv_draw_border(layer, &dsc, coords);
}


// A glossed skin's button over its fill and under its words, as her boards draw it: her trim for the look it shows,
// then the neutral's glow, a shade along the bottom and a light lip along the top. Pressed: the pressed trim alone
static void glossed_button_draw_cb(lv_event_t * e) {
    lv_obj_t * button = lv_event_get_current_target_obj(e);
    lv_layer_t * layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(button, &coords);
    const int32_t radius = lv_obj_get_style_radius(button, LV_PART_MAIN);

    // The look it shows is the one its fill is in (pressed and selected change it)
    const uint32_t fill = lv_color_to_u32(lv_obj_get_style_bg_color(button, LV_PART_MAIN)) & 0xFFFFFF;
    const ui_button_colours_t * looks[UI_LOOK_COUNT] = {
        [UI_LOOK_ACTION] = &ui_palette->action,
        [UI_LOOK_CONFIRM] = &ui_palette->confirm,
        [UI_LOOK_DANGER] = &ui_palette->danger,
        [UI_LOOK_NEUTRAL] = &ui_palette->neutral,
    };
    if (fill == ui_palette->pressed) {
        skin_trim_draw(layer, worn, UI_LOOK_COUNT, &coords, radius);
        return;
    }
    int look = 0;
    while (look < UI_LOOK_COUNT && looks[look]->top != fill) {
        look++;
    }
    if (look == UI_LOOK_COUNT) {
        return;
    }
    skin_trim_draw(layer, worn, look, &coords, radius);
    if (look == UI_LOOK_NEUTRAL && ui_palette->neutral_glow_opa != LV_OPA_TRANSP) {
        draw_edge(layer, &coords, radius, LV_BORDER_SIDE_FULL, 5, ui_palette->neutral_edge, ui_palette->neutral_glow_opa);
    }
    draw_edge(layer, &coords, radius, LV_BORDER_SIDE_BOTTOM, 5, 0x000014, 56);   // rgba(0,0,20,.22)
    draw_edge(layer, &coords, radius, LV_BORDER_SIDE_TOP, 3, 0xffffff, 64);      // rgba(255,255,255,.25)
}


lv_obj_t * ui_button_create(lv_obj_t * parent, ui_look_t look) {
    init_styles();
    lv_obj_t * button = lv_button_create(parent);
    if (ui_palette->glossed) {
        lv_obj_add_event_cb(button, glossed_button_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);
    }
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
        lv_obj_t * child = lv_obj_get_child(button, i);
        if (working) {
            lv_obj_set_style_text_color(child, UI_COLOUR_ACCENT, LV_PART_MAIN);
        }
        else {
            lv_obj_remove_local_style_prop(child, LV_STYLE_TEXT_COLOR, LV_PART_MAIN);  // the look's ink again
        }
    }
}


lv_obj_t * ui_label_create(lv_obj_t * parent, const lv_font_t * font) {
    lv_obj_t * label = lv_label_create(parent);
    // On a button (every one is ui_button_create's) the words take its look's ink, whatever its state; elsewhere the
    // text colour
    bool on_button = false;
    for (lv_obj_t * o = parent; o != NULL && !on_button; o = lv_obj_get_parent(o)) {
        on_button = lv_obj_check_type(o, &lv_button_class);
    }
    if (!on_button) {
        lv_obj_set_style_text_color(label, UI_COLOUR_TEXT, LV_PART_MAIN);
    }
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_center(label);
    return label;
}
