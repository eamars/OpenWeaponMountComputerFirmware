#include "settings_ui.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "esp_heap_caps.h"
#include "esp_log.h"

#include "app_cfg.h"
#include "display_shape.h"
#include "main_tileview.h"
#include "ui_bridge.h"
#include "value_editor.h"
#include "wifi.h"
#include "ui_theme.h"
#include "ui_confirm.h"

#define TAG "SettingsUI"

// Sizes (ADR-008, `embedded-ui-design`): an 8 px margin, 20 px between targets, the header pinned
#define SET_GAP_PX UI_GAP_PX
#define SET_HEADER_PORTRAIT_PX 92           // across the top; 92 so three 96 px rows fill the rest exactly
#define SET_HEADER_LANDSCAPE_PX 122         // down the left
#define SET_BACK_LANDSCAPE_PX 96            // landscape: Back's height in the column
#define SET_ROW_PORTRAIT_PX UI_ROW_PX              // portrait, three rows a screen (the owner's choice by hand, 2026-11-07)
#define SET_ROW_LANDSCAPE_PX UI_ACTION_PX
#define SET_ROW_PAD_PX 20                   // inside a row, left and right
#define SET_ROW_PAD_EDGE_PX 16              // beside an icon, a switch or a swatch at the row's edge (board 3.6)
#define SET_ROW_GAP_PX 12                   // between a row's icon, its words and its switch
#define SET_SWITCH_W_PX 60                  // leaves a toggle's label 148 px: two lines for most labels
#define SET_SWITCH_H_PX 34
#define SET_SWATCH_PX 44
#define SET_ROWS_MAX 24
#define SET_OPTIONS_MAX 32                  // a choice list's options: the level's 28 colours the longest
#define SET_PAGES_MAX 20
#define SET_STACK_MAX 5               // the hub, a root, a page, its page, a choice
#define SET_REFRESH_MS 500

typedef enum {
    ROW_LINK,
    ROW_CHOICE,
    ROW_COLOUR,
    ROW_TOGGLE,
    ROW_NUMBER,
    ROW_ACTION,
    ROW_RESET,
    ROW_STATUS,
    ROW_OPTION,     // one option on the choice list
} row_kind_t;

typedef struct row {
    row_kind_t kind;
    lv_obj_t * button;
    lv_obj_t * label;
    lv_obj_t * value_label;
    lv_obj_t * sw;
    lv_obj_t * swatch;
    const char * label_text;
    settings_text_fn value;
    void * ctx;
    settings_page_t * target;                   // ROW_LINK
    const char * const * options;               // ROW_CHOICE, ROW_COLOUR
    int count;
    lv_color_t (*colour)(int index);            // ROW_COLOUR
    int (*get_index)(void * ctx);
    void (*set_index)(int index, void * ctx);
    bool (*get_bool)(void * ctx);               // ROW_TOGGLE
    void (*set_bool)(bool on, void * ctx);
    settings_number_t number;                   // ROW_NUMBER
    int32_t (*get_number)(void * ctx);
    void (*set_number)(int32_t value, void * ctx);
    const char * question;                      // ROW_ACTION, ROW_RESET
    const char * confirm;
    bool destructive;
    const char * careful_question;              // a careful row (settings_row_careful)
    const char * careful_action;
    int32_t careful_default;
    bool careful_harm;                          // marked: a change can do harm, its question in red
    void (*action)(void * ctx);
    struct row * source;                        // ROW_OPTION: the choice row it belongs to
    int index;
    bool (*shown)(void);                        // NULL: always shown
} row_t;

struct settings_page {
    lv_obj_t * obj;
    lv_obj_t * header;
    lv_obj_t * back;
    lv_obj_t * status;
    lv_obj_t * title;
    lv_obj_t * list;        // rows
    lv_obj_t * body;        // or a page of its own content
    row_t * rows[SET_ROWS_MAX];
    int row_count;
    int32_t row_h;          // the locked grid, from the last layout
    int32_t list_h;
    int32_t scroll_y;       // where the list was when a page opened over it; Back returns there
};

static lv_obj_t * root = NULL;
static settings_page_t * pages[SET_PAGES_MAX];
static int page_count = 0;
static settings_page_t * stack[SET_STACK_MAX];
static int depth = 0;

static settings_page_t * choice_page = NULL;    // one list, rebuilt for each choice
HEAPS_CAPS_ATTR static row_t option_rows[SET_OPTIONS_MAX];

static ui_confirm_t * confirm = NULL;
static row_t * confirm_row = NULL;     // the row asking
static int32_t confirm_value = 0;      // a careful row's value, set if the answer is yes

static value_editor_t * editor = NULL;


static bool is_portrait(void) {
    return lv_obj_get_height(root) > lv_obj_get_width(root);
}


/*
----------------------------------------------------
Status: Wi-Fi and battery, on every page's header
----------------------------------------------------
*/

void settings_ui_format_status(char * buf, size_t size) {
    int32_t wifi_state = lv_subject_get_int(ui_wifi_state);
    int32_t level = lv_subject_get_int(ui_battery_level);

    const char * wifi = "";
    if (wifi_state == WIRELESS_STATE_CONNECTED) {
        wifi = LV_SYMBOL_WIFI "  ";
    }
    else if (wifi_state == WIRELESS_STATE_PROVISIONING) {
        wifi = LV_SYMBOL_SHUFFLE "  ";
    }

    if (level < 0) {
        snprintf(buf, size, "%s" LV_SYMBOL_WARNING, wifi);
    }
    else if (level > 100) {
        snprintf(buf, size, "%s" LV_SYMBOL_USB, wifi);
    }
    else {
        const char * battery = level < 10 ? LV_SYMBOL_BATTERY_EMPTY : level < 40 ? LV_SYMBOL_BATTERY_1 :
                               level < 70 ? LV_SYMBOL_BATTERY_2 : level < 90 ? LV_SYMBOL_BATTERY_3 :
                               LV_SYMBOL_BATTERY_FULL;
        snprintf(buf, size, "%s%s %ld%%", wifi, battery, (long) level);
    }
}


