#include "level_stream.h"

#include <math.h>
#include <string.h>

#include "esp_macros.h"

#include "app_cfg.h"
#include "dope_view.h"
#include "kestrel_service.h"
#include "level_band.h"
#include "system_config.h"
#include "ui_theme.h"

// Layout (ADR-026): Match's band (level_band.h), the holds where Match's are, so a change of foreground moves no
// number. Stream has no timer:
// - portrait: the gun's name and the range one under the other, in the place of Match's timer bar and header. Font
//   lines and gaps 30 + 6 + 22 + 6 put the holds 64 px into the band, Match's 8 + 10 + 35 + 10 at 63;
// - landscape, where two lines do not fit: the name and the range on Match's header line, after the bar's height
//   left empty (8 + 6 + 30 + 6, as Match's).
// The Kestrel sends at most 12 characters of the gun's name; one too wide for its line ends in an ellipsis, the range
// always whole. With no hold to show, the stream's state takes the header's place, on up to two lines.
#define STREAM_PAD_ROW_PX 6
#define STREAM_PAD_COLUMN_PX 10
#define STREAM_NAME_MAX_LANDSCAPE_PX 330    // the widest name (12 W) is 324 px; the range keeps the rest of 424

#define STREAM_REFRESH_MS 250
// A hold is live while the stream says so; the age is the backstop. The service reads once a second and gives a
// reading 3 s to arrive, so it has always said "not live" before this
#define STREAM_LIVE_MS 4500
#define STREAM_BLANK_MS 30000       // a hold older than this is not shown (ADR-020)

typedef struct {
    lv_obj_t * spacer;              // the timer bar's place, in landscape
    lv_obj_t * header;              // the name and the range: a column in portrait, a row in landscape
    lv_obj_t * name;                // the gun's name; with an old hold, the stream's state in a word
    lv_obj_t * range;               // the range; with an old hold, its age
    lv_obj_t * status;              // the stream's state, while no hold is shown
    level_band_holds_t holds;
    // What is on the screen, so it is drawn again only when it changes
    bool drawn;
    uint32_t sequence;              // the stream's count of changes
    int32_t age_s;                  // the age shown with a hold that is not live; -1 when none is shown
} stream_view_t;

static lv_obj_t * frame = NULL;
static lv_timer_t * refresh_timer = NULL;
HEAPS_CAPS_ATTR static stream_view_t view;    // PSRAM: internal RAM is kept for the services


static lv_obj_t * create_text(lv_obj_t * parent, const lv_font_t * font, lv_color_t colour) {
    lv_obj_t * label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, colour, LV_PART_MAIN);
    lv_label_set_text(label, "");
    return label;
}


// The state in a word, beside an old hold's age
static const char * state_word(kestrel_stream_state_t state) {
    switch (state) {
    case KESTREL_STREAM_OFF:
        return "Off";
    case KESTREL_STREAM_WAITING:
        return "Waiting";
    case KESTREL_STREAM_LINKING:
        return "Connecting";
    case KESTREL_STREAM_NO_SOLUTION:
        return "No solution";
    default:
        return "Not answering";     // the Kestrel did not answer in time, or no new reading came
    }
}


