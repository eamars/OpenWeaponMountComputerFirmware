/*
 * The screen before the first page (ADR-035, 35.23), the station's and its loader's: the page's picture, in a girl's
 * skin her world whole with her head where her band shows it, then a ring while how long is not known, or a bar and its
 * percent, and the firmware's version at the foot. In the skin worn (st_theme_use). In the LVGL task, but the reading
 * of the picture.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "st_theme.h"

/* The pictures, each the screen's size (tools/skins/make_station_skins.py) */
typedef enum { ST_START_PICTURE, ST_PAGE_PICTURE } st_start_picture_t;

/* Reads the skin's picture into memory, some 50 ms: on any task, before the screen it is for is made. NULL when it
 * could not: the screen is then plain. Given back with st_start_give_back, or by the screen it was given to */
lv_image_dsc_t *st_start_read(st_start_picture_t which);
void st_start_give_back(lv_image_dsc_t *picture);

/* The screen, over all that is on `parent`: `caption` alone under a ring that turns ("Starting"), or over `name` and a
 * bar. It takes `picture` (st_start_read), and gives it back when it is deleted */
lv_obj_t *st_start_make(lv_obj_t *parent, lv_image_dsc_t *picture, const char *caption, const char *name,
                        const char *version);

/* How far the bar is, 0 to 100 */
void st_start_percent(lv_obj_t *start, int percent);

/* The device's own: a skin's picture as ST_W x ST_H pixels, three bytes each, blue first; NULL when it can't.
 * st_start_art_esp.c on the Tab5, tools/sim on a PC */
uint8_t *st_start_pixels(st_skin_t skin, st_start_picture_t which);
void st_start_pixels_free(uint8_t *pixels);
