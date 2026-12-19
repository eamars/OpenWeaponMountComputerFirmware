#include "resolver_overview.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "display_shape.h"
#include "dope_view.h"
#include "settings_ui.h"
#include "ui_bridge.h"
#include "ui_theme.h"

// The stage from above, downrange up (board 27.2): you, each target aimed as its letter at its bearing and as far from
// you as its range (the farthest at the picture's edge), the wind's arrow coming in from where it blows, and north as
// a small arrow in the corner. Under the picture (beside it in landscape): the wind, and the targets not aimed.
// Downrange is the middle of the targets aimed. The picture is scaled to hold you, every target and the wind's arrow:
// on a narrow stage you are near its bottom; targets spread wide, or the wind from behind, move you up.

#define OVERVIEW_HEADER_PORTRAIT_PX 92      // Back and the title across the top, as the setup pages
#define OVERVIEW_SIDE_X 4                   // landscape: the column of the title and the lines (board 27.2)
#define OVERVIEW_SIDE_PX 136
#define OVERVIEW_TITLE_LANDSCAPE_Y 132
#define OVERVIEW_PICTURE_LANDSCAPE_X 162
#define OVERVIEW_DOT_PX 15                  // a target's disc, radius
#define OVERVIEW_YOU_PX 6
#define OVERVIEW_EDGE_PX 22                 // a target's centre, or the wind arrow's tail, from the picture's edge
#define OVERVIEW_NEAREST_PX 36              // a target nearer than this is drawn here, clear of you
#define OVERVIEW_DASH_PX 5
#define OVERVIEW_ARROW_TAIL 0.45f           // the wind arrow's tail from you, as a share of the farthest range
#define OVERVIEW_ARROW_HEAD_PX 24           // its head from you, at least
#define OVERVIEW_NORTH_INSET_PX 30

static bool portrait = true;
static void (*closed_cb)(void) = NULL;

static lv_obj_t * root = NULL;
static lv_obj_t * back = NULL;
static lv_obj_t * status = NULL;
static lv_obj_t * title = NULL;
static lv_obj_t * picture = NULL;
static lv_obj_t * info = NULL;              // the wind's line over the targets not aimed
static lv_obj_t * wind_line = NULL;
static lv_obj_t * not_aimed = NULL;

// What is drawn, copied from the stage at show
typedef struct {
    char name[DOPE_TARGET_NAME_SIZE];
    float range_m;
    float bearing_deg;      // in the stage's frame
} placed_t;

static placed_t placed[BALLISTICS_STAGE_MAX];
static int placed_count = 0;
static float wind_from_deg = 0.0f;
static float north_deg = 0.0f;              // the frame's 0 as a magnetic bearing


/*
----------------------------------------------------
Drawing
----------------------------------------------------
*/

// Degrees to -180..180
static float wrap_180(float deg) {
    deg = fmodf(deg + 180.0f, 360.0f);
    return (deg < 0.0f ? deg + 360.0f : deg) - 180.0f;
}


static void draw_line(lv_layer_t * layer, float x1, float y1, float x2, float y2, int32_t width, lv_color_t color) {
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = color;
    dsc.width = width;
    dsc.round_start = 1;
    dsc.round_end = 1;
    dsc.p1.x = (lv_value_precise_t) x1;
    dsc.p1.y = (lv_value_precise_t) y1;
    dsc.p2.x = (lv_value_precise_t) x2;
    dsc.p2.y = (lv_value_precise_t) y2;
    lv_draw_line(layer, &dsc);
}


