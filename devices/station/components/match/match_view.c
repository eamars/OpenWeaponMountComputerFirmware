/*
 * A stage's picture of where things stand, in a panel the station's stage page made: its title over the picture
 * match_view_picture.c draws.
 */
#include "match_view_internal.h"

lv_obj_t *mv_text(lv_obj_t *parent, int x, int y, int w, int h, const char *text, const lv_font_t *font,
                  lv_color_t colour, bool wrap) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_label_set_text(l, text ? text : "");
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, colour, 0);
    lv_obj_set_pos(l, x, y);
    lv_label_set_long_mode(l, wrap ? LV_LABEL_LONG_MODE_WRAP : LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(l, w, wrap ? h : lv_font_get_line_height(font));
    return l;
}

match_picture_t match_view_picture_kind(const match_stage_t *s) {
    return mv_picture_kind(s);
}

void match_view_picture(lv_obj_t *panel, const match_stage_t *s, const match_view_opts_t *o) {
    static const char *const TITLES[] = {"", "From above", "As drawn, no scale", "Along the range"};
    match_picture_t kind = mv_picture_kind(s);
    if (kind == MATCH_PICTURE_NONE) {
        return;
    }
    mv_text(panel, 20, 10, lv_obj_get_width(panel) - 40, 0, TITLES[kind], o->fonts.caption, MV_CAPTION, false);
    mv_picture(panel, s, o);
}
