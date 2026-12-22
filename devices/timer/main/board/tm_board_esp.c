/*
 * The StopWatch's board: the internal bus, its power manager (M5PM1, 0x6E) and its expander (M5IOE1, 0x4F), the
 * buttons and the motor (ADR-036). The registers and the power-on order are M5Stack's (M5GFX's stopwatch_power_on,
 * M5Unified's M5PM1 and M5IOE1 classes); the expander's PYG1 routes the rear pins and the USB, and is never touched.
 */
#include "tm_board.h"

#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "tm_board";

#define CLOCK_ADDR          0x32        /* RX8130CE */
#define CLOCK_SEC           0x10        /* seconds to years, 7 registers, BCD */
#define CLOCK_FLAGS         0x1D        /* bit 1: it lost its power since this was cleared */
#define CLOCK_CONTROL       0x1E        /* bit 6: stopped */
#define PMIC_ADDR           0x6E
#define IOE_ADDR            0x4F
#define BUS_HZ              100000      /* both chips' rate, as M5Stack runs them */
#define BUS_WAIT_MS         50

/* The power manager's registers */
#define PM1_DEVICE_ID       0x00
#define PM1_PWR_CFG         0x06        /* bits: 0 charge, 1 DC-DC, 2 LDO, 3 boost, 4 LED */
#define PM1_HOLD            0x07        /* bit 5: the 3.3 V of the clock and the motion chip kept on while off */
#define PM1_HOLD_CLOCK      0x20
#define PM1_I2C_CFG         0x09
#define PM1_WDT_CNT         0x0A
#define PM1_SYS_CMD         0x0C
#define PM1_GPIO_MODE       0x10
#define PM1_GPIO_IN         0x12
#define PM1_GPIO_FUNC0      0x16
#define PM1_VBAT_L          0x22
#define PM1_VIN_L           0x24
#define PM1_BTN_STATUS      0x48        /* bit 0: the red button down now; bit 7: pressed since last read */
#define PM1_BTN_CFG         0x49
/* What the manager itself does with the red button. It keeps this through a restart, so it is set at every start:
 * a double press (two within 250 ms) still switches off, the one way out when the firmware has stopped; one press does
 * nothing while on (bit 0); the hold into download mode at its longest, 4 s, clear of the Power menu's 1 s */
#define PM1_BTN_SETTING     0x3F
#define PM1_BTN_CFG_2       0x4A        /* bit 0: the double press ignored */
#define PM1_PWR_ON_BITS     0x07        /* charge, DC-DC and LDO, as M5Stack's power-on */
#define PM1_LED_BIT         0x10        /* the green light, lit while high (its default) */
#define PM1_SHUTDOWN        0xA1
#define PM1_TIMER           0x38        /* seconds, 4 bytes */
#define PM1_TIMER_CFG       0x3C        /* bit 3: armed; bits 0 to 2: what it does, 3 is on */
#define PM1_TIMER_KEY       0x3D        /* 0xA5 starts it */
#define PM1_CHARGE_PIN      2           /* the charger's status on the manager's G2, low while charging */

/* The expander's registers: each a pair, PYG1 to PYG8 in the first, PYG9 to PYG14 in the second */
#define IOE_MODE_L          0x03        /* 1: output */
#define IOE_OUT_L           0x05
#define IOE_DRV_L           0x13        /* 1: open drain */
#define IOE_PWM1_DUTY_L     0x1B        /* 12 bits, bit 7 of the high byte enables */
#define IOE_I2C_CFG         0x23
#define IOE_PWM_FREQ_L      0x25
#define MOTOR_PWM_HZ        2000

#define BUTTON_POLL_MS      5
#define BUTTON_HOLD_MS      15

static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_pmic;
static i2c_master_dev_handle_t s_ioe;
static bool s_pmic_ok;
static bool s_ioe_ok;

/* ---- the bus -------------------------------------------------------------------------------------------------------- */

static esp_err_t reg_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value) {
    uint8_t buf[2] = {reg, value};
    return i2c_master_transmit(dev, buf, sizeof buf, BUS_WAIT_MS);
}

