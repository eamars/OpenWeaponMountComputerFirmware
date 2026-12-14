#include "pmic_axp2101.h"
#include "power_page.h"

#include <math.h>
#include <stdio.h>

#include "ui_bridge.h"
#include "esp_log.h"
#include "esp_check.h"
#include "common.h"
#include "app_cfg.h"
#include "settings_ui.h"
#include "value_editor.h"
#include "display_shape.h"
#include "ota_mode.h"
#include "firmware_check.h"

#include "lvgl.h"
#include "app.h"
#include "ui_theme.h"

#define TAG "AXP2101"

static lv_obj_t * power_menu = NULL;

// FIXME: Make it generic (this is imported from ota_mode.c)
void on_reboot_button_pressed(lv_event_t * e);

void on_power_off_button_pressed(lv_event_t * e) {
    ESP_LOGI(TAG, "Shutting down");
    firmware_check_restart_asked();

    // The PMIC service's task does the shutdown; it is the only code that talks to the chip (ADR-005 step 3)
    ESP_ERROR_CHECK_WITHOUT_ABORT(pmic_request_power_off(PMIC_POWER_OFF_MENU));
}


/*
----------------------------------------------------
The power button's menu (ADR-008): a full screen over every view, as the settings' confirmations: what the
held button can do, each a large button, and Cancel. Portrait: stacked; landscape: side by side under the title
----------------------------------------------------
*/

#define POWER_MENU_GAP_PX UI_GAP_PX

static lv_obj_t * power_menu_title = NULL;
static lv_obj_t * reboot_button = NULL;
static lv_obj_t * power_off_button = NULL;
static lv_obj_t * power_cancel_button = NULL;


