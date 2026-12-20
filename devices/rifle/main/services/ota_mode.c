#include "ota_mode.h"

#include <stdio.h>
#include <string.h>

#include "low_power_mode.h"
#include "wifi.h"
#include "main_tileview.h"
#include "app_cfg.h"
#include "common.h"
#include "mem_diag.h"
#include "settings_ui.h"
#include "value_editor.h"
#include "display_shape.h"
#include "ota_port.h"

#include "esp_lvgl_port.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui_theme.h"
#include "firmware_check.h"

// The unit's update screens and its side of the update's engine (components/ota_update, ota_port.h)

#define TAG "OTAMode"

#define OTA_UI_LOCK_WAIT_MS 1000        // the OTA task waits this long for the screen to show a step or outcome
#define OTA_GAP_PX UI_GAP_PX
#define OTA_BAR_PX 24
#define OTA_SIDE_BUTTON_PX 150         // landscape: the buttons' column on the right
#define OTA_MIDDLE_GAP_PX 12

static lv_obj_t * progress_label;
static lv_obj_t * progress_bar;


static lv_obj_t * last_tile = NULL;  // last tile before entering the OTA mode
static lv_obj_t * ota_description_label;
static lv_obj_t * ota_prompt_view;
static lv_obj_t * ota_title_label;
static lv_obj_t * reboot_button;
static bool update_found = false;               // a newer firmware was found; set and read with the LVGL lock held

/*
----------------------------------------------------
The update's screens (ADR-008), in the settings' design: black, large buttons, wrapped text
- The offer: what the update is and its note, Install and Cancel, full screen over every view. Shown from the
  hub's "Update available" row, or at once for a critical update
- The OTA tile: what is happening, a large progress bar and the amount read, then the outcome and Restart
All with the LVGL lock held
----------------------------------------------------
*/

static lv_obj_t * offer_text = NULL;            // the offer's scrolling text area
static lv_obj_t * offer_title_label = NULL;
static lv_obj_t * offer_install_button = NULL;
static lv_obj_t * offer_cancel_button = NULL;
static lv_obj_t * ota_detail_label = NULL;


static bool is_portrait(lv_obj_t * obj) {
    return lv_obj_get_height(obj) > lv_obj_get_width(obj);
}


static void set_ota_prompt_view_visibility(bool is_visible) {
    if (is_visible) {
        lv_obj_set_hidden(ota_prompt_view, false);
        lv_obj_move_foreground(ota_prompt_view);
        lv_obj_scroll_to_y(offer_text, 0, LV_ANIM_OFF);
    } else {
        lv_obj_set_hidden(ota_prompt_view, true);
    }
}


// The manifest found (or a mock): the offer's text, the hub's row, and the offer at once when critical or asked for
void ota_port_offer(bool show) {
    // Waits for the lock however long: a busy screen must not lose the offer
    if (!lvgl_port_lock(0)) {
        return;
    }
    bool critical = ota_manifest.importance > OTA_IMPORTANCE_NORMAL;
    lv_label_set_text(offer_title_label, critical ? "Important update" : "Update available");
    lv_label_set_text_fmt(ota_description_label, "Firmware %s\n\n%s", ota_manifest.version, ota_manifest.note);
    update_found = true;        // the hub's row shows from its next refresh, the hub laid out again with it
    if (show) {
        set_ota_prompt_view_visibility(true);
    }
    lvgl_port_unlock();
}


// The OTA tile: the step under way, with the amount read when known
static void show_ota_step(const char * step) {
    lv_label_set_text(ota_title_label, step);
}


static void show_ota_progress(int read, int size) {
    if (size > 0) {
        lv_label_set_text_fmt(progress_label, "%d K of %d K", read / 1024, size / 1024);
        lv_bar_set_value(progress_bar, (int32_t) ((int64_t) read * 100 / size), LV_ANIM_OFF);
    }
    else {
        lv_label_set_text_fmt(progress_label, "%d K", read / 1024);    // the server sent no length
    }
}


static lv_obj_t * ota_view = NULL;
static void layout_ota_view(lv_obj_t * view);