static esp_err_t reg_read(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *data, size_t len) {
    return i2c_master_transmit_receive(dev, &reg, 1, data, len, BUS_WAIT_MS);
}

static esp_err_t reg_bits(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t set, uint8_t clear) {
    uint8_t v = 0;
    esp_err_t err = reg_read(dev, reg, &v, 1);
    if (err != ESP_OK) {
        return err;         /* never write back a value that was not read: it would rewrite the other pins */
    }
    return reg_write(dev, reg, (uint8_t)((v & ~clear) | set));
}

static i2c_master_dev_handle_t add_device(uint8_t addr) {
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = BUS_HZ,
    };
    i2c_master_dev_handle_t dev = NULL;
    return i2c_master_bus_add_device(s_bus, &cfg, &dev) == ESP_OK ? dev : NULL;
}

i2c_master_bus_handle_t tm_board_i2c(void) {
    return s_bus;
}

void tm_board_i2c_scan(char *out, size_t size) {
    size_t n = 0;
    out[0] = '\0';
    for (uint8_t a = 0x08; a < 0x78 && n + 6 < size; a++) {
        if (i2c_master_probe(s_bus, a, 20) == ESP_OK) {
            n += snprintf(out + n, size - n, "%s0x%02X", n ? " " : "", a);
        }
    }
}

/* ---- the expander --------------------------------------------------------------------------------------------------- */

static uint8_t ioe_reg(uint8_t base, int pyg) {
    return (uint8_t)(base + ((pyg - 1) >= 8 ? 1 : 0));
}

static uint8_t ioe_bit(int pyg) {
    return (uint8_t)(1u << ((pyg - 1) % 8));
}

esp_err_t tm_board_ioe_write(int pyg, bool high) {
    if (!s_ioe_ok || pyg < 2 || pyg > 14) {     /* PYG1 routes the USB: never driven here */
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t bit = ioe_bit(pyg);
    esp_err_t err = reg_bits(s_ioe, ioe_reg(IOE_OUT_L, pyg), high ? bit : 0, high ? 0 : bit);
    if (err == ESP_OK) {
        err = reg_bits(s_ioe, ioe_reg(IOE_DRV_L, pyg), 0, bit);       /* push-pull */
    }
    if (err == ESP_OK) {
        err = reg_bits(s_ioe, ioe_reg(IOE_MODE_L, pyg), bit, 0);      /* an output, the level already set */
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "expander: pin %d: %s", pyg, esp_err_to_name(err));
    }
    return err;
}