static void status_observer_cb(lv_observer_t * observer, lv_subject_t * subject) {
    char text[40];
    settings_ui_format_status(text, sizeof(text));
    for (int i = 0; i < page_count; i++) {
        lv_label_set_text(pages[i]->status, text);
    }
}


/*
----------------------------------------------------
Layout: the header pinned, the rows locked to a grid
----------------------------------------------------
*/

// The list's height comes from the screen's size and the margins, not from the list: this runs in LVGL's
// size-change event, inside a layout pass, where the list's own size is not updated yet (a nested layout update
// is ignored)
static int32_t row_height_for(int32_t list_height, bool portrait) {
    return display_locked_row_height(list_height, portrait ? SET_ROW_PORTRAIT_PX : SET_ROW_LANDSCAPE_PX, SET_GAP_PX);
}


// After the layout pass: the page showing back onto its grid, worked out from the grid itself: the scroll rounded
// to a row edge and kept within the last full screen. (LVGL's own snap update, run on a list that had been hidden,
// left the hub a row past its end.) Each page is realigned when it is shown
static void realign_lists_async(void * p) {
    if (depth == 0) {
        return;
    }
    settings_page_t * page = stack[depth - 1];
    int32_t shown = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(page->list); i++) {
        shown += !lv_obj_is_hidden(lv_obj_get_child(page->list, i));
    }
    int32_t pitch = page->row_h + SET_GAP_PX;
    int32_t content = shown > 0 ? shown * pitch - SET_GAP_PX : 0;
    int32_t max = content > page->list_h ? content - page->list_h : 0;
    int32_t y = pitch > 0 ? ((lv_obj_get_scroll_y(page->list) + pitch / 2) / pitch) * pitch : 0;
    y = y < 0 ? 0 : y > max ? max : y;
    lv_obj_update_layout(page->list);
    lv_obj_scroll_to_y(page->list, y, LV_ANIM_OFF);
}


