#include "st_sd.h"

#include "bsp/m5stack_tab5.h"
#include "driver/gpio.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "card";

#define TRIES 3
#define BETWEEN_MS 100
#define PINS_LDO 4                      /* the card's pins' supply, as the board support has it */

static void clocks(int n) {
    for (int i = 0; i < n; i++) {
        esp_rom_delay_us(2);
        gpio_set_level(BSP_SD_CLK, 1);
        esp_rom_delay_us(2);
        gpio_set_level(BSP_SD_CLK, 0);
    }
}

/* A restart in the middle of a read leaves the card sending, one data line held low, and the driver waits a second for
 * that line before every command: the card is told to stop and be idle (CMD0) by hand, before the driver has it */
static void card_to_idle(void) {
    static const uint8_t CMD0[] = {0x40, 0, 0, 0, 0, 0x95};
    esp_ldo_channel_handle_t supply;
    const esp_ldo_channel_config_t ldo = {.chan_id = PINS_LDO, .voltage_mv = 3300, .flags.adjustable = true};
    if (esp_ldo_acquire_channel(&ldo, &supply) != ESP_OK) {
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(2));
    const gpio_config_t out = {.pin_bit_mask = 1ULL << BSP_SD_CLK | 1ULL << BSP_SD_CMD, .mode = GPIO_MODE_OUTPUT};
    const gpio_config_t in = {.pin_bit_mask = 1ULL << BSP_SD_D0, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    gpio_set_level(BSP_SD_CLK, 0);
    gpio_set_level(BSP_SD_CMD, 1);
    gpio_config(&out);
    gpio_config(&in);
    esp_rom_delay_us(50);
    const bool sending = gpio_get_level(BSP_SD_D0) == 0;
    clocks(80);
    for (int i = 0; i < 48; i++) {
        gpio_set_level(BSP_SD_CMD, CMD0[i / 8] >> (7 - i % 8) & 1);
        clocks(1);
    }
    gpio_set_level(BSP_SD_CMD, 1);
    clocks(16);
    if (sending) {
        ESP_LOGW(TAG, "left sending by the restart: %s", gpio_get_level(BSP_SD_D0) ? "stopped" : "still sending");
    }
    gpio_reset_pin(BSP_SD_CLK);
    gpio_reset_pin(BSP_SD_CMD);
    gpio_reset_pin(BSP_SD_D0);
    esp_ldo_release_channel(supply);
}

esp_err_t st_sd_start(void) {
    esp_err_t err = ESP_FAIL;
    for (int i = 0; i < TRIES && err != ESP_OK; i++) {
        if (i) {
            bsp_sdcard_unmount();       /* the last try's supply, still held: with it no other can start */
            vTaskDelay(pdMS_TO_TICKS(BETWEEN_MS));
        }
        const int64_t t0 = esp_timer_get_time();
        card_to_idle();
        err = bsp_sdcard_mount();
        ESP_LOGI(TAG, "try %d: %s, %lld ms", i + 1, esp_err_to_name(err), (esp_timer_get_time() - t0) / 1000);
    }
    return err;
}