// The end, either way: what happened and Restart. A failed update leaves the running firmware in place; the
// error's name goes on a line of its own, so it is not broken inside
static void show_ota_result(bool ok, const char * reason, esp_err_t err) {
    lv_label_set_text(ota_title_label, ok ? "Update installed" : "Update failed");
    lv_obj_set_style_text_color(ota_title_label, ok ? UI_COLOUR_ACCENT : UI_COLOUR_ALERT, LV_PART_MAIN);
    if (ok) {
        lv_label_set_text(ota_detail_label, "Restart to run it.");
        lv_bar_set_value(progress_bar, 100, LV_ANIM_OFF);
    }
    else {
        lv_label_set_text_fmt(ota_detail_label, "%s\n%s\nThe unit keeps its firmware.", reason, esp_err_to_name(err));
    }
    lv_obj_set_hidden(ota_detail_label, false);
    lv_obj_set_hidden(reboot_button, false);
    layout_ota_view(ota_view);
}


// From the OTA task: each update waits for the lock, so no step or outcome is lost on a busy screen
void ota_port_show(const char * step, int read, int size) {
    if (lvgl_port_lock(OTA_UI_LOCK_WAIT_MS)) {
        if (read >= 0) {
            show_ota_progress(read, size);
        }
        if (step != NULL) {
            show_ota_step(step);
        }
        lvgl_port_unlock();
    }
}


void ota_port_result(bool ok, const char * reason, esp_err_t err) {
    // The install is over: on its result's screen the unit idles and switches itself off as on any other
    prevent_idle_mode_enter(false);
    if (lvgl_port_lock(OTA_UI_LOCK_WAIT_MS)) {
        show_ota_result(ok, reason, err);
        lvgl_port_unlock();
    }
}


const char * ota_port_manifest_name(void) {
    return "manifest.json";
}


void ota_port_hold_awake(bool hold) {
    prevent_idle_for_firmware_check(hold);
}


void ota_port_checkpoint(const char * where) {
    mem_diag_log_checkpoint(where);
}


static void on_ota_cancel_button_pressed(lv_event_t *e) {
    ESP_LOGI(TAG, "Cancel OTA");
    set_ota_prompt_view_visibility(false);
}

static void on_ota_accept_button_pressed(lv_event_t * e) {
    ESP_LOGI(TAG, "Install pressed");
    set_ota_prompt_view_visibility(false);

    // Shift to OTA view
    last_tile = main_tileview_jump_to(tile_ota_mode_view);

    ota_update_install();
}

void on_reboot_button_pressed(lv_event_t * e) {
    ESP_LOGI(TAG, "Restarting");
    firmware_check_restart_asked();
    esp_restart();
}


