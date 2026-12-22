/* LVGL's configuration for tools/sim: the devices' screens on a PC, in a window (SDL) or drawn to PNG files.
 * Everything not set here takes LVGL's default. The devices have their own (sdkconfig, through esp_lvgl_port). */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_XRGB8888
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB
#define LV_USE_OS LV_OS_NONE
#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1
#define LV_USE_SNAPSHOT 1
#define LV_USE_LODEPNG 1
#define LV_USE_TJPGD 1
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_24 1     /* the timer's symbols: the bolt, the warning mark */
#define LV_FONT_DEFAULT &lv_font_montserrat_14
#define LV_USE_FLOAT 1
#define LV_USE_SPAN 1
#define LV_USE_QRCODE 1
#define LV_DRAW_BUF_ALIGN 4
#define LV_USE_DRAW_SW 1
#define LV_DRAW_SW_COMPLEX 1

#define LV_USE_SDL 1
#define LV_SDL_INCLUDE_PATH <SDL.h>
#define LV_SDL_RENDER_MODE LV_DISPLAY_RENDER_MODE_DIRECT
#define LV_SDL_BUF_COUNT 1
#define LV_SDL_FULLSCREEN 0
#define LV_SDL_DIRECT_EXIT 1
#define LV_SDL_MOUSEWHEEL_MODE LV_SDL_MOUSEWHEEL_MODE_ENCODER

#endif
