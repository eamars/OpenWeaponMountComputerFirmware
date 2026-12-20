#include "resolver_view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "app_cfg.h"
#include "ballistics.h"
#include "display_shape.h"
#include "dope_view.h"
#include "font_dope_digits.h"
#include "kestrel_service.h"
#include "main_tileview.h"
#include "resolver_aim.h"
#include "resolver_overview.h"
#include "system_config.h"
#include "value_editor.h"
#include "ui_confirm.h"
#include "ui_theme.h"

// The target card (ADR-027 boards 27.1 to 27.3), the tile left of the level: what the holds are worked out with (the
// rifle in use and the weather), the one wind, then one row per target with its holds, then Add target, Send to the
// dope card (where the dope card stands inside it), Overview (the stage from above; ADR-027 step 8) and Clear all. A row opens the target's page (Back, the holds,
// Range, Aimed, Next); the wind row opens the wind's page (Wind, Gust, From, Read from Kestrel, Done).
// Where something is, a target or where the wind comes from, is shown as a magnetic bearing (ADR-027 step 7); the wind
// on a target's line as a clock on its row. Until a target is aimed the stage has no bearing, and the wind reads as a
// clock on the reference's line, the first target on the card (ADR-025).
// Every holds block is two columns, each its caption over its value. Rows are locked to the grid: two to a screen in
// landscape, three in portrait. The holds are worked out again whenever the stage, the weather or the rifle changed
// (ballistics_change_count), or the dope card's size or names did.

#define CARD_GAP_PX 20
#define CARD_ROW_MIN_PX UI_ACTION_PX
#define CARD_CELL_PX UI_ACTION_PX
#define CARD_ROW_INSET_PX 16
#define CARD_CELL_INSET_PX 6            // a cell's side padding
#define CARD_REFRESH_MS 300
#define CARD_FIRST_RANGE_M 300          // a new target's range when no target lies before it
#define CARD_OUTLINE_PX 3               // the current target's white outline
#define CARD_PAGE_CELL_PORTRAIT_PX 142  // a target's page in portrait: Range and Aimed (board 27.2)

#define TAG "ResolverView"

_Static_assert(BALLISTICS_STAGE_MAX == DOPE_TARGET_MAX, "the stage maps target to target onto the dope card");

typedef struct {
    lv_obj_t * row;
    lv_obj_t * head;            // the letter with the range and the angle: a column in landscape, a line in portrait
    lv_obj_t * letter;
    lv_obj_t * where;           // "520 m\n0°" or "520 m • 0°"
    lv_obj_t * elevation_caption;
    lv_obj_t * elevation;
    lv_obj_t * wind_caption;    // "Wind • 2:30"
    lv_obj_t * wind_box;
    lv_obj_t * wind;
    lv_obj_t * gust;            // "/0.9" after the wind
} target_row_t;

typedef struct {
    lv_obj_t * button;
    lv_obj_t * caption;
    lv_obj_t * value;
    lv_obj_t * unit;
} cell_t;

// What a value editor edits
typedef enum {
    EDIT_RANGE,
    EDIT_WIND,
    EDIT_GUST,
    EDIT_FROM,          // the wind's direction by hand: half hours on the reference's line
} edit_t;

static lv_obj_t * tile = NULL;
static value_editor_t * editor = NULL;
static lv_timer_t * refresh_timer = NULL;
static bool portrait = false;

// The card
static lv_obj_t * list = NULL;
static lv_obj_t * info_row = NULL;      // what the holds are worked out with: information, not a button
static lv_obj_t * info_name = NULL;
static lv_obj_t * info_weather = NULL;
static lv_obj_t * info_source = NULL;
static lv_obj_t * wind_row = NULL;
static lv_obj_t * wind_row_value = NULL;
static lv_obj_t * wind_row_unit = NULL;
static lv_obj_t * wind_row_from = NULL;
HEAPS_CAPS_ATTR static target_row_t rows[BALLISTICS_STAGE_MAX];
static lv_obj_t * add_row = NULL;
static lv_obj_t * add_value = NULL;     // "D, 300 m": the target Add opens, and the range it starts from
static int add_index = -1;              // the target Add opens; -1 when the card is full
static lv_obj_t * send_row = NULL;
static lv_obj_t * send_status = NULL;   // where the dope card stands
HEAPS_CAPS_ATTR static dope_target_t send_card[DOPE_TARGET_MAX];
static lv_obj_t * overview_row = NULL;
static lv_obj_t * clear_row = NULL;
static ui_confirm_t * confirm = NULL;   // Clear all asks first

// One target's page
static lv_obj_t * page = NULL;
static int page_index = -1;             // the target shown; -1 when the page is closed
HEAPS_CAPS_ATTR static cell_t page_back;
static lv_obj_t * page_holds = NULL;
static lv_obj_t * page_elevation_group = NULL;
static lv_obj_t * page_elevation_caption = NULL;
static lv_obj_t * page_elevation = NULL;
static lv_obj_t * page_wind_group = NULL;
static lv_obj_t * page_wind_caption = NULL;
static lv_obj_t * page_wind = NULL;
static lv_obj_t * page_gust = NULL;
static lv_obj_t * page_where = NULL;    // portrait: "410 m • 247° • 3° up" over the holds
HEAPS_CAPS_ATTR static cell_t page_range;
HEAPS_CAPS_ATTR static cell_t page_aimed;
HEAPS_CAPS_ATTR static cell_t page_next;

// The stage wind's page
static lv_obj_t * wind_page = NULL;
HEAPS_CAPS_ATTR static cell_t wind_cell;
HEAPS_CAPS_ATTR static cell_t gust_cell;
HEAPS_CAPS_ATTR static cell_t from_cell;
HEAPS_CAPS_ATTR static cell_t kestrel_cell;
static lv_obj_t * wind_done = NULL;
static uint32_t kestrel_read_sequence = 0;      // the Kestrel's status when the cell was tapped
static bool kestrel_read_started = false;       // the Kestrel cell shows how its read goes, from its tap to the close
static bool kestrel_busy_shown = false;         // tapped while another of the Kestrel's jobs ran
static uint32_t shown_kestrel_sequence = UINT32_MAX;

// What is shown, so the timer redraws only on a change
HEAPS_CAPS_ATTR static ballistics_stage_t stage;
HEAPS_CAPS_ATTR static ballistics_answer_t answers[BALLISTICS_STAGE_MAX];
static uint32_t shown_change_count = UINT32_MAX;
static int shown_count = -1;
static int shown_names = -1;
static int shown_current = -2;
static bool shown_have_rifle = false;
static uint32_t shown_rows_mask = UINT32_MAX;   // which target rows are shown, so the grid is locked again on a change


/*
----------------------------------------------------
Text
----------------------------------------------------
*/

// A clock on the bore from degrees, to the nearest half hour as the aim screen sets it: 90 is 3:00, 100 is 3:30. The
// holds are worked out from the degrees
static void format_clock_deg(char * buf, size_t size, int32_t deg) {
    const int32_t half_hours = (((int32_t) lroundf(deg / 15.0f) % 24) + 24) % 24;
    const int32_t hour = half_hours / 2;
    snprintf(buf, size, "%ld:%s", hour == 0 ? 12L : (long) hour, half_hours % 2 ? "30" : "00");
}


// The stage wind's clock on the reference's line
static void format_clock(char * buf, size_t size) {
    format_clock_deg(buf, size,
                     lroundf(stage.wind_from_x10 / 10.0f - ballistics_reference_deg(&stage, dope_target_count())));
}


