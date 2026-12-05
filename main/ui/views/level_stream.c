#include "level_stream.h"

#include <math.h>
#include <string.h>

#include "esp_macros.h"

#include "app_cfg.h"
#include "display_shape.h"
#include "dope_view.h"
#include "font_dope_digits.h"
#include "kestrel_service.h"
#include "system_config.h"

// Layout (ADR-020): from 20 px under the tilt box to 8 px from the bottom edge, as the card (ADR-018). No background:
// white text on the level's colour. Portrait: the status, the range, the elevation and the wind, one under another.
// Landscape: the status, then the three side by side.
// Widths checked against the fonts: portrait, "99.9" and its "U" are 200 px and "L12.5 / R12.5" 230 px of the 264
// inside; landscape, "1000 m", "99.9 U" and "L12.5" are 418 px of the 440 inside
#define STREAM_TOP_PX 86
#define STREAM_BOTTOM_PX DISPLAY_MARGIN_PX
#define STREAM_PAD_SIDE_PX DISPLAY_MARGIN_PX
#define STREAM_PAD_ROW_PX 8

#define STREAM_REFRESH_MS 250
// A hold is live while the stream says so; the age is the backstop. The service reads once a second and gives a
// reading 3 s to arrive, so it has always said "not live" before this
#define STREAM_LIVE_MS 4500
#define STREAM_BLANK_MS 30000       // a hold older than this is not shown (ADR-020)

typedef struct {
    lv_obj_t * status;
    lv_obj_t * values;
    lv_obj_t * range_group;         // the range and its "m", hidden when the Kestrel gives no range
    lv_obj_t * range;
    lv_obj_t * elevation;
    lv_obj_t * elevation_unit;
    lv_obj_t * wind;
    lv_obj_t * gust;
    // What is on the screen, so it is drawn again only when it changes
    bool drawn;
    uint32_t sequence;              // the stream's count of changes
    int32_t age_s;                  // the age shown with a hold that is not live; -1 when none is shown
} stream_view_t;

static lv_obj_t * panel = NULL;
static lv_timer_t * refresh_timer = NULL;
HEAPS_CAPS_ATTR static stream_view_t view;    // PSRAM: internal RAM is kept for the services


static lv_obj_t * create_text(lv_obj_t * parent, const lv_font_t * font, lv_color_t colour) {
    lv_obj_t * label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, colour, LV_PART_MAIN);
    lv_label_set_text(label, "");
    return label;
}