static lv_obj_t * create_black_screen(lv_obj_t * parent) {
    lv_obj_t * screen = lv_obj_create(parent);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(screen, UI_COLOUR_BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(screen, DISPLAY_MARGIN_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_row(screen, OTA_GAP_PX, LV_PART_MAIN);
    lv_obj_set_style_pad_column(screen, OTA_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(screen, false);
    return screen;
}


static lv_obj_t * create_wrapped_label(lv_obj_t * parent, const lv_font_t * font) {
    lv_obj_t * label = ui_label_create(parent, font);
    lv_obj_set_width(label, lv_pct(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    return label;
}


// The OTA tile: the step and progress in the middle; Restart, once it ends, along the bottom in portrait and in a
// column on the right in landscape (the screen is too low for both); the middle takes the whole width until then
static void layout_ota_view(lv_obj_t * view) {
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), OTA_SIDE_BUTTON_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};

    lv_obj_t * middle = lv_obj_get_child(view, 0);
    bool done = !lv_obj_is_hidden(reboot_button);
    if (is_portrait(view)) {
        lv_obj_set_grid_dsc_array(view, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(middle, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
        lv_obj_set_grid_cell(reboot_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(view, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(middle, LV_GRID_ALIGN_STRETCH, 0, done ? 1 : 2, LV_GRID_ALIGN_CENTER, 0, 2);
        lv_obj_set_grid_cell(reboot_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }
}


static void ota_view_size_changed_cb(lv_event_t * e) {
    layout_ota_view(lv_event_get_target_obj(e));
}


void create_ota_mode_view(lv_obj_t * parent) {
    // On the UI's screen, built behind the boot screen (ADR-032), not the screen showing now
    create_ota_prompt_view(lv_obj_get_screen(parent));

    lv_obj_t * view = create_black_screen(parent);
    ota_view = view;
    lv_obj_add_event_cb(view, ota_view_size_changed_cb, LV_EVENT_SIZE_CHANGED, NULL);

    lv_obj_t * middle = lv_obj_create(view);
    lv_obj_remove_style_all(middle);
    lv_obj_set_height(middle, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(middle, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(middle, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(middle, OTA_MIDDLE_GAP_PX, LV_PART_MAIN);
    lv_obj_set_scrollable(middle, false);

    ota_title_label = create_wrapped_label(middle, &lv_font_montserrat_28);
    lv_obj_set_style_text_align(ota_title_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_color(ota_title_label, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_label_set_text(ota_title_label, "Update");

    progress_bar = lv_bar_create(middle);
    lv_obj_set_size(progress_bar, lv_pct(100), OTA_BAR_PX);
    lv_obj_set_style_radius(progress_bar, OTA_BAR_PX / 2, LV_PART_MAIN);
    lv_obj_set_style_radius(progress_bar, OTA_BAR_PX / 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(progress_bar, UI_COLOUR_TRACK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(progress_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(progress_bar, UI_COLOUR_ACCENT, LV_PART_INDICATOR);
    lv_bar_set_range(progress_bar, 0, 100);

    progress_label = create_wrapped_label(middle, &lv_font_montserrat_24);
    lv_obj_set_style_text_align(progress_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_text(progress_label, "");

    ota_detail_label = create_wrapped_label(middle, &lv_font_montserrat_20);
    lv_obj_set_style_text_align(ota_detail_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_hidden(ota_detail_label, true);

    // Restart, once the update ended either way
    reboot_button = ui_button_create(view, UI_LOOK_ACTION);
    lv_label_set_text(ui_label_create(reboot_button, &lv_font_montserrat_32), "Restart");
    lv_obj_add_event_cb(reboot_button, on_reboot_button_pressed, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_set_hidden(reboot_button, true);

    layout_ota_view(view);

    ota_update_start();
}

static volatile bool ota_mode_active = false;

bool ota_mode_is_active(void) {
    return ota_mode_active;
}

void enter_ota_mode(bool enable) {
    ESP_LOGI(TAG, "OTA Mode %s", enable ? "enabled" : "disabled");
    ota_mode_active = enable;

    if (enable) {
        prevent_idle_mode_enter(true);
    }
    else {
        prevent_idle_mode_enter(false);
    }
}


// The offer: its text scrolls in the space beside the buttons. Portrait: Install over Cancel under the text;
// landscape: Install over Cancel in a column on the right (the screen is too low for text over buttons)
static void layout_offer(void) {
    static const int32_t portrait_cols[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static const int32_t portrait_rows[] = {LV_GRID_FR(1), UI_ACTION_PX, UI_ACTION_PX,
                                            LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_cols[] = {LV_GRID_FR(1), OTA_SIDE_BUTTON_PX, LV_GRID_TEMPLATE_LAST};
    static const int32_t landscape_rows[] = {UI_ACTION_PX, UI_ACTION_PX, LV_GRID_TEMPLATE_LAST};

    if (is_portrait(ota_prompt_view)) {
        lv_obj_set_grid_dsc_array(ota_prompt_view, portrait_cols, portrait_rows);
        lv_obj_set_grid_cell(offer_text, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(offer_install_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
        lv_obj_set_grid_cell(offer_cancel_button, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 2, 1);
    }
    else {
        lv_obj_set_grid_dsc_array(ota_prompt_view, landscape_cols, landscape_rows);
        lv_obj_set_grid_cell(offer_text, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 2);
        lv_obj_set_grid_cell(offer_install_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
        lv_obj_set_grid_cell(offer_cancel_button, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    }
}


static void offer_size_changed_cb(lv_event_t * e) {
    layout_offer();
}


void create_ota_prompt_view(lv_obj_t * parent) {
    ota_prompt_view = create_black_screen(parent);
    lv_obj_set_clickable(ota_prompt_view, true);       // nothing behind it takes a tap
    lv_obj_add_event_cb(ota_prompt_view, offer_size_changed_cb, LV_EVENT_SIZE_CHANGED, NULL);

    // The title, the version and the release note; scrolls when the note is long
    offer_text = lv_obj_create(ota_prompt_view);
    lv_obj_remove_style_all(offer_text);
    lv_obj_set_flex_flow(offer_text, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(offer_text, 12, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(offer_text, 12, LV_PART_MAIN);
    lv_obj_set_scroll_dir(offer_text, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(offer_text, LV_SCROLLBAR_MODE_AUTO);      // as the settings' lists
    lv_obj_set_style_width(offer_text, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(offer_text, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(offer_text, UI_COLOUR_CAPTION, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(offer_text, LV_OPA_COVER, LV_PART_SCROLLBAR);

    offer_title_label = create_wrapped_label(offer_text, &lv_font_montserrat_28);
    lv_obj_set_style_text_color(offer_title_label, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_label_set_text(offer_title_label, "Update available");

    ota_description_label = create_wrapped_label(offer_text, &lv_font_montserrat_20);
    lv_label_set_text(ota_description_label, "");

    offer_install_button = ui_button_create(ota_prompt_view, UI_LOOK_ACTION);
    lv_label_set_text(ui_label_create(offer_install_button, &lv_font_montserrat_32), "Install");
    lv_obj_add_event_cb(offer_install_button, on_ota_accept_button_pressed, LV_EVENT_SHORT_CLICKED, NULL);

    offer_cancel_button = ui_button_create(ota_prompt_view, UI_LOOK_NEUTRAL);
    lv_label_set_text(ui_label_create(offer_cancel_button, &lv_font_montserrat_32), "Cancel");
    lv_obj_add_event_cb(offer_cancel_button, on_ota_cancel_button_pressed, LV_EVENT_SHORT_CLICKED, NULL);

    layout_offer();
    set_ota_prompt_view_visibility(false);
}


/*
----------------------------------------------------
Test hooks for the remote control: the offer and the OTA tile's states with mock data, without a server
----------------------------------------------------
*/

void ota_mode_test_mock(bool critical) {
    memset(&ota_manifest, 0, sizeof(ota_manifest));
    ota_manifest.manifest_version = 1;
    snprintf(ota_manifest.version, sizeof(ota_manifest.version), "v0.0.2");
    snprintf(ota_manifest.path, sizeof(ota_manifest.path), "/p1/mock/firmware.bin");
    snprintf(ota_manifest.note, sizeof(ota_manifest.note),
             "Mock update for checking the screens. Settings pages in the new design; the level's dope band "
             "goes round the card; the power button's menu. Installing it fails: there is no such server.");
    ota_manifest.host = "mock.invalid";
    ota_manifest.port = OTA_MANIFEST_PORT;
    ota_manifest.importance = critical ? OTA_IMPORTANCE_CRITICAL : OTA_IMPORTANCE_NORMAL;
    ota_manifest.initialized = true;
    ota_update_offer();
}


void ota_mode_test_offer(bool show) {
    set_ota_prompt_view_visibility(show);
}


// The offer's note scrolled to its end (a long note)
void ota_mode_test_offer_end(void) {
    lv_obj_update_layout(offer_text);
    lv_obj_scroll_to_y(offer_text, lv_obj_get_scroll_y(offer_text) + lv_obj_get_scroll_bottom(offer_text), LV_ANIM_OFF);
}


// The OTA tile in one state: "connecting", "downloading" (mock progress), "done" or "failed". Shows the tile
// without starting the update task (a tap on its Restart would restart the unit)
bool ota_mode_test_view(const char * state) {
    lv_obj_set_style_text_color(ota_title_label, UI_COLOUR_ACCENT, LV_PART_MAIN);
    lv_obj_set_hidden(ota_detail_label, true);
    lv_obj_set_hidden(reboot_button, true);
    layout_ota_view(ota_view);
    lv_label_set_text(progress_label, "");
    lv_bar_set_value(progress_bar, 0, LV_ANIM_OFF);
    if (strcmp(state, "connecting") == 0) {
        show_ota_step("Connecting");
    }
    else if (strcmp(state, "downloading") == 0) {
        show_ota_step("Downloading");
        show_ota_progress(1260 * 1024, 2372 * 1024);
    }
    else if (strcmp(state, "done") == 0) {
        show_ota_progress(2372 * 1024, 2372 * 1024);
        show_ota_result(true, NULL, ESP_OK);
    }
    else if (strcmp(state, "failed") == 0) {
        show_ota_progress(1260 * 1024, 2372 * 1024);
        show_ota_result(false, "The download stopped.", ESP_ERR_HTTP_EAGAIN);
    }
    else {
        return false;
    }
    return true;
}


static void open_update_prompt(void * ctx) {
    set_ota_prompt_view_visibility(true);
}


// Where the check stands, in the row's second line
static void check_text(char * buf, size_t size, void * ctx) {
    ota_status_t s;
    char version[32];
    ota_mode_get_status(&s, version, sizeof(version));
    if (s.check == OTA_CHECK_WIFI_OFF && !wifi_user_config.wifi_enable) {
        snprintf(buf, size, "Wi-Fi is off");
        return;
    }
    if (s.check == OTA_CHECK_NOT_SET_UP && !wifi_is_provisioned()) {
        snprintf(buf, size, "Wi-Fi not set up");
        return;
    }
    switch (s.state) {
    case OTA_STATUS_WAITING:
        // Wi-Fi switched off since the check was asked: nothing is being waited for
        snprintf(buf, size, "%s", s.check != OTA_CHECK_ASKED ? "" :
                 wifi_user_config.wifi_enable ? "Waiting for Wi-Fi..." : "Wi-Fi is off");
        break;
    case OTA_STATUS_CHECKING:
        snprintf(buf, size, "Checking... %d s", (int) ((esp_timer_get_time() - s.since_us) / 1000000));
        break;
    case OTA_STATUS_NONE:
        snprintf(buf, size, "Up to date");
        break;
    case OTA_STATUS_NO_ANSWER:
        snprintf(buf, size, "No answer: try again");
        break;
    case OTA_STATUS_OFFERED:
        snprintf(buf, size, "%s found", version);
        break;
    case OTA_STATUS_INSTALLING:
        snprintf(buf, size, "Installing");
        break;
    case OTA_STATUS_INSTALLED:
        snprintf(buf, size, "Installed: restart to run it");
        break;
    case OTA_STATUS_FAILED:
        snprintf(buf, size, "Update failed");
        break;
    }
}


static void check_tapped(void * ctx) {
    ota_status_t s;
    char version[32];
    ota_mode_get_status(&s, version, sizeof(version));
    if (s.state == OTA_STATUS_OFFERED) {
        set_ota_prompt_view_visibility(true);   // the version found: its offer
        return;
    }
    ota_mode_check_now();
}


void ota_mode_add_check_row(settings_page_t * page) {
    settings_row_action(page, LV_SYMBOL_REFRESH, "Check for update", check_text, NULL, check_tapped, NULL, NULL, false);
}


static bool update_row_shown(void) {
    return update_found;
}


// "Update available" in orange, shown once a newer firmware is found (ADR-008): the first row of Settings, and of
// Version and update (ADR-026). No version under it: in portrait the label takes two lines of the row (the offer
// shows the version)
lv_obj_t * create_settings_update_row(settings_page_t * page) {
    lv_obj_t * row = settings_row_action(page, LV_SYMBOL_DOWNLOAD, "Update available", NULL, NULL, open_update_prompt,
                                         NULL, NULL, false);
    settings_row_highlight(page);
    settings_row_shown_when(page, update_row_shown);
    return row;
}