// Where the wind comes from as a magnetic bearing ("243°"); false while no target is aimed, so the stage has none
static bool format_wind_bearing(char * buf, size_t size) {
    if (ballistics_reference(&stage, dope_target_count()) < 0) {
        return false;
    }
    snprintf(buf, size, "%ld°", (long) lroundf(ballistics_magnetic_x10(&stage, stage.wind_from_x10) / 10.0f) % 360);
    return true;
}


// The reference's name ("A"): the first target on the card that is aimed, else the first on the card
static void reference_name(char * buf, size_t size) {
    const int count = dope_target_count();
    int index = ballistics_reference(&stage, count);
    for (int i = 0; index < 0 && i < count && i < BALLISTICS_STAGE_MAX; i++) {
        if (stage.target[i].range_m != 0) {
            index = i;
        }
    }
    dope_target_name(buf, size, index < 0 ? 0 : index);
}


static void format_speed(char * buf, size_t size, int32_t x10) {
    snprintf(buf, size, "%ld.%ld", (long) (x10 / 10), (long) (x10 % 10));
}


// A target's direction: its magnetic bearing in whole degrees, "247°"; "not aimed" before it is aimed (on the
// reference's line)
static void format_angle(char * buf, size_t size, const ballistics_target_t * t) {
    if (t->angle_x10 == BALLISTICS_NOT_AIMED) {
        snprintf(buf, size, "not aimed");
    }
    else {
        snprintf(buf, size, "%ld°", (long) ((ballistics_magnetic_x10(&stage, t->angle_x10) + 5) / 10 % 360));
    }
}


// "3° up", "level", "2° down"
static void format_up(char * buf, size_t size, int32_t inclination_x10) {
    const long up = lroundf(inclination_x10 / 10.0f);
    if (up == 0) {
        snprintf(buf, size, "level");
    }
    else {
        snprintf(buf, size, "%ld° %s", labs(up), up > 0 ? "up" : "down");
    }
}


// Where a target with no range starts: the range of the target before it, as a stage's targets often lie near each
// other
static int32_t start_range(int index) {
    for (int i = index - 1; i >= 0; i--) {
        if (stage.target[i].range_m != 0) {
            return stage.target[i].range_m;
        }
    }
    return CARD_FIRST_RANGE_M;
}


// A target's holds as a dope card target, marked as from the resolver, with its range; false when it has none
static bool dope_target_of(int index, dope_target_t * dt) {
    const ballistics_answer_t * a = &answers[index];
    if (index >= shown_count || stage.target[index].range_m == 0 || a->result != ESP_OK) {
        return false;
    }
    dope_target_from_kestrel(dt, a->holds.elevation_mil, a->holds.wind1_mil, a->holds.wind2_mil);
    dt->flags = (dt->flags & ~DOPE_TARGET_FROM_KESTREL) | DOPE_TARGET_FROM_RESOLVER;
    dt->range_m = stage.target[index].range_m;
    if (stage.gust_x10 == 0) {
        // No gust: no second hold
        dt->gust_x10 = DOPE_HOLD_NONE;
        dt->flags &= ~(DOPE_TARGET_GUST_LEFT | DOPE_TARGET_GUST_RIGHT);
    }
    return true;
}


// A target's holds as the dope card writes them; "-" when it has none
static void format_holds(int index, char * elevation, char * wind, char * gust, size_t size) {
    dope_target_t dt;
    if (!dope_target_of(index, &dt)) {
        snprintf(elevation, size, "-");
        snprintf(wind, size, "-");
        gust[0] = '\0';
        return;
    }
    dope_format_elevation(elevation, size, dt.elevation_x10);
    dope_format_target_wind(wind, size, &dt);
    if (dt.gust_x10 == DOPE_HOLD_NONE) {
        gust[0] = '\0';
        return;
    }
    char text[12];
    dope_format_target_gust(text, sizeof(text), &dt);
    snprintf(gust, size, "/%s", text);
}


/*
----------------------------------------------------
Drawing
----------------------------------------------------
*/

// What the holds are worked out with: the rifle in use, the weather and where it comes from; with no rifle, where to
// get one
static void show_info_row(void) {
    if (!shown_have_rifle) {
        lv_label_set_text(info_name, "No rifle yet");
        lv_label_set_text(info_weather, "Swipe right for Rifles");
        lv_obj_set_style_text_color(info_weather, UI_COLOUR_ACCENT, LV_PART_MAIN);
        lv_obj_set_hidden(info_source, true);
        return;
    }
    const ballistics_status_t status = ballistics_get_status();
    const ballistics_weather_t w = ballistics_get_weather();
    lv_label_set_text(info_name, status.rifle.name);
    lv_label_set_text_fmt(info_weather, "%ld °C • %ld hPa", lroundf(w.temperature_x10 / 10.0f),
                          lroundf(ballistics_station_pressure_hpa(&w)));
    lv_obj_set_style_text_color(info_weather, UI_COLOUR_TEXT_SOFT, LV_PART_MAIN);
    lv_obj_set_hidden(info_source, false);
    char text[32];
    const int32_t age_s = ballistics_kestrel_weather_age_s();
    if (w.source != BALLISTICS_WEATHER_KESTREL) {
        snprintf(text, sizeof(text), "Hand");
    }
    else if (age_s < 0) {
        snprintf(text, sizeof(text), "Kestrel");
    }
    else if (age_s < 60) {
        snprintf(text, sizeof(text), "Kestrel, just now");
    }
    else if (age_s < 3600) {
        snprintf(text, sizeof(text), "Kestrel, %ld min ago", (long) (age_s / 60));
    }
    else {
        snprintf(text, sizeof(text), "Kestrel, %ld h ago", (long) (age_s / 3600));
    }
    if (strcmp(lv_label_get_text(info_source), text) != 0) {
        lv_label_set_text(info_source, text);
    }
}


static void show_wind_row(void) {
    char wind[24];
    char gust[24];
    char from[24];
    char reference[DOPE_TARGET_NAME_SIZE];
    format_speed(wind, sizeof(wind), stage.wind_x10);
    format_speed(gust, sizeof(gust), stage.gust_x10);
    reference_name(reference, sizeof(reference));
    if (stage.gust_x10 == 0) {
        lv_label_set_text(wind_row_value, wind);
    }
    else {
        lv_label_set_text_fmt(wind_row_value, "%s / %s", wind, gust);
    }
    if (format_wind_bearing(from, sizeof(from))) {
        lv_label_set_text_fmt(wind_row_from, "from %s", from);
    }
    else {
        format_clock(from, sizeof(from));
        lv_label_set_text_fmt(wind_row_from, "from %s at %s", from, reference);
    }
}