// A group sized by its content and laid out by `flow`, its children centred across it
static lv_obj_t * create_group(lv_obj_t * parent, lv_flex_flow_t flow, lv_flex_align_t cross_align) {
    lv_obj_t * group = lv_obj_create(parent);
    lv_obj_remove_style_all(group);
    lv_obj_set_size(group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(group, flow);
    lv_obj_set_flex_align(group, LV_FLEX_ALIGN_START, cross_align, cross_align);
    lv_obj_set_scrollable(group, false);
    lv_obj_set_clickable(group, false);
    return group;
}


static void refresh(lv_timer_t * timer) {
    ESP_UNUSED(timer);
    if (panel == NULL) {
        return;
    }

    const kestrel_stream_t s = kestrel_stream_get();
    const uint32_t age_ms = s.have_reading ? kestrel_stream_now_ms() - s.reading_ms : UINT32_MAX;
    const bool held = age_ms < STREAM_BLANK_MS;
    const bool live = s.state == KESTREL_STREAM_LIVE && age_ms < STREAM_LIVE_MS;
    const int32_t age_s = held && !live ? (int32_t) (age_ms / 1000) : -1;
    if (view.drawn && s.sequence == view.sequence && age_s == view.age_s) {
        return;
    }
    view.drawn = true;
    view.sequence = s.sequence;
    view.age_s = age_s;

    // The status: the Kestrel's gun while live; else what the stream waits for, and how old the hold shown is
    if (live) {
        lv_label_set_text(view.status, s.reading.gun[0] != '\0' ? s.reading.gun : "Live");
    }
    else if (held && s.state == KESTREL_STREAM_LIVE) {
        lv_label_set_text_fmt(view.status, "%d s ago", (int) age_s);
    }
    else if (held) {
        lv_label_set_text_fmt(view.status, "%s\n%d s ago", s.message, (int) age_s);
    }
    else {
        lv_label_set_text(view.status, s.message);
    }
    lv_obj_set_style_text_color(view.status,
                                live ? lv_palette_main(LV_PALETTE_ORANGE) : lv_palette_lighten(LV_PALETTE_GREY, 3),
                                LV_PART_MAIN);

    lv_obj_set_hidden(view.values, !held);
    if (!held) {
        return;
    }

    // The holds, in the card's signs and to its 0.1 mil, so the same solution reads the same on every foreground
    dope_target_t target;
    char text[16];
    dope_target_from_kestrel(&target, s.reading.elevation_mil, s.reading.wind1_mil, s.reading.wind2_mil);

    // Elevation: the number large, the direction small after it, as the band's
    const int32_t elevation = target.elevation_x10;
    dope_format_elevation(text, sizeof(text), elevation < 0 ? -elevation : elevation);
    lv_label_set_text(view.elevation, text);
    lv_label_set_text(view.elevation_unit, elevation > 0 ? "U" : elevation < 0 ? "D" : "");

    dope_format_target_wind(text, sizeof(text), &target);
    lv_label_set_text(view.wind, text);
    if (isfinite(s.reading.wind2_mil)) {
        dope_format_target_gust(text, sizeof(text), &target);
        lv_label_set_text_fmt(view.gust, "/ %s", text);
    }
    else {
        lv_label_set_text(view.gust, "");
    }

    const bool has_range = isfinite(s.reading.range_m) && s.reading.range_m >= 0.5f;
    lv_obj_set_hidden(view.range_group, !has_range);
    if (has_range) {
        lv_label_set_text_fmt(view.range, "%d", (int) lroundf(s.reading.range_m));
    }

    // Not live: grey, so an old hold does not pass for a current one
    const lv_color_t colour = live ? lv_color_white() : lv_palette_main(LV_PALETTE_GREY);
    lv_obj_set_style_text_color(view.range, colour, LV_PART_MAIN);
    lv_obj_set_style_text_color(view.elevation, colour, LV_PART_MAIN);
    lv_obj_set_style_text_color(view.wind, colour, LV_PART_MAIN);
}


// Build the texts for the rotation in use; the panel's children are deleted first
static void build(bool portrait) {
    lv_obj_clean(panel);
    memset(&view, 0, sizeof(view));

    const lv_color_t light_grey = lv_palette_lighten(LV_PALETTE_GREY, 3);
    const lv_font_t * value_font = portrait ? &lv_font_montserrat_48 : &lv_font_montserrat_40;

    view.status = create_text(panel, &lv_font_montserrat_20, light_grey);
    lv_obj_set_width(view.status, lv_pct(100));
    lv_label_set_long_mode(view.status, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(view.status, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    view.values = create_group(panel, portrait ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_width(view.values, lv_pct(100));
    lv_obj_set_flex_align(view.values, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(view.values, STREAM_PAD_ROW_PX, LV_PART_MAIN);

    view.range_group = create_group(view.values, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(view.range_group, 4, LV_PART_MAIN);
    view.range = create_text(view.range_group, value_font, lv_color_white());
    lv_obj_t * metres = create_text(view.range_group, &lv_font_montserrat_24, light_grey);
    lv_label_set_text(metres, "m");

    lv_obj_t * elevation_group = create_group(view.values, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(elevation_group, 6, LV_PART_MAIN);
    view.elevation = create_text(elevation_group, &font_dope_digits_84, lv_color_white());
    view.elevation_unit = create_text(elevation_group, &lv_font_montserrat_24, light_grey);

    // The gust after the wind in portrait, under it in landscape
    lv_obj_t * wind_group = create_group(view.values, portrait ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN,
                                         portrait ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(wind_group, 8, LV_PART_MAIN);
    view.wind = create_text(wind_group, value_font, lv_color_white());
    view.gust = create_text(wind_group, portrait ? &lv_font_montserrat_28 : &lv_font_montserrat_24, light_grey);
}


void level_stream_create(lv_obj_t * overlay) {
    panel = lv_obj_create(overlay);
    lv_obj_remove_style_all(panel);     // transparent
    lv_obj_set_style_pad_hor(panel, STREAM_PAD_SIDE_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(panel, STREAM_PAD_ROW_PX, LV_PART_MAIN);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(panel, false);
    lv_obj_set_clickable(panel, false);     // nothing to tap: a touch goes to the tile under it

    level_stream_set_rotation(system_config.rotation);
    refresh_timer = lv_timer_create(refresh, STREAM_REFRESH_MS, NULL);
    kestrel_stream_set(true);
}


void level_stream_delete(void) {
    if (panel == NULL) {
        return;
    }
    kestrel_stream_set(false);
    lv_timer_delete(refresh_timer);
    refresh_timer = NULL;
    lv_obj_delete(panel);   // the texts with it
    panel = NULL;
    memset(&view, 0, sizeof(view));
}


void level_stream_set_rotation(lv_display_rotation_t rotation) {
    if (panel == NULL) {
        return;
    }
    const bool portrait = rotation == LV_DISPLAY_ROTATION_0 || rotation == LV_DISPLAY_ROTATION_180;
    const int32_t width = portrait ? 280 : 456;
    const int32_t height = portrait ? 456 : 280;

    lv_obj_set_pos(panel, 0, STREAM_TOP_PX);
    lv_obj_set_size(panel, width, height - STREAM_TOP_PX - STREAM_BOTTOM_PX);
    build(portrait);
    refresh(NULL);
}