// LVGL dashes only level and upright lines, so a slanted one is drawn dash by dash
static void draw_dashed(lv_layer_t * layer, float x1, float y1, float x2, float y2, lv_color_t color) {
    const float length = hypotf(x2 - x1, y2 - y1);
    if (length < 1.0f) {
        return;
    }
    const float ux = (x2 - x1) / length;
    const float uy = (y2 - y1) / length;
    for (float s = 0.0f; s < length; s += 2 * OVERVIEW_DASH_PX) {
        const float e = fminf(s + OVERVIEW_DASH_PX, length);
        lv_draw_line_dsc_t dsc;
        lv_draw_line_dsc_init(&dsc);
        dsc.color = color;
        dsc.width = 2;
        dsc.p1.x = (lv_value_precise_t) (x1 + ux * s);
        dsc.p1.y = (lv_value_precise_t) (y1 + uy * s);
        dsc.p2.x = (lv_value_precise_t) (x1 + ux * e);
        dsc.p2.y = (lv_value_precise_t) (y1 + uy * e);
        lv_draw_line(layer, &dsc);
    }
}


static void draw_disc(lv_layer_t * layer, float x, float y, int32_t radius, lv_color_t color) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;
    dsc.bg_opa = LV_OPA_COVER;
    dsc.radius = LV_RADIUS_CIRCLE;
    const lv_area_t area = {(int32_t) lroundf(x) - radius, (int32_t) lroundf(y) - radius,
                            (int32_t) lroundf(x) + radius, (int32_t) lroundf(y) + radius};
    lv_draw_rect(layer, &dsc, &area);
}


// Text centred on (x, y)
static void draw_text(lv_layer_t * layer, float x, float y, const char * text, const lv_font_t * font, lv_color_t color,
                      int32_t width) {
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.text = text;
    dsc.font = font;
    dsc.color = color;
    dsc.align = LV_TEXT_ALIGN_CENTER;
    const int32_t h = lv_font_get_line_height(font);
    const lv_area_t area = {(int32_t) lroundf(x) - width / 2, (int32_t) lroundf(y) - h / 2,
                            (int32_t) lroundf(x) + width / 2, (int32_t) lroundf(y) + h - h / 2};
    lv_draw_label(layer, &dsc, &area);
}


