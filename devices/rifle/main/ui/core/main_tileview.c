#include <lvgl.h>

#include <stdio.h>

#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "app_cfg.h"
#include "main_tileview.h"
#include "digital_level_view.h"
#include "digital_level_view_controller.h"
#include "settings_hub.h"
#include "timer_view.h"
#include "dope_view.h"
#include "acceleration_analysis_view.h"
#include "bno085.h"
#include "system_config.h"
#include "ota_mode.h"
#include "point_of_aim_view.h"
#include "opentrickler_remote_controller_view.h"
#include "sensor_calibration_view.h"
#include "compass_calibration_view.h"
#include "low_power_mode.h"
#include "resolver.h"
#include "resolver_view.h"
#include "boot_screen.h"

#include "widgets/tileview/lv_tileview_private.h"  // lv_tileview_tile_t.dir (not in lvgl.h)

#define TAG "MainTileView"


lv_obj_t * main_tileview = NULL;
lv_obj_t * tile_ota_mode_view = NULL;
lv_obj_t * tile_sensor_calibration_view = NULL;
lv_obj_t * tile_compass_calibration_view = NULL;

lv_obj_t * default_tile = NULL;


void tile_change_callback(lv_event_t * e) {
    // Store the previous tile to determine the switch event
    static lv_obj_t * previous_tile = NULL;

    // Get active tile
    lv_obj_t * tileview = lv_event_get_target(e);
    lv_obj_t * active_tile = lv_tileview_get_tile_active(tileview);

    ESP_LOGI(TAG, "Active: %p", active_tile);

    if (active_tile != previous_tile) {
        // Disable the callback of the previous view
        if (previous_tile != NULL) {
            tile_update_enable_cb_t tile_update_enable_cb = lv_obj_get_user_data(previous_tile);
            if (tile_update_enable_cb != NULL) {
                tile_update_enable_cb(false);
            }
        }
        
        // Record the last tile
        previous_tile = active_tile;

        // Run the callback to enable the current view
        tile_update_enable_cb_t tile_update_enable_cb = lv_obj_get_user_data(active_tile);
        if (tile_update_enable_cb) {
            tile_update_enable_cb(true);
        }
        else {
            ESP_LOGI(TAG, "No enable callback associated with tile %p", active_tile);
        }
    }

}


static void force_update_tile(lv_timer_t * timer) {
    lv_obj_t * active_tile = lv_tileview_get_tile_active(main_tileview);
    lv_tileview_set_tile(main_tileview, active_tile, LV_ANIM_OFF);

    lv_timer_del(timer);
}

static void main_tile_view_rotation_event_callback(lv_event_t * e) {
    lv_obj_t * tileview = lv_event_get_target(e);
    // Remember current active tile
    lv_obj_t * active_tile = lv_tileview_get_tile_active(tileview);

    // Force reset to the current tile
    if (active_tile) {
        // Some workaround to force the tile to update after the redraw
        lv_timer_create(force_update_tile, 1, NULL);
    }
}


lv_obj_t * main_tileview_jump_to(lv_obj_t * tile) {
    lv_obj_t * previous = lv_tileview_get_tile_active(main_tileview);
    lv_tileview_set_tile(main_tileview, tile, LV_ANIM_OFF);
    lv_obj_send_event(main_tileview, LV_EVENT_VALUE_CHANGED, (void *) main_tileview);
    return previous;
}


void main_tileview_set_tile_dir(lv_obj_t * tile, lv_dir_t dir) {
    // The tile view takes a tile's directions when it becomes the active one; the active tile's are set at once
    ((lv_tileview_tile_t *) tile)->dir = dir;
    if (lv_tileview_get_tile_active(main_tileview) == tile) {
        lv_obj_set_scroll_dir(main_tileview, dir);
    }
}


// The UI is built at start out of sight, behind the boot screen (ADR-032). Between tiles the LVGL lock is let go for a
// tick, so the boot screen's ring keeps turning and CPU 1's idle task runs (the task watchdog, 5 s); the boot screen
// counts the tiles
static int boot_tiles_built;
static int boot_tiles;

static void boot_count(void) {
    char count[32];
    snprintf(count, sizeof(count), "%d of %d", boot_tiles_built + 1, boot_tiles);
    boot_screen_set_step("Preparing screens", count);
}

static void boot_yield(void) {
    boot_tiles_built++;
    if (boot_tiles_built < boot_tiles) {
        boot_count();
    }
    lvgl_port_unlock();
    vTaskDelay(1);
    lvgl_port_lock(0);
}


// LVGL 9.6 keeps each label waiting for its text on the display's event list until the next layout pass, and every
// change to a widget walks that list. The build has no pass, so while it runs the labels waiting are given their text
// once there are a few, as the pass would (ADR-032)
#define BUILD_LABELS_WAITING_MAX 8

