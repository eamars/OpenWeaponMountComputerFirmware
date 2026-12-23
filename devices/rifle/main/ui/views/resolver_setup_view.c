#include "resolver_view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"

#include "app_cfg.h"
#include "ballistics.h"
#include "display_shape.h"
#include "kestrel_service.h"
#include "main_tileview.h"
#include "settings_ui.h"
#include "system_config.h"
#include "ui_bridge.h"
#include "value_editor.h"
#include "ui_confirm.h"
#include "ui_theme.h"

// The resolver's set-up, two tiles in the row left of the level (ADR-027 boards 27.1, 27.4, 27.5). Each is a page as
// Settings' are, its title in the header with the Wi-Fi and battery status, and no Back: a sideways swipe leaves it.
// - Rifles: the rifles kept on the unit, the one in use outlined in white with a tick, each with its velocity and
//   zero; then Fetch gun data, the action that opens the ways to add one (board 27.4): the Kestrel 5700, saying what it
//   needs as the unit is set up, and how the read goes; a rifle read ends on "Read and in use". A rifle opens its
//   page: In use or Use this rifle, its numbers as received, Delete this rifle.
// - Weather: Update (Kestrel or Hand), Read now, the values, Pressure given as, and the density altitude worked out.
// Rows are locked to the grid (96 px in portrait, 122 px in landscape); a row is shown only while it does something.

#define SETUP_GAP_PX UI_GAP_PX
#define SETUP_ROW_PORTRAIT_PX UI_ROW_PX
#define SETUP_ROW_LANDSCAPE_PX UI_ACTION_PX
#define SETUP_ROW_INSET_PX 16
#define SETUP_HEADER_PORTRAIT_PX 92     // Back and the title across the top, as the settings pages
#define SETUP_SIDE_LANDSCAPE_PX UI_ACTION_PX    // Back and the title in a column on the left
#define SETUP_TITLE_LANDSCAPE_Y 132     // the title's top in landscape, under Back's place (board 27.1)
#define SETUP_OUTLINE_PX 3              // the rifle in use's white outline, as the target card's current target
#define SETUP_INFO_LINE_PX 40           // a line of a rifle's numbers
#define SETUP_REFRESH_MS 300
#define SOURCE_INSET_PX (SETUP_ROW_INSET_PX + 4)    // a source's words from its button's edges (board 27.4)

#define TAG "ResolverSetup"

typedef enum {
    W_UPDATE,
    W_READ_NOW,
    W_TEMPERATURE,
    W_PRESSURE_GIVEN,
    W_STATION,
    W_ALTITUDE,
    W_SEA_LEVEL,
    W_HUMIDITY,
    W_LATITUDE,
    W_DENSITY,
    W_COUNT,
} weather_row_t;

// The rifles list: the kept rifles, "No rifles yet" when there are none, and Fetch gun data
#define RIFLE_ROW_NONE BALLISTICS_RIFLE_MAX
#define RIFLE_ROW_FETCH (BALLISTICS_RIFLE_MAX + 1)
#define RIFLE_ROW_COUNT (BALLISTICS_RIFLE_MAX + 2)

// The ways to fetch gun data, on the Fetch page
typedef enum {
    SOURCE_KESTREL_5700,
    SOURCE_KESTREL_APP,     // ADR-027 step 5
    SOURCE_COUNT,
} source_t;

// A rifle's numbers on its page
typedef enum {
    INFO_VELOCITY,
    INFO_ZERO,
    INFO_SIGHT,
    INFO_TWIST,
    INFO_DRAG,
    INFO_BULLET,
    INFO_FROM,
    INFO_COUNT,
} info_line_t;

// A page on a tile: its header (Back, when it has one; the status; the title) and its list
typedef struct {
    lv_obj_t * root;
    lv_obj_t * back;
    lv_obj_t * status;
    lv_obj_t * title;
    lv_obj_t * list;
    lv_obj_t ** rows;           // locked to the grid; NULL for a page that scrolls freely
    int count;
} page_t;

// A full-screen choice of two (embedded-ui-design rule 4): the current one marked
typedef void (*choice_cb_t)(int index);

static bool portrait = false;

