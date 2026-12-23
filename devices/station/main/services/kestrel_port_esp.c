/*
 * The station's side of the Kestrel service (components/kestrel_service, kestrel_port.h) and of the Bluetooth host: its controller is
 * the C6's, reached through ESP-Hosted, brought up before NimBLE starts and let go after it stops.
 */
#include "kestrel_port.h"

#include "bt_host_port.h"

#include "esp_heap_caps.h"
#include "esp_hosted_bt_host_stack.h"
#include "esp_log.h"
#include "st_c6.h"
#include "st_platform.h"

static const char *TAG = "kestrel_port";

int kestrel_port_battery_percent(void) {
    return st_platform_battery();
}

void kestrel_port_activity(void) {
    /* its screens ask how the service stands (ui/st_busy.c) */
}

int kestrel_port_stack(void) {
    return 12288;                               /* a rifle's file is written on it (st_rifles_keep) */
}

const char *kestrel_port_radio_blocked(void) {
    return st_c6_up() ? NULL : "The station's radio has not started";
}

void kestrel_port_checkpoint(const char *where) {
    ESP_LOGI(TAG, "%s: free internal %u (largest %u), PSRAM %u", where,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

esp_err_t bt_host_port_up(void) {
    esp_hosted_bt_host_stack_cfg_t cfg = ESP_HOSTED_BT_HOST_STACK_CONFIG_DEFAULT();
    esp_err_t err = esp_hosted_bt_host_stack_setup(&cfg);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "the C6's Bluetooth did not start: %s", esp_err_to_name(err));
    }
    return err;
}

void bt_host_port_down(void) {
    esp_hosted_bt_host_stack_teardown();
}