static void show_target_row(int i) {
    target_row_t * r = &rows[i];
    const ballistics_target_t * t = &stage.target[i];
    char text[24];
    char angle[16];

    dope_target_name(text, sizeof(text), i);
    lv_label_set_text(r->letter, text);
    format_angle(angle, sizeof(angle), t);
    lv_label_set_text_fmt(r->where, portrait ? "%u m • %s" : "%u m\n%s", t->range_m, angle);

    char elevation[24];
    char wind[24];
    char gust[24];
    format_holds(i, elevation, wind, gust, sizeof(elevation));
    lv_label_set_text(r->elevation, elevation);
    lv_label_set_text(r->wind, wind);
    lv_label_set_text(r->gust, gust);
    lv_obj_set_hidden(r->gust, gust[0] == '\0');    // an empty line under the wind would lift it off the elevation's
    if (answers[i].result == ESP_ERR_INVALID_ARG) {
        lv_label_set_text(r->wind_caption, "Out of reach");
    }
    else {
        format_clock_deg(text, sizeof(text), answers[i].wind_clock_deg);
        lv_label_set_text_fmt(r->wind_caption, "Wind • %s", text);
    }
    lv_obj_set_style_border_width(r->row, i == shown_current ? CARD_OUTLINE_PX : 0, LV_PART_MAIN);
}


static void realign_list_async(void * p) {
    lv_obj_update_layout(list);
    // Rows gone (Clear all, a smaller card) leave the list scrolled past its end, empty below: back to its end
    const int32_t past_end = lv_obj_get_scroll_bottom(list);
    if (past_end < 0) {
        lv_obj_scroll_by(list, 0, -past_end, LV_ANIM_OFF);
    }
    lv_obj_update_snap(list, LV_ANIM_OFF);  // back onto a row edge
}


// Whole rows only (embedded-ui-design rule 12): one height for every row, as many as fit, stretched to fill. The
// list's height comes from the screen (the list fills the tile), so the rows are sized before LVGL lays them out, never
// from inside its layout pass
static void lock_rows_to_list(void) {
    const int32_t hor = lv_display_get_horizontal_resolution(NULL);
    const int32_t ver = lv_display_get_vertical_resolution(NULL);
    const int32_t height = (portrait ? LV_MAX(hor, ver) : LV_MIN(hor, ver)) - 2 * DISPLAY_MARGIN_PX;
    const int32_t row_height = display_locked_row_height(height, CARD_ROW_MIN_PX, CARD_GAP_PX);
    lv_obj_set_height(info_row, row_height);
    lv_obj_set_height(wind_row, row_height);
    for (int i = 0; i < BALLISTICS_STAGE_MAX; i++) {
        lv_obj_set_height(rows[i].row, row_height);
    }
    lv_obj_set_height(add_row, row_height);
    lv_obj_set_height(send_row, row_height);
    lv_obj_set_height(overview_row, row_height);
    lv_obj_set_height(clear_row, row_height);
    display_locked_list_snap(list, (height + CARD_GAP_PX) / (row_height + CARD_GAP_PX));
    lv_async_call(realign_list_async, NULL);    // once laid out
}


// The line under Send: "Not sent yet", "Sent 3 min ago", "Changed since sent"; redrawn only when its text changes
static void show_send_status(void) {
    char text[32];
    if (stage.sent == BALLISTICS_SENT) {
        const int32_t age = ballistics_sent_age_s();
        if (age < 0) {
            snprintf(text, sizeof(text), "Sent");
        }
        else if (age < 60) {
            snprintf(text, sizeof(text), "Sent just now");
        }
        else if (age < 3600) {
            snprintf(text, sizeof(text), "Sent %ld min ago", (long) (age / 60));
        }
        else {
            snprintf(text, sizeof(text), "Sent %ld h ago", (long) (age / 3600));
        }
    }
    else {
        snprintf(text, sizeof(text), "%s",
                 stage.sent == BALLISTICS_CHANGED_SINCE_SENT ? "Changed since sent" : "Not sent yet");
    }
    if (strcmp(lv_label_get_text(send_status), text) != 0) {
        lv_label_set_text(send_status, text);
    }
}


static void show_card(void) {
    const int count = dope_target_count();
    uint32_t mask = 0;
    int last = -1;
    int first_free = -1;
    for (int i = 0; i < BALLISTICS_STAGE_MAX; i++) {
        // Targets with no range are not listed
        const bool shown = i < count && stage.target[i].range_m != 0;
        lv_obj_set_hidden(rows[i].row, !shown);
        if (shown) {
            mask |= 1U << i;
            last = i;
            show_target_row(i);
        }
        else if (i < count && first_free < 0) {
            first_free = i;
        }
    }
    show_info_row();
    show_wind_row();

    // Add opens the first target not on the card (the next one, or one taken off with Range Off), while the card has
    // room, at the range it will start from
    add_index = first_free;
    lv_obj_set_hidden(add_row, add_index < 0);
    if (add_index >= 0) {
        char name[DOPE_TARGET_NAME_SIZE];
        dope_target_name(name, sizeof(name), add_index);
        lv_label_set_text_fmt(add_value, "%s, %ld m", name, (long) start_range(add_index));
        mask |= 1U << 31;
    }

    // Send, while some target has holds to send
    bool any_holds = false;
    for (int i = 0; i < count && i < BALLISTICS_STAGE_MAX; i++) {
        any_holds |= answers[i].result == ESP_OK && stage.target[i].range_m != 0;
    }
    lv_obj_set_hidden(send_row, !any_holds);
    if (any_holds) {
        mask |= 1U << 30;
    }
    show_send_status();

    // Overview, then Clear all, last, while there is something on the card
    const bool any_target = last >= 0;
    lv_obj_set_hidden(overview_row, !any_target);
    lv_obj_set_hidden(clear_row, !any_target);
    if (any_target) {
        mask |= 3U << 28;
    }

    if (mask != shown_rows_mask) {
        shown_rows_mask = mask;
        lock_rows_to_list();
    }
}


static void show_target_page(void) {
    if (page_index < 0) {
        return;
    }
    const ballistics_target_t * t = &stage.target[page_index];
    char name[DOPE_TARGET_NAME_SIZE];
    char text[24];

    dope_target_name(name, sizeof(name), page_index);
    lv_label_set_text_fmt(page_back.value, LV_SYMBOL_LEFT " %s", name);

    char elevation[24];
    char wind[24];
    char gust[24];
    format_holds(page_index, elevation, wind, gust, sizeof(elevation));
    lv_label_set_text(page_elevation, elevation);
    lv_label_set_text(page_wind, wind);
    lv_label_set_text(page_gust, gust);
    lv_obj_set_hidden(page_gust, gust[0] == '\0');
    if (answers[page_index].result == ESP_ERR_INVALID_ARG) {
        lv_label_set_text(page_wind_caption, "Out of reach");
    }
    else {
        format_clock_deg(text, sizeof(text), answers[page_index].wind_clock_deg);
        lv_label_set_text_fmt(page_wind_caption, "Wind • %s", text);
    }

    // Portrait: where the target lies over its holds, "410 m • 247° • 3° up"
    char angle[16];
    char up[24];
    format_angle(angle, sizeof(angle), t);
    format_up(up, sizeof(up), t->inclination_x10);
    if (t->range_m == 0) {
        lv_label_set_text(page_where, "");
    }
    else if (t->angle_x10 == BALLISTICS_NOT_AIMED) {
        lv_label_set_text_fmt(page_where, "%u m • not aimed", t->range_m);
    }
    else {
        lv_label_set_text_fmt(page_where, "%u m • %s • %s", t->range_m, angle, up);
    }

    if (t->range_m == 0) {
        lv_label_set_text(page_range.value, "Off");
        lv_label_set_text(page_range.unit, "");
    }
    else {
        lv_label_set_text_fmt(page_range.value, "%u", t->range_m);
        lv_label_set_text(page_range.unit, "m");
    }

    // Its direction over its inclination, once aimed; a tap opens the aim screen
    lv_label_set_text(page_aimed.value, t->angle_x10 == BALLISTICS_NOT_AIMED ? "not\naimed" : angle);
    lv_label_set_text(page_aimed.unit, t->angle_x10 == BALLISTICS_NOT_AIMED ? "" : up);

    // Next: the following target of the card, so a stage is entered A, B, C... without going back
    const bool has_next = page_index + 1 < dope_target_count();
    lv_obj_set_hidden(page_next.button, !has_next);
    if (has_next) {
        dope_target_name(name, sizeof(name), page_index + 1);
        lv_label_set_text_fmt(page_next.value, portrait ? "%s" : "%s " LV_SYMBOL_RIGHT, name);
    }
}


