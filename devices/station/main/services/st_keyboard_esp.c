/*
 * The Tab5 Keyboard (M5Stack A164) on Ext.Port1 (ADR-035): its own I2C bus (SDA GPIO 0, SCL GPIO 1), its controller
 * at 0x6D, its interrupt on GPIO 50 (low while events wait). The protocol is M5Stack's (the keyboard's firmware,
 * MIT): Normal mode gives each press and release as one byte, row and column; the station repeats a held key itself
 * and keeps the key map. Its two lights are the station's: power on one, the radios on the other.
 */
#include "st_keyboard.h"

#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "st_kestrel.h"
#include "st_platform.h"

static const char *TAG = "st_keyboard";

#define KB_SDA GPIO_NUM_0
#define KB_SCL GPIO_NUM_1
#define KB_INT GPIO_NUM_50
#define KB_ADDR 0x6D
#define KB_HZ 100000
#define KB_I2C_MS 20

#define REG_INT_CFG 0x00            /* bit 0: an interrupt for Normal mode's events */
#define REG_INT_STAT 0x01           /* 0 written: cleared, the interrupt let go */
#define REG_EVENTS 0x02             /* how many events wait; 0 written: none, the queue emptied */
#define REG_MODE 0x10               /* 0 Normal, 1 HID, 2 Character; then 0x11, the lights: 0 the keyboard's, 1 ours */
#define REG_EVENT 0x20              /* one event a read: bit 7 pressed, bits 6-4 the row, 3-0 the column; 0xFF none */
#define REG_LIGHTS 0x60             /* each light B, G, R and a spare byte: 0x60 the first, 0x64 the second */
#define REG_VERSION 0xFE

#define ROWS 5
#define COLS 14
#define STUCK_MS 10000              /* a key held this long (none needs it): water across the matrix, or a key stuck */
#define BURST 20                    /* more presses than this in a second: no thumb types that fast */
#define CHECK_MS 1000               /* whether it answers, and still in our mode (a keyboard plugged in again is not) */
#define TICK_MS 50
#define LIGHT_LEVEL 20              /* the keyboard's own: visible in the day, not glaring at night */

/* The keys as the keyboard's firmware lays them out (its key_value_map), the second layer while Sym or Aa is held.
 * 0 is a key that types nothing itself: Sym, Aa, Ctrl, Alt. */