static void picture_draw_cb(lv_event_t * e) {
    lv_layer_t * layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(picture, &coords);
    const float x0 = coords.x1;
    const float y0 = coords.y1;
    const float w = lv_area_get_width(&coords);
    const float h = lv_area_get_height(&coords);

    if (placed_count == 0) {
        draw_text(layer, x0 + w / 2, y0 + h / 2, "No target aimed yet", &lv_font_montserrat_20, UI_COLOUR_CAPTION,
                  (int32_t) w);
        return;
    }

    // Downrange: the middle of the targets aimed, and how far they spread from it
    float sx = 0.0f;
    float sy = 0.0f;
    float far = 0.0f;
    for (int i = 0; i < placed_count; i++) {
        sx += sinf(placed[i].bearing_deg * (float) M_PI / 180.0f);
        sy += cosf(placed[i].bearing_deg * (float) M_PI / 180.0f);
        far = fmaxf(far, placed[i].range_m);
    }
    const float up = hypotf(sx, sy) > 1e-3f ? atan2f(sx, sy) * 180.0f / (float) M_PI : placed[0].bearing_deg;

    // Where each thing lies with you at 0, the farthest target at 1, downrange up; then the scale and the place of you
    // that fit them all in the picture, centred
    float ux[BALLISTICS_STAGE_MAX + 1];
    float uy[BALLISTICS_STAGE_MAX + 1];
    for (int i = 0; i <= placed_count; i++) {
        const bool wind = i == placed_count;
        const float a = wrap_180((wind ? wind_from_deg : placed[i].bearing_deg) - up) * (float) M_PI / 180.0f;
        const float d = wind ? OVERVIEW_ARROW_TAIL : placed[i].range_m / far;
        ux[i] = d * sinf(a);
        uy[i] = d * cosf(a);
    }
    float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;     // you are in it too
    for (int i = 0; i <= placed_count; i++) {
        min_x = fminf(min_x, ux[i]);
        max_x = fmaxf(max_x, ux[i]);
        min_y = fminf(min_y, uy[i]);
        max_y = fmaxf(max_y, uy[i]);
    }
    const float scale = fminf((w - 2 * OVERVIEW_EDGE_PX) / fmaxf(max_x - min_x, 1e-3f),
                              (h - 2 * OVERVIEW_EDGE_PX) / fmaxf(max_y - min_y, 1e-3f));
    const float cx = x0 + w / 2 - scale * (min_x + max_x) / 2;
    const float cy = y0 + h / 2 + scale * (min_y + max_y) / 2;

    #define AT_X(bearing, dist) (cx + (dist) * sinf(wrap_180((bearing) - up) * (float) M_PI / 180.0f))
    #define AT_Y(bearing, dist) (cy - (dist) * cosf(wrap_180((bearing) - up) * (float) M_PI / 180.0f))

    // North: magnetic north lies at the frame's -north
    const float north = (-north_deg - up) * (float) M_PI / 180.0f;
    const float nx = x0 + w - OVERVIEW_NORTH_INSET_PX;
    const float ny = y0 + OVERVIEW_NORTH_INSET_PX;
    draw_line(layer, nx - 14 * sinf(north), ny + 14 * cosf(north), nx + 14 * sinf(north), ny - 14 * cosf(north), 4,
              UI_COLOUR_ACCENT);
    draw_text(layer, nx + 26 * sinf(north), ny - 26 * cosf(north), "N", &lv_font_montserrat_18, UI_COLOUR_ACCENT, 24);

    // Each target's line, then its disc and letter over every line
    float tx[BALLISTICS_STAGE_MAX];
    float ty[BALLISTICS_STAGE_MAX];
    for (int i = 0; i < placed_count; i++) {
        const float dist = fmaxf(scale * placed[i].range_m / far, OVERVIEW_NEAREST_PX);
        tx[i] = AT_X(placed[i].bearing_deg, dist);
        ty[i] = AT_Y(placed[i].bearing_deg, dist);
        draw_dashed(layer, cx, cy, tx[i], ty[i], UI_COLOUR_DIM);
    }
    for (int i = 0; i < placed_count; i++) {
        draw_disc(layer, tx[i], ty[i], OVERVIEW_DOT_PX, UI_COLOUR_TRACK);
        draw_text(layer, tx[i], ty[i], placed[i].name, &lv_font_montserrat_20, UI_COLOUR_ACCENT,
                  2 * OVERVIEW_DOT_PX + 16);
    }

    // The wind, coming in towards you from where it blows
    const float tail = scale * OVERVIEW_ARROW_TAIL;
    const float head = fmaxf(OVERVIEW_ARROW_HEAD_PX, tail * 0.25f);
    const float ax = AT_X(wind_from_deg, tail);
    const float ay = AT_Y(wind_from_deg, tail);
    const float hx = AT_X(wind_from_deg, head);
    const float hy = AT_Y(wind_from_deg, head);
    draw_line(layer, ax, ay, hx, hy, 4, UI_COLOUR_TEXT);
    const float a = atan2f(hy - ay, hx - ax);
    for (int s = -1; s <= 1; s += 2) {
        draw_line(layer, hx, hy, hx - 14 * cosf(a + s * 0.5f), hy - 14 * sinf(a + s * 0.5f), 4, UI_COLOUR_TEXT);
    }
    draw_disc(layer, cx, cy, OVERVIEW_YOU_PX, UI_COLOUR_TEXT);

    #undef AT_X
    #undef AT_Y
}


/*
----------------------------------------------------
The page
----------------------------------------------------
*/

static void status_observer_cb(lv_observer_t * observer, lv_subject_t * subject) {
    char text[40];
    settings_ui_format_status(text, sizeof(text));
    lv_label_set_text(lv_observer_get_target_obj(observer), text);
}


static void back_clicked_cb(lv_event_t * e) {
    resolver_overview_close();
    if (closed_cb != NULL) {
        closed_cb();
    }
}