static uint32_t build_display_events;   // the display's own callbacks, this one's included

static void build_settle_labels_cb(lv_event_t * e) {
    static bool settling;
    lv_display_t * display = lv_event_get_current_target(e);
    if (settling || lv_display_get_event_count(display) < build_display_events + BUILD_LABELS_WAITING_MAX) {
        return;
    }
    settling = true;
    lv_display_send_event(display, LV_EVENT_UPDATE_LAYOUT_COMPLETED, NULL);
    settling = false;
}


void create_main_tileview(lv_obj_t *parent)
{
    lv_display_t * display = lv_obj_get_display(parent);
    lv_display_add_event_cb(display, build_settle_labels_cb, LV_EVENT_REFR_REQUEST, NULL);
    build_display_events = lv_display_get_event_count(display);

    // Every tile below ends with boot_yield(): the OTA, both calibrations and the settings, and with the sensor the
    // timer, the level and the dope card, and the resolver's three in a build with it
    boot_tiles = 4;
#if USE_BNO085
    boot_tiles += 3 + (resolver_present() ? 3 : 0);
#endif  // USE_BNO085
    boot_tiles_built = 0;
    boot_count();

    main_tileview = lv_tileview_create(parent);

    // Hide the slider
    lv_obj_set_scrollbar_mode(main_tileview, LV_SCROLLBAR_MODE_OFF);

    // Add callback to the scroll event
    lv_obj_add_event_cb(main_tileview, tile_change_callback, LV_EVENT_VALUE_CHANGED, NULL);

#if USE_BNO085
    // The level's column (main_tileview.h): every build has the same columns

    // Timer config view (swiped up from digital level view)
    lv_obj_t * tile_countdown_timer_config_view = lv_tileview_add_tile(main_tileview, MAIN_TILEVIEW_LEVEL_COL, 0,
                                                                       LV_DIR_BOTTOM);
    lv_obj_set_user_data(tile_countdown_timer_config_view, enable_countdown_timer_config_view);
    create_countdown_timer_config_view(tile_countdown_timer_config_view);
    boot_yield();
    lv_obj_add_event_cb(tile_countdown_timer_config_view, countdown_timer_rotation_event_callback, LV_EVENT_SIZE_CHANGED, NULL);

    // Digital level view (main tile). The view takes away the swipes its foreground has no use for (ADR-017), and
    // keeps the one left to the resolver in a build with it (ADR-023)
    lv_obj_t * tile_digital_level_view = lv_tileview_add_tile(main_tileview, MAIN_TILEVIEW_LEVEL_COL,
                                                              MAIN_TILEVIEW_LEVEL_ROW, LV_DIR_VER | LV_DIR_RIGHT |
                                                              (resolver_present() ? LV_DIR_LEFT : LV_DIR_NONE));
    lv_obj_set_user_data(tile_digital_level_view, enable_digital_level_view_controller);
    create_digital_level_view(tile_digital_level_view);
    boot_yield();

    // Dope view (swiped down from digital level view)
    lv_obj_t * tile_dope_config_view = lv_tileview_add_tile(main_tileview, MAIN_TILEVIEW_LEVEL_COL, 2, LV_DIR_TOP);
    lv_obj_set_user_data(tile_dope_config_view, enable_dope_config_view);
    create_dope_config_view(tile_dope_config_view);
    boot_yield();
    lv_obj_add_event_cb(tile_dope_config_view, dope_config_view_rotation_event_callback, LV_EVENT_SIZE_CHANGED, NULL);

    // The resolver, left of the level in a row of three (ADR-027): the target card nearest the level, then the rifles,
    // then the weather; only in a build with the resolver. Sideways swipes only: up and down scroll each tile's list.
    // Column 0 stays the unit's own screens, so the weather's only way is back right
    if (resolver_present()) {
        lv_obj_t * tile_resolver_view = lv_tileview_add_tile(main_tileview, MAIN_TILEVIEW_LEVEL_COL - 1,
                                                               MAIN_TILEVIEW_LEVEL_ROW, LV_DIR_HOR);
        lv_obj_set_user_data(tile_resolver_view, enable_resolver_view);
        create_resolver_view(tile_resolver_view);
        boot_yield();
        lv_obj_add_event_cb(tile_resolver_view, resolver_view_rotation_event_callback, LV_EVENT_SIZE_CHANGED, NULL);

        lv_obj_t * tile_resolver_rifles_view = lv_tileview_add_tile(main_tileview, MAIN_TILEVIEW_LEVEL_COL - 2,
                                                                      MAIN_TILEVIEW_LEVEL_ROW, LV_DIR_HOR);
        lv_obj_set_user_data(tile_resolver_rifles_view, enable_resolver_rifles_view);
        create_resolver_rifles_view(tile_resolver_rifles_view);
        boot_yield();
        lv_obj_add_event_cb(tile_resolver_rifles_view, resolver_rifles_view_rotation_event_callback,
                            LV_EVENT_SIZE_CHANGED, NULL);

        lv_obj_t * tile_resolver_weather_view = lv_tileview_add_tile(main_tileview, MAIN_TILEVIEW_LEVEL_COL - 3,
                                                                       MAIN_TILEVIEW_LEVEL_ROW, LV_DIR_RIGHT);
        lv_obj_set_user_data(tile_resolver_weather_view, enable_resolver_weather_view);
        create_resolver_weather_view(tile_resolver_weather_view);
        boot_yield();
        lv_obj_add_event_cb(tile_resolver_weather_view, resolver_weather_view_rotation_event_callback,
                            LV_EVENT_SIZE_CHANGED, NULL);
    }

    // Acceleration analysis view (swiped right from configuration view)
    // lv_obj_t * tile_acceleration_analysis_view = lv_tileview_add_tile(main_tileview, 4, 1, LV_DIR_HOR);
    // lv_obj_set_user_data(tile_acceleration_analysis_view, enable_acceleration_analysis_view);
    // create_acceleration_analysis_view(tile_acceleration_analysis_view);


    // Point of aim view
    // lv_obj_t * tile_point_of_aim_view = lv_tileview_add_tile(main_tileview, 5, 1, LV_DIR_HOR);
    // lv_obj_set_user_data(tile_point_of_aim_view, enable_point_of_aim_view);
    // create_point_of_aim_view(tile_point_of_aim_view);

#endif  // USE_BNO085

    // // OpenTrickler remote controller view
    // lv_obj_t * tile_opentrickler_controller_view = lv_tileview_add_tile(main_tileview, 6, 1, LV_DIR_HOR);
    // lv_obj_set_user_data(tile_opentrickler_controller_view, enable_opentrickler_remote_controller_mode);
    // create_opentrickler_remote_controller_view(tile_opentrickler_controller_view);

    // Tiles at column 0 are reserved for control purposes

    // 0, 1 for OTA mode
    tile_ota_mode_view = lv_tileview_add_tile(main_tileview, 0, 1, LV_DIR_NONE);  // The tile can only be entered automatically
    lv_obj_set_user_data(tile_ota_mode_view, enter_ota_mode);  // Use enter and exit code to activate and deactivate the low power mode
    create_ota_mode_view(tile_ota_mode_view);
    boot_yield();

    // Sensor calibration view
    tile_sensor_calibration_view = lv_tileview_add_tile(main_tileview, 0, 2, LV_DIR_BOTTOM);
    lv_obj_set_user_data(tile_sensor_calibration_view, enter_sensor_calibration_mode);  // No need for callback
    create_sensor_calibration_view(tile_sensor_calibration_view);
    boot_yield();

    // The compass's calibration by the user (ADR-025): entered from Settings, Compass; left by its own buttons
    tile_compass_calibration_view = lv_tileview_add_tile(main_tileview, 0, 0, LV_DIR_NONE);
    lv_obj_set_user_data(tile_compass_calibration_view, enter_compass_calibration_mode);
    create_compass_calibration_view(tile_compass_calibration_view);
    boot_yield();

    // Configuration view (Swiped right from digital level view). Every setting it shows is read at start-up, so it
    // does not depend on the other views being created first. The last column: the only swipe is back to the level
    lv_obj_t * tile_config_view = lv_tileview_add_tile(main_tileview, MAIN_TILEVIEW_LEVEL_COL + 1,
                                                       MAIN_TILEVIEW_LEVEL_ROW, LV_DIR_LEFT);
    create_config_view(tile_config_view);
    boot_yield();

    // Built: the boot screen fades out while the UI is laid out, the first time, as the tile is set (ADR-032)
    boot_screen_fade_out();

    // Switch to the default view
#if USE_BNO085
    default_tile = tile_digital_level_view;
    // default_tile = tile_sensor_calibration_view;
#else
    default_tile = tile_config_view;
#endif  // USE_BNO085

    lv_tileview_set_tile(main_tileview, default_tile, LV_ANIM_OFF);
    lv_obj_send_event(main_tileview, LV_EVENT_VALUE_CHANGED, (void *) main_tileview);

    lv_obj_add_event_cb(main_tileview, main_tile_view_rotation_event_callback, LV_EVENT_SIZE_CHANGED, NULL);

    lv_display_remove_event_cb_with_user_data(display, build_settle_labels_cb, NULL);
}