// The Kestrel cell: "Read from" over "Kestrel" as its neighbours read. From its tap until the read ends, the work
// under way in orange, as the rifles' read; once the values arrive in Wind, Gust and From, as before; when the read
// failed, why, until the next tap (a message too long for the cell ends in an ellipsis)
#define KESTREL_CELL_LINES 4
static void show_kestrel_cell(void) {
    const kestrel_status_t k = kestrel_get_status();
    shown_kestrel_sequence = k.sequence;
    const bool ended = k.sequence != kestrel_read_sequence && k.state != KESTREL_PULL_RUNNING;
    if (kestrel_read_started && ended && k.state == KESTREL_PULL_DONE) {
        kestrel_read_started = false;
    }
    lv_obj_set_hidden(kestrel_cell.caption, kestrel_read_started);
    if (kestrel_read_started) {
        const lv_font_t * font = ended ? &lv_font_montserrat_18 : &lv_font_montserrat_20;
        lv_obj_set_style_text_font(kestrel_cell.value, font, LV_PART_MAIN);
        lv_obj_set_style_text_color(kestrel_cell.value, ended ? UI_COLOUR_TEXT_SOFT : UI_COLOUR_ACCENT, LV_PART_MAIN);
        lv_label_set_long_mode(kestrel_cell.value, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(kestrel_cell.value, LV_MIN(KESTREL_CELL_LINES,
                                                     lv_obj_get_content_height(kestrel_cell.button) /
                                                     lv_font_get_line_height(font)) * lv_font_get_line_height(font));
        lv_label_set_text(kestrel_cell.value, ended ? k.message : "Reading the Kestrel...");
    }
    else {
        // Tapped while another job ran: "Kestrel is busy" until that job ends, then the cell as before
        kestrel_busy_shown = kestrel_busy_shown && k.state == KESTREL_PULL_RUNNING;
        lv_obj_set_hidden(kestrel_cell.caption, kestrel_busy_shown);
        lv_obj_set_style_text_font(kestrel_cell.value, kestrel_busy_shown ? &lv_font_montserrat_20 :
                                   &lv_font_montserrat_28, LV_PART_MAIN);
        lv_obj_set_style_text_color(kestrel_cell.value, UI_COLOUR_TEXT, LV_PART_MAIN);
        lv_label_set_long_mode(kestrel_cell.value, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_height(kestrel_cell.value, LV_SIZE_CONTENT);
        lv_label_set_text(kestrel_cell.value, kestrel_busy_shown ? "Kestrel is busy" : "Kestrel");
    }
}


static void show_wind_page(void) {
    char text[24];
    format_speed(text, sizeof(text), stage.wind_x10);
    lv_label_set_text(wind_cell.value, text);
    if (stage.gust_x10 == 0) {
        lv_label_set_text(gust_cell.value, "None");
        lv_label_set_text(gust_cell.unit, "");
    }
    else {
        format_speed(text, sizeof(text), stage.gust_x10);
        lv_label_set_text(gust_cell.value, text);
        lv_label_set_text(gust_cell.unit, "m/s");
    }
    if (format_wind_bearing(text, sizeof(text))) {
        lv_label_set_text(from_cell.value, text);
        lv_label_set_text(from_cell.caption, "From");
    }
    else {
        format_clock(text, sizeof(text));
        lv_label_set_text(from_cell.value, text);
        char reference[DOPE_TARGET_NAME_SIZE];
        reference_name(reference, sizeof(reference));
        lv_label_set_text_fmt(from_cell.caption, "From, at %s", reference);
    }
    show_kestrel_cell();
}


// The overview, while it is open: the stage as the card holds it, the wind's line as the wind row reads
static void show_overview(void) {
    if (!resolver_overview_is_open()) {
        return;
    }
    char wind[48];
    snprintf(wind, sizeof(wind), "%s %s %s", lv_label_get_text(wind_row_value), lv_label_get_text(wind_row_unit),
             lv_label_get_text(wind_row_from));
    resolver_overview_show(&stage, dope_target_count(), wind);
}


// Work the card out again and draw it, with the page open over it
static void update_swipes(void);

static void refresh(void) {
    const int64_t start = esp_timer_get_time();
    ballistics_get_stage(&stage);
    shown_change_count = ballistics_change_count();
    shown_count = dope_target_count();
    shown_names = dope_settings.target_names;
    shown_current = dope_current_target();
    shown_have_rifle = ballistics_get_status().have_rifle;
    ballistics_solve_stage(shown_count, answers);
    const int64_t solved = esp_timer_get_time();

    show_card();
    show_target_page();
    show_wind_page();
    show_overview();
    ESP_LOGI(TAG, "card: %d targets worked out in %ld ms, drawn in %ld ms", shown_count,
             (long) ((solved - start) / 1000), (long) ((esp_timer_get_time() - solved) / 1000));
}


static void refresh_timer_cb(lv_timer_t * timer) {
    if ((kestrel_read_started || kestrel_busy_shown) && kestrel_get_status().sequence != shown_kestrel_sequence) {
        show_kestrel_cell();
    }
    if (ballistics_change_count() != shown_change_count || dope_target_count() != shown_count ||
        dope_settings.target_names != shown_names || dope_current_target() != shown_current) {
        refresh();
    }
    else {
        show_send_status();     // its age
        if (shown_have_rifle) {
            show_info_row();    // the weather's age
        }
    }
    update_swipes();
}


/*
----------------------------------------------------
Editing
----------------------------------------------------
*/

static void format_range(char * buf, size_t size, int32_t value) {
    if (value < BALLISTICS_RANGE_MIN_M) {
        snprintf(buf, size, "Off");
    }
    else {
        snprintf(buf, size, "%ld m", (long) value);
    }
}


static void format_range_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld m", direction < 0 ? '-' : '+', (long) step);
}


static void format_speed_value(char * buf, size_t size, int32_t value) {
    char text[24];
    format_speed(text, sizeof(text), value);
    snprintf(buf, size, "%s m/s", text);
}


static void format_gust_value(char * buf, size_t size, int32_t value) {
    if (value == 0) {
        snprintf(buf, size, "None");
    }
    else {
        format_speed_value(buf, size, value);
    }
}


static void format_speed_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld.%ld", direction < 0 ? '-' : '+', (long) (step / 10), (long) (step % 10));
}


// Done (or leaving the tile): used and stored at once, only when it changed; the holds follow
// Half hours on the reference's line, shown as a clock whichever way round the editor has gone
static void format_half_hours(char * buf, size_t size, int32_t value) {
    format_clock_deg(buf, size, value * 15);
}


static void format_half_hours_step(char * buf, size_t size, int direction, int32_t step) {
    snprintf(buf, size, "%c%ld:%s", direction < 0 ? '-' : '+', (long) (step / 2), step % 2 ? "30" : "00");
}


