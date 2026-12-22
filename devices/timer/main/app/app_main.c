/*
 * The shot timer (ADR-036) on the M5Stack StopWatch: the console, the settings, the board (its power manager and
 * expander), the screen, the sound, the buttons, Wi-Fi, the remote control. Start-up order and wiring only; each part
 * lives in its own role's folder (ADR-012). Nothing here waits on a part that may be missing: without a screen, a touch
 * or a codec the timer starts all the same, and says what it lacks in its log and to the remote control's `state`.
 */
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "firmware_check.h"
#include "her_view.h"
#include "ota_update.h"
#include "nvs_flash.h"
#include "tm_audio.h"
#include "tm_board.h"
#include "tm_display.h"
#include "tm_face.h"
#include "tm_log.h"
#include "tm_network.h"
#include "tm_platform.h"
#include "tm_remote.h"
#include "tm_settings.h"

static const char *TAG = "timer";

/* The LVGL task's stack: a screen is built whole in it, and a copy of the screen (snap) is drawn in it */
#define FADE_STEPS      12
#define FADE_STEP_MS    40
#define LVGL_TASK_STACK (16 * 1024)

/* The panel is lit once its first frame is drawn: before that its memory shows noise */

/* The timer's face, which takes the buttons and listens; the check of the board is behind `check` */
static void ui_start(void *unused) {
    (void)unused;
    tm_face_show(true);
    ESP_LOGI(TAG, "screen built");
}

static void button_log_cb(tm_button_id_t button, bool pressed, int64_t at_us, void *ctx) {
    (void)ctx;
    ESP_LOGI(TAG, "button %s %s at %lld us", button == TM_BUTTON_ID_YELLOW ? "yellow" : "blue",
             pressed ? "down" : "up", (long long)at_us);
}

void app_main(void) {
    /* the console on the USB-C port, buffered, so a pause of the PC's never drops the log or a reply (as the unit's) */
    usb_serial_jtag_driver_config_t console = {.tx_buffer_size = 4096, .rx_buffer_size = 1024};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&console));
    usb_serial_jtag_vfs_use_driver();

    esp_chip_info_t chip;
    esp_chip_info(&chip);
    ESP_LOGI(TAG, "version %s, ESP32-S3 v%d.%d, PSRAM %u KB, started by %d", esp_app_get_description()->version,
             chip.revision / 100, chip.revision % 100, (unsigned)(esp_psram_get_size() / 1024), esp_reset_reason());

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    tm_log_start();
    firmware_check_init();          /* how this firmware was booted: one installed over the air proves itself (ADR-029) */

    /* the remote control first, so a timer whose screen or sound fails can still be asked what failed */
    tm_remote_start();

    if (tm_board_start() == ESP_OK) {
        bool screen = tm_display_start(LVGL_TASK_STACK) == ESP_OK;
        tm_audio_start();                       /* before the face, which listens from its first frame */
        tm_settings_load();
        if (screen) {
            her_pack_start(tm_settings()->skin);    /* reads flash: here, on this task's internal stack */
        }
        if (screen) {
            lvgl_port_lock(0);
            lv_async_call(ui_start, NULL);
            lvgl_port_unlock();
            vTaskDelay(pdMS_TO_TICKS(150));
            for (int i = 1; i <= FADE_STEPS; i++) {     /* the light comes up, as the unit's */
                lvgl_port_lock(0);
                tm_platform_brightness((uint8_t)(tm_settings()->brightness * i / FADE_STEPS));
                lvgl_port_unlock();
                vTaskDelay(pdMS_TO_TICKS(FADE_STEP_MS));
            }
        } else {
            tm_board_buttons_start(button_log_cb, NULL);    /* no face to take them: the log shows them */
        }
    }
    /* the network last, its internal memory taken after the screen's and the sound's; then the remote control over it */
    if (tm_network_start() == ESP_OK) {
        tm_remote_start_wifi();
        ota_update_start();
    } else {
        ESP_LOGE(TAG, "Wi-Fi did not start");
    }
    firmware_check_start();
    ESP_LOGI(TAG, "started");
}