/* The expander boots hundreds of milliseconds after the power manager: it is waited for, up to 500 ms */
static bool ioe_wait(void) {
    for (int i = 0; i < 50; i++) {
        if (i2c_master_probe(s_bus, IOE_ADDR, 20) == ESP_OK) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return false;
}

/* The panel's and the touch's supply, then both resets pulsed (M5Stack's order) */
static void ioe_power_on(void) {
    const uint8_t outs = ioe_bit(TM_IOE_AUDIO_POWER) | ioe_bit(TM_IOE_TOUCH_RESET) | ioe_bit(TM_IOE_PANEL_RESET) |
                         ioe_bit(TM_IOE_PANEL_POWER);
    const uint8_t on = ioe_bit(TM_IOE_TOUCH_RESET) | ioe_bit(TM_IOE_PANEL_RESET) | ioe_bit(TM_IOE_PANEL_POWER);
    const uint8_t resets = ioe_bit(TM_IOE_TOUCH_RESET) | ioe_bit(TM_IOE_PANEL_RESET);
    esp_err_t err = ESP_FAIL;
    for (int i = 0; i < 3 && err != ESP_OK; i++) {              /* the first transfer may only wake it */
        err = reg_write(s_ioe, IOE_I2C_CFG, 0x00);              /* no sleep between transfers */
    }
    int failed = 0;                     /* the first of the writes below that failed */
    failed = reg_bits(s_ioe, IOE_DRV_L, 0, outs) == ESP_OK || failed ? failed : 1;
    failed = reg_bits(s_ioe, IOE_MODE_L, outs, 0) == ESP_OK || failed ? failed : 2;
    failed = reg_bits(s_ioe, IOE_OUT_L, on, 0) == ESP_OK || failed ? failed : 3;                   /* the audio stays off until it is used */
    vTaskDelay(pdMS_TO_TICKS(10));
    failed = reg_bits(s_ioe, IOE_OUT_L, 0, resets) == ESP_OK || failed ? failed : 4;
    vTaskDelay(pdMS_TO_TICKS(8));
    failed = reg_bits(s_ioe, IOE_OUT_L, resets, 0) == ESP_OK || failed ? failed : 5;
    vTaskDelay(pdMS_TO_TICKS(20));                              /* it answers nothing for some ms after the resets */
    /* the amplifier an output, off */
    failed = tm_board_ioe_write(TM_IOE_AMPLIFIER, false) == ESP_OK || failed ? failed : 6;
    /* the motor: its PWM off, its pin an output */
    uint8_t duty[3] = {IOE_PWM1_DUTY_L, 0, 0};
    failed = i2c_master_transmit(s_ioe, duty, sizeof duty, BUS_WAIT_MS) == ESP_OK || failed ? failed : 7;
    uint8_t freq[3] = {IOE_PWM_FREQ_L, MOTOR_PWM_HZ & 0xFF, MOTOR_PWM_HZ >> 8};
    failed = i2c_master_transmit(s_ioe, freq, sizeof freq, BUS_WAIT_MS) == ESP_OK || failed ? failed : 8;
    failed = tm_board_ioe_write(TM_IOE_MOTOR, false) == ESP_OK || failed ? failed : 9;
    if (err != ESP_OK || failed) {
        ESP_LOGE(TAG, "expander: the power-on's write %d failed", failed);
    }
}

void tm_board_motor(int duty) {
    if (!s_ioe_ok) {
        return;
    }
    duty = duty < 0 ? 0 : duty > 100 ? 100 : duty;
    uint32_t d12 = (uint32_t)duty * 4095u / 100u;
    uint8_t on[3] = {IOE_PWM1_DUTY_L, (uint8_t)(d12 & 0xFF), (uint8_t)(((d12 >> 8) & 0x0F) | (duty ? 0x80 : 0))};
    i2c_master_transmit(s_ioe, on, sizeof on, BUS_WAIT_MS);
}

void tm_board_vibrate(uint32_t ms, int duty) {
    if (ms == 0 || duty <= 0) {
        tm_board_motor(0);
        return;
    }
    tm_board_motor(duty);
    vTaskDelay(pdMS_TO_TICKS(ms));
    tm_board_motor(0);
}

/* ---- the power manager ---------------------------------------------------------------------------------------------- */

static bool pmic_start(void) {
    uint8_t id[2] = {0};
    for (int i = 0; i < 3; i++) {       /* it may miss a transfer once after a bare start and stop on the bus */
        if (reg_read(s_pmic, PM1_DEVICE_ID, id, sizeof id) == ESP_OK) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    uint16_t dev = (uint16_t)(id[1] << 8 | id[0]);
    if (dev != 0x2050) {
        ESP_LOGE(TAG, "power manager: id 0x%04X, not the M5PM1's 0x2050", dev);
        return dev != 0;        /* an answer with another id: carry on and say so */
    }
    esp_err_t err = reg_write(s_pmic, PM1_I2C_CFG, 0x00);      /* no sleep between transfers */
    err |= reg_write(s_pmic, PM1_WDT_CNT, 0x00);                /* its watchdog off */
    err |= reg_bits(s_pmic, PM1_PWR_CFG, PM1_PWR_ON_BITS, PM1_LED_BIT);
    err |= reg_bits(s_pmic, PM1_GPIO_FUNC0, 0, 0x03 << (PM1_CHARGE_PIN * 2));   /* G2 a plain pin */
    err |= reg_bits(s_pmic, PM1_GPIO_MODE, 0, 1u << PM1_CHARGE_PIN);             /* an input */
    err |= reg_write(s_pmic, PM1_HOLD, PM1_HOLD_CLOCK);         /* some microamperes: a new day is told by the clock */
    err |= reg_write(s_pmic, PM1_BTN_CFG, PM1_BTN_SETTING);
    err |= reg_write(s_pmic, PM1_BTN_CFG_2, 0x00);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "power manager: a write failed in the power-on");
    }
    return true;
}

