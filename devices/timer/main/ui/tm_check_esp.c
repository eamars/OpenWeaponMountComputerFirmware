/*
 * The check: the StopWatch's first screen while its firmware is brought up (ADR-036 step 4). It shows, live, what works:
 * the round's edge (a ring on the round's own outline, so a panel offset shows as an uneven ring), each button lighting
 * its arc while pressed, the touch as a dot, the battery and what the microphone hears.
 */
#include <inttypes.h>
#include <stdio.h>

#include "esp_app_desc.h"
#include "lvgl.h"
#include "tm_audio.h"
#include "tm_board.h"
#include "tm_display.h"
#include "tm_check.h"

#define ROUND_D         466
#define ROUND_X         1               /* the round's first column on the 468 panel */
#define ARC_SPAN        36
#define YELLOW_AT       225             /* LVGL's degrees from 3 o'clock, clockwise: 10:30 */
#define BLUE_AT         315             /* 1:30 */

static lv_obj_t *s_yellow;
static lv_obj_t *s_blue;
static lv_obj_t *s_power;
static lv_obj_t *s_sound;
static lv_obj_t *s_touch;
static lv_obj_t *s_dot;
static lv_timer_t *s_refresh;

static lv_obj_t *button_arc(lv_obj_t *parent, int at, lv_color_t colour) {
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_set_clickable(arc, false);
    lv_obj_set_size(arc, ROUND_D - 8, ROUND_D - 8);
    lv_obj_center(arc);
    lv_arc_set_bg_angles(arc, (lv_value_precise_t)(at - ARC_SPAN / 2), (lv_value_precise_t)(at + ARC_SPAN / 2));
    lv_arc_set_angles(arc, (lv_value_precise_t)(at - ARC_SPAN / 2), (lv_value_precise_t)(at + ARC_SPAN / 2));
    lv_obj_set_style_arc_width(arc, 14, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 14, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x303030), LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, colour, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_INDICATOR);
    return arc;
}

static lv_obj_t *line_label(lv_obj_t *parent, int y, const lv_font_t *font, lv_color_t colour) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, colour, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(l, 360);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    lv_label_set_text(l, "");
    return l;
}

static void refresh_cb(lv_timer_t *t) {
    (void)t;
    lv_obj_set_style_arc_opa(s_yellow, tm_board_button_down(TM_BUTTON_ID_YELLOW) ? LV_OPA_COVER : LV_OPA_TRANSP,
                             LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(s_blue, tm_board_button_down(TM_BUTTON_ID_BLUE) ? LV_OPA_COVER : LV_OPA_TRANSP,
                             LV_PART_INDICATOR);
    tm_board_power_t p = tm_board_power();
    if (p.pmic) {
        lv_label_set_text_fmt(s_power, "%u mV%s", p.battery_mv, p.charging ? ", charging" : "");
    } else {
        lv_label_set_text(s_power, "no power manager");
    }
    tm_audio_state_t a = tm_audio_state();
    if (a.up) {
        lv_label_set_text_fmt(s_sound, "sound %.0f dB, peak %.0f", (double)a.floor_db, (double)a.peak_db);
    } else {
        lv_label_set_text(s_sound, "no sound");
    }
    tm_display_state_t d = tm_display_state();
    lv_label_set_text_fmt(s_touch, "touch %s: %" PRIu32, d.touch, d.touches);
    if (d.touches) {
        lv_obj_set_hidden(s_dot, false);
        lv_obj_set_pos(s_dot, d.last_x - 10, d.last_y - 10);
    }
}

void tm_check_start(void) {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_scrollable(scr, false);

    lv_obj_t *ring = lv_obj_create(scr);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, ROUND_D, ROUND_D);
    lv_obj_set_pos(ring, ROUND_X, ROUND_X);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ring, 2, 0);
    lv_obj_set_style_border_color(ring, lv_color_hex(0x808080), 0);
    lv_obj_set_clickable(ring, false);

    s_yellow = button_arc(scr, YELLOW_AT, lv_color_hex(0xF5C400));
    s_blue = button_arc(scr, BLUE_AT, lv_color_hex(0x2F80ED));

    lv_obj_t *title = line_label(scr, 120, &lv_font_montserrat_48, lv_color_white());
    lv_label_set_text(title, "Timer");
    lv_obj_t *version = line_label(scr, 180, &lv_font_montserrat_24, lv_color_hex(0x9A9A9A));
    lv_label_set_text(version, esp_app_get_description()->version);
    s_power = line_label(scr, 236, &lv_font_montserrat_24, lv_color_white());
    s_sound = line_label(scr, 276, &lv_font_montserrat_24, lv_color_white());
    s_touch = line_label(scr, 316, &lv_font_montserrat_24, lv_color_hex(0x9A9A9A));

    s_dot = lv_obj_create(scr);
    lv_obj_remove_style_all(s_dot);
    lv_obj_set_size(s_dot, 20, 20);
    lv_obj_set_style_radius(s_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s_dot, lv_color_hex(0xFF7A1A), 0);
    lv_obj_set_style_bg_opa(s_dot, LV_OPA_COVER, 0);
    lv_obj_set_hidden(s_dot, true);
    lv_obj_set_clickable(s_dot, false);

    if (!s_refresh) {
        s_refresh = lv_timer_create(refresh_cb, 100, NULL);
    }
}

void tm_check_stop(void) {
    if (s_refresh) {
        lv_timer_delete(s_refresh);
        s_refresh = NULL;
    }
}