enum { MOD = 0 };
static const uint32_t KEYS[2][ROWS][COLS] = {
    {
        {LV_KEY_ESC, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '+', LV_KEY_DEL},
        {'`', '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '[', ']', '\\'},
        {LV_KEY_NEXT, 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', ';', '\'', LV_KEY_BACKSPACE},
        {MOD, MOD, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', LV_KEY_UP, '_', LV_KEY_ENTER},
        {MOD, MOD, 'z', 'x', 'c', 'v', 'b', 'n', 'm', '.', LV_KEY_LEFT, LV_KEY_DOWN, LV_KEY_RIGHT, ' '},
    },
    {
        {LV_KEY_ESC, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '+', LV_KEY_DEL},
        {'~', '?', '@', '#', '$', '%', '^', '&', '/', '<', '>', '{', '}', '|'},
        {LV_KEY_NEXT, 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', ':', '"', LV_KEY_BACKSPACE},
        {MOD, MOD, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', LV_KEY_UP, '=', LV_KEY_ENTER},
        {MOD, MOD, 'Z', 'X', 'C', 'V', 'B', 'N', 'M', ',', LV_KEY_LEFT, LV_KEY_DOWN, LV_KEY_RIGHT, ' '},
    },
};
#define IS_SHIFT(r, c) ((r) == 3 && (c) <= 1)       /* Sym, Aa */

static i2c_master_dev_handle_t s_dev;
static QueueHandle_t s_keys;
static TaskHandle_t s_task;
static volatile bool s_answers;     /* it answers and is in our mode */
static volatile bool s_stopped;     /* not read: a key held too long or presses too fast, until all are let go */
static int s_version = -1;
static uint32_t s_events;
static uint8_t s_last = 0xFF;       /* the last event, as read */
static uint32_t s_last_key;         /* the last key handed on */

/* ---- the bus -------------------------------------------------------------------------------------------------- */

static bool kb_write(const uint8_t *data, size_t n) {
    return s_dev && i2c_master_transmit(s_dev, data, n, KB_I2C_MS) == ESP_OK;
}

static bool kb_read(uint8_t reg, uint8_t *out, size_t n) {
    return s_dev && i2c_master_transmit_receive(s_dev, &reg, 1, out, n, KB_I2C_MS) == ESP_OK;
}

static void IRAM_ATTR int_isr(void *arg) {
    (void)arg;
    BaseType_t woke = pdFALSE;
    vTaskNotifyGiveFromISR(s_task, &woke);
    portYIELD_FROM_ISR(woke);
}

/* Normal mode, the lights ours, its interrupt on and cleared, its queue emptied (the keys pressed before the station
 * read it are not taken), the lights' level: none of it survives the keyboard losing power */
static bool kb_setup(void) {
    uint8_t version;
    const uint8_t mode[] = {REG_MODE, 0, 1};
    const uint8_t sys[] = {REG_INT_CFG, 0x01, 0, 0, LIGHT_LEVEL};     /* 0x00 to 0x03, the last the lights' level */
    if (!kb_read(REG_VERSION, &version, 1) || !kb_write(mode, sizeof mode) || !kb_write(sys, sizeof sys)) {
        return false;
    }
    s_version = version;
    return true;
}

/* Still answering, and still in our mode */
static bool kb_check(void) {
    uint8_t m[2];
    return kb_read(REG_MODE, m, 2) && m[0] == 0 && m[1] == 1;
}

/* ---- the keys ------------------------------------------------------------------------------------------------- */

static bool s_held[ROWS][COLS];
static int64_t s_held_at[ROWS][COLS];
static int s_repeat_r = -1, s_repeat_c;
static int64_t s_repeat_next;
static int64_t s_burst_at;
static int s_burst;

static int held_count(void) {
    int n = 0;
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            n += s_held[r][c];
        }
    }
    return n;
}

static bool shifted(void) {
    return s_held[3][0] || s_held[3][1];
}

static void send(uint32_t key, uint32_t held) {
    if (key != MOD && !s_stopped) {
        s_last_key = key;
        key |= held;
        xQueueSend(s_keys, &key, 0);
    }
}

static bool repeats(uint32_t key) {
    return key == LV_KEY_UP || key == LV_KEY_DOWN || key == LV_KEY_LEFT || key == LV_KEY_RIGHT || key == '+' ||
           key == '-' || key == LV_KEY_BACKSPACE || key == LV_KEY_DEL;
}

static void stop(const char *why) {
    if (!s_stopped) {
        s_stopped = true;
        s_repeat_r = -1;
        xQueueReset(s_keys);
        ESP_LOGW(TAG, "not read until every key is let go: %s", why);
    }
}

static void event(uint8_t e, int64_t now) {
    bool pressed = e & 0x80;
    int r = (e >> 4) & 0x07, c = e & 0x0F;
    if (r >= ROWS || c >= COLS) {
        return;
    }
    s_events++;
    s_last = e;
    s_held[r][c] = pressed;
    s_held_at[r][c] = now;
    if (!pressed) {
        if (r == s_repeat_r && c == s_repeat_c) {
            s_repeat_r = -1;
        }
        return;
    }
    if (now - s_burst_at > 1000000) {
        s_burst_at = now;
        s_burst = 0;
    }
    if (++s_burst > BURST) {
        stop("presses faster than a thumb");
        return;
    }
    uint32_t key = KEYS[shifted()][r][c];
    send(key, 0);
    if (repeats(key)) {
        s_repeat_r = r;
        s_repeat_c = c;
        s_repeat_next = now + ST_KEY_REPEAT_AFTER_MS * 1000;
    }
}

static void keys_tick(int64_t now) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (s_held[r][c] && !IS_SHIFT(r, c) && now - s_held_at[r][c] > STUCK_MS * 1000LL) {
                stop("a key held 10 s");
            }
        }
    }
    if (s_stopped && held_count() == 0 && now - s_burst_at > 2000000) {
        s_stopped = false;
        ESP_LOGI(TAG, "read again: every key let go");
    }
    if (s_repeat_r >= 0 && now >= s_repeat_next) {
        send(KEYS[shifted()][s_repeat_r][s_repeat_c], ST_KEY_HELD);
        s_repeat_next = now + ST_KEY_REPEAT_MS * 1000;
    }
}

static void drain(int64_t now) {
    uint8_t n = 0;
    if (!kb_read(REG_EVENTS, &n, 1)) {
        return;
    }
    for (int i = 0; i < n; i++) {
        uint8_t e;
        if (!kb_read(REG_EVENT, &e, 1) || e == 0xFF) {
            break;
        }
        event(e, now);
    }
    const uint8_t clear[] = {REG_INT_STAT, 0};
    kb_write(clear, sizeof clear);
}

/* ---- the lights ----------------------------------------------------------------------------------------------- */

#define RGB(r, g, b) (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (b))
#define GREEN RGB(0, 255, 0)
#define RED RGB(255, 0, 0)
#define BLUE RGB(0, 0, 255)
#define CYAN RGB(0, 200, 255)

static bool blink(int64_t now, int period_ms) {
    return (now / 1000 / (period_ms / 2)) % 2 == 0;
}

static atomic_uint_fast32_t s_theme;        /* the skin's colour */

void st_platform_keyboard_light(uint32_t rgb) {
    atomic_store(&s_theme, rgb);
}

/* Power: green while charging; a slow red blink when the battery runs low, fast when nearly empty; else the skin's
 * colour, dark while the screen is */