// The wind's line at 20 px, or 18 where that does not fit on one line (a gust makes it longer); in landscape the
// column's 18, wrapped
static void fit_wind_line(void) {
    const lv_font_t * font = &lv_font_montserrat_18;
    if (portrait) {
        lv_point_t size;
        lv_text_get_size(&size, lv_label_get_text(wind_line), &lv_font_montserrat_20, 0, 0, LV_COORD_MAX,
                         LV_TEXT_FLAG_NONE);
        if (size.x <= lv_obj_get_width(info)) {
            font = &lv_font_montserrat_20;
        }
    }
    if (lv_obj_get_style_text_font(wind_line, LV_PART_MAIN) != font) {
        lv_obj_set_style_text_font(wind_line, font, LV_PART_MAIN);
    }
}


void resolver_overview_show(const ballistics_stage_t * stage, int count, const char * wind) {
    char missing[64] = "";
    size_t used = 0;
    int missing_count = 0;
    placed_count = 0;
    for (int i = 0; i < count && i < BALLISTICS_STAGE_MAX; i++) {
        const ballistics_target_t * t = &stage->target[i];
        if (t->range_m == 0) {
            continue;       // not on the card
        }
        char name[DOPE_TARGET_NAME_SIZE];
        dope_target_name(name, sizeof(name), i);
        if (t->angle_x10 == BALLISTICS_NOT_AIMED) {
            if (used < sizeof(missing)) {
                used += snprintf(missing + used, sizeof(missing) - used, "%s%s", missing_count ? ", " : "", name);
            }
            missing_count++;
            continue;
        }
        placed_t * p = &placed[placed_count++];
        snprintf(p->name, sizeof(p->name), "%s", name);
        p->range_m = t->range_m;
        p->bearing_deg = t->angle_x10 / 10.0f;
    }
    wind_from_deg = stage->wind_from_x10 / 10.0f;
    north_deg = stage->north_x10 / 10.0f;

    lv_label_set_text_fmt(wind_line, "Wind %s", wind);
    fit_wind_line();
    // With none aimed the picture says so; the line lists the rest
    if (missing_count == 0 || placed_count == 0) {
        lv_label_set_text(not_aimed, "");
    }
    else {
        lv_label_set_text_fmt(not_aimed, "%s not aimed", missing);
    }
    lv_obj_invalidate(picture);
}