tm_board_power_t tm_board_power(void) {
    tm_board_power_t p = {.pmic = s_pmic_ok, .expander = s_ioe_ok};
    if (!s_pmic_ok) {
        return p;
    }
    uint8_t b[2];
    if (reg_read(s_pmic, PM1_VBAT_L, b, 2) == ESP_OK) {
        p.battery_mv = (uint16_t)(b[1] << 8 | b[0]);
    }
    if (reg_read(s_pmic, PM1_VIN_L, b, 2) == ESP_OK) {
        p.vin_mv = (uint16_t)(b[1] << 8 | b[0]);
    }
    uint8_t in = 0xFF;
    if (reg_read(s_pmic, PM1_GPIO_IN, &in, 1) == ESP_OK) {
        p.charging = (in & (1u << PM1_CHARGE_PIN)) == 0;
    }
    return p;
}

bool tm_board_power_button(bool *pressed) {
    uint8_t v = 0;
    if (!s_pmic_ok || reg_read(s_pmic, PM1_BTN_STATUS, &v, 1) != ESP_OK) {
        v = 0;
    }
    *pressed = v != 0;
    return (v & 0x01) != 0;
}

esp_err_t tm_board_led(bool on) {
    return s_pmic_ok ? reg_bits(s_pmic, PM1_PWR_CFG, on ? PM1_LED_BIT : 0, on ? 0 : PM1_LED_BIT) : ESP_ERR_INVALID_STATE;
}

static uint32_t bcd(uint8_t v, uint8_t mask) {
    v &= mask;
    return (uint32_t)(v >> 4) * 10 + (v & 0x0F);
}

bool tm_board_clock(uint32_t *seconds) {
    static i2c_master_dev_handle_t s_clock;
    if (!s_clock && s_bus) {
        s_clock = add_device(CLOCK_ADDR);
    }
    uint8_t flags, t[7];
    if (!s_clock || reg_read(s_clock, CLOCK_FLAGS, &flags, 1) != ESP_OK) {
        return false;
    }
    if (flags & 0x02) {                 /* its power was gone: started from 1 January 2000 */
        const uint8_t from[] = {CLOCK_SEC, 0x00, 0x00, 0x00, 0x40, 0x01, 0x01, 0x00};
        if (reg_write(s_clock, CLOCK_CONTROL, 0x40) != ESP_OK ||
            i2c_master_transmit(s_clock, from, sizeof from, BUS_WAIT_MS) != ESP_OK ||
            reg_write(s_clock, CLOCK_FLAGS, 0x00) != ESP_OK || reg_write(s_clock, CLOCK_CONTROL, 0x00) != ESP_OK) {
            return false;
        }
        ESP_LOGW(TAG, "the clock chip had lost its power: it counts from now");
    }
    if (reg_read(s_clock, CLOCK_SEC, t, sizeof t) != ESP_OK) {
        return false;
    }
    /* days since 1 March 2000, by years that begin in March, so the leap day is a year's last */
    uint32_t day = bcd(t[4], 0x3F), month = bcd(t[5], 0x1F), year = bcd(t[6], 0xFF);
    uint32_t m = (month + 9) % 12, y = year + 1 - (month < 3);      /* one more, so January 2000 is not under 0 */
    uint32_t days = y * 365 + y / 4 + (m * 306 + 5) / 10 + day - 1;
    *seconds = days * 86400 + bcd(t[2], 0x3F) * 3600 + bcd(t[1], 0x7F) * 60 + bcd(t[0], 0x7F);
    return true;
}

void tm_board_power_off_for(uint32_t seconds) {
    if (!s_pmic_ok) {
        return;
    }
    const uint8_t count[] = {PM1_TIMER, (uint8_t)seconds, (uint8_t)(seconds >> 8), (uint8_t)(seconds >> 16),
                             (uint8_t)(seconds >> 24)};
    if (i2c_master_transmit(s_pmic, count, sizeof count, BUS_WAIT_MS) == ESP_OK &&
        reg_write(s_pmic, PM1_TIMER_CFG, 0x08 | 0x03) == ESP_OK && reg_write(s_pmic, PM1_TIMER_KEY, 0xA5) == ESP_OK) {
        tm_board_power_off();
    }
}