static uint32_t power_light(int64_t now) {
    const uint32_t quiet = (uint32_t)atomic_load(&s_theme);
    st_power_t p = st_platform_power();
    if (!p.known) {
        return quiet;
    }
    if (p.charging) {
        return GREEN;
    }
    if (p.current_ma < 0 && p.percent <= 5) {
        return blink(now, 250) ? RED : 0;
    }
    if (p.current_ma < 0 && p.percent <= 15) {
        return blink(now, 1000) ? RED : 0;
    }
    return quiet;
}

/* The radios: blue blinking while Bluetooth works (a search, a read, waiting for Kestrel LiNK); cyan while Wi-Fi is
 * connected, blinking while it connects or is being set up; off when neither */
static uint32_t radio_light(int64_t now) {
    st_kestrel_status_t k;
    st_kestrel_status(&k);
    if (k.state == ST_K_SEARCHING || k.state == ST_K_READING || k.state == ST_K_RECEIVING) {
        return blink(now, 500) ? BLUE : 0;
    }
    st_wifi_t w = st_platform_wifi();
    if (strcmp(w.state, "connected") == 0) {
        return CYAN;
    }
    if (strcmp(w.state, "connecting") == 0 || strcmp(w.state, "setting up") == 0) {
        return blink(now, 2000) ? CYAN : 0;
    }
    return 0;
}

static uint32_t s_shown[2] = {0xFFFFFFFF, 0xFFFFFFFF};

static void lights(int64_t now, bool again) {
    uint32_t want[2] = {power_light(now), radio_light(now)};
    if (!again && want[0] == s_shown[0] && want[1] == s_shown[1]) {
        return;
    }
    uint8_t out[9] = {REG_LIGHTS};
    for (int i = 0; i < 2; i++) {
        out[1 + 4 * i] = want[i] & 0xFF;
        out[2 + 4 * i] = (want[i] >> 8) & 0xFF;
        out[3 + 4 * i] = (want[i] >> 16) & 0xFF;
    }
    if (kb_write(out, sizeof out)) {
        s_shown[0] = want[0];
        s_shown[1] = want[1];
    }
}

/* ---- the task ------------------------------------------------------------------------------------------------- */

static void kb_task(void *arg) {
    (void)arg;
    int64_t checked = 0;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TICK_MS));
        int64_t now = esp_timer_get_time();
        if (now - checked >= CHECK_MS * 1000LL || !s_answers) {
            checked = now;
            bool was = s_answers;
            s_answers = (was && kb_check()) || kb_setup();   /* found again: set up afresh, its queue emptied */
            if (s_answers != was) {
                if (s_answers) {
                    ESP_LOGI(TAG, "keyboard answers, firmware %d", s_version);
                } else {
                    ESP_LOGW(TAG, "keyboard not answering");
                }
                memset(s_held, 0, sizeof s_held);
                s_repeat_r = -1;
                lights(now, true);
            }
            if (!s_answers) {
                vTaskDelay(pdMS_TO_TICKS(CHECK_MS));
                continue;
            }
        }
        if (gpio_get_level(KB_INT) == 0) {
            drain(now);
        }
        keys_tick(now);
        lights(now, false);
    }
}

void st_keyboard_start(void) {
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = -1,
        .sda_io_num = KB_SDA,
        .scl_io_num = KB_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    i2c_device_config_t dev_cfg = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = KB_ADDR,
                                   .scl_speed_hz = KB_HZ};
    if (i2c_new_master_bus(&bus_cfg, &bus) != ESP_OK || i2c_master_bus_add_device(bus, &dev_cfg, &s_dev) != ESP_OK) {
        ESP_LOGE(TAG, "no bus for the keyboard");
        return;
    }
    s_keys = xQueueCreate(32, sizeof(uint32_t));
    xTaskCreate(kb_task, "keyboard", 3072, NULL, 5, &s_task);
    gpio_config_t io = {.pin_bit_mask = 1ULL << KB_INT, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE,
                        .intr_type = GPIO_INTR_NEGEDGE};
    gpio_config(&io);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(KB_INT, int_isr, NULL);
}

void st_keyboard_status(char *out, size_t len) {
    snprintf(out, len,
             "answers=%d firmware=%d stopped=%d events=%" PRIu32 " held=%d last=%d,%d,%s key=%" PRIu32
             " lights=%06" PRIX32 ",%06" PRIX32,
             s_answers, s_version, s_stopped, s_events, held_count(), (s_last >> 4) & 7, s_last & 15,
             s_last & 0x80 ? "down" : "up", s_last_key, s_shown[0], s_shown[1]);
}

bool st_platform_keyboard(void) {
    return s_answers && !s_stopped;
}

bool st_platform_key(uint32_t *key) {
    return s_keys && xQueueReceive(s_keys, key, 0) == pdTRUE;
}