// The Weather tile
static lv_obj_t * weather_tile = NULL;
static value_editor_t * weather_editor = NULL;
static lv_timer_t * weather_timer = NULL;
HEAPS_CAPS_ATTR static page_t weather_page;
HEAPS_CAPS_ATTR static lv_obj_t * weather_rows[W_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * weather_values[W_COUNT];
static uint32_t weather_shown_visible = UINT32_MAX;
static uint32_t weather_shown_change = UINT32_MAX;
static uint32_t weather_shown_kestrel = UINT32_MAX;
static int32_t weather_shown_age_min = INT32_MIN;

// The choice screen, on the Weather tile
HEAPS_CAPS_ATTR static page_t choice_page;      // a page as the others: Back, the status, the title, two rows
HEAPS_CAPS_ATTR static lv_obj_t * choice_buttons[2];
HEAPS_CAPS_ATTR static lv_obj_t * choice_labels[2];
HEAPS_CAPS_ATTR static lv_obj_t * choice_subs[2];
static choice_cb_t choice_cb = NULL;

// The Rifles tile
static lv_obj_t * rifles_tile = NULL;
static lv_timer_t * rifles_timer = NULL;
HEAPS_CAPS_ATTR static page_t rifles_page;
HEAPS_CAPS_ATTR static lv_obj_t * rifle_rows[RIFLE_ROW_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * rifle_marks[BALLISTICS_RIFLE_MAX];
HEAPS_CAPS_ATTR static lv_obj_t * rifle_names[BALLISTICS_RIFLE_MAX];
HEAPS_CAPS_ATTR static lv_obj_t * rifle_values[BALLISTICS_RIFLE_MAX];
static bool read_started = false;               // the read was started here, so its button follows it
static uint32_t read_sequence = 0;              // the Kestrel's status when the read was tapped
static uint32_t rifles_shown_visible = UINT32_MAX;
static uint32_t rifles_shown_id = UINT32_MAX;
static uint32_t rifles_shown_kestrel = UINT32_MAX;

// A rifle's page, on the Rifles tile
HEAPS_CAPS_ATTR static page_t rifle_page;
static int rifle_page_index = -1;               // the kept rifle shown; -1 when the page is closed
static char rifle_page_name[RESOLVER_NAME_SIZE]; // its name: a read can put another rifle in its place
static lv_obj_t * rifle_in_use = NULL;          // the line "In use", for the rifle in use
static lv_obj_t * rifle_use = NULL;             // Use this rifle, the action, for any other
HEAPS_CAPS_ATTR static lv_obj_t * info_values[INFO_COUNT];
static lv_obj_t * rifle_delete = NULL;
static ui_confirm_t * confirm = NULL;           // Delete this rifle asks first

// The Fetch page, and the screen a read ends on
HEAPS_CAPS_ATTR static page_t fetch_page;
HEAPS_CAPS_ATTR static lv_obj_t * source_rows[SOURCE_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * source_names[SOURCE_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * source_needs[SOURCE_COUNT];   // what it needs; while it reads, the step; why it failed
static lv_obj_t * done_screen = NULL;
static lv_obj_t * done_text = NULL;             // "Read and in use", the rifle's name, its speed and zero
static lv_obj_t * done_caption = NULL;
static lv_obj_t * done_name = NULL;
static lv_obj_t * done_line = NULL;
static lv_obj_t * done_button = NULL;

// Receiving from the Kestrel app: the name to connect to, how it goes, Stop (board 27.4)
static bool receive_started = false;            // a receive was started here, so the page follows it
static uint32_t receive_sequence = 0;           // the Kestrel's status when it was tapped
static uint32_t receive_received_id = 0;        // the guns received before it
static lv_obj_t * receive_screen = NULL;
static lv_obj_t * receive_text = NULL;
static lv_obj_t * receive_line = NULL;          // "Waiting for the phone...", "Connected", "Receiving"
static lv_obj_t * receive_button = NULL;

// Picking the Kestrel 5700's guns (ADR-027 step 6, board 27.4): what to do and how the read goes, the guns as they
// arrive, Keep. Rows locked to the grid: the first row, one per slot, Keep
#define PICK_ROW_INFO 0
#define PICK_ROW_GUN(slot) (1 + (slot))
#define PICK_ROW_KEEP (KESTREL_GUN_LIST_MAX + 1)
#define PICK_ROW_COUNT (KESTREL_GUN_LIST_MAX + 2)
_Static_assert(PICK_ROW_COUNT <= 32, "a bit for each row in the visible mask");
HEAPS_CAPS_ATTR static page_t pick_page;
HEAPS_CAPS_ATTR static lv_obj_t * pick_rows[PICK_ROW_COUNT];
HEAPS_CAPS_ATTR static lv_obj_t * pick_marks[KESTREL_GUN_LIST_MAX];
HEAPS_CAPS_ATTR static lv_obj_t * pick_names[KESTREL_GUN_LIST_MAX];
HEAPS_CAPS_ATTR static lv_obj_t * pick_values[KESTREL_GUN_LIST_MAX];
static lv_obj_t * pick_lines[3];                // the first row's lines
static lv_obj_t * pick_keep_label = NULL;
static uint32_t pick_ticked = 0;                // a bit for each slot ticked
static bool pick_preticked = false;             // the gun selected on the Kestrel was ticked as it arrived
static uint32_t pick_shown_visible = UINT32_MAX;
static uint32_t pick_shown_guns = UINT32_MAX;
static bool keep_started = false;               // Keep was tapped; its end opens the end page
static uint32_t keep_kept_id = 0;


/*
----------------------------------------------------
Text
----------------------------------------------------
*/

// A value in tenths, whole when it is: "18 °C", "18.4 °C"
static void format_x10(char * buf, size_t size, int32_t x10, const char * unit) {
    if (x10 % 10 == 0) {
        snprintf(buf, size, "%ld%s", (long) (x10 / 10), unit);
    }
    else {
        snprintf(buf, size, "%s%ld.%ld%s", x10 < 0 ? "-" : "", labs(x10) / 10, labs(x10) % 10, unit);
    }
}


static void format_temperature(char * buf, size_t size, int32_t x10) {
    format_x10(buf, size, x10, " °C");
}


static void format_pressure(char * buf, size_t size, int32_t x10) {
    format_x10(buf, size, x10, " hPa");
}


static void format_altitude(char * buf, size_t size, int32_t m) {
    snprintf(buf, size, "%ld m", (long) m);
}


static void format_humidity(char * buf, size_t size, int32_t pct) {
    snprintf(buf, size, "%ld %%", (long) pct);
}


static void format_latitude(char * buf, size_t size, int32_t x10) {
    const long a = labs((long) x10);
    snprintf(buf, size, "%ld.%ld° %s", a / 10, a % 10, x10 < 0 ? "S" : "N");
}


// How long ago the Kestrel's values were read: "2 min ago", "just now"; empty before any read since the unit started
// (the unit has no clock, so a read before a restart has no age)
static void format_age(char * buf, size_t size) {
    const int32_t age_s = ballistics_kestrel_weather_age_s();
    if (age_s < 0) {
        buf[0] = '\0';
    }
    else if (age_s < 60) {
        snprintf(buf, size, "just now");
    }
    else if (age_s < 3600) {
        snprintf(buf, size, "%ld min ago", (long) (age_s / 60));
    }
    else {
        snprintf(buf, size, "%ld h ago", (long) (age_s / 3600));
    }
}


// A rifle's line in the list: "863 m/s • zero 97 m"
static void format_rifle_line(char * buf, size_t size, const resolver_rifle_info_t * r) {
    snprintf(buf, size, "%ld m/s • zero %ld m", lroundf(r->muzzle_velocity_ms), lroundf(r->zero_range_m));
}


/*
----------------------------------------------------
Pages: the header and rows locked to the grid
----------------------------------------------------
*/

static int32_t screen_width(void) {
    const int32_t hor = lv_display_get_horizontal_resolution(NULL);
    const int32_t ver = lv_display_get_vertical_resolution(NULL);
    return portrait ? LV_MIN(hor, ver) : LV_MAX(hor, ver);
}


static int32_t screen_height(void) {
    const int32_t hor = lv_display_get_horizontal_resolution(NULL);
    const int32_t ver = lv_display_get_vertical_resolution(NULL);
    return portrait ? LV_MAX(hor, ver) : LV_MIN(hor, ver);
}


static void realign_async(void * p) {
    page_t * page = p;
    lv_obj_update_layout(page->list);
    lv_obj_update_snap(page->list, LV_ANIM_OFF);   // back onto a row edge
}


// As the settings pages: portrait, the header across the top (Back left, the status over the title right) and the
// list under it; landscape, a column on the left (Back, the status, the title) and the list right of it. One height
// for every shown row, as many as fit, stretched to fill (embedded-ui-design rule 12); the height comes from the
// screen, so the rows are sized before LVGL lays them out
static void layout_page(page_t * page) {
    const int32_t m = DISPLAY_MARGIN_PX;
    const int32_t w = screen_width();
    const int32_t h = screen_height();
    const bool has_back = page->back != NULL;
    int32_t list_height;

    if (portrait) {
        if (has_back) {
            lv_obj_set_pos(page->back, m, m);
            lv_obj_set_size(page->back, SETUP_HEADER_PORTRAIT_PX, SETUP_HEADER_PORTRAIT_PX);
        }
        const int32_t text_w = w - 2 * m - (has_back ? SETUP_HEADER_PORTRAIT_PX : 0) - 12;
        lv_obj_set_width(page->status, text_w);
        lv_obj_set_width(page->title, text_w);
        // The largest size at which it fits on one line: 28, 24 or 20 px (a rifle's name has no spaces to break at).
        // Words that do not fit on one line of 28 take two lines of 24, as Settings' pages, as does a title with its
        // own line break
        static const lv_font_t * const sizes[] = {&lv_font_montserrat_28, &lv_font_montserrat_24,
                                                  &lv_font_montserrat_20};
        const char * text = lv_label_get_text(page->title);
        const lv_font_t * font = sizes[2];
        for (int i = 0; i < 2; i++) {
            lv_point_t size;
            lv_text_get_size(&size, text, sizes[i], 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            if (size.x <= text_w) {
                font = sizes[i];
                break;
            }
        }
        const bool two_lines = (font != sizes[0] && strchr(text, ' ') != NULL) || strchr(text, '\n') != NULL;
        if (two_lines) {
            font = sizes[1];
        }
        lv_label_set_long_mode(page->title, two_lines ? LV_LABEL_LONG_MODE_WRAP : LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_font(page->title, font, LV_PART_MAIN);
        lv_obj_set_style_text_align(page->status, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_set_style_text_align(page->title, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_align(page->status, LV_ALIGN_TOP_RIGHT, -(m + 2), m + 6);
        lv_obj_align(page->title, LV_ALIGN_TOP_RIGHT, -(m + 12), two_lines ? 44 : 52);

        const int32_t top = m + SETUP_HEADER_PORTRAIT_PX + SETUP_GAP_PX;
        list_height = h - top - m;
        lv_obj_set_pos(page->list, m, top);
        lv_obj_set_size(page->list, w - m, list_height);
        lv_obj_set_style_pad_right(page->list, 2 * m, LV_PART_MAIN);       // rows 256 wide, as the boards draw them
        lv_obj_set_style_pad_right(page->list, 6, LV_PART_SCROLLBAR);
    }
    else {
        if (has_back) {
            lv_obj_set_pos(page->back, m, m);
            lv_obj_set_size(page->back, SETUP_SIDE_LANDSCAPE_PX, UI_ROW_PX);
        }
        lv_obj_set_width(page->status, SETUP_SIDE_LANDSCAPE_PX);
        lv_obj_set_width(page->title, SETUP_SIDE_LANDSCAPE_PX);
        lv_obj_set_style_text_font(page->title, &lv_font_montserrat_24, LV_PART_MAIN);  // as Settings' column
        lv_label_set_long_mode(page->title, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_align(page->status, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_set_style_text_align(page->title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_align(page->status, LV_ALIGN_TOP_LEFT, m, has_back ? m + UI_ROW_PX + 8 : m + 6);
        lv_obj_align(page->title, LV_ALIGN_TOP_LEFT, m, SETUP_TITLE_LANDSCAPE_Y);

        const int32_t left = m + SETUP_SIDE_LANDSCAPE_PX + SETUP_GAP_PX;
        list_height = h - 2 * m;
        lv_obj_set_pos(page->list, left, m);
        lv_obj_set_size(page->list, w - left, list_height);
        lv_obj_set_style_pad_right(page->list, 12, LV_PART_MAIN);          // rows 294 wide, as the boards draw them
        lv_obj_set_style_pad_right(page->list, 2, LV_PART_SCROLLBAR);
    }

    if (page->rows != NULL) {
        const int32_t min_row = portrait ? SETUP_ROW_PORTRAIT_PX : SETUP_ROW_LANDSCAPE_PX;
        const int32_t row_height = display_locked_row_height(list_height, min_row, SETUP_GAP_PX);
        for (int i = 0; i < page->count; i++) {
            lv_obj_set_height(page->rows[i], row_height);
        }
        display_locked_list_snap(page->list, (list_height + SETUP_GAP_PX) / (row_height + SETUP_GAP_PX));
        lv_async_call(realign_async, page);
    }
}


static void status_observer_cb(lv_observer_t * observer, lv_subject_t * subject) {
    char text[40];
    settings_ui_format_status(text, sizeof(text));
    lv_label_set_text(lv_observer_get_target_obj(observer), text);
}


static lv_obj_t * create_back(lv_obj_t * parent, lv_event_cb_t cb) {
    lv_obj_t * back = ui_button_create(parent, UI_LOOK_NEUTRAL);
    lv_obj_t * label = ui_label_create(back, &lv_font_montserrat_48);
    lv_obj_set_style_text_color(label, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_label_set_text(label, LV_SYMBOL_LEFT);
    lv_obj_add_event_cb(back, cb, LV_EVENT_SHORT_CLICKED, NULL);
    return back;
}


// A page filling the tile, over what is under it; `back` NULL for a tile's own page. `snap`: rows locked to the grid
static void create_page(page_t * page, lv_obj_t * tile, const char * title, lv_event_cb_t back, bool snap) {
    lv_obj_t * root = lv_obj_create(tile);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(root, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_scrollable(root, false);
    lv_obj_set_clickable(root, true);       // a tap between its buttons stays on it
    page->root = root;
    page->back = back != NULL ? create_back(root, back) : NULL;

    page->status = lv_label_create(root);
    lv_obj_set_style_text_font(page->status, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(page->status, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_label_set_text(page->status, "");
    lv_subject_add_observer_obj(ui_wifi_state, status_observer_cb, page->status, NULL);
    lv_subject_add_observer_obj(ui_battery_level, status_observer_cb, page->status, NULL);

    page->title = lv_label_create(root);
    lv_obj_set_style_text_font(page->title, &lv_font_montserrat_28, LV_PART_MAIN);
    lv_obj_set_style_text_color(page->title, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_label_set_long_mode(page->title, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(page->title, title);

    page->list = lv_obj_create(root);
    lv_obj_remove_style_all(page->list);
    lv_obj_set_style_pad_row(page->list, snap ? SETUP_GAP_PX : 0, LV_PART_MAIN);
    lv_obj_set_flex_flow(page->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(page->list, LV_DIR_VER);
    if (snap) {
        lv_obj_set_scroll_snap_y(page->list, LV_SCROLL_SNAP_START);
    }
    page->rows = NULL;
    page->count = 0;
}


// A row: its caption over its value, left aligned. A row that does something is a grey button; one to read is text,
// on black
static lv_obj_t * create_row(lv_obj_t * parent, const char * caption, bool tappable, lv_event_cb_t cb, int id,
                             lv_obj_t ** value_out) {
    lv_obj_t * r;
    if (tappable) {
        r = ui_button_create(parent, UI_LOOK_NEUTRAL);
        lv_obj_add_event_cb(r, cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) id);
    }
    else {
        r = lv_obj_create(parent);
        lv_obj_remove_style_all(r);
        lv_obj_set_scrollable(r, false);
    }
    lv_obj_set_size(r, lv_pct(100), SETUP_ROW_PORTRAIT_PX);     // the lock sets the height
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_hor(r, SETUP_ROW_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(r, 2, LV_PART_MAIN);

    lv_obj_t * c = lv_label_create(r);
    lv_obj_set_width(c, lv_pct(100));
    lv_label_set_long_mode(c, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_font(c, &lv_font_montserrat_24, LV_PART_MAIN);
    if (!tappable) {
        lv_obj_set_style_text_color(c, UI_COLOUR_TEXT, LV_PART_MAIN);       // on a button: the look's ink
    }
    lv_label_set_text(c, caption);

    lv_obj_t * v = lv_label_create(r);
    lv_obj_set_width(v, lv_pct(100));
    lv_label_set_long_mode(v, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_font(v, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(v, tappable ? UI_COLOUR_ACCENT : UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_label_set_text(v, "");
    *value_out = v;
    return r;
}


/*
----------------------------------------------------
The Weather tile
----------------------------------------------------
*/

// A row of the Weather page: its value, and for the Kestrel's where it came from
static void show_weather_value(weather_row_t row, const char * text, bool from_kestrel) {
    if (from_kestrel) {
        lv_label_set_text_fmt(weather_values[row], "%s • Kestrel", text);
    }
    else {
        lv_label_set_text(weather_values[row], text);
    }
}


static void show_weather(void) {
    const ballistics_weather_t w = ballistics_get_weather();
    const bool kestrel = w.source == BALLISTICS_WEATHER_KESTREL;
    const bool altitude = !kestrel && w.pressure_given == BALLISTICS_PRESSURE_ALTITUDE;
    char text[48];
    char age[24];
    format_age(age, sizeof(age));

    lv_label_set_text(weather_values[W_UPDATE], kestrel ? "Kestrel" : "Hand");

    const kestrel_status_t k = kestrel_get_status();
    weather_shown_kestrel = k.sequence;
    if (k.state == KESTREL_PULL_RUNNING || k.state == KESTREL_PULL_FAILED) {
        lv_label_set_text(weather_values[W_READ_NOW], k.message);
    }
    else if (age[0] == '\0') {
        lv_label_set_text(weather_values[W_READ_NOW], "not read yet");
    }
    else {
        lv_label_set_text_fmt(weather_values[W_READ_NOW], "read %s", age);
    }

    format_temperature(text, sizeof(text), w.temperature_x10);
    show_weather_value(W_TEMPERATURE, text, kestrel);
    lv_label_set_text(weather_values[W_PRESSURE_GIVEN], altitude ? "Altitude, sea level" : "Station pressure");
    format_pressure(text, sizeof(text), w.station_x10);
    show_weather_value(W_STATION, text, kestrel);
    format_altitude(text, sizeof(text), w.altitude_m);
    show_weather_value(W_ALTITUDE, text, false);
    format_pressure(text, sizeof(text), w.sea_level_x10);
    show_weather_value(W_SEA_LEVEL, text, false);
    format_humidity(text, sizeof(text), w.humidity_pct);
    show_weather_value(W_HUMIDITY, text, kestrel);
    format_latitude(text, sizeof(text), w.latitude_x10);
    show_weather_value(W_LATITUDE, text, kestrel);

    // Information last: the density altitude the holds are worked out with, and the station pressure worked out
    const long da = lroundf(ballistics_density_altitude_m(&w));
    if (altitude) {
        lv_label_set_text_fmt(weather_values[W_DENSITY], "%ld m\nStation pressure %ld hPa, worked out", da,
                              lroundf(ballistics_station_pressure_hpa(&w)));
    }
    else {
        lv_label_set_text_fmt(weather_values[W_DENSITY], "%ld m", da);
    }
}


// Rows shown only while they do something (rule 13); the list is locked again when that changes
static void show_weather_rows(void) {
    const ballistics_weather_t w = ballistics_get_weather();
    const bool kestrel = w.source == BALLISTICS_WEATHER_KESTREL;
    const bool altitude = !kestrel && w.pressure_given == BALLISTICS_PRESSURE_ALTITUDE;
    uint32_t visible = 0;
    for (int i = 0; i < W_COUNT; i++) {
        bool shown = true;
        switch (i) {
            case W_READ_NOW: shown = kestrel; break;
            case W_PRESSURE_GIVEN: shown = !kestrel; break;
            case W_STATION: shown = !altitude; break;
            case W_ALTITUDE:
            case W_SEA_LEVEL: shown = altitude; break;
            default: break;
        }
        lv_obj_set_hidden(weather_rows[i], !shown);
        visible |= (uint32_t) shown << i;
    }
    if (visible != weather_shown_visible) {
        weather_shown_visible = visible;
        layout_page(&weather_page);
    }
}


static void weather_refresh(void) {
    weather_shown_change = ballistics_change_count();
    const int32_t age_s = ballistics_kestrel_weather_age_s();
    weather_shown_age_min = age_s < 0 ? -1 : age_s / 60;
    show_weather_rows();
    show_weather();
}


// While the choice or the editor is open, a sideways swipe does not leave the tile (it would close them)
static void weather_update_swipes(void) {
    const bool open = !lv_obj_is_hidden(choice_page.root) || value_editor_is_open(weather_editor);
    main_tileview_set_tile_dir(weather_tile, open ? LV_DIR_NONE : LV_DIR_RIGHT);
}


static void weather_timer_cb(lv_timer_t * timer) {
    weather_update_swipes();
    const int32_t age_s = ballistics_kestrel_weather_age_s();
    if (kestrel_get_status().sequence != weather_shown_kestrel || ballistics_change_count() != weather_shown_change ||
        (age_s < 0 ? -1 : age_s / 60) != weather_shown_age_min) {
        weather_refresh();
    }
}


static void format_step(char * buf, size_t size, int direction, int32_t step, const char * unit) {
    snprintf(buf, size, "%c%ld%s", direction < 0 ? '-' : '+', (long) step, unit);
}


static void format_temperature_step(char * buf, size_t size, int direction, int32_t step) {
    format_step(buf, size, direction, step / 10, " °C");
}


static void format_pressure_step(char * buf, size_t size, int direction, int32_t step) {
    format_step(buf, size, direction, step / 10, " hPa");
}


static void format_altitude_step(char * buf, size_t size, int direction, int32_t step) {
    format_step(buf, size, direction, step, " m");
}


static void format_humidity_step(char * buf, size_t size, int direction, int32_t step) {
    format_step(buf, size, direction, step, " %");
}


static void format_latitude_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld.%ld°", direction < 0 ? '-' : '+', (long) (step / 10), (long) (step % 10));
}


// Done: used and stored at once (only when it changed)
static void weather_editor_closed(int32_t value, void * ctx) {
    ballistics_weather_t w = ballistics_get_weather();
    switch ((weather_row_t) (intptr_t) ctx) {
        case W_TEMPERATURE: w.temperature_x10 = (int16_t) value; break;
        case W_STATION: w.station_x10 = (int16_t) value; break;
        case W_ALTITUDE: w.altitude_m = (int16_t) value; break;
        case W_SEA_LEVEL: w.sea_level_x10 = (int16_t) value; break;
        case W_HUMIDITY: w.humidity_pct = (int16_t) value; break;
        case W_LATITUDE: w.latitude_x10 = (int16_t) value; break;
        default: return;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_weather(&w));
    weather_refresh();
}


static void open_weather_editor(weather_row_t row) {
    const ballistics_weather_t w = ballistics_get_weather();
    value_editor_params_t params;
    switch (row) {
        case W_TEMPERATURE:
            params = (value_editor_params_t) {.title = "Temperature", .value = w.temperature_x10, .min = -400,
                                              .max = 600, .step = 10, .fast_steps = 5,
                                              .format_value = format_temperature,
                                              .format_step = format_temperature_step};
            break;
        case W_STATION:
            // The air where you stand: a Kestrel or a phone's barometer gives it
            params = (value_editor_params_t) {.title = "Station pressure", .value = w.station_x10, .min = 5000,
                                              .max = 11000, .step = 10, .fast_steps = 10,
                                              .format_value = format_pressure, .format_step = format_pressure_step};
            break;
        case W_ALTITUDE:
            params = (value_editor_params_t) {.title = "Altitude", .value = w.altitude_m, .min = -400, .max = 5000,
                                              .step = 10, .fast_steps = 10, .format_value = format_altitude,
                                              .format_step = format_altitude_step};
            break;
        case W_SEA_LEVEL:
            params = (value_editor_params_t) {.title = "Sea-level pressure", .value = w.sea_level_x10, .min = 9000,
                                              .max = 11000, .step = 10, .fast_steps = 10,
                                              .format_value = format_pressure, .format_step = format_pressure_step};
            break;
        case W_HUMIDITY:
            // 50 % when it is not known: it matters little
            params = (value_editor_params_t) {.title = "Humidity", .value = w.humidity_pct, .min = 0, .max = 100,
                                              .step = 5, .fast_steps = 2, .format_value = format_humidity,
                                              .format_step = format_humidity_step};
            break;
        case W_LATITUDE:
            params = (value_editor_params_t) {.title = "Latitude", .value = w.latitude_x10, .min = -900, .max = 900,
                                              .step = 1, .fast_steps = 10, .format_value = format_latitude,
                                              .format_step = format_latitude_step};
            break;
        default:
            return;
    }
    params.closed = weather_editor_closed;
    params.ctx = (void *) (intptr_t) row;
    value_editor_open(weather_editor, &params);
    weather_update_swipes();
}


static void open_choice(const char * title, const char * const labels[2], const char * const subs[2], int current,
                        choice_cb_t cb) {
    if (strcmp(lv_label_get_text(choice_page.title), title) != 0) {
        lv_label_set_text(choice_page.title, title);
        layout_page(&choice_page);  // the title's size follows its length
    }
    for (int i = 0; i < 2; i++) {
        // The one picked: the action's orange, with a tick
        lv_label_set_text_fmt(choice_labels[i], "%s%s", i == current ? LV_SYMBOL_OK "  " : "", labels[i]);
        lv_obj_set_hidden(choice_subs[i], subs[i] == NULL);
        lv_label_set_text(choice_subs[i], subs[i] != NULL ? subs[i] : "");
        lv_obj_set_state(choice_buttons[i], LV_STATE_CHECKED, i == current);
        lv_obj_set_style_text_color(choice_subs[i], i == current ? UI_COLOUR_ACTION_INK : UI_COLOUR_CAPTION,
                                    LV_PART_MAIN);
    }
    choice_cb = cb;
    lv_obj_set_hidden(choice_page.root, false);
    weather_update_swipes();
}


static void choice_clicked_cb(lv_event_t * e) {
    lv_obj_set_hidden(choice_page.root, true);
    if (choice_cb != NULL) {
        choice_cb((int) (intptr_t) lv_event_get_user_data(e));
    }
}


static void choice_back_cb(lv_event_t * e) {
    lv_obj_set_hidden(choice_page.root, true);
}


// Switching keeps the values shown: to Hand they become editable, as the Kestrel's Lock; back to Kestrel the old ones
// stay until the next read
static void update_chosen(int index) {
    ballistics_weather_t w = ballistics_get_weather();
    w.source = index == 0 ? BALLISTICS_WEATHER_KESTREL : BALLISTICS_WEATHER_HAND;
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_weather(&w));
    weather_refresh();
}


static void pressure_given_chosen(int index) {
    ballistics_weather_t w = ballistics_get_weather();
    w.pressure_given = index == 0 ? BALLISTICS_PRESSURE_STATION : BALLISTICS_PRESSURE_ALTITUDE;
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_weather(&w));
    weather_refresh();
}


static void weather_row_clicked_cb(lv_event_t * e) {
    static const char * const update_labels[] = {"Kestrel", "Hand"};
    static const char * const update_subs[] = {NULL, "Typed here"};
    static const char * const pressure_labels[] = {"Station pressure", "Altitude, sea level"};
    static const char * const pressure_subs[] = {"a Kestrel, a phone's barometer", "a weather report"};

    const ballistics_weather_t w = ballistics_get_weather();
    const bool kestrel = w.source == BALLISTICS_WEATHER_KESTREL;
    const weather_row_t row = (weather_row_t) (intptr_t) lv_event_get_user_data(e);
    switch (row) {
        case W_UPDATE:
            open_choice("Update", update_labels, update_subs, kestrel ? 0 : 1, update_chosen);
            break;
        case W_READ_NOW:
            if (ballistics_read_kestrel(false, 0) != ESP_OK) {     // the weather alone: no stage wind, no line
                lv_label_set_text(weather_values[W_READ_NOW], "Kestrel is off or busy");
            }
            break;
        case W_PRESSURE_GIVEN:
            open_choice("Pressure given as", pressure_labels, pressure_subs,
                        w.pressure_given == BALLISTICS_PRESSURE_ALTITUDE ? 1 : 0, pressure_given_chosen);
            break;
        case W_DENSITY:
            break;
        default:
            // The Kestrel's values are read, not set (the Kestrel refuses edits in Live): a tap offers the choice
            // of where they come from, so typing one is a step away
            if (!kestrel || row == W_ALTITUDE || row == W_SEA_LEVEL) {
                open_weather_editor(row);
            }
            else {
                open_choice("Update", update_labels, update_subs, 0, update_chosen);
            }
            break;
    }
}


// The choice, a page as Settings' choices: Back, the status and the title, the two options as rows (board 27.5)
static void create_choice_page(lv_obj_t * tile) {
    create_page(&choice_page, tile, "", choice_back_cb, true);
    lv_obj_set_hidden(choice_page.root, true);
    for (int i = 0; i < 2; i++) {
        lv_obj_t * b = ui_button_create(choice_page.list, UI_LOOK_NEUTRAL);
        lv_obj_set_size(b, lv_pct(100), SETUP_ROW_PORTRAIT_PX);     // the lock sets the height
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_hor(b, SETUP_ROW_INSET_PX, LV_PART_MAIN);
        lv_obj_set_style_pad_ver(b, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_row(b, 0, LV_PART_MAIN);
        lv_obj_add_event_cb(b, choice_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) i);
        choice_labels[i] = lv_label_create(b);
        lv_obj_set_width(choice_labels[i], lv_pct(100));
        lv_label_set_long_mode(choice_labels[i], LV_LABEL_LONG_MODE_WRAP);  // "Station pressure" on two (board 27.5)
        lv_obj_set_style_text_font(choice_labels[i], &lv_font_montserrat_24, LV_PART_MAIN);     // the look's ink
        // Lines of 25 and 21 px, as the board draws them: two lines of each fit a row of 96
        lv_obj_set_style_text_line_space(choice_labels[i], 25 - lv_font_get_line_height(&lv_font_montserrat_24),
                                         LV_PART_MAIN);
        choice_subs[i] = lv_label_create(b);
        lv_obj_set_width(choice_subs[i], lv_pct(100));
        lv_label_set_long_mode(choice_subs[i], LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_font(choice_subs[i], &lv_font_montserrat_18, LV_PART_MAIN);
        lv_obj_set_style_text_line_space(choice_subs[i], 21 - lv_font_get_line_height(&lv_font_montserrat_18),
                                         LV_PART_MAIN);
        lv_obj_set_style_text_color(choice_subs[i], UI_COLOUR_CAPTION, LV_PART_MAIN);
        choice_buttons[i] = b;
    }
    choice_page.rows = choice_buttons;
    choice_page.count = 2;
}


void create_resolver_weather_view(lv_obj_t * parent) {
    weather_tile = parent;
    create_page(&weather_page, parent, "Weather", NULL, true);
    static const struct {
        const char * caption;
        bool tappable;
    } spec[W_COUNT] = {
        [W_UPDATE] = {"Update", true},
        [W_READ_NOW] = {LV_SYMBOL_REFRESH " Read now", true},
        [W_TEMPERATURE] = {"Temperature", true},
        [W_PRESSURE_GIVEN] = {"Pressure given as", true},
        [W_STATION] = {"Station pressure", true},
        [W_ALTITUDE] = {"Altitude", true},
        [W_SEA_LEVEL] = {"Sea-level pressure", true},
        [W_HUMIDITY] = {"Humidity", true},
        [W_LATITUDE] = {"Latitude", true},
        [W_DENSITY] = {"Density altitude", false},
    };
    for (int i = 0; i < W_COUNT; i++) {
        weather_rows[i] = create_row(weather_page.list, spec[i].caption, spec[i].tappable, weather_row_clicked_cb, i,
                                     &weather_values[i]);
    }
    weather_page.rows = weather_rows;
    weather_page.count = W_COUNT;

    create_choice_page(parent);
    weather_editor = value_editor_create(parent);     // last: over the rest
    ESP_ERROR_CHECK(weather_editor == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    resolver_weather_view_rotation_event_callback(NULL);
    weather_refresh();
}


void resolver_weather_view_rotation_event_callback(lv_event_t * e) {
    portrait = system_config.rotation == LV_DISPLAY_ROTATION_0 || system_config.rotation == LV_DISPLAY_ROTATION_180;
    layout_page(&weather_page);
    layout_page(&choice_page);
    value_editor_set_rotation(weather_editor, system_config.rotation);
}


void enable_resolver_weather_view(bool enable) {
    if (enable) {
        weather_refresh();
        if (weather_timer == NULL) {
            weather_timer = lv_timer_create(weather_timer_cb, SETUP_REFRESH_MS, NULL);
        }
    }
    else {
        // Leaving keeps an edit in progress, as Done does, and comes back to the list
        value_editor_close(weather_editor);
        lv_obj_set_hidden(choice_page.root, true);
        weather_update_swipes();
        if (weather_timer != NULL) {
            lv_timer_delete(weather_timer);
            weather_timer = NULL;
        }
    }
}


/*
----------------------------------------------------
The Rifles tile
----------------------------------------------------
*/

// What the Kestrel 5700 needs, as the unit is set up (Settings, Kestrel)
static const char * kestrel_needs(void) {
    switch (kestrel_settings.mode) {
        case KESTREL_MODE_HUD:
            return "In HUD Connect";
        case KESTREL_MODE_PHONE:
            return "With the phone app closed";
        default:
            return "Off in Settings, Kestrel";
    }
}


static void show_done(const char * caption);

// The width of a source's words: its row (as layout_page sizes the list) less its insets
static int32_t source_text_width(void) {
    const int32_t m = DISPLAY_MARGIN_PX;
    const int32_t row_w = portrait ? screen_width() - 3 * m :
                                     screen_width() - (m + SETUP_SIDE_LANDSCAPE_PX + SETUP_GAP_PX) - 12;
    return row_w - 2 * SOURCE_INSET_PX;
}

static void show_receive(const kestrel_status_t * k);
static void show_pick(void);

// A source's words take as many lines as they need, up to three (what fits in a row), cut with dots past them
static void fit_source_needs(source_t source) {
    lv_obj_t * needs = source_needs[source];
    const int32_t line_px = lv_font_get_line_height(&lv_font_montserrat_18);
    lv_point_t size;
    lv_text_get_size(&size, lv_label_get_text(needs), &lv_font_montserrat_18, 0, 0, source_text_width(),
                     LV_TEXT_FLAG_NONE);
    lv_obj_set_height(needs, LV_CLAMP(1, (size.y + line_px - 1) / line_px, 3) * line_px);
}


// The Kestrel LiNK app's button, named as the app: orange, "Sent from the phone"; grey while the Kestrel 5700 reads,
// as board 27.4 draws; why the last receive ended without a gun, until the next tap
static void show_app_source(const kestrel_status_t * k, bool failed) {
    const bool waiting = k->state == KESTREL_PULL_RUNNING;
    lv_obj_t * row = source_rows[SOURCE_KESTREL_APP];
    lv_obj_t * name = source_names[SOURCE_KESTREL_APP];
    lv_obj_t * needs = source_needs[SOURCE_KESTREL_APP];
    ui_button_set_look(row, waiting ? UI_LOOK_NEUTRAL : UI_LOOK_ACTION);
    const lv_color_t ink = waiting ? UI_COLOUR_CAPTION : UI_COLOUR_ACTION_INK;
    lv_obj_set_style_text_color(name, ink, LV_PART_MAIN);
    lv_obj_set_style_text_color(needs, ink, LV_PART_MAIN);
    lv_label_set_text(name, "Kestrel LiNK");
    lv_label_set_text(needs, failed ? k->message : "Sent from the phone");
    fit_source_needs(SOURCE_KESTREL_APP);
}


// The Kestrel 5700's button on the Fetch page: orange, its name over what it needs; while its read runs, grey, the
// name "Reading..." and the step under way in orange, as Pull on the dope tile; while another of the Kestrel's jobs
// runs, or the app is received from, grey. A read that failed says why in place of what it needs until the next
// tap; one that ended well opens "Read and in use"
static void show_fetch(void) {
    const kestrel_status_t k = kestrel_get_status();
    rifles_shown_kestrel = k.sequence;
    const bool running = k.state == KESTREL_PULL_RUNNING;
    const bool ended = read_started && k.sequence != read_sequence && !running;
    const bool failed = ended && k.state == KESTREL_PULL_FAILED;
    if (ended && k.state == KESTREL_PULL_DONE) {
        read_started = false;       // the guns' page shows what was read
    }
    show_receive(&k);
    static bool receive_failed = false;
    if (receive_started && k.sequence != receive_sequence && !running) {
        receive_failed = k.state == KESTREL_PULL_FAILED;
        receive_started = false;
    }
    else if (receive_started || read_started) {
        receive_failed = false;
    }
    show_app_source(&k, receive_failed);
    if (receive_started || (running && !read_started)) {
        // While the app is being received from, or another of the Kestrel's jobs runs, the 5700 waits greyed
        ui_button_set_look(source_rows[SOURCE_KESTREL_5700], UI_LOOK_NEUTRAL);
        lv_obj_set_style_text_color(source_names[SOURCE_KESTREL_5700], UI_COLOUR_CAPTION, LV_PART_MAIN);
        lv_obj_set_style_text_color(source_needs[SOURCE_KESTREL_5700], UI_COLOUR_CAPTION, LV_PART_MAIN);
        lv_label_set_text(source_names[SOURCE_KESTREL_5700], "Kestrel 5700");
        lv_label_set_text(source_needs[SOURCE_KESTREL_5700], receive_started ? kestrel_needs() : "The Kestrel is busy");
        fit_source_needs(SOURCE_KESTREL_5700);
        return;
    }
    lv_obj_t * row = source_rows[SOURCE_KESTREL_5700];
    lv_obj_t * name = source_names[SOURCE_KESTREL_5700];
    lv_obj_t * needs = source_needs[SOURCE_KESTREL_5700];
    ui_button_set_look(row, running ? UI_LOOK_NEUTRAL : UI_LOOK_ACTION);
    const lv_color_t ink = running ? UI_COLOUR_ACCENT : UI_COLOUR_ACTION_INK;
    lv_obj_set_style_text_color(name, ink, LV_PART_MAIN);
    lv_obj_set_style_text_color(needs, ink, LV_PART_MAIN);
    if (running && read_started) {
        lv_label_set_text(name, "Reading" LV_SYMBOL_DUMMY "...");
        lv_label_set_text(needs, k.message);
    }
    else if (running) {
        lv_label_set_text(name, "Kestrel 5700");
        lv_label_set_text(needs, "The Kestrel is busy");
    }
    else {
        lv_label_set_text(name, "Kestrel 5700");
        lv_label_set_text(needs, failed ? k.message : kestrel_needs());
    }
    fit_source_needs(SOURCE_KESTREL_5700);
}


// The kept rifles, the one in use outlined with a tick; "No rifles yet" alone when there are none. Returns which rows
// are shown
static uint32_t show_rifles(void) {
    const int in_use = ballistics_rifle_in_use();
    uint32_t shown = 0;
    for (int i = 0; i < BALLISTICS_RIFLE_MAX; i++) {
        char name[RESOLVER_NAME_SIZE];
        const bool kept = ballistics_rifle_name(i, name, sizeof(name));
        lv_obj_set_hidden(rifle_rows[i], !kept);
        if (!kept) {
            continue;
        }
        shown |= 1U << i;
        lv_label_set_text(rifle_names[i], name);
        resolver_rifle_info_t info;
        char line[48] = "";
        if (ballistics_rifle_info(i, &info)) {
            format_rifle_line(line, sizeof(line), &info);
        }
        lv_label_set_text(rifle_values[i], line);
        lv_obj_set_hidden(rifle_marks[i], i != in_use);
        lv_obj_set_style_border_width(rifle_rows[i], i == in_use ? SETUP_OUTLINE_PX : 0, LV_PART_MAIN);
    }
    lv_obj_set_hidden(rifle_rows[RIFLE_ROW_NONE], shown != 0);
    return shown == 0 ? 1U << RIFLE_ROW_NONE : shown;
}


static void show_rifle_page(void) {
    if (rifle_page_index < 0) {
        return;
    }
    char name[RESOLVER_NAME_SIZE];
    if (!ballistics_rifle_name(rifle_page_index, name, sizeof(name)) || strcmp(name, rifle_page_name) != 0) {
        // Gone (deleted, or another rifle put in its place by a read): back to the list, its question closed
        rifle_page_index = -1;
        lv_obj_set_hidden(rifle_page.root, true);
        ui_confirm_close(confirm);
        return;
    }
    if (strcmp(lv_label_get_text(rifle_page.title), name) != 0) {
        lv_label_set_text(rifle_page.title, name);
        layout_page(&rifle_page);   // the title's size follows its length
    }

    // The rifle in use says so; another rifle has Use this rifle, the action, in the same place. A kept rifle whose
    // numbers cannot be worked out shows none and cannot be used, but can still be deleted
    resolver_rifle_info_t r;
    const bool known = ballistics_rifle_info(rifle_page_index, &r);
    const bool in_use = rifle_page_index == ballistics_rifle_in_use();
    lv_obj_set_hidden(rifle_in_use, !in_use);
    lv_obj_set_hidden(rifle_use, in_use || !known);
    if (!known) {
        for (int i = 0; i < INFO_COUNT; i++) {
            lv_label_set_text(info_values[i], "-");
        }
        return;
    }

    lv_label_set_text_fmt(info_values[INFO_VELOCITY], "%ld m/s", lroundf(r.muzzle_velocity_ms));
    lv_label_set_text_fmt(info_values[INFO_ZERO], "%ld m", lroundf(r.zero_range_m));
    lv_label_set_text_fmt(info_values[INFO_SIGHT], "%ld mm", lroundf(r.sight_height_mm));
    // A turn's length in inches, as rifles are sold; its hand
    const float twist_in = fabsf(r.twist_mm) / 25.4f;
    if (r.twist_mm == 0.0f) {
        lv_label_set_text(info_values[INFO_TWIST], "-");
    }
    else if (fabsf(twist_in - roundf(twist_in)) < 0.05f) {
        lv_label_set_text_fmt(info_values[INFO_TWIST], "1:%ld in, %s", lroundf(twist_in),
                              r.twist_mm > 0.0f ? "right" : "left");
    }
    else {
        lv_label_set_text_fmt(info_values[INFO_TWIST], "1:%.1f in, %s", (double) twist_in,
                              r.twist_mm > 0.0f ? "right" : "left");
    }
    if (r.bc > 0.0f) {
        lv_label_set_text_fmt(info_values[INFO_DRAG], "%s %.3f", r.drag_model, (double) r.bc);
    }
    else {
        lv_label_set_text(info_values[INFO_DRAG], "Custom curve");
    }
    lv_label_set_text_fmt(info_values[INFO_BULLET], "%.1f g • %.1f mm", (double) r.bullet_mass_g,
                          (double) r.bullet_diameter_mm);
    const bool from_app = ballistics_rifle_source(rifle_page_index) == KESTREL_GUN_FROM_APP;
    lv_label_set_text(info_values[INFO_FROM], from_app ? "Kestrel LiNK" : "Kestrel 5700");
}


static void rifles_refresh(void) {
    rifles_shown_id = ballistics_get_status().rifle_id;
    const uint32_t visible = show_rifles();
    if (visible != rifles_shown_visible) {
        rifles_shown_visible = visible;
        layout_page(&rifles_page);
    }
    show_fetch();
    show_pick();
    show_rifle_page();
}


// While a page, the end of a read or the question is open, a sideways swipe does not leave the tile
static void rifles_update_swipes(void) {
    const bool open = !lv_obj_is_hidden(rifle_page.root) || !lv_obj_is_hidden(fetch_page.root) ||
                      !lv_obj_is_hidden(done_screen) || !lv_obj_is_hidden(receive_screen) ||
                      !lv_obj_is_hidden(pick_page.root) ||
                      ui_confirm_is_open(confirm);
    main_tileview_set_tile_dir(rifles_tile, open ? LV_DIR_NONE : LV_DIR_HOR);
}


static void rifles_timer_cb(lv_timer_t * timer) {
    rifles_update_swipes();
    const kestrel_status_t k = kestrel_get_status();
    if (ballistics_get_status().rifle_id != rifles_shown_id || k.sequence != rifles_shown_kestrel ||
        (!lv_obj_is_hidden(pick_page.root) && k.guns_id != pick_shown_guns)) {
        rifles_refresh();
    }
}


static void open_rifle_page(int index) {
    if (!ballistics_rifle_name(index, rifle_page_name, sizeof(rifle_page_name))) {
        return;
    }
    rifle_page_index = index;
    lv_obj_scroll_to_y(rifle_page.list, 0, LV_ANIM_OFF);
    lv_obj_set_hidden(rifle_page.root, false);
    show_rifle_page();
    rifles_update_swipes();
}


static void rifle_row_clicked_cb(lv_event_t * e) {
    const int index = (int) (intptr_t) lv_event_get_user_data(e);
    if (index < BALLISTICS_RIFLE_MAX) {
        open_rifle_page(index);
    }
    else if (index == RIFLE_ROW_FETCH) {
        lv_obj_scroll_to_y(fetch_page.list, 0, LV_ANIM_OFF);
        lv_obj_set_hidden(fetch_page.root, false);
        show_fetch();
        rifles_update_swipes();
    }
}


// The Kestrel 5700: the gun selected on it, its button showing how it goes, a refusal saying why. The Kestrel app:
// the unit waits for the phone on its own screen
static void source_clicked_cb(lv_event_t * e) {
    const kestrel_status_t k = kestrel_get_status();
    if (k.state == KESTREL_PULL_RUNNING) {
        return;
    }
    if ((source_t) (intptr_t) lv_event_get_user_data(e) == SOURCE_KESTREL_APP) {
        receive_sequence = k.sequence;
        receive_received_id = k.received_id;
        if (kestrel_request_receive() == ESP_OK) {
            receive_started = true;
            lv_label_set_text(receive_line, "Starting Bluetooth");
            lv_obj_set_hidden(receive_screen, false);
            lv_obj_move_foreground(receive_screen);
        }
        show_fetch();
        rifles_update_swipes();
        return;
    }
    // The Kestrel 5700: its guns' page, as they are read; a read refused says why on the button
    read_started = true;
    read_sequence = k.sequence;
    if (kestrel_request_guns() == ESP_OK) {
        pick_ticked = 0;
        pick_preticked = false;
        keep_started = false;
        pick_shown_guns = UINT32_MAX;
        lv_obj_scroll_to_y(pick_page.list, 0, LV_ANIM_OFF);
        lv_obj_set_hidden(pick_page.root, false);
        lv_obj_move_foreground(pick_page.root);
        show_pick();
    }
    show_fetch();
    rifles_update_swipes();
}


// The receive's screen follows it: its step under the name; a gun received opens "Received and in use", and each
// gun after it (the app may send several) shows there in its place; a receive that ended without one goes back to
// the Fetch page, its button saying why
static void show_receive(const kestrel_status_t * k) {
    if (!receive_started) {
        return;
    }
    if (k->received_id != receive_received_id) {
        receive_received_id = k->received_id;
        if (!lv_obj_is_hidden(receive_screen) || !lv_obj_is_hidden(done_screen)) {
            lv_obj_set_hidden(receive_screen, true);
            show_done("Received and in use");
        }
        return;
    }
    if (lv_obj_is_hidden(receive_screen)) {
        return;
    }
    if (k->state == KESTREL_PULL_RUNNING) {
        lv_label_set_text(receive_line, k->message);
    }
    else if (k->sequence != receive_sequence) {
        lv_obj_set_hidden(receive_screen, true);
        rifles_update_swipes();
    }
}


// Stop: the unit no longer shows itself as a Kestrel; back to the Fetch page
static void receive_stop_cb(lv_event_t * e) {
    kestrel_stop_receive();
    lv_obj_set_hidden(receive_screen, true);
    rifles_update_swipes();
}


// One of the first row's lines; NULL hides it
static void set_pick_line(int i, const char * text, const lv_font_t * font, lv_color_t colour) {
    lv_obj_set_hidden(pick_lines[i], text == NULL);
    if (text != NULL) {
        lv_label_set_text(pick_lines[i], text);
        lv_obj_set_style_text_font(pick_lines[i], font, LV_PART_MAIN);
        lv_obj_set_style_text_color(pick_lines[i], colour, LV_PART_MAIN);
    }
}


// The first row: what to do on the Kestrel while it connects; the guns read while they arrive; then what to do with
// them, or that there are none. A read that stopped before the last gun says so, and, when the Kestrel may be left on
// another gun, to check it
_Static_assert(BALLISTICS_RIFLE_MAX == 6, "the words say six");
static void show_pick_info(const kestrel_status_t * k, bool reading, int read, int ticked) {
    char text[48];
    if (reading && !k->guns_reading) {
        const bool hud = kestrel_settings.mode == KESTREL_MODE_HUD;
        char name[KESTREL_NAME_SIZE];
        if (hud) {
            kestrel_hud_name(name, sizeof(name));
        }
        else {
            strlcpy(name, kestrel_settings.peer_name, sizeof(name));
        }
        set_pick_line(0, hud ? "In HUD Connect, pick" : "With the phone app closed", &lv_font_montserrat_18,
                      UI_COLOUR_CAPTION);
        set_pick_line(1, name, &lv_font_montserrat_20, UI_COLOUR_TEXT);
        set_pick_line(2, strncmp(k->message, "Waiting", 7) == 0 ? "Waiting for the Kestrel..." : k->message,
                      &lv_font_montserrat_18, UI_COLOUR_ACCENT);
        return;
    }
    if (reading) {
        snprintf(text, sizeof(text), "%d read", read);
        set_pick_line(0, "Reading the guns...", &lv_font_montserrat_20, UI_COLOUR_ACCENT);
        set_pick_line(1, text, &lv_font_montserrat_18, UI_COLOUR_CAPTION);
        set_pick_line(2, NULL, NULL, UI_COLOUR_TEXT);
        return;
    }
    if (read == 0) {
        set_pick_line(0, "No guns found", &lv_font_montserrat_20, UI_COLOUR_TEXT);
        set_pick_line(1, "Nothing to keep", &lv_font_montserrat_18, UI_COLOUR_CAPTION);
        set_pick_line(2, NULL, NULL, UI_COLOUR_TEXT);
        return;
    }
    const bool stopped = k->state == KESTREL_PULL_FAILED;
    if (k->guns_more) {
        snprintf(text, sizeof(text), "The first %d guns • up to six", read);
    }
    else {
        snprintf(text, sizeof(text), "%d gun%s%s • up to six", read, read == 1 ? "" : "s", stopped ? " read" : "");
    }
    set_pick_line(0, stopped ? "The read stopped" : "Tap the guns to keep", &lv_font_montserrat_20,
                  stopped ? UI_COLOUR_ACCENT : UI_COLOUR_TEXT);
    set_pick_line(1, text, &lv_font_montserrat_18, UI_COLOUR_CAPTION);
    if (!k->guns_restored) {
        set_pick_line(2, "Check the Kestrel's gun", &lv_font_montserrat_18, UI_COLOUR_ACCENT);
    }
    else if (ticked >= BALLISTICS_RIFLE_MAX) {
        set_pick_line(2, "Six ticked: the most", &lv_font_montserrat_18, UI_COLOUR_ACCENT);
    }
    else {
        set_pick_line(2, NULL, NULL, UI_COLOUR_TEXT);
    }
}


// The guns' page follows the read: each gun as it arrives, the one selected on the Kestrel ticked; a gun that cannot
// be worked out greyed, not to be ticked; with six ticked, the others greyed. Keep once the read has ended and a gun
// is ticked. A read that failed before any gun goes back to the Fetch page, its button saying why; Keep's end opens
// the end page
static void show_pick(void) {
    if (lv_obj_is_hidden(pick_page.root)) {
        return;
    }
    const kestrel_status_t k = kestrel_get_status();
    pick_shown_guns = k.guns_id;
    if (keep_started) {
        if (k.kept_id != keep_kept_id && k.state != KESTREL_PULL_RUNNING) {
            keep_started = false;
            char caption[32];
            if (k.kept_count == 1) {
                strlcpy(caption, "Kept and in use", sizeof(caption));
            }
            else {
                snprintf(caption, sizeof(caption), "%d kept, in use", k.kept_count);
            }
            show_done(caption);
            lv_obj_set_hidden(pick_page.root, true);
            lv_obj_move_foreground(done_screen);
        }
        return;
    }
    const bool reading = k.state == KESTREL_PULL_RUNNING;
    const int read = __builtin_popcount(k.guns_read);
    if (!reading && read == 0 && k.state != KESTREL_PULL_DONE) {
        lv_obj_set_hidden(pick_page.root, true);
        rifles_update_swipes();
        return;
    }

    // The selected gun ticked once, as it arrives
    resolver_rifle_info_t info;
    if (!pick_preticked && k.guns_selected >= 0 && (k.guns_read & (1U << k.guns_selected))) {
        pick_preticked = true;
        if (ballistics_gun_list_info(k.guns_selected, &info)) {
            pick_ticked |= 1U << k.guns_selected;
        }
    }
    pick_ticked &= k.guns_read;
    const int ticked = __builtin_popcount(pick_ticked);

    uint32_t visible = 1U << PICK_ROW_INFO;
    for (int slot = 0; slot < KESTREL_GUN_LIST_MAX; slot++) {
        lv_obj_t * row = pick_rows[PICK_ROW_GUN(slot)];
        const bool have = k.guns_read & (1U << slot);
        lv_obj_set_hidden(row, !have);
        if (!have) {
            continue;
        }
        visible |= 1U << PICK_ROW_GUN(slot);
        uint8_t record[KL_GUN_RECORD_SIZE];
        char name[KL_GUN_NAME_SIZE] = "";
        if (kestrel_gun_list_record(slot, record)) {
            memcpy(name, &record[382], KL_GUN_NAME_SIZE - 1);     // record offset 382, 12 ASCII (ICD §7.5)
            name[KL_GUN_NAME_SIZE - 1] = '\0';
        }
        const bool known = ballistics_gun_list_info(slot, &info);
        const bool on = pick_ticked & (1U << slot);
        const bool greyed = !known || (!on && ticked >= BALLISTICS_RIFLE_MAX);
        char line[48];
        if (known) {
            format_rifle_line(line, sizeof(line), &info);
        }
        else {
            strlcpy(line, "Cannot be used here", sizeof(line));
        }
        lv_label_set_text(pick_names[slot], known ? info.name : name);
        lv_label_set_text(pick_values[slot], line);
        lv_obj_set_state(row, LV_STATE_CHECKED, on);
        lv_obj_set_hidden(pick_marks[slot], !on);
        lv_obj_set_style_text_color(pick_names[slot], greyed ? UI_COLOUR_CAPTION : UI_COLOUR_TEXT, LV_PART_MAIN);
        lv_obj_set_style_text_color(pick_values[slot], on ? UI_COLOUR_ACTION_INK :
                                    greyed ? UI_COLOUR_CAPTION : UI_COLOUR_ACCENT, LV_PART_MAIN);
    }
    show_pick_info(&k, reading, read, ticked);
    const bool keep = !reading && ticked > 0;
    lv_obj_set_hidden(pick_rows[PICK_ROW_KEEP], !keep);
    if (keep) {
        visible |= 1U << PICK_ROW_KEEP;
        lv_label_set_text_fmt(pick_keep_label, "Keep %d", ticked);
    }
    if (visible != pick_shown_visible) {
        pick_shown_visible = visible;
        layout_page(&pick_page);
    }
}


// A gun: ticked or unticked, up to six; one that cannot be worked out does nothing
static void pick_row_clicked_cb(lv_event_t * e) {
    const int slot = (int) (intptr_t) lv_event_get_user_data(e);
    resolver_rifle_info_t info;
    if (keep_started || !ballistics_gun_list_info(slot, &info)) {
        return;
    }
    const uint32_t bit = 1U << slot;
    if (pick_ticked & bit) {
        pick_ticked &= ~bit;
    }
    else if (__builtin_popcount(pick_ticked) < BALLISTICS_RIFLE_MAX) {
        pick_ticked |= bit;
    }
    show_pick();
}


// Keep: the ticked guns, the one selected on the Kestrel in use if it is ticked, otherwise the first ticked
static void keep_clicked_cb(lv_event_t * e) {
    const kestrel_status_t k = kestrel_get_status();
    if (pick_ticked == 0 || keep_started) {
        return;
    }
    const int in_use = k.guns_selected >= 0 && (pick_ticked & (1U << k.guns_selected)) ? k.guns_selected :
                       __builtin_ctz(pick_ticked);
    if (kestrel_keep_guns(pick_ticked, in_use) == ESP_OK) {
        keep_started = true;
        keep_kept_id = k.kept_id;
    }
}


// Back: the read stops (the Kestrel's gun put back first), the guns read are let go
static void pick_back_cb(lv_event_t * e) {
    kestrel_stop_guns();
    lv_obj_set_hidden(pick_page.root, true);
    rifles_update_swipes();
}


// Back to the list; a read under way goes on, and its end still shows
static void fetch_back_cb(lv_event_t * e) {
    lv_obj_set_hidden(fetch_page.root, true);
    rifles_update_swipes();
}


// The rifle read or received, now in use: its name, speed and zero, over the Fetch page
static void show_done(const char * caption) {
    lv_label_set_text(done_caption, caption);
    const int in_use = ballistics_rifle_in_use();
    char name[RESOLVER_NAME_SIZE] = "";
    char line[48] = "";
    resolver_rifle_info_t info;
    if (in_use >= 0) {
        ballistics_rifle_name(in_use, name, sizeof(name));
        if (ballistics_rifle_info(in_use, &info)) {
            format_rifle_line(line, sizeof(line), &info);
        }
    }
    lv_label_set_text(done_name, name);
    lv_label_set_text(done_line, line);
    lv_obj_set_hidden(done_screen, false);
    lv_obj_move_foreground(done_screen);
    rifles_update_swipes();
}


// Done: back to the list, the rifle read outlined in it; a receive ends
static void done_clicked_cb(lv_event_t * e) {
    kestrel_stop_receive();
    lv_obj_set_hidden(pick_page.root, true);
    lv_obj_set_hidden(done_screen, true);
    lv_obj_set_hidden(fetch_page.root, true);
    const int in_use = ballistics_rifle_in_use();
    if (in_use >= 0 && in_use < BALLISTICS_RIFLE_MAX) {
        lv_obj_update_layout(rifles_page.list);
        lv_obj_scroll_to_view(rifle_rows[in_use], LV_ANIM_OFF);
        lv_obj_update_snap(rifles_page.list, LV_ANIM_OFF);
    }
    rifles_update_swipes();
}


static void rifle_back_cb(lv_event_t * e) {
    rifle_page_index = -1;
    lv_obj_set_hidden(rifle_page.root, true);
    ui_confirm_close(confirm);
    rifles_update_swipes();
}


static void use_clicked_cb(lv_event_t * e) {
    if (rifle_page_index >= 0 && rifle_page_index != ballistics_rifle_in_use()) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_use_rifle(rifle_page_index));
        rifles_refresh();
    }
}


static void delete_answered(bool confirmed, void * ctx) {
    char name[RESOLVER_NAME_SIZE];
    // Only the rifle the question named: a read may have put another in its place since
    if (!confirmed || rifle_page_index < 0 || !ballistics_rifle_name(rifle_page_index, name, sizeof(name)) ||
        strcmp(name, rifle_page_name) != 0) {
        return;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_delete_rifle(rifle_page_index));
    rifle_page_index = -1;
    lv_obj_set_hidden(rifle_page.root, true);
    rifles_refresh();
}


static void delete_clicked_cb(lv_event_t * e) {
    char name[RESOLVER_NAME_SIZE];
    char question[RESOLVER_NAME_SIZE + 16];
    if (rifle_page_index < 0 || !ballistics_rifle_name(rifle_page_index, name, sizeof(name))) {
        return;
    }
    snprintf(question, sizeof(question), "Delete %s?", name);
    ui_confirm_open(confirm, question, "Delete", UI_LOOK_DANGER, delete_answered, NULL);
}


// A rifle's row: the tick when it is in use, then its name over its velocity and zero
static lv_obj_t * create_rifle_row(int i) {
    lv_obj_t * r = ui_button_create(rifles_page.list, UI_LOOK_NEUTRAL);
    lv_obj_add_event_cb(r, rifle_row_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) i);
    lv_obj_set_size(r, lv_pct(100), SETUP_ROW_PORTRAIT_PX);     // the lock sets the height
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(r, SETUP_ROW_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(r, 12, LV_PART_MAIN);
    lv_obj_set_style_border_color(r, UI_COLOUR_TEXT, LV_PART_MAIN);

    rifle_marks[i] = lv_label_create(r);
    lv_obj_set_style_text_font(rifle_marks[i], &lv_font_montserrat_28, LV_PART_MAIN);
    lv_label_set_text(rifle_marks[i], LV_SYMBOL_OK);

    lv_obj_t * text = lv_obj_create(r);
    lv_obj_remove_style_all(text);
    lv_obj_set_flex_grow(text, 1);
    lv_obj_set_height(text, LV_SIZE_CONTENT);
    lv_obj_set_scrollable(text, false);
    lv_obj_set_clickable(text, false);
    lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(text, 2, LV_PART_MAIN);
    rifle_names[i] = lv_label_create(text);
    lv_obj_set_width(rifle_names[i], lv_pct(100));
    lv_label_set_long_mode(rifle_names[i], LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(rifle_names[i], &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_height(rifle_names[i], lv_font_get_line_height(&lv_font_montserrat_24));     // one line, cut with dots
    rifle_values[i] = lv_label_create(text);
    lv_obj_set_width(rifle_values[i], lv_pct(100));
    lv_label_set_long_mode(rifle_values[i], LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(rifle_values[i], &lv_font_montserrat_18, LV_PART_MAIN);
    lv_obj_set_height(rifle_values[i], lv_font_get_line_height(&lv_font_montserrat_18));
    lv_obj_set_style_text_color(rifle_values[i], UI_COLOUR_ACCENT, LV_PART_MAIN);
    return r;
}


static void create_rifles_list(void) {
    for (int i = 0; i < BALLISTICS_RIFLE_MAX; i++) {
        rifle_rows[i] = create_rifle_row(i);
    }
    lv_obj_t * none_value;
    rifle_rows[RIFLE_ROW_NONE] = create_row(rifles_page.list, "No rifles yet", false, NULL, RIFLE_ROW_NONE,
                                            &none_value);
    lv_label_set_text(none_value, "Fetch one, below");

    // The action that opens the ways to add a rifle, orange as the dope tile's Pull
    lv_obj_t * fetch = ui_button_create(rifles_page.list, UI_LOOK_ACTION);
    lv_obj_set_size(fetch, lv_pct(100), SETUP_ROW_PORTRAIT_PX);
    lv_obj_add_event_cb(fetch, rifle_row_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) RIFLE_ROW_FETCH);
    lv_obj_t * label = ui_label_create(fetch, &lv_font_montserrat_28);
    lv_label_set_text(label, "Fetch gun data");
    rifle_rows[RIFLE_ROW_FETCH] = fetch;

    rifles_page.rows = rifle_rows;
    rifles_page.count = RIFLE_ROW_COUNT;
}


// A line of a rifle's numbers: its caption left, its value right
static void create_info_line(lv_obj_t * parent, info_line_t line, const char * caption) {
    lv_obj_t * l = lv_obj_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_size(l, lv_pct(100), SETUP_INFO_LINE_PX);
    lv_obj_set_scrollable(l, false);
    lv_obj_set_style_pad_hor(l, 12, LV_PART_MAIN);
    lv_obj_set_flex_flow(l, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(l, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t * c = lv_label_create(l);
    lv_obj_set_style_text_font(c, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(c, UI_COLOUR_CAPTION, LV_PART_MAIN);
    lv_label_set_text(c, caption);
    info_values[line] = lv_label_create(l);
    lv_obj_set_style_text_font(info_values[line], &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_color(info_values[line], UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_label_set_text(info_values[line], "");
}


static void create_rifle_page(lv_obj_t * tile) {
    create_page(&rifle_page, tile, "", rifle_back_cb, false);
    lv_obj_set_hidden(rifle_page.root, true);
    lv_obj_t * list = rifle_page.list;

    rifle_in_use = lv_label_create(list);
    lv_obj_set_height(rifle_in_use, SETUP_INFO_LINE_PX);
    lv_obj_set_style_pad_left(rifle_in_use, 12, LV_PART_MAIN);
    lv_obj_set_style_text_font(rifle_in_use, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_color(rifle_in_use, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_label_set_text(rifle_in_use, LV_SYMBOL_OK "  In use");

    rifle_use = ui_button_create(list, UI_LOOK_ACTION);
    lv_obj_set_size(rifle_use, lv_pct(100), UI_ACTION_PX);
    lv_obj_set_style_margin_bottom(rifle_use, SETUP_GAP_PX, LV_PART_MAIN);
    lv_obj_add_event_cb(rifle_use, use_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t * use_label = ui_label_create(rifle_use, &lv_font_montserrat_28);
    lv_label_set_text(use_label, "Use this rifle");

    static const char * const captions[INFO_COUNT] = {
        [INFO_VELOCITY] = "Velocity",
        [INFO_ZERO] = "Zero",
        [INFO_SIGHT] = "Sight height",
        [INFO_TWIST] = "Twist",
        [INFO_DRAG] = "Drag",
        [INFO_BULLET] = "Bullet",
        [INFO_FROM] = "From",
    };
    for (int i = 0; i < INFO_COUNT; i++) {
        create_info_line(list, (info_line_t) i, captions[i]);
    }

    rifle_delete = ui_button_create(list, UI_LOOK_DANGER);
    lv_obj_set_size(rifle_delete, lv_pct(100), SETUP_ROW_PORTRAIT_PX);
    lv_obj_set_style_margin_top(rifle_delete, SETUP_GAP_PX, LV_PART_MAIN);
    lv_obj_add_event_cb(rifle_delete, delete_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t * label = ui_label_create(rifle_delete, &lv_font_montserrat_28);
    lv_label_set_text(label, "Delete this rifle");
}


// A way to fetch gun data: an orange action, its name over what it needs (board 27.4)
static void create_source_row(source_t source) {
    lv_obj_t * r = ui_button_create(fetch_page.list, UI_LOOK_ACTION);
    lv_obj_set_size(r, lv_pct(100), SETUP_ROW_PORTRAIT_PX);     // the lock sets the height
    lv_obj_add_event_cb(r, source_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) source);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_hor(r, SOURCE_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(r, 2, LV_PART_MAIN);
    source_names[source] = lv_label_create(r);
    lv_obj_set_style_text_font(source_names[source], &lv_font_montserrat_24, LV_PART_MAIN);
    source_needs[source] = lv_label_create(r);
    lv_obj_set_width(source_needs[source], lv_pct(100));
    lv_label_set_long_mode(source_needs[source], LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(source_needs[source], &lv_font_montserrat_18, LV_PART_MAIN);
    lv_obj_set_height(source_needs[source], lv_font_get_line_height(&lv_font_montserrat_18));
    source_rows[source] = r;
}


static void create_fetch_page(lv_obj_t * tile) {
    create_page(&fetch_page, tile, "Fetch gun data", fetch_back_cb, true);
    lv_obj_set_hidden(fetch_page.root, true);
    for (int i = 0; i < SOURCE_COUNT; i++) {
        create_source_row((source_t) i);
    }
    fetch_page.rows = source_rows;
    fetch_page.count = SOURCE_COUNT;

    // The end of a read: "Read and in use", the rifle, Done (board 27.4)
    done_screen = lv_obj_create(tile);
    lv_obj_remove_style_all(done_screen);
    lv_obj_set_size(done_screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(done_screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(done_screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_scrollable(done_screen, false);
    lv_obj_set_clickable(done_screen, true);
    lv_obj_set_hidden(done_screen, true);
    done_text = lv_obj_create(done_screen);
    lv_obj_remove_style_all(done_text);
    lv_obj_set_scrollable(done_text, false);
    lv_obj_set_flex_flow(done_text, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(done_text, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(done_text, 10, LV_PART_MAIN);
    done_caption = ui_label_create(done_text, &lv_font_montserrat_20);
    lv_obj_set_style_text_color(done_caption, UI_COLOUR_CAPTION, LV_PART_MAIN);
    lv_label_set_text(done_caption, "Read and in use");
    done_name = ui_label_create(done_text, &lv_font_montserrat_32);
    done_line = ui_label_create(done_text, &lv_font_montserrat_20);
    lv_obj_set_style_text_color(done_line, UI_COLOUR_TEXT_SOFT, LV_PART_MAIN);
    done_button = ui_button_create(done_screen, UI_LOOK_NEUTRAL);
    lv_obj_add_event_cb(done_button, done_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t * label = ui_label_create(done_button, &lv_font_montserrat_32);
    lv_label_set_text(label, "Done");

    // Receiving from the Kestrel app: what to connect to in the app, how it goes, Stop (board 27.4)
    receive_screen = lv_obj_create(tile);
    lv_obj_remove_style_all(receive_screen);
    lv_obj_set_size(receive_screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(receive_screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(receive_screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_scrollable(receive_screen, false);
    lv_obj_set_clickable(receive_screen, true);
    lv_obj_set_hidden(receive_screen, true);
    receive_text = lv_obj_create(receive_screen);
    lv_obj_remove_style_all(receive_text);
    lv_obj_set_scrollable(receive_text, false);
    lv_obj_set_flex_flow(receive_text, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(receive_text, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(receive_text, 12, LV_PART_MAIN);
    lv_obj_t * caption = ui_label_create(receive_text, &lv_font_montserrat_20);
    lv_obj_set_style_text_color(caption, UI_COLOUR_CAPTION, LV_PART_MAIN);
    lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_text(caption, "In Kestrel LiNK,\nconnect to");
    lv_obj_t * name = ui_label_create(receive_text, &lv_font_montserrat_28);
    char text[24];
    kestrel_receive_name(text, sizeof(text));
    lv_label_set_text(name, text);
    receive_line = ui_label_create(receive_text, &lv_font_montserrat_20);
    lv_obj_set_style_text_color(receive_line, UI_COLOUR_ACCENT, LV_PART_MAIN);
    receive_button = ui_button_create(receive_screen, UI_LOOK_NEUTRAL);
    lv_obj_add_event_cb(receive_button, receive_stop_cb, LV_EVENT_SHORT_CLICKED, NULL);
    label = ui_label_create(receive_button, &lv_font_montserrat_32);
    lv_label_set_text(label, "Stop");
}


// The end of a read, and the receive's screen: their words from the top, a full action at the bottom
// A gun on the guns' page: the tick when ticked, its name over its velocity and zero, as a kept rifle's row
static lv_obj_t * create_pick_row(int slot) {
    lv_obj_t * r = ui_button_create(pick_page.list, UI_LOOK_NEUTRAL);
    lv_obj_add_event_cb(r, pick_row_clicked_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) slot);
    lv_obj_set_size(r, lv_pct(100), SETUP_ROW_PORTRAIT_PX);     // the lock sets the height
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(r, SETUP_ROW_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(r, 12, LV_PART_MAIN);
    lv_obj_set_hidden(r, true);

    pick_marks[slot] = lv_label_create(r);
    lv_obj_set_style_text_font(pick_marks[slot], &lv_font_montserrat_28, LV_PART_MAIN);
    lv_obj_set_style_text_color(pick_marks[slot], UI_COLOUR_ACTION_INK, LV_PART_MAIN);
    lv_label_set_text(pick_marks[slot], LV_SYMBOL_OK);

    lv_obj_t * text = lv_obj_create(r);
    lv_obj_remove_style_all(text);
    lv_obj_set_flex_grow(text, 1);
    lv_obj_set_height(text, LV_SIZE_CONTENT);
    lv_obj_set_scrollable(text, false);
    lv_obj_set_clickable(text, false);
    lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(text, 2, LV_PART_MAIN);
    pick_names[slot] = lv_label_create(text);
    lv_obj_set_width(pick_names[slot], lv_pct(100));
    lv_label_set_long_mode(pick_names[slot], LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(pick_names[slot], &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_height(pick_names[slot], lv_font_get_line_height(&lv_font_montserrat_24));
    pick_values[slot] = lv_label_create(text);
    lv_obj_set_width(pick_values[slot], lv_pct(100));
    lv_label_set_long_mode(pick_values[slot], LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(pick_values[slot], &lv_font_montserrat_18, LV_PART_MAIN);
    lv_obj_set_height(pick_values[slot], lv_font_get_line_height(&lv_font_montserrat_18));
    return r;
}


// Kestrel 5700: the guns' page (board 27.4)
static void create_pick_page(lv_obj_t * tile) {
    create_page(&pick_page, tile, "Kestrel\n5700", pick_back_cb, true);       // two lines, as board 27.4
    lv_obj_set_hidden(pick_page.root, true);

    // The first row: information, not a button; up to three lines
    lv_obj_t * info = lv_obj_create(pick_page.list);
    lv_obj_remove_style_all(info);
    lv_obj_set_scrollable(info, false);
    lv_obj_set_size(info, lv_pct(100), SETUP_ROW_PORTRAIT_PX);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(info, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_hor(info, SETUP_ROW_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(info, 2, LV_PART_MAIN);
    for (int i = 0; i < 3; i++) {
        pick_lines[i] = lv_label_create(info);
        lv_obj_set_width(pick_lines[i], lv_pct(100));
        lv_label_set_long_mode(pick_lines[i], LV_LABEL_LONG_MODE_DOTS);
        lv_label_set_text(pick_lines[i], "");
    }
    pick_rows[PICK_ROW_INFO] = info;

    for (int slot = 0; slot < KESTREL_GUN_LIST_MAX; slot++) {
        pick_rows[PICK_ROW_GUN(slot)] = create_pick_row(slot);
    }

    lv_obj_t * keep = ui_button_create(pick_page.list, UI_LOOK_ACTION);
    lv_obj_set_size(keep, lv_pct(100), SETUP_ROW_PORTRAIT_PX);
    lv_obj_add_event_cb(keep, keep_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);
    pick_keep_label = ui_label_create(keep, &lv_font_montserrat_28);
    lv_obj_set_hidden(keep, true);
    pick_rows[PICK_ROW_KEEP] = keep;

    pick_page.rows = pick_rows;
    pick_page.count = PICK_ROW_COUNT;
}


static void layout_done(void) {
    const int32_t m = DISPLAY_MARGIN_PX;
    const int32_t w = screen_width();
    const int32_t h = screen_height();
    lv_obj_set_pos(done_text, m, portrait ? 52 : 20);
    lv_obj_set_size(done_text, w - 2 * m, LV_SIZE_CONTENT);
    lv_obj_set_pos(done_button, m, h - m - UI_ACTION_PX);
    lv_obj_set_size(done_button, w - 2 * m, UI_ACTION_PX);
    lv_obj_set_pos(receive_text, m, portrait ? 52 : 20);
    lv_obj_set_size(receive_text, w - 2 * m, LV_SIZE_CONTENT);
    lv_obj_set_pos(receive_button, m, h - m - UI_ACTION_PX);
    lv_obj_set_size(receive_button, w - 2 * m, UI_ACTION_PX);
}


void create_resolver_rifles_view(lv_obj_t * parent) {
    rifles_tile = parent;
    create_page(&rifles_page, parent, "Rifles", NULL, true);
    create_rifles_list();
    create_rifle_page(parent);
    create_fetch_page(parent);
    create_pick_page(parent);
    confirm = ui_confirm_create(parent);    // last: over the rest
    ESP_ERROR_CHECK(confirm == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    resolver_rifles_view_rotation_event_callback(NULL);
    rifles_refresh();
}


void resolver_rifles_view_rotation_event_callback(lv_event_t * e) {
    portrait = system_config.rotation == LV_DISPLAY_ROTATION_0 || system_config.rotation == LV_DISPLAY_ROTATION_180;
    layout_page(&rifles_page);
    layout_page(&rifle_page);
    layout_page(&fetch_page);
    layout_page(&pick_page);
    layout_done();
    show_fetch();       // its words' lines follow the row's width
    // Delete this rifle: a row of the list's height
    lv_obj_set_height(rifle_delete, portrait ? SETUP_ROW_PORTRAIT_PX : SETUP_ROW_LANDSCAPE_PX);
    ui_confirm_set_rotation(confirm, portrait);
}


void enable_resolver_rifles_view(bool enable) {
    if (enable) {
        rifles_refresh();
        if (rifles_timer == NULL) {
            rifles_timer = lv_timer_create(rifles_timer_cb, SETUP_REFRESH_MS, NULL);
        }
    }
    else {
        // Leaving comes back to the list; a read under way goes on, and its end shows on return. A receive ends: the
        // unit no longer waits for the phone once its screen is gone
        if (receive_started) {
            kestrel_stop_receive();
        }
        lv_obj_set_hidden(receive_screen, true);
        // The guns' page is let go: a read of them stops, the Kestrel's gun put back
        kestrel_stop_guns();
        lv_obj_set_hidden(pick_page.root, true);
        keep_started = false;
        rifle_page_index = -1;
        lv_obj_set_hidden(rifle_page.root, true);
        lv_obj_set_hidden(fetch_page.root, true);
        lv_obj_set_hidden(done_screen, true);
        ui_confirm_close(confirm);
        rifles_update_swipes();
        if (rifles_timer != NULL) {
            lv_timer_delete(rifles_timer);
            rifles_timer = NULL;
        }
    }
}