static void layout_power_menu(void) {
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, UI_ACTION_PX, UI_ACTION_PX,
                                            LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};

    // Three buttons side by side in landscape are 133 px wide: "Power off" fits at 24 px, not at 32
    bool portrait = lv_obj_get_height(power_menu) > lv_obj_get_width(power_menu);
    const lv_font_t * font = portrait ? &lv_font_montserrat_32 : &lv_font_montserrat_24;
    lv_obj_t * buttons[] = {reboot_button, power_off_button, power_cancel_button};
    for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
        lv_obj_set_style_text_font(lv_obj_get_child(buttons[i], 0), font, LV_PART_MAIN);
    }

    // Portrait: three actions fill the screen, so no title
    lv_obj_set_hidden(power_menu_title, portrait);
    if (portrait) {
        lv_obj_set_grid_dsc_array(power_menu, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(power_menu_title, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(reboot_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(power_off_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
        lv_obj_set_grid_cell(power_cancel_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 3, 1);
    }
    else {
        // Cancel on the left, as the settings' confirmations
        lv_obj_set_grid_dsc_array(power_menu, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(power_menu_title, LV_GRID_ALIGN_STRETCH, 0, 3, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(power_cancel_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(reboot_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(power_off_button, LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }
}


static void power_menu_size_changed_cb(lv_event_t * e) {
    layout_power_menu();
}


static void power_cancel_cb(lv_event_t * e) {
    power_menu_show(false);
}


static lv_obj_t * create_power_menu_button(const char * text, ui_look_t look, lv_event_cb_t cb) {
    lv_obj_t * button = ui_button_create(power_menu, look);
    lv_label_set_text(ui_label_create(button, &lv_font_montserrat_32), text);
    lv_obj_add_event_cb(button, cb, LV_EVENT_SHORT_CLICKED, NULL);
    return button;
}


void power_menu_show(bool show) {
    if (power_menu == NULL) {
        return;
    }
    if (show) {
        layout_power_menu();
        lv_obj_set_hidden(power_menu, false);
        lv_obj_move_foreground(power_menu);
    }
    else {
        lv_obj_set_hidden(power_menu, true);
    }
}


bool power_menu_shown(void) {
    return power_menu != NULL && !lv_obj_is_hidden(power_menu);
}


// On the screen, over the tiles (brought to the front when shown), so it covers whichever view is showing; the
// remote control's capture reads the screen
void create_power_menu_overlay(lv_obj_t * screen) {
    power_menu = lv_obj_create(screen);
    lv_obj_remove_style_all(power_menu);
    lv_obj_set_size(power_menu, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(power_menu, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(power_menu, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(power_menu, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(power_menu, POWER_MENU_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(power_menu, POWER_MENU_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(power_menu, false);
    lv_obj_set_clickable(power_menu, true);       // nothing behind it takes a tap
    lv_obj_add_event_cb(power_menu, power_menu_size_changed_cb, LV_EVENT_SIZE_CHANGED, NULL);

    power_menu_title = ui_label_create(power_menu, &lv_font_montserrat_24);
    lv_obj_set_style_text_align(power_menu_title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_text(power_menu_title, "Power");

    reboot_button = create_power_menu_button("Reboot", UI_LOOK_ACTION, on_reboot_button_pressed);
    power_off_button = create_power_menu_button("Power off", UI_LOOK_DANGER, on_power_off_button_pressed);
    power_cancel_button = create_power_menu_button("Cancel", UI_LOOK_NEUTRAL, power_cancel_cb);

    layout_power_menu();
    lv_obj_set_hidden(power_menu, true);
}


/*
----------------------------------------------------
Settings: the Power page (ADR-008: each change stored when made)
----------------------------------------------------
*/

static const char * const idle_timeout_names[] = {"Never", "1 min", "5 min", "10 min", "10 s"};
static const char * const sleep_timeout_names[] = {"Never", "1 h", "2 h", "5 h", "1 min"};
static const char * const vbus_current_limit_names[] = {"100 mA", "500 mA", "900 mA", "1000 mA", "1500 mA", "2000 mA"};
static const char * const battery_charge_current_names[] = {"100 mA", "200 mA", "300 mA", "400 mA", "500 mA",
                                                            "600 mA", "700 mA", "800 mA", "900 mA", "1000 mA"};
static const char * const battery_charge_voltage_names[] = {"4.0 V", "4.1 V", "4.2 V", "4.35 V", "4.4 V"};


static void save_power(void) {
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_pmic_config());
}


// The charge settings reach the chip at once, as Save did (ADR-005 B15)
static void save_charging(void) {
    esp_err_t ret = save_pmic_config();
    ESP_ERROR_CHECK_WITHOUT_ABORT(ret);
    if (ret == ESP_OK) {
        axp2101_request_apply_charge_settings(axp2101_dev);
    }
}


static int get_idle_timeout(void * ctx) {
    return power_management_config.idle_timeout;
}


static void set_idle_timeout(int index, void * ctx) {
    power_management_config.idle_timeout = (idle_timeout_t) index;
    save_power();
}


static int get_sleep_timeout(void * ctx) {
    return power_management_config.sleep_timeout;
}


static void set_sleep_timeout(int index, void * ctx) {
    power_management_config.sleep_timeout = (sleep_timeout_t) index;
    save_power();
}


static void power_status_text(char * buf, size_t size, void * ctx) {
    const axp2101_status_t * status = (const axp2101_status_t *) lv_subject_get_pointer(ui_pmic_status);
    if (status == NULL) {
        snprintf(buf, size, "Battery: no reading yet");
        return;
    }
    // The board temperature from TH1 (ADR-009); dashes when out of the thermistor table's range
    char board[16] = "--";
    if (!isnan(status->ts_temperature)) {
        snprintf(board, sizeof(board), "%.1f\xC2\xB0" "C", (double) status->ts_temperature);
    }
    snprintf(buf, size, "Battery %d%%, %d mV\nUSB %d mV\nSystem %d mV\nBoard %s", status->battery_percentage,
             status->vbatt_voltage_mv, status->vbus_voltage_mv, status->vsys_voltage_mv, board);
}


static void reset_power(void * ctx) {
    power_management_config.idle_timeout = default_power_management_config.idle_timeout;
    power_management_config.sleep_timeout = default_power_management_config.sleep_timeout;
    power_management_config.vbus_current_limit = default_power_management_config.vbus_current_limit;
    power_management_config.battery_charge_current = default_power_management_config.battery_charge_current;
    power_management_config.battery_charge_voltage = default_power_management_config.battery_charge_voltage;
    save_charging();
}


void pmic_settings_summary(char * buf, size_t size, void * ctx) {
    snprintf(buf, size, "Idle %s, sleep %s", idle_timeout_names[power_management_config.idle_timeout % 5],
             sleep_timeout_names[power_management_config.sleep_timeout % 5]);
}


static int get_vbus_limit(void * ctx) {
    return power_management_config.vbus_current_limit;
}


static void set_vbus_limit(int index, void * ctx) {
    power_management_config.vbus_current_limit = (pmic_vbus_current_limit_e) index;
    save_charging();
}


static int get_charge_current(void * ctx) {
    return power_management_config.battery_charge_current;
}


static void set_charge_current(int index, void * ctx) {
    power_management_config.battery_charge_current = (pmic_battery_charge_current_e) index;
    save_charging();
}


static int get_charge_voltage(void * ctx) {
    return power_management_config.battery_charge_voltage;
}


static void set_charge_voltage(int index, void * ctx) {
    power_management_config.battery_charge_voltage = (pmic_battery_charge_voltage_e) index;
    save_charging();
}


settings_page_t * create_power_settings_page(void) {
    settings_page_t * page = settings_page_create("Power");
    settings_row_status(page, power_status_text, NULL);
    settings_row_choice(page, "Idle timeout", idle_timeout_names, 5, get_idle_timeout, set_idle_timeout, NULL);
    settings_row_choice(page, "Sleep timeout", sleep_timeout_names, 5, get_sleep_timeout, set_sleep_timeout, NULL);
    settings_row_choice(page, "USB current limit", vbus_current_limit_names, 6, get_vbus_limit, set_vbus_limit, NULL);
    settings_row_careful(page, "USB limit %s? Too low, it may not charge; too high can overload a weak port.", "Change",
                         default_power_management_config.vbus_current_limit);
    settings_row_choice(page, "Charge current", battery_charge_current_names, 10, get_charge_current,
                        set_charge_current, NULL);
    settings_row_careful(page, "Charge at %s? More than the cell is made for can damage it.", "Change",
                         default_power_management_config.battery_charge_current);
    settings_row_choice(page, "Charge voltage", battery_charge_voltage_names, 5, get_charge_voltage,
                        set_charge_voltage, NULL);
    settings_row_careful(page, "Charge to %s? Only for a cell made for it: more can damage it.", "Change",
                         default_power_management_config.battery_charge_voltage);
    settings_row_reset(page, "Reset Power", "Reset the Power settings? The timeouts and charging go back to their "
                       "defaults.", reset_power, NULL);
    return page;
}