static int32_t from_opened = 0;     // the half hour the wind's From editor opened on


static void editor_closed(int32_t value, void * ctx) {
    switch ((edit_t) (intptr_t) ctx) {
        case EDIT_RANGE:
            ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_target_range(page_index, (uint16_t) value));
            break;
        case EDIT_WIND:
            ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_stage_wind((uint16_t) value, stage.gust_x10,
                                                                    stage.wind_from_x10));
            break;
        case EDIT_GUST:
            ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_stage_wind(stage.wind_x10, (uint16_t) value,
                                                                    stage.wind_from_x10));
            break;
        case EDIT_FROM: {
            if (value == from_opened) {
                break;      // no press: a wind aimed to the degree stays as aimed, not moved to the half hour shown
            }
            const int32_t from_x10 = value * 150 + lroundf(ballistics_reference_deg(&stage, dope_target_count()) * 10);
            ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_set_stage_wind(stage.wind_x10, stage.gust_x10,
                                                                    (uint16_t) ((from_x10 % 3600 + 3600) % 3600)));
            break;
        }
        default:
            return;
    }
    refresh();
}


static void open_editor(edit_t edit) {
    static char title[24];      // the editor copies the parameters, not the text
    value_editor_params_t params = {
        .closed = editor_closed,
        .ctx = (void *) (intptr_t) edit,
    };
    switch (edit) {
        case EDIT_RANGE: {
            // 1 m a press; held, 10 m a step after a second, as a Kestrel's keys (ADR-027). One press below 25 m it
            // reads Off. A target with no range starts from the one before it
            char name[DOPE_TARGET_NAME_SIZE];
            dope_target_name(name, sizeof(name), page_index);
            snprintf(title, sizeof(title), "%s • Range", name);
            const int32_t value = stage.target[page_index].range_m;
            params.title = title;
            params.value = value == 0 ? start_range(page_index) : value;
            params.min = BALLISTICS_RANGE_MIN_M - 1;
            params.max = BALLISTICS_RANGE_MAX_M;
            params.step = 1;
            params.fast_steps = 10;
            params.format_value = format_range;
            params.format_step = format_range_step;
            break;
        }
        case EDIT_WIND:
        case EDIT_GUST:
            // 0.5 m/s a press, 0 to 20 m/s; a gust of 0 means no second hold
            params.title = edit == EDIT_WIND ? "Wind" : "Gust";
            params.value = edit == EDIT_WIND ? stage.wind_x10 : stage.gust_x10;
            params.min = 0;
            params.max = 200;
            params.step = 5;
            params.fast_steps = 2;
            params.format_value = edit == EDIT_WIND ? format_speed_value : format_gust_value;
            params.format_step = format_speed_step;
            break;
        case EDIT_FROM: {
            // Half an hour a press on the reference's line, an hour a step held; round the clock both ways (two turns
            // of room each way, shown modulo twelve hours)
            char reference[DOPE_TARGET_NAME_SIZE];
            reference_name(reference, sizeof(reference));
            snprintf(title, sizeof(title), "From, at %s", reference);
            const float on_line = stage.wind_from_x10 / 10.0f - ballistics_reference_deg(&stage, dope_target_count());
            params.title = title;
            params.value = ((lroundf(on_line / 15.0f) % 24) + 24) % 24;
            from_opened = params.value;
            params.min = -48;
            params.max = 72;
            params.step = 1;
            params.fast_steps = 2;
            params.format_value = format_half_hours;
            params.format_step = format_half_hours_step;
            break;
        }
        default:
            return;
    }
    value_editor_open(editor, &params);
    update_swipes();
}


/*
----------------------------------------------------
Pages
----------------------------------------------------
*/

// While a page, the aim screen, an editor or the question is open, a sideways swipe does not leave the tile (it would
// close them)
static void update_swipes(void) {
    const bool open = !lv_obj_is_hidden(page) || !lv_obj_is_hidden(wind_page) || value_editor_is_open(editor) ||
                      resolver_aim_is_open() || resolver_overview_is_open() || ui_confirm_is_open(confirm);
    main_tileview_set_tile_dir(tile, open ? LV_DIR_NONE : LV_DIR_HOR);
}


static void open_target_page(int index) {
    page_index = index;
    lv_obj_set_hidden(wind_page, true);
    lv_obj_set_hidden(page, false);
    show_target_page();
    if (stage.target[index].range_m == 0) {
        open_editor(EDIT_RANGE);    // a new target: its range first
    }
    update_swipes();
}


static void close_pages(void) {
    resolver_aim_close();
    resolver_overview_close();
    page_index = -1;
    kestrel_read_started = false;
    kestrel_busy_shown = false;
    lv_obj_set_hidden(page, true);
    lv_obj_set_hidden(wind_page, true);
    update_swipes();
}


static void target_row_clicked_cb(lv_event_t * e) {
    open_target_page((int) (intptr_t) lv_event_get_user_data(e));
}


static void add_row_clicked_cb(lv_event_t * e) {
    if (add_index >= 0) {
        open_target_page(add_index);
    }
}


static void overview_clicked_cb(lv_event_t * e) {
    resolver_overview_open();
    show_overview();
    update_swipes();
}


static void wind_row_clicked_cb(lv_event_t * e) {
    lv_obj_set_hidden(wind_page, false);
    show_wind_page();
    update_swipes();
}


// The Kestrel's current wind becomes the stage's: its two speeds and where it comes from (ADR-023)
static void kestrel_clicked_cb(lv_event_t * e) {
    kestrel_read_sequence = kestrel_get_status().sequence;
    const bool refused = ballistics_read_kestrel(true, dope_target_count()) != ESP_OK &&
                         kestrel_get_status().state == KESTREL_PULL_RUNNING;
    kestrel_read_started = !refused;    // the other job's outcome is not this read's
    kestrel_busy_shown = refused;
    show_kestrel_cell();
}


// Send: every shown target's holds onto the dope card, worked out again now; the card's other shown targets are cleared,
// and those past the Card size are kept as they are, as a pull keeps them
static void send_clicked_cb(lv_event_t * e) {
    refresh();
    const uint32_t solved = shown_change_count;
    int sent = 0;
    for (int i = 0; i < DOPE_TARGET_MAX; i++) {
        dope_target_t * dt = &send_card[i];
        if (dope_target_of(i, dt)) {
            sent++;
        }
        else {
            memset(dt, 0, sizeof(*dt));
            dt->gust_x10 = DOPE_HOLD_NONE;
        }
    }
    dope_card_replace(send_card);
    ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_mark_sent(solved));
    ESP_LOGI(TAG, "sent %d targets to the dope card", sent);
    refresh();
}


static void clear_answered(bool confirmed, void * ctx) {
    if (confirmed) {
        // The dope card keeps what was sent; the targets past the Card size keep their ranges
        ESP_ERROR_CHECK_WITHOUT_ABORT(ballistics_clear_stage(dope_target_count()));
        refresh();
    }
    update_swipes();
}


// Clear all: every shown target, their aims and the wind, after asking
static void clear_clicked_cb(lv_event_t * e) {
    int count = 0;
    for (int i = 0; i < dope_target_count() && i < BALLISTICS_STAGE_MAX; i++) {
        count += stage.target[i].range_m != 0;
    }
    char question[64];
    snprintf(question, sizeof(question), "Clear all?\n%d target%s, %s and the wind", count,
             count == 1 ? "" : "s", count == 1 ? "its aim" : "their aims");
    ui_confirm_open(confirm, question, "Clear", UI_LOOK_DANGER, clear_answered, NULL);
    update_swipes();
}