static void refresh(lv_timer_t * timer) {
    ESP_UNUSED(timer);
    if (frame == NULL) {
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

    // No hold: the stream's state alone, in the header's place
    lv_obj_set_hidden(view.status, held);
    lv_obj_set_hidden(view.header, !held);
    lv_obj_set_hidden(view.holds.row, !held);
    if (!held) {
        lv_label_set_text(view.status, s.message);
        return;
    }

    // The header: live, the gun's name and the range; not live, the state in a word and the hold's age, grey so an
    // old hold does not pass for a current one
    if (live) {
        lv_label_set_text(view.name, s.reading.gun[0] != '\0' ? s.reading.gun : "Live");
        const bool has_range = isfinite(s.reading.range_m) && s.reading.range_m >= 0.5f;
        if (has_range) {
            lv_label_set_text_fmt(view.range, "%d m", (int) lroundf(s.reading.range_m));
        }
        else {
            lv_label_set_text(view.range, "");     // its line stays, so the holds do not move
        }
    }
    else {
        lv_label_set_text(view.name, state_word(s.state));
        lv_label_set_text_fmt(view.range, "%d s ago", (int) age_s);
    }
    lv_obj_set_style_text_color(view.name, live ? UI_COLOUR_ACCENT : UI_COLOUR_TEXT_SOFT, LV_PART_MAIN);

    // The holds, in the card's signs and to its 0.1 mil, so the same solution reads the same on every foreground
    dope_target_t target;
    dope_target_from_kestrel(&target, s.reading.elevation_mil, s.reading.wind1_mil, s.reading.wind2_mil);
    if (!isfinite(s.reading.wind2_mil)) {
        target.gust_x10 = DOPE_HOLD_NONE;
    }
    level_band_holds_show(&view.holds, &target, live ? UI_COLOUR_TEXT : UI_COLOUR_DIM);
}


// Build the texts for the rotation in use; the frame's children are deleted first
static void build(bool portrait) {
    lv_obj_clean(frame);
    memset(&view, 0, sizeof(view));

    lv_obj_set_style_pad_row(frame, STREAM_PAD_ROW_PX, LV_PART_MAIN);

    // The timer bar's place, kept empty in landscape so the holds sit where Match's do
    view.spacer = lv_obj_create(frame);
    lv_obj_remove_style_all(view.spacer);
    lv_obj_set_size(view.spacer, lv_pct(100), LEVEL_BAND_BAR_HEIGHT_PX);
    lv_obj_set_hidden(view.spacer, portrait);

    view.header = lv_obj_create(frame);
    lv_obj_remove_style_all(view.header);
    lv_obj_set_size(view.header, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(view.header, portrait ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    // Both lines from the left edge in portrait; on one line in landscape, centred on each other
    lv_obj_set_flex_align(view.header, LV_FLEX_ALIGN_START, portrait ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(view.header, STREAM_PAD_ROW_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(view.header, STREAM_PAD_COLUMN_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(view.header, false);

    view.name = create_text(view.header, &lv_font_montserrat_28, UI_COLOUR_ACCENT);
    lv_label_set_long_mode(view.name, LV_LABEL_LONG_MODE_DOTS);
    if (portrait) {
        lv_obj_set_width(view.name, lv_pct(100));
    }
    else {
        lv_obj_set_style_max_width(view.name, STREAM_NAME_MAX_LANDSCAPE_PX, LV_PART_MAIN);
    }
    view.range = create_text(view.header, &lv_font_montserrat_20, UI_COLOUR_TEXT_SOFT);

    view.status = create_text(frame, &lv_font_montserrat_20, UI_COLOUR_TEXT_SOFT);
    lv_obj_set_width(view.status, lv_pct(100));
    lv_label_set_long_mode(view.status, LV_LABEL_LONG_MODE_WRAP);

    level_band_holds_create(frame, &view.holds);
    level_band_holds_set_rotation(&view.holds, portrait);
}


void level_stream_create(lv_obj_t * overlay) {
    frame = level_band_frame_create(overlay);    // not clickable: a touch goes to the tile under it

    level_stream_set_rotation(system_config.rotation);
    refresh_timer = lv_timer_create(refresh, STREAM_REFRESH_MS, NULL);
    kestrel_stream_set(true);
}


void level_stream_delete(void) {
    if (frame == NULL) {
        return;
    }
    kestrel_stream_set(false);
    lv_timer_delete(refresh_timer);
    refresh_timer = NULL;
    lv_obj_delete(frame);   // the texts with it
    frame = NULL;
    memset(&view, 0, sizeof(view));
}


void level_stream_set_rotation(lv_display_rotation_t rotation) {
    if (frame == NULL) {
        return;
    }
    build(level_band_frame_place(frame, rotation));
    refresh(NULL);
}