static int32_t text_width(const char * text, size_t len, const lv_font_t * font) {
    char part[64];
    len = len < sizeof(part) - 1 ? len : sizeof(part) - 1;
    memcpy(part, text, len);
    part[len] = '\0';
    lv_point_t size;
    lv_text_get_size(&size, part, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}


// Whether every word of the text fits the width (a word wider than the label breaks in the middle)
static bool words_fit(const char * text, const lv_font_t * font, int32_t width) {
    const char * word = text;
    while (*word != '\0') {
        size_t len = strcspn(word, " ");
        if (text_width(word, len, font) > width) {
            return false;
        }
        word += len;
        word += strspn(word, " ");
    }
    return true;
}


// The title's size: the largest at which no word breaks. Portrait: 28 px on one line, else two lines of 24 px (two
// of 28 run into the status line); landscape's 122 px column: 24 px. 20 px when a word is wider still
static void fit_title(lv_obj_t * title, int32_t width, bool portrait) {
    const char * text = lv_label_get_text(title);
    const lv_font_t * font = &lv_font_montserrat_20;
    if (portrait && text_width(text, strlen(text), &lv_font_montserrat_28) <= width) {
        font = &lv_font_montserrat_28;
    }
    else if (words_fit(text, &lv_font_montserrat_24, width)) {
        font = &lv_font_montserrat_24;
    }
    lv_obj_set_style_text_font(title, font, LV_PART_MAIN);
}


static void fit_row_words(row_t * row);

static void layout_page(settings_page_t * page) {
    int32_t w = lv_obj_get_width(root);
    int32_t h = lv_obj_get_height(root);
    int32_t m = DISPLAY_MARGIN_PX;
    bool has_back = page->back != NULL;
    int32_t list_height;

    if (h > w) {
        // Portrait: the header across the top, Back on its left, status over the title on its right
        lv_obj_set_pos(page->header, m, m);
        lv_obj_set_size(page->header, w - 2 * m, SET_HEADER_PORTRAIT_PX);
        if (has_back) {
            lv_obj_set_pos(page->back, 0, 0);
            lv_obj_set_size(page->back, SET_HEADER_PORTRAIT_PX, SET_HEADER_PORTRAIT_PX);
        }
        // As board 3.6 draws it: the status ending 2 px in; one line of title at 52 px down, two lines (and a
        // choice list's title) at 44, their right edges 12 px in
        int32_t text_w = w - 2 * m - (has_back ? SET_HEADER_PORTRAIT_PX : 0) - 12;
        lv_obj_set_width(page->title, text_w);
        lv_obj_set_width(page->status, text_w);
        fit_title(page->title, text_w, page != choice_page);
        lv_obj_set_style_text_align(page->title, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_set_style_text_align(page->status, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_align(page->status, LV_ALIGN_TOP_RIGHT, -2, 6);
        bool one_line = lv_obj_get_style_text_font(page->title, LV_PART_MAIN) == &lv_font_montserrat_28;
        lv_obj_align(page->title, LV_ALIGN_TOP_RIGHT, -12, one_line ? 52 - m : 44 - m);

        // The rows run to the screen's right edge so the scroll bar sits in the margin
        int32_t top = m + SET_HEADER_PORTRAIT_PX + SET_GAP_PX;
        list_height = h - top - m;
        lv_obj_set_pos(page->list, m, top);
        lv_obj_set_size(page->list, w - m, list_height);
        lv_obj_set_style_pad_right(page->list, 2 * m, LV_PART_MAIN);       // rows 256 wide, as the boards draw them
        lv_obj_set_style_pad_right(page->list, 6, LV_PART_SCROLLBAR);      // the bar at 270 px
        lv_obj_set_pos(page->body, m, top);
        lv_obj_set_size(page->body, w - 2 * m, list_height);
    }
    else {
        // Landscape: a column on the left, Back at its top, status and title under it
        lv_obj_set_pos(page->header, m, m);
        lv_obj_set_size(page->header, SET_HEADER_LANDSCAPE_PX, h - 2 * m);
        if (has_back) {
            lv_obj_set_pos(page->back, 0, 0);
            lv_obj_set_size(page->back, SET_HEADER_LANDSCAPE_PX, SET_BACK_LANDSCAPE_PX);
        }
        int32_t below = has_back ? SET_BACK_LANDSCAPE_PX : 0;
        lv_obj_set_width(page->title, SET_HEADER_LANDSCAPE_PX);
        lv_obj_set_width(page->status, SET_HEADER_LANDSCAPE_PX);
        fit_title(page->title, SET_HEADER_LANDSCAPE_PX, false);
        lv_obj_set_style_text_align(page->title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_set_style_text_align(page->status, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_align(page->status, LV_ALIGN_TOP_RIGHT, -2, below + 8);      // board 3.6: status at 112, title at 140
        lv_obj_align(page->title, LV_ALIGN_TOP_MID, 0, below + 36);

        int32_t left = m + SET_HEADER_LANDSCAPE_PX + SET_GAP_PX;
        list_height = h - 2 * m;
        lv_obj_set_pos(page->list, left, m);
        lv_obj_set_size(page->list, w - left, list_height);
        lv_obj_set_style_pad_right(page->list, 12, LV_PART_MAIN);          // rows 294 wide, as the boards draw them
        lv_obj_set_style_pad_right(page->list, 2, LV_PART_SCROLLBAR);      // the bar at 450 px
        lv_obj_set_pos(page->body, left, m);
        lv_obj_set_size(page->body, w - left - m, list_height);
    }

    int32_t row_h = row_height_for(list_height, h > w);
    uint32_t children = lv_obj_get_child_count(page->list);
    for (uint32_t i = 0; i < children; i++) {
        lv_obj_set_height(lv_obj_get_child(page->list, i), row_h);
    }
    // Their words for the new height; a new width refits them again once laid out (fit_row_words)
    for (int i = 0; i < page->row_count; i++) {
        if (page->rows[i]->kind != ROW_STATUS) {
            fit_row_words(page->rows[i]);
        }
    }
    display_locked_list_snap(page->list, (list_height + SET_GAP_PX) / (row_h + SET_GAP_PX));
    page->row_h = row_h;
    page->list_h = list_height;
}


static void layout_all(void) {
    for (int i = 0; i < page_count; i++) {
        layout_page(pages[i]);
    }
    ui_confirm_set_rotation(confirm, is_portrait());
    value_editor_set_rotation(editor, is_portrait() ? LV_DISPLAY_ROTATION_0 : LV_DISPLAY_ROTATION_90);
    lv_async_call(realign_lists_async, NULL);
}


static void root_size_changed_cb(lv_event_t * e) {
    layout_all();
}


void settings_page_relayout(settings_page_t * page) {
    layout_page(page);
    lv_async_call(realign_lists_async, NULL);
}


/*
----------------------------------------------------
Rows
----------------------------------------------------
*/

static bool set_label_if_changed(lv_obj_t * label, const char * text) {
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
        return true;
    }
    return false;
}


// A row's words keep out of the band a skin's trim may take along the button's top and bottom, the same in every
// skin (ADR-028): the label at the largest of 24, 20 and 18 px at which it and its value fit between the bands (18
// when none does). Run when the row's width or its value changes
static void fit_row_words(row_t * row) {
    lv_obj_t * column = lv_obj_get_parent(row->label);
    const int32_t width = lv_obj_get_content_width(column);
    // The height the row is set to: its laid-out height lags a rotation, when the width has already changed
    const int32_t room = lv_obj_get_style_height(row->button, LV_PART_MAIN) - 2 * UI_TRIM_INSET_PX;
    if (width <= 0 || room <= 0) {
        return;
    }
    lv_point_t size;
    int32_t value_height = 0;
    if (row->value_label != NULL && !lv_obj_is_hidden(row->value_label)) {
        lv_text_get_size(&size, lv_label_get_text(row->value_label), &lv_font_montserrat_18, 0, 0, width,
                         LV_TEXT_FLAG_NONE);
        value_height = lv_obj_get_style_pad_row(column, LV_PART_MAIN) + size.y;
    }
    static const lv_font_t * const sizes[] = {&lv_font_montserrat_24, &lv_font_montserrat_20, &lv_font_montserrat_18};
    const lv_font_t * font = sizes[2];
    for (int i = 0; i < 2; i++) {
        lv_text_get_size(&size, lv_label_get_text(row->label), sizes[i], 0, 0, width, LV_TEXT_FLAG_NONE);
        if (size.y + value_height <= room) {
            font = sizes[i];
            break;
        }
    }
    if (lv_obj_get_style_text_font(row->label, LV_PART_MAIN) != font) {
        lv_obj_set_style_text_font(row->label, font, LV_PART_MAIN);
    }
}


static void row_words_size_cb(lv_event_t * e) {
    fit_row_words(lv_event_get_user_data(e));
}


static void refresh_row(row_t * row) {
    char text[96] = "";
    switch (row->kind) {
    case ROW_LINK:
    case ROW_ACTION:
    case ROW_STATUS:
        if (row->value != NULL) {
            row->value(text, sizeof(text), row->ctx);
        }
        break;
    case ROW_CHOICE:
    case ROW_COLOUR: {
        int index = row->get_index(row->ctx);
        bool known = index >= 0 && index < row->count;
        snprintf(text, sizeof(text), "%s", known ? row->options[index] : "");
        if (row->kind == ROW_COLOUR && known) {
            lv_obj_set_style_bg_color(row->swatch, row->colour(index), LV_PART_MAIN);
        }
        break;
    }
    case ROW_TOGGLE:
        if (row->get_bool(row->ctx)) {
            lv_obj_add_state(row->sw, LV_STATE_CHECKED);
        }
        else {
            lv_obj_remove_state(row->sw, LV_STATE_CHECKED);
        }
        break;
    case ROW_NUMBER:
        row->number.format_value(text, sizeof(text), row->get_number(row->ctx));
        break;
    default:
        break;
    }

    lv_obj_t * target = row->kind == ROW_STATUS ? row->label : row->value_label;
    if (target != NULL) {
        const bool changed = set_label_if_changed(target, text);
        if (row->kind != ROW_STATUS) {
            if (text[0] == '\0') {
                lv_obj_set_hidden(target, true);
            }
            else {
                lv_obj_set_hidden(target, false);
            }
            if (changed) {
                fit_row_words(row);
            }
        }
    }
}


// The rows shown in the present state (settings_row_shown_when); true when one came or went
static bool apply_shown(settings_page_t * page) {
    bool changed = false;
    for (int i = 0; i < page->row_count; i++) {
        row_t * row = page->rows[i];
        if (row->shown == NULL) {
            continue;
        }
        bool want = row->shown();
        if (want == lv_obj_is_hidden(row->button)) {
            if (want) {
                lv_obj_set_hidden(row->button, false);
            }
            else {
                lv_obj_set_hidden(row->button, true);
            }
            changed = true;
        }
    }
    return changed;
}


// The page's rows and values; true when a row came or went (the caller lays the page out again)
static bool refresh_page(settings_page_t * page) {
    bool changed = apply_shown(page);
    for (int i = 0; i < page->row_count; i++) {
        refresh_row(page->rows[i]);
    }
    return changed;
}


// The page showing: its live values (status, battery, a search), and its rows laid out again when one came or went
static void refresh_top(void) {
    if (depth > 0 && refresh_page(stack[depth - 1])) {
        settings_page_relayout(stack[depth - 1]);
    }
}


// Only while Settings is the tile on screen: a tile scrolled away is not hidden, and a page's rows may keep a sensor
// reporting while they are read (the Compass page)
static void refresh_timer_cb(lv_timer_t * timer) {
    if (!lv_obj_is_hidden(root) && lv_tileview_get_tile_active(main_tileview) == lv_obj_get_parent(root)) {
        refresh_top();
    }
}


static void show_top(void) {
    for (int i = 0; i < page_count; i++) {
        if (pages[i] == stack[depth - 1]) {
            lv_obj_set_hidden(pages[i]->obj, false);
        }
        else {
            lv_obj_set_hidden(pages[i]->obj, true);
        }
    }
    settings_page_t * top = stack[depth - 1];
    refresh_page(top);
    settings_page_relayout(top);
}


void settings_ui_open(settings_page_t * page) {
    if (depth > 0) {
        stack[depth - 1]->scroll_y = lv_obj_get_scroll_y(stack[depth - 1]->list);
    }
    if (depth < SET_STACK_MAX) {
        stack[depth++] = page;
    }
    lv_obj_scroll_to_y(page->list, 0, LV_ANIM_OFF);
    show_top();
}


static void go_back(void) {
    if (depth > 1) {
        depth--;
    }
    settings_page_t * page = stack[depth - 1];
    lv_obj_scroll_to_y(page->list, page->scroll_y, LV_ANIM_OFF);
    show_top();
}


static void back_clicked_cb(lv_event_t * e) {
    go_back();
}


static void open_choice(row_t * source);
static void open_confirm(row_t * row);
static void change_value(row_t * row, int32_t value);


static void number_editor_closed(int32_t value, void * ctx) {
    row_t * row = (row_t *) ctx;
    if (value != row->get_number(row->ctx)) {
        change_value(row, value);           // stores it, or asks first
    }
    refresh_row(row);
}


static void format_step_default(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld", direction < 0 ? '-' : '+', (long) step);
}


static void open_number(row_t * row) {
    value_editor_params_t params = {
        .title = row->label_text,
        .value = row->get_number(row->ctx),
        .min = row->number.min,
        .max = row->number.max,
        .step = row->number.step,
        .fast_steps = row->number.fast_steps > 0 ? row->number.fast_steps : 1,
        .format_value = row->number.format_value,
        .format_step = row->number.format_step != NULL ? row->number.format_step : format_step_default,
        .closed = number_editor_closed,
        .ctx = row,
    };
    value_editor_open(editor, &params);
}


static void row_clicked_cb(lv_event_t * e) {
    row_t * row = (row_t *) lv_event_get_user_data(e);
    switch (row->kind) {
    case ROW_LINK:
        if (row->target != NULL) {
            settings_ui_open(row->target);
        }
        break;
    case ROW_CHOICE:
    case ROW_COLOUR:
        open_choice(row);
        break;
    case ROW_TOGGLE:
        change_value(row, !row->get_bool(row->ctx));            // stores it, or asks first
        break;
    case ROW_NUMBER:
        open_number(row);
        break;
    case ROW_ACTION:
        if (row->question != NULL) {
            open_confirm(row);
        }
        else {
            row->action(row->ctx);
            refresh_row(row);
        }
        break;
    case ROW_RESET:
        open_confirm(row);
        break;
    case ROW_OPTION:
        // Back to the page, which shows the value; store only a change (or ask first, over the page)
        go_back();
        if (row->index != row->source->get_index(row->source->ctx)) {
            change_value(row->source, row->index);
        }
        break;
    case ROW_STATUS:
        break;
    }
}


static lv_obj_t * create_swatch(lv_obj_t * parent) {
    lv_obj_t * swatch = lv_obj_create(parent);
    lv_obj_remove_style_all(swatch);
    lv_obj_set_clickable(swatch, false);
    lv_obj_set_scrollable(swatch, false);
    lv_obj_set_size(swatch, SET_SWATCH_PX, SET_SWATCH_PX);
    lv_obj_set_style_radius(swatch, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(swatch, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(swatch, UI_COLOUR_CAPTION, LV_PART_MAIN);
    return swatch;
}


// A row: the whole row is the target; its label, and its value under it in orange
static row_t * add_row(settings_page_t * page, row_t * row, const char * symbol, const char * label) {
    if (row->kind == ROW_STATUS) {
        // Text to read: no panel, so it does not look like a button
        row->button = lv_obj_create(page->list);
        lv_obj_remove_style_all(row->button);
        lv_obj_set_clickable(row->button, false);
        lv_obj_set_scrollable(row->button, false);
        lv_obj_set_width(row->button, lv_pct(100));
        lv_obj_set_style_pad_hor(row->button, SET_ROW_PAD_PX, LV_PART_MAIN);  // in line with the row labels
        lv_obj_set_flex_flow(row->button, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row->button, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        row->label = ui_label_create(row->button, &lv_font_montserrat_18);     // the boards' 19 px on 22 px lines
        lv_obj_set_style_text_line_space(row->label, 2, LV_PART_MAIN);
        lv_obj_set_flex_grow(row->label, 1);
        lv_label_set_long_mode(row->label, LV_LABEL_LONG_MODE_WRAP);
        lv_label_set_text(row->label, "");
        if (page->row_count < SET_ROWS_MAX) {
            page->rows[page->row_count++] = row;
        }
        return row;
    }

    row->button = ui_button_create(page->list, UI_LOOK_NEUTRAL);
    lv_obj_set_scroll_on_focus(row->button, false);   // the list's position is the grid's
    lv_obj_set_width(row->button, lv_pct(100));
    lv_obj_set_style_pad_hor(row->button, SET_ROW_PAD_PX, LV_PART_MAIN);
    lv_obj_set_flex_flow(row->button, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row->button, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row->button, SET_ROW_GAP_PX, LV_PART_MAIN);
    lv_obj_add_event_cb(row->button, row_clicked_cb, LV_EVENT_SHORT_CLICKED, row);

    if (symbol != NULL) {
        lv_obj_set_style_pad_left(row->button, SET_ROW_PAD_EDGE_PX, LV_PART_MAIN);
        lv_obj_t * icon = ui_label_create(row->button, &lv_font_montserrat_20);      // the boards' 20 px icon
        lv_obj_set_style_text_color(icon, UI_COLOUR_ACCENT, LV_PART_MAIN);
        lv_label_set_text(icon, symbol);
    }

    lv_obj_t * column = lv_obj_create(row->button);
    lv_obj_remove_style_all(column);
    lv_obj_set_clickable(column, false);
    lv_obj_set_scrollable(column, false);
    lv_obj_set_flex_grow(column, 1);
    lv_obj_set_height(column, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(column, 4, LV_PART_MAIN);

    row->label = ui_label_create(column, &lv_font_montserrat_24);
    lv_obj_set_width(row->label, lv_pct(100));
    lv_label_set_long_mode(row->label, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(row->label, label);
    row->label_text = label;
    lv_obj_add_event_cb(column, row_words_size_cb, LV_EVENT_SIZE_CHANGED, row);

    // A toggle's switch shows its state (its knob's side and colour), so its label gets the row's two lines
    if (row->kind != ROW_RESET && row->kind != ROW_OPTION && row->kind != ROW_TOGGLE) {
        row->value_label = ui_label_create(column, &lv_font_montserrat_18);     // the boards' 18 px value
        lv_obj_set_width(row->value_label, lv_pct(100));
        lv_label_set_long_mode(row->value_label, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_color(row->value_label, UI_COLOUR_ACCENT, LV_PART_MAIN);
    }

    if (page != choice_page && page->row_count < SET_ROWS_MAX) {
        page->rows[page->row_count++] = row;
    }
    return row;
}


static row_t * new_row(row_kind_t kind) {
    row_t * row = heap_caps_calloc(1, sizeof(row_t), HEAPS_CAPS_ALLOC_DEFAULT_FLAGS);
    if (row != NULL) {
        row->kind = kind;
    }
    return row;
}


void settings_row_link(settings_page_t * page, const char * symbol, const char * label, settings_text_fn value,
                       void * ctx, settings_page_t * target) {
    row_t * row = new_row(ROW_LINK);
    if (row == NULL) {
        return;
    }
    row->value = value;
    row->ctx = ctx;
    row->target = target;
    add_row(page, row, symbol, label);
}


void settings_row_choice(settings_page_t * page, const char * label, const char * const * options, int count,
                         int (*get)(void * ctx), void (*set)(int index, void * ctx), void * ctx) {
    row_t * row = new_row(ROW_CHOICE);
    if (row == NULL) {
        return;
    }
    row->options = options;
    row->count = count;
    row->get_index = get;
    row->set_index = set;
    row->ctx = ctx;
    add_row(page, row, NULL, label);
}


void settings_row_colour(settings_page_t * page, const char * label, const char * const * names, int count,
                         lv_color_t (*colour)(int index), int (*get)(void * ctx), void (*set)(int index, void * ctx),
                         void * ctx) {
    row_t * row = new_row(ROW_COLOUR);
    if (row == NULL) {
        return;
    }
    row->options = names;
    row->count = count;
    row->colour = colour;
    row->get_index = get;
    row->set_index = set;
    row->ctx = ctx;
    add_row(page, row, NULL, label);
    row->swatch = create_swatch(row->button);
}


void settings_row_toggle(settings_page_t * page, const char * label, bool (*get)(void * ctx),
                         void (*set)(bool on, void * ctx), void * ctx) {
    row_t * row = new_row(ROW_TOGGLE);
    if (row == NULL) {
        return;
    }
    row->get_bool = get;
    row->set_bool = set;
    row->ctx = ctx;
    add_row(page, row, NULL, label);

    // The switch only shows the state: the row takes the tap
    lv_obj_set_style_pad_right(row->button, SET_ROW_PAD_EDGE_PX, LV_PART_MAIN);
    row->sw = lv_switch_create(row->button);
    lv_obj_set_clickable(row->sw, false);
    lv_obj_set_size(row->sw, SET_SWITCH_W_PX, SET_SWITCH_H_PX);
    lv_obj_set_style_bg_color(row->sw, UI_COLOUR_SWITCH_OFF, LV_PART_MAIN);
    lv_obj_set_style_bg_color(row->sw, UI_COLOUR_ACCENT, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(row->sw, UI_COLOUR_TEXT, LV_PART_KNOB);
}


void settings_row_number(settings_page_t * page, const char * label, const settings_number_t * number,
                         int32_t (*get)(void * ctx), void (*set)(int32_t value, void * ctx), void * ctx) {
    row_t * row = new_row(ROW_NUMBER);
    if (row == NULL) {
        return;
    }
    row->number = *number;
    row->get_number = get;
    row->set_number = set;
    row->ctx = ctx;
    add_row(page, row, NULL, label);
}


lv_obj_t * settings_row_action(settings_page_t * page, const char * symbol, const char * label,
                               settings_text_fn value, void * ctx, void (*action)(void * ctx),
                               const char * question, const char * confirm, bool destructive) {
    row_t * row = new_row(ROW_ACTION);
    if (row == NULL) {
        return NULL;
    }
    row->value = value;
    row->ctx = ctx;
    row->action = action;
    row->question = question;
    row->confirm = confirm;
    row->destructive = destructive;
    add_row(page, row, symbol, label);
    if (destructive) {
        ui_button_set_look(row->button, UI_LOOK_DANGER);
    }
    return row->button;
}


void settings_row_reset(settings_page_t * page, const char * label, const char * question,
                        void (*reset)(void * ctx), void * ctx) {
    row_t * row = new_row(ROW_RESET);
    if (row == NULL) {
        return;
    }
    row->question = question;
    row->confirm = "Reset";
    row->destructive = true;
    row->action = reset;
    row->ctx = ctx;
    add_row(page, row, NULL, label);
    ui_button_set_look(row->button, UI_LOOK_DANGER);
}


void settings_row_status(settings_page_t * page, settings_text_fn text, void * ctx) {
    row_t * row = new_row(ROW_STATUS);
    if (row == NULL) {
        return;
    }
    row->value = text;
    row->ctx = ctx;
    add_row(page, row, NULL, NULL);
}


void settings_row_highlight(settings_page_t * page) {
    if (page->row_count == 0) {
        return;
    }
    row_t * row = page->rows[page->row_count - 1];
    ui_button_set_look(row->button, UI_LOOK_ACTION);
    if (row->value_label != NULL) {
        lv_obj_set_style_text_color(row->value_label, UI_COLOUR_ACTION_INK, LV_PART_MAIN);
    }
    uint32_t children = lv_obj_get_child_count(row->button);        // the icon
    for (uint32_t i = 0; i < children; i++) {
        lv_obj_set_style_text_color(lv_obj_get_child(row->button, i), UI_COLOUR_ACTION_INK, LV_PART_MAIN);
    }
}


void settings_row_shown_when(settings_page_t * page, bool (*shown)(void)) {
    if (page->row_count == 0) {
        return;
    }
    row_t * row = page->rows[page->row_count - 1];
    row->shown = shown;
    if (!shown()) {
        lv_obj_set_hidden(row->button, true);
    }
}


void settings_row_asks(settings_page_t * page, const char * question, const char * action) {
    if (page->row_count == 0) {
        return;
    }
    row_t * row = page->rows[page->row_count - 1];
    row->careful_question = question;
    row->careful_action = action;
    row->careful_default = INT32_MIN;   // no value is exempt
    row->careful_harm = false;
}


void settings_row_careful(settings_page_t * page, const char * question, const char * action, int32_t default_value) {
    if (page->row_count == 0) {
        return;
    }
    row_t * row = page->rows[page->row_count - 1];
    row->careful_question = question;
    row->careful_action = action;
    row->careful_default = default_value;
    row->careful_harm = true;
    lv_obj_set_style_pad_left(row->button, SET_ROW_PAD_EDGE_PX, LV_PART_MAIN);
    lv_obj_t * mark = ui_label_create(row->button, &lv_font_montserrat_20);      // as a row's icon
    lv_obj_set_style_text_color(mark, UI_COLOUR_WARN, LV_PART_MAIN);
    lv_label_set_text(mark, LV_SYMBOL_WARNING);
    lv_obj_move_to_index(mark, 0);      // before the label, where a row's icon goes
}


void settings_page_clear(settings_page_t * page) {
    lv_obj_clean(page->list);
    for (int i = 0; i < page->row_count; i++) {
        heap_caps_free(page->rows[i]);
        page->rows[i] = NULL;
    }
    page->row_count = 0;
}


/*
----------------------------------------------------
The choice list and the confirmation
----------------------------------------------------
*/

// A full-screen list of the options, titled with the setting; the current one ticked, in orange
static void open_choice(row_t * source) {
    lv_obj_clean(choice_page->list);
    lv_label_set_text(choice_page->title, source->label_text);
    int current = source->get_index(source->ctx);
    int count = source->count < SET_OPTIONS_MAX ? source->count : SET_OPTIONS_MAX;
    for (int i = 0; i < count; i++) {
        row_t * row = &option_rows[i];
        memset(row, 0, sizeof(*row));
        row->kind = ROW_OPTION;
        row->source = source;
        row->index = i;
        add_row(choice_page, row, i == current ? LV_SYMBOL_OK : NULL, source->options[i]);
        if (i == current) {
            lv_obj_add_state(row->button, LV_STATE_CHECKED);
            lv_obj_set_style_text_color(lv_obj_get_child(row->button, 0), UI_COLOUR_ACTION_INK, LV_PART_MAIN);  // the tick
        }
        if (source->kind == ROW_COLOUR) {
            lv_obj_set_style_bg_color(create_swatch(row->button), source->colour(i), LV_PART_MAIN);
        }
    }
    // Open at the current option's screen
    settings_ui_open(choice_page);
    if (current > 0 && current < count) {
        lv_obj_update_layout(choice_page->list);
        lv_obj_scroll_to_view(option_rows[current].button, LV_ANIM_OFF);
        lv_async_call(realign_lists_async, NULL);
    }
}


static void close_confirm(void) {
    ui_confirm_close(confirm);
    confirm_row = NULL;
}


static void set_value(row_t * row, int32_t value) {
    switch (row->kind) {
    case ROW_CHOICE:
    case ROW_COLOUR:
        row->set_index((int) value, row->ctx);
        break;
    case ROW_TOGGLE:
        row->set_bool(value != 0, row->ctx);
        break;
    case ROW_NUMBER:
        row->set_number(value, row->ctx);
        break;
    default:
        break;
    }
}


static void confirm_answered(bool confirmed, void * ctx) {
    row_t * row = confirm_row;
    confirm_row = NULL;
    if (row == NULL) {
        return;
    }
    if (confirmed) {
        if (row->kind == ROW_ACTION || row->kind == ROW_RESET) {
            row->action(row->ctx);      // a reset stores the defaults
        }
        else {
            set_value(row, confirm_value);
        }
    }
    refresh_top();      // Cancel shows the value kept; rows that follow the setting come or go
}


static void open_confirm(row_t * row) {
    confirm_row = row;
    ui_confirm_open(confirm, row->question, row->confirm != NULL ? row->confirm : "OK",
                    row->destructive ? UI_LOOK_DANGER : UI_LOOK_ACTION, confirm_answered, NULL);
}


// The question with the value asked about in place of its "%s"
static void careful_question(char * buf, size_t size, const row_t * row, int32_t value) {
    char text[48] = "";
    switch (row->kind) {
    case ROW_CHOICE:
    case ROW_COLOUR:
        snprintf(text, sizeof(text), "%s", value >= 0 && value < row->count ? row->options[value] : "");
        break;
    case ROW_TOGGLE:
        snprintf(text, sizeof(text), "%s", value != 0 ? "on" : "off");
        break;
    case ROW_NUMBER:
        row->number.format_value(text, sizeof(text), value);
        break;
    default:
        break;
    }
    const char * question = row->careful_question;
    const char * mark = strstr(question, "%s");
    if (mark == NULL) {
        snprintf(buf, size, "%s", question);
    }
    else {
        snprintf(buf, size, "%.*s%s%s", (int) (mark - question), question, text, mark + 2);
    }
}


// A change from a row: stored at once, unless the row is careful and the change is not back to its default
static void change_value(row_t * row, int32_t value) {
    if (row->careful_question == NULL || value == row->careful_default) {
        set_value(row, value);
        refresh_top();      // rows that follow the setting come or go
        return;
    }
    char question[160];
    careful_question(question, sizeof(question), row, value);
    confirm_row = row;
    confirm_value = value;
    ui_confirm_open(confirm, question, row->careful_action, row->careful_harm ? UI_LOOK_DANGER : UI_LOOK_ACTION,
                    confirm_answered, NULL);
}


/*
----------------------------------------------------
Pages
----------------------------------------------------
*/

static settings_page_t * page_create(const char * title, bool with_back) {
    if (page_count >= SET_PAGES_MAX) {
        ESP_LOGE(TAG, "too many pages");
        return NULL;
    }
    settings_page_t * page = heap_caps_calloc(1, sizeof(settings_page_t), HEAPS_CAPS_ALLOC_DEFAULT_FLAGS);
    if (page == NULL) {
        return NULL;
    }

    page->obj = lv_obj_create(root);
    lv_obj_remove_style_all(page->obj);
    lv_obj_set_size(page->obj, lv_pct(100), lv_pct(100));
    lv_obj_set_scrollable(page->obj, false);
    lv_obj_set_hidden(page->obj, true);

    page->header = lv_obj_create(page->obj);
    lv_obj_remove_style_all(page->header);
    lv_obj_set_scrollable(page->header, false);
    lv_obj_set_clickable(page->header, false);

    if (with_back) {
        page->back = ui_button_create(page->header, UI_LOOK_NEUTRAL);
        lv_obj_t * arrow = ui_label_create(page->back, &lv_font_montserrat_40);
        lv_obj_set_style_text_color(arrow, UI_COLOUR_ACCENT, LV_PART_MAIN);
        lv_label_set_text(arrow, LV_SYMBOL_LEFT);
        lv_obj_add_event_cb(page->back, back_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);
    }

    page->status = ui_label_create(page->header, &lv_font_montserrat_18);   // the boards' 17 px, in white
    char status[40];
    settings_ui_format_status(status, sizeof(status));
    lv_label_set_text(page->status, status);

    page->title = ui_label_create(page->header, &lv_font_montserrat_28);
    lv_obj_set_style_text_color(page->title, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_label_set_long_mode(page->title, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(page->title, title);

    // The rows: a column that snaps to row edges; the scroll bar in the right margin shows there is more
    page->list = lv_obj_create(page->obj);
    lv_obj_remove_style_all(page->list);
    lv_obj_set_style_pad_row(page->list, SET_GAP_PX, LV_PART_MAIN);
    lv_obj_set_flex_flow(page->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(page->list, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(page->list, LV_SCROLL_SNAP_START);
    lv_obj_set_scrollbar_mode(page->list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(page->list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(page->list, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(page->list, UI_COLOUR_SCROLLBAR, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(page->list, LV_OPA_COVER, LV_PART_SCROLLBAR);

    page->body = lv_obj_create(page->obj);
    lv_obj_remove_style_all(page->body);
    lv_obj_set_scrollable(page->body, false);
    lv_obj_set_hidden(page->body, true);

    pages[page_count++] = page;
    return page;
}


settings_page_t * settings_page_create(const char * title) {
    return page_create(title, true);
}


lv_obj_t * settings_page_body(settings_page_t * page) {
    lv_obj_set_hidden(page->list, true);
    lv_obj_set_hidden(page->body, false);
    return page->body;
}


void settings_page_rows(settings_page_t * page) {
    lv_obj_set_hidden(page->list, false);
    lv_obj_set_hidden(page->body, true);
}


settings_page_t * settings_ui_create(lv_obj_t * tile) {
    root = lv_obj_create(tile);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(root, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_scrollable(root, false);

    settings_page_t * hub = page_create("Settings", false);
    choice_page = page_create("", true);
    confirm = ui_confirm_create(root);
    editor = value_editor_create(root);

    lv_subject_add_observer_obj(ui_wifi_state, status_observer_cb, root, NULL);
    lv_subject_add_observer_obj(ui_battery_level, status_observer_cb, root, NULL);
    lv_obj_add_event_cb(root, root_size_changed_cb, LV_EVENT_SIZE_CHANGED, NULL);
    lv_timer_create(refresh_timer_cb, SET_REFRESH_MS, NULL);

    stack[0] = hub;
    depth = 1;
    return hub;
}


void settings_ui_start(void) {
    layout_all();
    show_top();
}


bool settings_ui_is_open(settings_page_t * page) {
    for (int i = 0; i < depth; i++) {
        if (stack[i] == page) {
            return true;
        }
    }
    return false;
}


bool settings_ui_in_view(void) {
    return root != NULL && lv_obj_is_visible(root);
}


void settings_ui_ask(const char * question, const char * action, const char * cancel, ui_look_t look,
                     void (*answered)(bool confirmed, void * ctx), void * ctx) {
    ui_confirm_open(confirm, question, action, look, answered, ctx);
    ui_confirm_set_cancel(confirm, cancel);
}


void settings_ui_ask_end(void) {
    if (ui_confirm_is_open(confirm)) {
        ui_confirm_close(confirm);
    }
}


bool settings_ui_is_top(settings_page_t * page) {
    return depth > 0 && stack[depth - 1] == page;
}


/*
----------------------------------------------------
Test hooks (remote control): look without touching, change nothing
----------------------------------------------------
*/

void settings_ui_test_home(void) {
    close_confirm();
    if (value_editor_is_open(editor)) {
        value_editor_cancel(editor);
    }
    depth = 1;
    show_top();
}


bool settings_ui_test_open(const char * title) {
    for (int i = 0; i < page_count; i++) {
        if (pages[i] != choice_page && strcasecmp(lv_label_get_text(pages[i]->title), title) == 0) {
            settings_ui_open(pages[i]);
            return true;
        }
    }
    return false;
}


bool settings_ui_test_row(int index) {
    settings_page_t * page = stack[depth - 1];
    if (index < 0 || index >= page->row_count) {
        return false;
    }
    row_t * row = page->rows[index];
    if (lv_obj_is_hidden(row->button)) {
        return false;       // not on screen
    }
    switch (row->kind) {
    case ROW_LINK:
        if (row->target == NULL) {
            return false;
        }
        settings_ui_open(row->target);
        return true;
    case ROW_CHOICE:
    case ROW_COLOUR:
        open_choice(row);
        return true;
    case ROW_NUMBER:
        open_number(row);
        return true;
    case ROW_ACTION:
        if (row->question == NULL) {
            return false;   // it would act at once
        }
        open_confirm(row);
        return true;
    case ROW_RESET:
        open_confirm(row);
        return true;
    default:
        return false;       // a toggle would change its setting; a status line does nothing
    }
}


void settings_ui_test_back(void) {
    if (ui_confirm_is_open(confirm)) {
        close_confirm();
    }
    else if (value_editor_is_open(editor)) {
        value_editor_cancel(editor);
    }
    else {
        go_back();
    }
}


void settings_ui_test_scroll(int index) {
    settings_page_t * page = stack[depth - 1];
    lv_obj_scroll_to_y(page->list, index * (page->row_h + SET_GAP_PX), LV_ANIM_OFF);
    lv_async_call(realign_lists_async, NULL);
}


const char * settings_ui_test_title(void) {
    if (ui_confirm_is_open(confirm)) {
        return "confirm";
    }
    if (value_editor_is_open(editor)) {
        return "editor";
    }
    return lv_label_get_text(stack[depth - 1]->title);
}