static void back_clicked_cb(lv_event_t * e) {
    close_pages();
}


static void next_clicked_cb(lv_event_t * e) {
    if (page_index >= 0 && page_index + 1 < dope_target_count()) {
        open_target_page(page_index + 1);
    }
}


// Aimed: the aim screen for the page's target; From: for the wind's direction, whose By hand opens the editor
static void aimed_clicked_cb(lv_event_t * e) {
    if (page_index >= 0) {
        resolver_aim_open_target(page_index);
        update_swipes();
    }
}


static void from_clicked_cb(lv_event_t * e) {
    resolver_aim_open_wind();
    update_swipes();
}


// By hand on the wind's aim screen, which has closed: the clock in the editor
static void wind_by_hand(void) {
    open_editor(EDIT_FROM);
}


static void cell_clicked_cb(lv_event_t * e) {
    open_editor((edit_t) (intptr_t) lv_event_get_user_data(e));
}


/*
----------------------------------------------------
Building
----------------------------------------------------
*/

static lv_obj_t * create_label(lv_obj_t * parent, const lv_font_t * font, lv_color_t color) {
    lv_obj_t * label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN);
    lv_label_set_text(label, "");
    return label;
}


static lv_obj_t * create_box(lv_obj_t * parent) {
    lv_obj_t * box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_scrollable(box, false);
    lv_obj_set_clickable(box, false);   // a tap goes to the row or the cell
    return box;
}