void tm_board_power_off(void) {
    if (s_pmic_ok) {
        reg_write(s_pmic, PM1_SYS_CMD, PM1_SHUTDOWN);
    }
}

esp_err_t tm_board_reg_read(bool expander, uint8_t reg, uint8_t *value) {
    i2c_master_dev_handle_t dev = expander ? s_ioe : s_pmic;
    return dev ? reg_read(dev, reg, value, 1) : ESP_ERR_INVALID_STATE;
}

/* ---- the buttons ---------------------------------------------------------------------------------------------------- */

static tm_button_cb_t s_button_cb;
static void *s_button_ctx;
static esp_timer_handle_t s_button_timer;
static bool s_down[2];
static uint8_t s_held_ms[2];

static const int BUTTON_GPIO[2] = {TM_GPIO_YELLOW, TM_GPIO_BLUE};

/* An edge counts once the new level has held for BUTTON_HOLD_MS; its moment is its first sample, not the poll's */
static void button_poll_cb(void *arg) {
    (void)arg;
    static int64_t first_us[2];
    int64_t now = esp_timer_get_time();
    for (int i = 0; i < 2; i++) {
        bool down = gpio_get_level(BUTTON_GPIO[i]) == 0;
        if (down == s_down[i]) {
            s_held_ms[i] = 0;
            continue;
        }
        if (s_held_ms[i] == 0) {
            first_us[i] = now;
        }
        s_held_ms[i] += BUTTON_POLL_MS;
        if (s_held_ms[i] >= BUTTON_HOLD_MS) {
            s_down[i] = down;
            s_held_ms[i] = 0;
            if (s_button_cb) {
                s_button_cb((tm_button_id_t)i, down, first_us[i], s_button_ctx);
            }
        }
    }
}

esp_err_t tm_board_buttons_start(tm_button_cb_t cb, void *ctx) {
    s_button_cb = cb;
    s_button_ctx = ctx;
    if (s_button_timer) {
        return ESP_OK;
    }
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << TM_GPIO_YELLOW) | (1ULL << TM_GPIO_BLUE),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,      /* the board pulls them up */
    };
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK) {
        return err;
    }
    const esp_timer_create_args_t args = {.callback = button_poll_cb, .name = "tm_buttons"};
    err = esp_timer_create(&args, &s_button_timer);
    if (err == ESP_OK) {
        err = esp_timer_start_periodic(s_button_timer, BUTTON_POLL_MS * 1000);
    }
    return err;
}

bool tm_board_button_down(tm_button_id_t button) {
    return s_down[button & 1];
}

/* ---- start ---------------------------------------------------------------------------------------------------------- */

esp_err_t tm_board_start(void) {
    /* the panel's chip select high before its supply comes up (M5Stack's order) */
    gpio_set_level(TM_LCD_CS, 1);
    gpio_set_direction(TM_LCD_CS, GPIO_MODE_OUTPUT);

    i2c_master_bus_config_t bus = {
        .i2c_port = TM_I2C_PORT,
        .sda_io_num = TM_I2C_SDA,
        .scl_io_num = TM_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t err = i2c_new_master_bus(&bus, &s_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "the internal bus did not start: %s", esp_err_to_name(err));
        return err;
    }
    i2c_master_bus_reset(s_bus);        /* a chip left in the middle of an answer, by a crash, lets go of the bus */
    s_pmic = add_device(PMIC_ADDR);
    s_pmic_ok = s_pmic && pmic_start();
    s_ioe_ok = ioe_wait() && (s_ioe = add_device(IOE_ADDR)) != NULL;
    if (s_ioe_ok) {
        ioe_power_on();
    }
    char found[96];
    tm_board_i2c_scan(found, sizeof found);
    ESP_LOGI(TAG, "power manager %s, expander %s; the bus answers at %s", s_pmic_ok ? "up" : "MISSING",
             s_ioe_ok ? "up" : "MISSING", found[0] ? found : "nothing");
    return ESP_OK;
}