void resolver_overview_set_rotation(bool is_portrait) {
    portrait = is_portrait;
    const int32_t m = DISPLAY_MARGIN_PX;
    const int32_t hor = lv_display_get_horizontal_resolution(NULL);
    const int32_t ver = lv_display_get_vertical_resolution(NULL);
    const int32_t w = portrait ? LV_MIN(hor, ver) : LV_MAX(hor, ver);
    const int32_t h = portrait ? LV_MAX(hor, ver) : LV_MIN(hor, ver);

    if (portrait) {
        lv_obj_set_pos(back, m, m);
        lv_obj_set_size(back, OVERVIEW_HEADER_PORTRAIT_PX, OVERVIEW_HEADER_PORTRAIT_PX);
        const int32_t text_w = w - 2 * m - OVERVIEW_HEADER_PORTRAIT_PX - 12;
        lv_obj_set_width(status, text_w);
        lv_obj_set_width(title, text_w);
        lv_obj_set_style_text_font(title, &lv_font_montserrat_28, LV_PART_MAIN);
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_align(status, LV_ALIGN_TOP_RIGHT, -(m + 2), m + 6);
        lv_obj_align(title, LV_ALIGN_TOP_RIGHT, -(m + 12), 52);

        const int32_t top = m + OVERVIEW_HEADER_PORTRAIT_PX + 12;
        const int32_t side = w - 2 * m;
        lv_obj_set_pos(picture, m, top);
        lv_obj_set_size(picture, side, side);
        lv_obj_set_pos(info, m, top + side + 8);
        lv_obj_set_size(info, side, h - (top + side + 8) - m);
        lv_label_set_long_mode(not_aimed, LV_LABEL_LONG_MODE_DOTS);
    }
    else {
        lv_obj_set_pos(back, m, m);
        lv_obj_set_size(back, UI_ACTION_PX, UI_ROW_PX);
        lv_obj_set_width(status, UI_ACTION_PX);
        lv_obj_set_width(title, OVERVIEW_SIDE_PX);
        lv_obj_set_style_text_font(title, &lv_font_montserrat_24, LV_PART_MAIN);
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_align(status, LV_ALIGN_TOP_LEFT, m, m + UI_ROW_PX + 8);
        lv_obj_align(title, LV_ALIGN_TOP_LEFT, OVERVIEW_SIDE_X, OVERVIEW_TITLE_LANDSCAPE_Y);

        const int32_t info_top = OVERVIEW_TITLE_LANDSCAPE_Y + 40;
        lv_obj_set_pos(info, OVERVIEW_SIDE_X, info_top);
        lv_obj_set_size(info, OVERVIEW_SIDE_PX, h - info_top - m);
        lv_label_set_long_mode(not_aimed, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_pos(picture, OVERVIEW_PICTURE_LANDSCAPE_X, m);
        lv_obj_set_size(picture, w - OVERVIEW_PICTURE_LANDSCAPE_X - m, h - 2 * m);
    }
    fit_wind_line();
}


void resolver_overview_open(void) {
    lv_obj_set_hidden(root, false);
}


void resolver_overview_close(void) {
    lv_obj_set_hidden(root, true);
}


bool resolver_overview_is_open(void) {
    return root != NULL && !lv_obj_is_hidden(root);
}


void resolver_overview_create(lv_obj_t * parent, void (*closed)(void)) {
    closed_cb = closed;
    root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(root, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_scrollable(root, false);
    lv_obj_set_clickable(root, true);       // a tap on the picture stays on it

    back = ui_button_create(root, UI_LOOK_NEUTRAL);
    lv_obj_t * chevron = ui_label_create(back, &lv_font_montserrat_48);
    lv_obj_set_style_text_color(chevron, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_label_set_text(chevron, LV_SYMBOL_LEFT);
    lv_obj_add_event_cb(back, back_clicked_cb, LV_EVENT_SHORT_CLICKED, NULL);

    status = lv_label_create(root);
    lv_obj_set_style_text_font(status, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(status, UI_COLOUR_TEXT, LV_PART_MAIN);
    lv_label_set_text(status, "");
    lv_subject_add_observer_obj(ui_wifi_state, status_observer_cb, status, NULL);
    lv_subject_add_observer_obj(ui_battery_level, status_observer_cb, status, NULL);

    title = lv_label_create(root);
    lv_obj_set_style_text_color(title, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_label_set_text(title, "Overview");

    picture = lv_obj_create(root);
    lv_obj_remove_style_all(picture);
    lv_obj_set_clickable(picture, false);
    lv_obj_add_event_cb(picture, picture_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    info = lv_obj_create(root);
    lv_obj_remove_style_all(info);
    lv_obj_set_clickable(info, false);
    lv_obj_set_scrollable(info, false);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(info, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(info, 6, LV_PART_MAIN);
    wind_line = lv_label_create(info);
    lv_obj_set_width(wind_line, lv_pct(100));
    lv_label_set_long_mode(wind_line, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(wind_line, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_color(wind_line, UI_COLOUR_TEXT, LV_PART_MAIN);
    not_aimed = lv_label_create(info);
    lv_obj_set_width(not_aimed, lv_pct(100));
    lv_obj_set_style_text_align(not_aimed, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_font(not_aimed, &lv_font_montserrat_18, LV_PART_MAIN);
    lv_obj_set_style_text_color(not_aimed, UI_COLOUR_CAPTION, LV_PART_MAIN);
    lv_label_set_text(wind_line, "");
    lv_label_set_text(not_aimed, "");

    lv_obj_set_hidden(root, true);
}