// A cell: its caption over its value and unit, centred; `event_cb` NULL for one that only shows (no button)
static void create_cell(cell_t * cell, lv_obj_t * parent, const char * caption, lv_event_cb_t event_cb,
                        void * user_data) {
    if (event_cb != NULL) {
        cell->button = ui_button_create(parent, UI_LOOK_NEUTRAL);
        lv_obj_add_event_cb(cell->button, event_cb, LV_EVENT_SHORT_CLICKED, user_data);
    }
    else {
        cell->button = create_box(parent);
    }
    lv_obj_set_flex_flow(cell->button, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cell->button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(cell->button, 2, LV_PART_MAIN);
    // Centred text needs little side room: "From, at B" is 105 px in a third of landscape (133), "Read from" 107 in half
    // of portrait (122)
    lv_obj_set_style_pad_hor(cell->button, CARD_CELL_INSET_PX, LV_PART_MAIN);

    cell->caption = create_label(cell->button, &lv_font_montserrat_20, UI_COLOUR_CAPTION);
    lv_obj_set_width(cell->caption, lv_pct(100));
    lv_label_set_long_mode(cell->caption, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(cell->caption, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_text(cell->caption, caption);
    lv_obj_set_hidden(cell->caption, caption == NULL);

    lv_obj_t * row = create_box(cell->button);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(row, 4, LV_PART_MAIN);
    cell->value = create_label(row, &lv_font_montserrat_40, UI_COLOUR_TEXT);
    cell->unit = create_label(row, &lv_font_montserrat_20, UI_COLOUR_TEXT_SOFT);
}


static lv_obj_t * create_list_row(lv_event_cb_t event_cb, void * user_data) {
    lv_obj_t * row = ui_button_create(list, UI_LOOK_NEUTRAL);
    lv_obj_set_size(row, lv_pct(100), CARD_ROW_MIN_PX);     // the lock sets the height
    lv_obj_set_style_pad_hor(row, CARD_ROW_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_border_color(row, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_obj_add_event_cb(row, event_cb, LV_EVENT_SHORT_CLICKED, user_data);
    return row;
}


static void create_target_row(int i) {
    target_row_t * r = &rows[i];
    r->row = create_list_row(target_row_clicked_cb, (void *) (intptr_t) i);

    r->head = create_box(r->row);
    r->letter = create_label(r->head, &lv_font_montserrat_40, UI_COLOUR_ACCENT);
    r->where = create_label(r->head, &lv_font_montserrat_20, UI_COLOUR_TEXT_SOFT);

    r->elevation_caption = create_label(r->row, &lv_font_montserrat_20, UI_COLOUR_CAPTION);
    lv_label_set_text(r->elevation_caption, "Elevation");
    r->elevation = create_label(r->row, &font_dope_digits_64, UI_COLOUR_TEXT);

    r->wind_caption = create_label(r->row, &lv_font_montserrat_20, UI_COLOUR_CAPTION);
    r->wind_box = create_box(r->row);
    lv_obj_set_flex_flow(r->wind_box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r->wind_box, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    r->wind = create_label(r->wind_box, &lv_font_montserrat_48, UI_COLOUR_TEXT);
    r->gust = create_label(r->wind_box, &lv_font_montserrat_24, UI_COLOUR_TEXT_SOFT);
}


static void create_card(void) {
    list = lv_obj_create(tile);
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(list, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(list, CARD_GAP_PX, LV_PART_MAIN);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(list, LV_SCROLL_SNAP_START);

    // What the holds are worked out with: text on black, not a button
    info_row = lv_obj_create(list);
    lv_obj_remove_style_all(info_row);
    lv_obj_set_size(info_row, lv_pct(100), CARD_ROW_MIN_PX);    // the lock sets the height
    lv_obj_set_scrollable(info_row, false);
    lv_obj_set_style_pad_hor(info_row, CARD_ROW_INSET_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(info_row, 4, LV_PART_MAIN);
    lv_obj_set_flex_flow(info_row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(info_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    info_name = create_label(info_row, &lv_font_montserrat_24, UI_COLOUR_TEXT);
    info_weather = create_label(info_row, &lv_font_montserrat_20, UI_COLOUR_TEXT_SOFT);
    info_source = create_label(info_row, &lv_font_montserrat_18, UI_COLOUR_CAPTION);

    // The one wind
    wind_row = create_list_row(wind_row_clicked_cb, NULL);
    lv_obj_set_flex_flow(wind_row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(wind_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_t * caption = create_label(wind_row, &lv_font_montserrat_20, UI_COLOUR_CAPTION);
    lv_label_set_text(caption, "Wind");
    lv_obj_t * speed = create_box(wind_row);
    lv_obj_set_flex_flow(speed, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(speed, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(speed, 6, LV_PART_MAIN);
    wind_row_value = create_label(speed, &lv_font_montserrat_28, UI_COLOUR_TEXT);
    wind_row_unit = create_label(speed, &lv_font_montserrat_18, UI_COLOUR_TEXT_SOFT);
    lv_label_set_text(wind_row_unit, "m/s");
    wind_row_from = create_label(wind_row, &lv_font_montserrat_18, UI_COLOUR_ACCENT);

    for (int i = 0; i < BALLISTICS_STAGE_MAX; i++) {
        create_target_row(i);
    }

    // Add target: a row as a setting's, its value the target it adds and the range that starts from
    add_row = create_list_row(add_row_clicked_cb, NULL);
    lv_obj_set_flex_flow(add_row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(add_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(add_row, 2, LV_PART_MAIN);
    lv_obj_t * add_caption = create_label(add_row, &lv_font_montserrat_24, UI_COLOUR_TEXT);
    lv_label_set_text(add_caption, "Add target");
    add_value = create_label(add_row, &lv_font_montserrat_18, UI_COLOUR_ACCENT);

    // Send: the card's one primary action, orange as the dope tile's Pull, with where the dope card stands under it
    send_row = create_list_row(send_clicked_cb, NULL);
    ui_button_set_look(send_row, UI_LOOK_ACTION);
    lv_obj_set_flex_flow(send_row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(send_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(send_row, 6, LV_PART_MAIN);
    lv_obj_t * send_caption = create_label(send_row, &lv_font_montserrat_28, UI_COLOUR_ACTION_INK);
    lv_label_set_text(send_caption, "Send to the\ndope card");
    lv_obj_set_style_text_align(send_caption, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    send_status = create_label(send_row, &lv_font_montserrat_20, UI_COLOUR_ACTION_INK);

    // Overview: the stage from above, a row as Add target's
    overview_row = create_list_row(overview_clicked_cb, NULL);
    lv_obj_set_flex_flow(overview_row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(overview_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(overview_row, 2, LV_PART_MAIN);
    lv_obj_t * overview_caption = create_label(overview_row, &lv_font_montserrat_24, UI_COLOUR_TEXT);
    lv_label_set_text(overview_caption, "Overview");
    lv_obj_t * overview_value = create_label(overview_row, &lv_font_montserrat_18, UI_COLOUR_ACCENT);
    lv_label_set_text(overview_value, "From above");

    // Clear all, last: it asks first
    clear_row = create_list_row(clear_clicked_cb, NULL);
    ui_button_set_look(clear_row, UI_LOOK_DANGER);
    lv_obj_t * clear_caption = create_label(clear_row, &lv_font_montserrat_28, UI_COLOUR_TEXT);
    lv_label_set_text(clear_caption, "Clear all");
    lv_obj_center(clear_caption);
}


static lv_obj_t * create_page(void) {
    lv_obj_t * p = lv_obj_create(tile);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(p, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(p, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(p, CARD_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(p, CARD_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(p, false);
    lv_obj_set_hidden(p, true);
    return p;
}


static void create_target_page(void) {
    page = create_page();

    create_cell(&page_back, page, NULL, back_clicked_cb, NULL);
    lv_obj_set_style_text_color(page_back.value, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_obj_set_style_text_font(page_back.value, &lv_font_montserrat_40, LV_PART_MAIN);

    // Where it lies (portrait), then the holds: read only
    page_holds = create_box(page);
    page_where = create_label(page_holds, &lv_font_montserrat_18, UI_COLOUR_ACCENT);
    lv_obj_t * columns = create_box(page_holds);
    lv_obj_set_width(columns, lv_pct(100));
    lv_obj_set_flex_flow(columns, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(columns, 8, LV_PART_MAIN);
    page_elevation_group = create_box(columns);
    page_elevation_caption = create_label(page_elevation_group, &lv_font_montserrat_18, UI_COLOUR_CAPTION);
    lv_label_set_text(page_elevation_caption, "Elevation");
    page_elevation = create_label(page_elevation_group, &lv_font_montserrat_48, UI_COLOUR_TEXT);
    page_wind_group = create_box(columns);
    page_wind_caption = create_label(page_wind_group, &lv_font_montserrat_18, UI_COLOUR_CAPTION);
    lv_obj_t * wind_box = create_box(page_wind_group);
    lv_obj_set_flex_flow(wind_box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(wind_box, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    page_wind = create_label(wind_box, &lv_font_montserrat_40, UI_COLOUR_TEXT);
    page_gust = create_label(wind_box, &lv_font_montserrat_20, UI_COLOUR_TEXT_SOFT);
    lv_obj_t * groups[] = {page_elevation_group, page_wind_group};
    for (int i = 0; i < 2; i++) {
        lv_obj_set_flex_grow(groups[i], 1);
        lv_obj_set_flex_flow(groups[i], LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(groups[i], LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    }
    lv_obj_set_flex_flow(page_holds, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page_holds, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(page_holds, 4, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(page_holds, CARD_ROW_INSET_PX, LV_PART_MAIN);

    create_cell(&page_range, page, "Range", cell_clicked_cb, (void *) (intptr_t) EDIT_RANGE);
    lv_obj_set_style_text_font(page_range.value, &lv_font_montserrat_32, LV_PART_MAIN);
    create_cell(&page_aimed, page, "Aimed", aimed_clicked_cb, NULL);
    lv_obj_set_style_text_font(page_aimed.value, &lv_font_montserrat_28, LV_PART_MAIN);
    lv_obj_set_style_text_align(page_aimed.value, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_flex_flow(lv_obj_get_parent(page_aimed.value), LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(lv_obj_get_parent(page_aimed.value), LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    // Next: "Next C" on one line, its caption beside the letter (board 27.2)
    create_cell(&page_next, page, "Next", next_clicked_cb, NULL);
    lv_obj_set_style_text_color(page_next.value, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_obj_set_flex_flow(page_next.button, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(page_next.button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(page_next.button, 8, LV_PART_MAIN);
    lv_obj_set_width(page_next.caption, LV_SIZE_CONTENT);
    lv_label_set_long_mode(page_next.caption, LV_LABEL_LONG_MODE_CLIP);
}


static void create_wind_page(void) {
    wind_page = create_page();
    create_cell(&wind_cell, wind_page, "Wind", cell_clicked_cb, (void *) (intptr_t) EDIT_WIND);
    lv_label_set_text(wind_cell.unit, "m/s");
    lv_obj_set_style_text_font(wind_cell.value, &lv_font_montserrat_32, LV_PART_MAIN);
    create_cell(&gust_cell, wind_page, "Gust", cell_clicked_cb, (void *) (intptr_t) EDIT_GUST);
    lv_obj_set_style_text_font(gust_cell.value, &lv_font_montserrat_32, LV_PART_MAIN);
    create_cell(&from_cell, wind_page, "From, at A", from_clicked_cb, NULL);
    lv_obj_set_style_text_font(from_cell.value, &lv_font_montserrat_32, LV_PART_MAIN);
    create_cell(&kestrel_cell, wind_page, "Read from", kestrel_clicked_cb, NULL);
    lv_obj_set_style_text_align(kestrel_cell.value, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_width(kestrel_cell.value, lv_pct(100));
    lv_obj_set_width(lv_obj_get_parent(kestrel_cell.value), lv_pct(100));

    wind_done = ui_button_create(wind_page, UI_LOOK_NEUTRAL);     // it only goes back: each value is kept as set
    lv_obj_t * done_label = ui_label_create(wind_done, &lv_font_montserrat_32);
    lv_label_set_text(done_label, "Done");
    lv_obj_add_event_cb(wind_done, back_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);
}


/*
----------------------------------------------------
Rotation
----------------------------------------------------
*/

static void set_rotation_target_row(target_row_t * r) {
    // Every holds block in two equal columns, each its caption over its value: Elevation, then Wind (L or R, the gust
    // after the slash). Portrait: the letter and where it lies on a line over them. Landscape: the letter over the
    // range and angle in a column on the left
    static const int32_t landscape_cols[] = {96, LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};

    lv_obj_set_style_grid_row_align(r->row, LV_GRID_ALIGN_SPACE_EVENLY, LV_PART_MAIN);
    lv_obj_set_flex_flow(r->wind_box, LV_FLEX_FLOW_ROW);
    if (portrait) {
        lv_obj_set_grid_dsc_array(r->row, portrait_cols, portrait_rows);
        lv_obj_set_flex_flow(r->head, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(r->head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        lv_obj_set_style_pad_column(r->head, 10, LV_PART_MAIN);
        lv_obj_set_style_text_font(r->letter, &lv_font_montserrat_28, LV_PART_MAIN);
        lv_obj_set_style_text_font(r->where, &lv_font_montserrat_20, LV_PART_MAIN);
        lv_obj_set_grid_cell(r->head, LV_GRID_ALIGN_START, 0, 2, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(r->elevation_caption, LV_GRID_ALIGN_CENTER, 0, 1, LV_GRID_ALIGN_END, 1, 1);
        lv_obj_set_grid_cell(r->wind_caption, LV_GRID_ALIGN_CENTER, 1, 1, LV_GRID_ALIGN_END, 1, 1);
        lv_obj_set_grid_cell(r->elevation, LV_GRID_ALIGN_CENTER, 0, 1, LV_GRID_ALIGN_START, 2, 1);
        lv_obj_set_grid_cell(r->wind_box, LV_GRID_ALIGN_CENTER, 1, 1, LV_GRID_ALIGN_START, 2, 1);
        lv_obj_set_style_text_font(r->elevation, &lv_font_montserrat_40, LV_PART_MAIN);
        lv_obj_set_style_text_font(r->wind, &lv_font_montserrat_32, LV_PART_MAIN);
        lv_obj_set_style_text_font(r->gust, &lv_font_montserrat_18, LV_PART_MAIN);
    }
    else {
        lv_obj_set_grid_dsc_array(r->row, landscape_cols, landscape_rows);
        lv_obj_set_flex_flow(r->head, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(r->head, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(r->head, 0, LV_PART_MAIN);
        lv_obj_set_style_text_font(r->letter, &lv_font_montserrat_32, LV_PART_MAIN);
        lv_obj_set_style_text_font(r->where, &lv_font_montserrat_18, LV_PART_MAIN);
        lv_obj_set_grid_cell(r->head, LV_GRID_ALIGN_START, 0, 1, LV_GRID_ALIGN_CENTER, 0, 2);
        lv_obj_set_grid_cell(r->elevation_caption, LV_GRID_ALIGN_CENTER, 1, 1, LV_GRID_ALIGN_END, 0, 1);
        lv_obj_set_grid_cell(r->elevation, LV_GRID_ALIGN_CENTER, 1, 1, LV_GRID_ALIGN_START, 1, 1);
        lv_obj_set_grid_cell(r->wind_caption, LV_GRID_ALIGN_CENTER, 2, 1, LV_GRID_ALIGN_END, 0, 1);
        lv_obj_set_grid_cell(r->wind_box, LV_GRID_ALIGN_CENTER, 2, 1, LV_GRID_ALIGN_START, 1, 1);
        lv_obj_set_style_text_font(r->elevation, &lv_font_montserrat_48, LV_PART_MAIN);
        lv_obj_set_style_text_font(r->wind, &lv_font_montserrat_40, LV_PART_MAIN);
        lv_obj_set_style_text_font(r->gust, &lv_font_montserrat_20, LV_PART_MAIN);
    }
}


static void set_rotation_target_page(void) {
    // Landscape: Back and the holds over Range, Aimed and Next (three cells of 133 x 122 px). Portrait: Back and
    // Next, where the target lies over the holds, Range and Aimed (board 27.2)
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), CARD_CELL_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {UI_ROW_PX, LV_GRID_FR(1), CARD_PAGE_CELL_PORTRAIT_PX,
                                            LV_GRID_TEMPLATE_LAST};

    if (portrait) {
        lv_obj_set_grid_dsc_array(page, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(page_back.button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(page_next.button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(page_holds, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(page_range.button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
        lv_obj_set_grid_cell(page_aimed.button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
        lv_obj_set_style_text_font(page_elevation, &lv_font_montserrat_48, LV_PART_MAIN);
        lv_obj_set_style_text_font(page_wind, &lv_font_montserrat_32, LV_PART_MAIN);
        lv_obj_set_style_text_font(page_next.value, &lv_font_montserrat_40, LV_PART_MAIN);
        lv_obj_set_hidden(page_where, false);
    }
    else {
        lv_obj_set_grid_dsc_array(page, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(page_back.button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(page_holds, LV_GRID_ALIGN_STRETCH, 1, 2, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(page_range.button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(page_aimed.button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(page_next.button, LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_style_text_font(page_elevation, &lv_font_montserrat_48, LV_PART_MAIN);
        lv_obj_set_style_text_font(page_wind, &lv_font_montserrat_32, LV_PART_MAIN);
        lv_obj_set_style_text_font(page_next.value, &lv_font_montserrat_32, LV_PART_MAIN);
        lv_obj_set_hidden(page_where, true);
    }
}


static void set_rotation_wind_page(void) {
    // Board 27.3. Landscape: Wind, Gust and From over Done (two thirds) and Read from Kestrel; portrait: Wind and Gust,
    // From and Read from Kestrel, then Done across, three rows of one height
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), CARD_CELL_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};

    if (portrait) {
        lv_obj_set_grid_dsc_array(wind_page, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(wind_cell.button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(gust_cell.button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(from_cell.button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(kestrel_cell.button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(wind_done, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 2, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(wind_page, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(wind_cell.button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(gust_cell.button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(from_cell.button, LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(wind_done, LV_GRID_ALIGN_STRETCH, 0, 2, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(kestrel_cell.button, LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }
}


static void set_rotation_resolver_view(lv_display_rotation_t rotation) {
    portrait = rotation == LV_DISPLAY_ROTATION_0 || rotation == LV_DISPLAY_ROTATION_180;
    for (int i = 0; i < BALLISTICS_STAGE_MAX; i++) {
        set_rotation_target_row(&rows[i]);
    }
    set_rotation_target_page();
    set_rotation_wind_page();
    value_editor_set_rotation(editor, rotation);
    resolver_aim_set_rotation(portrait);
    resolver_overview_set_rotation(portrait);
    ui_confirm_set_rotation(confirm, portrait);
    lock_rows_to_list();
}


void create_resolver_view(lv_obj_t * parent) {
    tile = parent;
    create_card();
    create_target_page();
    create_wind_page();
    resolver_overview_create(parent, update_swipes);
    editor = value_editor_create(parent);     // over the pages
    ESP_ERROR_CHECK(editor == NULL ? ESP_ERR_NO_MEM : ESP_OK);
    resolver_aim_create(parent, wind_by_hand);
    confirm = ui_confirm_create(parent);      // last: over the rest
    ESP_ERROR_CHECK(confirm == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    // Not laid out here, which would lay out every tile built before it (ADR-032): the tile refreshes again when it is
    // shown, laid out
    set_rotation_resolver_view(system_config.rotation);
    refresh();
}


void resolver_view_rotation_event_callback(lv_event_t * e) {
    set_rotation_resolver_view(system_config.rotation);
    refresh();      // the rows' text differs by rotation
}


void enable_resolver_view(bool enable) {
    if (enable) {
        refresh();
        if (refresh_timer == NULL) {
            refresh_timer = lv_timer_create(refresh_timer_cb, CARD_REFRESH_MS, NULL);
        }
    }
    else {
        // Leaving the tile keeps an edit in progress, as Done does, and comes back to the card
        value_editor_close(editor);
        ui_confirm_close(confirm);
        close_pages();
        if (refresh_timer != NULL) {
            lv_timer_delete(refresh_timer);
            refresh_timer = NULL;
        }
    }
}
