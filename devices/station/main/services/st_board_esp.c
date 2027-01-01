/*
 * The Tab5's own hardware for the station (Settings, 35.12): its supply, its clock, its motion sensor, its sound and
 * its screen. On the board's internal I2C bus (the BSP's): the INA226 that measures the battery (0x41, a 5 mOhm
 * shunt), the second I/O expander (0x44: the charger's enable and its 1 A select, the USB-A port's 5 V, the
 * power-off line), the RX8130CE clock (0x32) and the BMI270 (0x68). Addresses and pins as M5Stack's own library has
 * them for the Tab5.
 *
 * The motion sensor is a source behind one interface (st_motion.h): the GNSS module's, a BMI270 with a BMM150 compass on
 * the M5-Bus, takes the Tab5's place when it is fitted (ADR-038).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "bmi270.h"
#include "bsp/esp-bsp.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_app_desc.h"
#include "esp_codec_dev.h"
#include "esp_io_expander.h"
#include "esp_io_expander_pi4ioe5v6408.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "firmware_check.h"
#include "gnss_barometer.h"
#include "gnss_module.h"
#include "st_board.h"
#include "st_gnss.h"
#include "st_motion.h"
#include "st_started.h"
#include "st_platform.h"

static const char *TAG = "board";

#define I2C_MS 50

static i2c_master_bus_handle_t s_bus;

static i2c_master_dev_handle_t add(uint8_t addr) {
    i2c_device_config_t cfg = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 400000};
    i2c_master_dev_handle_t dev = NULL;
    if (!s_bus || i2c_master_bus_add_device(s_bus, &cfg, &dev) != ESP_OK) {
        return NULL;
    }
    return dev;
}

static bool read_regs(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *out, size_t n) {
    return dev && i2c_master_transmit_receive(dev, &reg, 1, out, n, I2C_MS) == ESP_OK;
}

static bool write_regs(i2c_master_dev_handle_t dev, uint8_t reg, const uint8_t *data, size_t n) {
    uint8_t buf[72];                                        /* the GNSS module is given its 8 KB 64 at a time */
    if (!dev || n + 1 > sizeof buf) {
        return false;
    }
    buf[0] = reg;
    memcpy(buf + 1, data, n);
    return i2c_master_transmit(dev, buf, n + 1, I2C_MS) == ESP_OK;
}

/* ---- the backlight ---------------------------------------------------------------------------------------------- */

/* Its PWM as the BSP sets it up, 10 bits. Faded in steps from the esp_timer task, which runs before the drawing, so it
 * is even however busy that is. Not by the LEDC's own curve fade: the first after a start ran past the top and began
 * again from the bottom, over and over (ESP-IDF 6.1.1, a P4 v1.3) */
#define LIGHT_MODE LEDC_LOW_SPEED_MODE
#define LIGHT_CH CONFIG_BSP_DISPLAY_BRIGHTNESS_LEDC_CH
#define LIGHT_FULL 1023
#define OUT_CURVE 2.2f                          /* going dark: most of the light first, then gently to black */
#define IN_CURVE 1.0f                           /* waking: straight, so the page can be read soon */
#define FADE_OUT_MS 600
#define FADE_IN_MS 250
#define FADE_STEP_US 5000

static portMUX_TYPE s_light_lock = portMUX_INITIALIZER_UNLOCKED;
static struct {
    uint32_t to;
    int ms;
    bool fresh;                                 /* not taken up by light_step yet */
} s_light_ask;
static esp_timer_handle_t s_light_timer;

/* The one place the backlight is set, in the esp_timer task, from where it is */
static void light_step(void *arg) {
    (void)arg;
    static float from, to, curve;
    static uint32_t target;
    static int64_t begun;
    static int ms;
    const int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&s_light_lock);
    const bool fresh = s_light_ask.fresh;
    if (fresh) {
        target = s_light_ask.to;
        ms = s_light_ask.ms;
        s_light_ask.fresh = false;
    }
    portEXIT_CRITICAL(&s_light_lock);
    if (fresh) {
        const uint32_t is = ledc_get_duty(LIGHT_MODE, LIGHT_CH);
        curve = target < is ? OUT_CURVE : IN_CURVE;
        from = powf((float)is / LIGHT_FULL, 1 / curve);
        to = powf((float)target / LIGHT_FULL, 1 / curve);
        begun = now;
    }
    const float part = ms > 0 ? (float)(now - begun) / (ms * 1000.0f) : 1;
    ledc_set_duty(LIGHT_MODE, LIGHT_CH,
                  part >= 1 ? target : (uint32_t)lroundf(LIGHT_FULL * powf(from + (to - from) * part, curve)));
    ledc_update_duty(LIGHT_MODE, LIGHT_CH);
    if (part >= 1) {
        esp_timer_stop(s_light_timer);
        portENTER_CRITICAL(&s_light_lock);
        const bool more = s_light_ask.fresh;    /* asked since: whoever asked may have found the timer still running */
        portEXIT_CRITICAL(&s_light_lock);
        if (more) {
            esp_timer_start_periodic(s_light_timer, FADE_STEP_US);
        }
    }
}

static int brightness(void) {
    char v[8];
    return st_platform_setting("brightness", v, sizeof v) ? atoi(v) : 80;
}

/* The backlight to a brightness in `ms`, 0: at once. A fade under way turns from where it has got to */
static void light_to(int percent, int ms) {
    if (!s_light_timer) {
        const esp_timer_create_args_t t = {.callback = light_step, .name = "light", .skip_unhandled_events = true};
        if (esp_timer_create(&t, &s_light_timer) != ESP_OK) {
            return;
        }
    }
    portENTER_CRITICAL(&s_light_lock);
    s_light_ask.to = (uint32_t)(LIGHT_FULL * percent / 100);
    s_light_ask.ms = ms;
    s_light_ask.fresh = true;
    portEXIT_CRITICAL(&s_light_lock);
    esp_timer_start_periodic(s_light_timer, FADE_STEP_US);      /* refused while it runs: it takes this up */
}

int st_board_light(void) {
    return (int)ledc_get_duty(LIGHT_MODE, LIGHT_CH);
}

/* ---- the supply: INA226 and the charger's pins ------------------------------------------------------------------ */

#define INA226_ADDR 0x41
#define INA_SHUNT_OHM 0.005
#define INA_MAX_A 2.0
#define INA_LSB_A (INA_MAX_A / 32768.0)

#define PIN_USB5V IO_EXPANDER_PIN_NUM_3
#define PIN_PWROFF IO_EXPANDER_PIN_NUM_4
#define PIN_NCHG_QC IO_EXPANDER_PIN_NUM_5      /* low: 1 A */
#define PIN_CHG_EN IO_EXPANDER_PIN_NUM_7

static i2c_master_dev_handle_t s_ina;
static esp_io_expander_handle_t s_io1;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static st_power_t s_power;
static int s_pretend = -1;                     /* a battery at this charge, for a test; -1: as it is */

static bool ina_write16(uint8_t reg, uint16_t v) {
    uint8_t b[2] = {(uint8_t)(v >> 8), (uint8_t)v};
    return write_regs(s_ina, reg, b, 2);
}

static bool ina_read16(uint8_t reg, uint16_t *v) {
    uint8_t b[2];
    if (!read_regs(s_ina, reg, b, 2)) {
        return false;
    }
    *v = (uint16_t)(b[0] << 8 | b[1]);
    return true;
}

static void power_start(void) {
    s_ina = add(INA226_ADDR);
    uint16_t id = 0;
    if (!ina_read16(0xFF, &id) || id != 0x2260) {
        ESP_LOGW(TAG, "the battery monitor does not answer (id %04x)", id);
        s_ina = NULL;
    } else {
        /* 16 samples averaged, 1.1 ms each for the bus and the shunt, both continuously */
        ina_write16(0x00, 0x4000 | (2 << 9) | (4 << 6) | (4 << 3) | 7);
        ina_write16(0x05, (uint16_t)(0.00512 / (INA_LSB_A * INA_SHUNT_OHM)));
    }
    s_io1 = bsp_io_expander1_init();
    if (s_io1) {
        uint32_t out = PIN_CHG_EN | PIN_NCHG_QC | PIN_PWROFF;
        esp_io_expander_set_dir(s_io1, out, IO_EXPANDER_OUTPUT);
        /* the expander's outputs start floating (its high-impedance register), so a level alone drives nothing:
         * the charger stayed off. Driven, as the board package's own outputs are */
        esp_io_expander_set_output_mode(s_io1, out, IO_EXPANDER_OUTPUT_MODE_PUSH_PULL);
        esp_io_expander_set_level(s_io1, PIN_PWROFF, 0);
        esp_io_expander_set_level(s_io1, PIN_CHG_EN, 1);       /* the Tab5 charges the battery while it is on */
    }
    char v[8] = "";
    st_platform_set_fast_charge(st_platform_setting("fast_charge", v, sizeof v) && strcmp(v, "1") == 0);
    st_platform_set_usb_out(!(st_platform_setting("usb_out", v, sizeof v) && strcmp(v, "0") == 0));
}

/* The monitor's readings; only they are written back, so a setting changed by another task meanwhile stays */
static void power_read(void) {
    uint16_t bus, cur;
    st_power_t p = {0};
    p.known = s_ina && ina_read16(0x02, &bus) && ina_read16(0x04, &cur);
    if (p.known) {
        p.pack_mv = (int)(bus * 1.25);
        p.current_ma = (int)(-1000.0 * (int16_t)cur * INA_LSB_A);  /* the monitor reads the other way: + is into it */
        int cell = p.pack_mv / 2;
        p.percent = (cell - 3300) * 100 / (4150 - 3300);
        p.percent = p.percent < 0 ? 0 : p.percent > 100 ? 100 : p.percent;
        p.charging = p.current_ma > 10;
        p.on_battery = p.current_ma < -50;                  /* the station alone takes 300 and more */
    }
    if (s_pretend >= 0) {
        p.known = p.on_battery = true;
        p.percent = s_pretend;
        p.current_ma = -400;
        p.charging = false;
    }
    taskENTER_CRITICAL(&s_lock);
    s_power.known = p.known;
    if (p.known) {                  /* not answering: the last readings are kept, as before, with known false */
        s_power.pack_mv = p.pack_mv;
        s_power.current_ma = p.current_ma;
        s_power.percent = p.percent;
        s_power.charging = p.charging;
        s_power.on_battery = p.on_battery;
    }
    taskEXIT_CRITICAL(&s_lock);
}

st_power_t st_platform_power(void) {
    taskENTER_CRITICAL(&s_lock);
    st_power_t p = s_power;
    taskEXIT_CRITICAL(&s_lock);
    return p;
}

int st_platform_battery(void) {
    st_power_t p = st_platform_power();
    return p.known ? p.percent : -1;
}

void st_platform_set_fast_charge(bool on) {
    if (s_io1) {
        esp_io_expander_set_level(s_io1, PIN_NCHG_QC, on ? 0 : 1);
    }
    taskENTER_CRITICAL(&s_lock);
    s_power.fast_charge = on;
    taskEXIT_CRITICAL(&s_lock);
    st_platform_set_setting("fast_charge", on ? "1" : "0");
}

void st_platform_set_usb_out(bool on) {
    bsp_feature_enable(BSP_FEATURE_USB, on);
    taskENTER_CRITICAL(&s_lock);
    s_power.usb_out = on;
    taskEXIT_CRITICAL(&s_lock);
    st_platform_set_setting("usb_out", on ? "1" : "0");
}

void st_platform_power_regs(char *out, size_t len) {
    static const uint8_t REGS[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0xFF};
    int n = snprintf(out, len, "ina");
    for (size_t i = 0; i < sizeof REGS && n < (int)len; i++) {
        uint16_t v;
        if (s_ina && ina_read16(REGS[i], &v)) {
            n += snprintf(out + n, len - n, " %02x=%04x", REGS[i], v);
        } else {
            n += snprintf(out + n, len - n, " %02x=-", REGS[i]);
        }
    }
    /* the expander's own registers: its outputs (direction 03, level 05, floating 07) and its inputs (0f) */
    static i2c_master_dev_handle_t io;
    if (!io) {
        io = add(BSP_IO_EXPANDER_ADDRESS_1);
    }
    static const uint8_t IO_REGS[] = {0x03, 0x05, 0x07, 0x0F};
    n += snprintf(out + n, len - n, " io");
    for (size_t i = 0; i < sizeof IO_REGS && n < (int)len; i++) {
        uint8_t v;
        if (read_regs(io, IO_REGS[i], &v, 1)) {
            n += snprintf(out + n, len - n, " %02x=%02x", IO_REGS[i], v);
        } else {
            n += snprintf(out + n, len - n, " %02x=-", IO_REGS[i]);
        }
    }
}

void st_platform_power_pretend(int percent) {
    s_pretend = percent;
}

void st_platform_switch_off(st_off_t why) {
    ESP_LOGW(TAG, "switching off%s", s_pretend >= 0 ? ": not done, a test" : "");
    if (s_pretend >= 0) {
        return;
    }
    st_started_off_now(why);
    firmware_check_restart_asked();         /* asked for: a firmware still proving itself is kept first (ADR-030) */
    light_to(0, 0);
    for (int i = 0; s_io1 && i < 10; i++) {                  /* the power controller's off: pulses on its line */
        esp_io_expander_set_level(s_io1, PIN_PWROFF, i & 1);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    vTaskDelay(pdMS_TO_TICKS(1000));                         /* the power gone meanwhile */
    ESP_LOGE(TAG, "still on: the power controller did not take it");
    light_to(brightness(), 0);
}

/* ---- the clock: RX8130CE, kept in UTC; shown in the station's time zone ------------------------------------------ */

#define RTC_ADDR 0x32
#define RTC_ALARM 0x17                      /* minute, hour, day; bit 7: any */
#define RTC_FLAGS 0x1D
#define RTC_CONTROL 0x1E
#define RTC_ALARM_FLAG 0x08                 /* in RTC_FLAGS, cleared by a 0; and its interrupt's bit in RTC_CONTROL */
#define TZ_DEFAULT "NZST-12NZDT,M9.5.0,M4.1.0/3"     /* New Zealand; Settings' time zone, when it is made */

static i2c_master_dev_handle_t s_rtc;
static bool s_clock_set;

static uint8_t bcd(int v) {
    return (uint8_t)((v / 10) << 4 | v % 10);
}

static int unbcd(uint8_t v) {
    return (v >> 4) * 10 + (v & 0x0F);
}

static void alarm_off(void) {
    const uint8_t none = (uint8_t)~RTC_ALARM_FLAG;
    uint8_t control;
    if (read_regs(s_rtc, RTC_CONTROL, &control, 1) && (control & RTC_ALARM_FLAG)) {
        control &= none;
        write_regs(s_rtc, RTC_CONTROL, &control, 1);
        write_regs(s_rtc, RTC_FLAGS, &none, 1);
    }
}

static void clock_start(void) {
    char tz[48];
    setenv("TZ", st_platform_setting("tz", tz, sizeof tz) ? tz : TZ_DEFAULT, 1);
    tzset();
    s_rtc = add(RTC_ADDR);
    uint8_t flags = 0, t[7], ctl;
    if (!read_regs(s_rtc, 0x1D, &flags, 1)) {
        ESP_LOGW(TAG, "the clock does not answer");
        s_rtc = NULL;
        return;
    }
    alarm_off();                                            /* st_board_off_and_on's: it has done its work */
    if (read_regs(s_rtc, 0x1F, &ctl, 1)) {
        ctl |= 0x30;                                        /* its backup kept charged, as M5Stack's library does */
        write_regs(s_rtc, 0x1F, &ctl, 1);
    }
    if ((flags & 0x80) || !read_regs(s_rtc, 0x10, t, 7)) {
        ESP_LOGW(TAG, "the clock lost its time (flags %02x): not set", flags);
        return;
    }
    struct tm tm = {.tm_sec = unbcd(t[0] & 0x7F), .tm_min = unbcd(t[1] & 0x7F), .tm_hour = unbcd(t[2] & 0x3F),
                    .tm_mday = unbcd(t[4] & 0x3F), .tm_mon = unbcd(t[5] & 0x1F) - 1, .tm_year = unbcd(t[6]) + 100};
    char *old = getenv("TZ") ? strdup(getenv("TZ")) : NULL;
    setenv("TZ", "UTC0", 1);
    tzset();
    time_t utc = mktime(&tm);
    setenv("TZ", old ? old : TZ_DEFAULT, 1);
    tzset();
    free(old);
    if (tm.tm_year + 1900 < 2025) {
        ESP_LOGW(TAG, "the clock says %d: not set", tm.tm_year + 1900);
        return;
    }
    struct timeval tv = {.tv_sec = utc};
    settimeofday(&tv, NULL);
    s_clock_set = true;
    ESP_LOGI(TAG, "the time from the clock: %04d-%02d-%02d %02d:%02d UTC", tm.tm_year + 1900, tm.tm_mon + 1,
             tm.tm_mday, tm.tm_hour, tm.tm_min);
}

static bool time_known(struct tm *out) {
    if (!s_clock_set) {
        return false;
    }
    time_t now = time(NULL);
    localtime_r(&now, out);
    return true;
}

bool st_board_off_and_on(void) {
    uint8_t now[2], control;
    if (!s_rtc || !read_regs(s_rtc, 0x10, now, 2) || !read_regs(s_rtc, RTC_CONTROL, &control, 1)) {
        return false;
    }
    const bool soon = unbcd(now[0] & 0x7F) > 60 - 5;        /* switching off takes a second: the minute after, then */
    const uint8_t at[3] = {bcd((unbcd(now[1] & 0x7F) + (soon ? 2 : 1)) % 60), 0x80, 0x80};
    const uint8_t none = (uint8_t)~RTC_ALARM_FLAG;
    control |= RTC_ALARM_FLAG;
    write_regs(s_rtc, RTC_ALARM, at, sizeof at);
    write_regs(s_rtc, RTC_FLAGS, &none, 1);
    write_regs(s_rtc, RTC_CONTROL, &control, 1);
    st_platform_switch_off(ST_OFF_REMOTE);
    return true;
}

void st_platform_when(int64_t utc, char date[11], char clock[6]) {
    const time_t t = (time_t)utc;
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(date, 11, "%Y-%m-%d", &tm);
    strftime(clock, 6, "%H:%M", &tm);
}

void st_platform_clock(char out[8]) {
    struct tm tm;
    if (time_known(&tm)) {
        strftime(out, 8, "%H:%M", &tm);
    } else {
        out[0] = 0;
    }
}

void st_platform_date(char out[11]) {
    struct tm tm;
    if (time_known(&tm)) {
        strftime(out, 11, "%Y-%m-%d", &tm);
    } else {
        out[0] = 0;
    }
}

/* The time as it now is, kept by the clock chip, and where it is from */
static bool clock_keep(time_t t, const char *how) {
    char from[16];
    s_clock_set = true;
    if (!st_platform_setting("time_from", from, sizeof from) || strcmp(from, how) != 0) {
        st_platform_set_setting("time_from", how);
    }
    struct tm u;
    gmtime_r(&t, &u);
    uint8_t r[7] = {bcd(u.tm_sec), bcd(u.tm_min), bcd(u.tm_hour), (uint8_t)(1u << u.tm_wday), bcd(u.tm_mday),
                    bcd(u.tm_mon + 1), bcd(u.tm_year - 100)};
    bool ok = write_regs(s_rtc, 0x10, r, 7);
    uint8_t clear = 0x7F;                                   /* the low-voltage flag cleared: the time is good */
    return write_regs(s_rtc, 0x1D, &clear, 1) && ok;
}

/* From the internet, once Wi-Fi is up and then every hour. Told on the network's task; kept by the board's */
static volatile bool s_synced;

static void on_sync(struct timeval *tv) {
    (void)tv;
    s_synced = true;
}

void st_board_clock_sync(void) {
    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    cfg.sync_cb = on_sync;
    esp_err_t err = esp_netif_sntp_init(&cfg);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "the time is not asked for: %s", esp_err_to_name(err));
    }
}

/* The satellites' time, told by their task and used by the board's. Wi-Fi's, once it came, is the better one */
static portMUX_TYPE s_told_lock = portMUX_INITIALIZER_UNLOCKED;
static int64_t s_told_utc, s_told_us;

void st_board_clock_told(int64_t utc) {
    taskENTER_CRITICAL(&s_told_lock);
    s_told_utc = utc;
    s_told_us = esp_timer_get_time();
    taskEXIT_CRITICAL(&s_told_lock);
}

static void clock_by_satellite(void) {
    taskENTER_CRITICAL(&s_told_lock);
    int64_t utc = s_told_utc;
    const int64_t at = s_told_us;
    s_told_utc = 0;
    taskEXIT_CRITICAL(&s_told_lock);
    if (!utc) {
        return;
    }
    utc += (esp_timer_get_time() - at) / 1000000;
    if (s_clock_set && llabs(utc - (int64_t)time(NULL)) <= 1) {
        return;
    }
    struct timeval tv = {.tv_sec = (time_t)utc};
    settimeofday(&tv, NULL);
    ESP_LOGI(TAG, "time set (GNSS)%s", clock_keep((time_t)utc, "GNSS") ? "" : ", the clock chip not written");
}

static void clock_step(void) {
    static bool wifi;
    if (!s_synced) {
        if (!wifi) {
            clock_by_satellite();
        }
        return;
    }
    wifi = true;
    s_synced = false;
    time_t now = time(NULL);
    bool ok = clock_keep(now, "Wi-Fi");
    ESP_LOGI(TAG, "time set (Wi-Fi)%s, stack left %u", ok ? "" : ", the clock chip not written",
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
}

bool st_platform_set_time(int year, int month, int day, int hour, int minute, const char *how) {
    struct tm tm = {.tm_year = year - 1900, .tm_mon = month - 1, .tm_mday = day, .tm_hour = hour, .tm_min = minute,
                    .tm_isdst = -1};
    time_t t = mktime(&tm);                                 /* local time, in the station's zone */
    if (t < 0 || year < 2025 || year > 2099) {
        return false;
    }
    struct timeval tv = {.tv_sec = t};
    settimeofday(&tv, NULL);
    bool ok = clock_keep(t, how);
    ESP_LOGI(TAG, "time set (%s): %04d-%02d-%02d %02d:%02d local%s", how, year, month, day, hour, minute,
             ok ? "" : ", the clock chip not written");
    return true;
}

void st_platform_time_source(char out[16]) {
    if (!s_clock_set || !st_platform_setting("time_from", out, 16)) {
        out[0] = 0;
    }
}

/* ---- the motion sensor ------------------------------------------------------------------------------------------ */

/* The Tab5's own: a BMI270 at 0x68 */
static bmi270_handle_t *s_imu;

static bool tab5_start(void) {
    bmi270_driver_config_t cfg = {.addr = BMI270_I2C_ADDRESS_L, .interface = BMI270_USE_I2C, .i2c_bus = s_bus};
    if (!s_imu && bmi270_create(&cfg, &s_imu) != ESP_OK) {
        return false;
    }
    bmi270_config_t run = {.acce_odr = BMI270_ACC_ODR_100_HZ, .acce_range = BMI270_ACC_RANGE_2_G,
                           .gyro_odr = BMI270_GYR_ODR_100_HZ, .gyro_range = BMI270_GYR_RANGE_250_DPS};
    return bmi270_start(s_imu, &run) == ESP_OK;
}

static bool tab5_read(float acc[3], float gyro[3], float mag[3], bool *mag_new) {
    float a[3], g[3];
    (void)mag;
    *mag_new = false;
    if (bmi270_get_acce_data(s_imu, &a[0], &a[1], &a[2]) != ESP_OK ||
        bmi270_get_gyro_data(s_imu, &g[0], &g[1], &g[2]) != ESP_OK) {
        return false;
    }
    /* the station's frame, held in landscape: x to the right edge, y to the top, z out of the screen. On the Tab5
     * the chip's x points to the top, its y to the right, its z out of the back (measured on the owner's Tab5:
     * flat face up z = -1 g, upright x = +1 g) */
    acc[0] = a[1];
    acc[1] = a[0];
    acc[2] = -a[2];
    gyro[0] = g[1];
    gyro[1] = g[0];
    gyro[2] = -g[2];
    return true;
}

/* The GNSS module's, with its compass (ADR-038) */
static i2c_master_dev_handle_t s_gnss;
static const char *volatile s_gnss_problem = "";

static bool gnss_read(uint8_t reg, uint8_t *data, size_t n) {
    return read_regs(s_gnss, reg, data, n);
}

static bool gnss_write(uint8_t reg, const uint8_t *data, size_t n) {
    return write_regs(s_gnss, reg, data, n);
}

static void gnss_wait(uint32_t us) {
    if (us < 1000) {
        esp_rom_delay_us(us);
    } else {
        vTaskDelay(pdMS_TO_TICKS(us / 1000) + 1);
    }
}

/* Its barometer, read each second by the board's task */
static i2c_master_dev_handle_t s_baro;
static gnss_barometer_t s_baro_cal;
static portMUX_TYPE s_baro_lock = portMUX_INITIALIZER_UNLOCKED;
static double s_hpa;                                        /* to a tenth; 0: none */

static bool baro_read(uint8_t reg, uint8_t *data, size_t n) {
    return read_regs(s_baro, reg, data, n);
}

static bool baro_write(uint8_t reg, const uint8_t *data, size_t n) {
    return write_regs(s_baro, reg, data, n);
}

static void baro_step(void) {
    static const gnss_module_bus_t BUS = {baro_read, baro_write, NULL};
    static bool started;
    static int missed;
    double hpa;
    if (!s_baro) {
        return;
    }
    if (!started) {
        started = gnss_barometer_start(&s_baro_cal, &BUS);
        return;
    }
    if (gnss_barometer_read(&s_baro_cal, &BUS, &hpa)) {
        missed = 0;
        if (fabs(hpa - s_hpa) > 0.08) {                     /* one on a tenth's edge does not go to and fro */
            taskENTER_CRITICAL(&s_baro_lock);
            s_hpa = round(hpa * 10) / 10;
            taskEXIT_CRITICAL(&s_baro_lock);
        }
    } else if (++missed >= 10) {                            /* gone: no pressure, rather than an old one */
        missed = 0;
        started = false;
        taskENTER_CRITICAL(&s_baro_lock);
        s_hpa = 0;
        taskEXIT_CRITICAL(&s_baro_lock);
    }
}

bool st_board_pressure(double *hpa) {
    taskENTER_CRITICAL(&s_baro_lock);
    *hpa = s_hpa;
    taskEXIT_CRITICAL(&s_baro_lock);
    return *hpa > 0;
}

bool st_platform_module_value(st_weather_value_t which, double *out) {
    return which == ST_W_PRESSURE ? st_board_pressure(out) : which == ST_W_LATITUDE ? st_gnss_latitude(out) : false;
}

static bool gnss_start(void) {
    static const gnss_module_bus_t BUS = {gnss_read, gnss_write, gnss_wait};
    const int64_t from = esp_timer_get_time();
    const gnss_module_state_t is = gnss_module_start(&BUS);
    s_gnss_problem = is == GNSS_MODULE_OK ? "" : is == GNSS_MODULE_NO_COMPASS ? "its compass does not answer" :
                     "it does not start";
    ESP_LOGI(TAG, "GNSS module: %s, %d ms", is == GNSS_MODULE_OK ? "started" : s_gnss_problem,
             (int)((esp_timer_get_time() - from) / 1000));
    return is == GNSS_MODULE_OK;
}

static const st_motion_source_t SOURCES[] = {
    {"the GNSS module", "gyro_zero_gnss", true, gnss_start, gnss_module_read},
    {"the station", "gyro_zero", false, tab5_start, tab5_read},
};
#define TAB5 1                                              /* the first of them with no module */

/* The module is asked for once, at 0x69, where its BMI270 is beside the Tab5's own (0.3 ms with none). Its barometer
 * there without it says that its switch has it at the Tab5's address: two chips would answer as one, and what is read
 * be neither's, so nothing is */
static void motion_start(void) {
    uint8_t id = 0;
    const uint8_t what = 0xD0;                              /* a BMP280 says 0x58 */
    int first = TAB5, n = 1;
    if (i2c_master_probe(s_bus, GNSS_MODULE_BMI270, I2C_MS) == ESP_OK) {
        s_gnss = add(GNSS_MODULE_BMI270);
        first = 0;
        n = 2;
    } else if (i2c_master_probe(s_bus, GNSS_MODULE_BMP280, I2C_MS) == ESP_OK) {
        i2c_master_dev_handle_t bmp = add(GNSS_MODULE_BMP280);
        if (read_regs(bmp, what, &id, 1) && id == 0x58) {
            s_gnss_problem = "set its switch to 0x69";
            n = 0;
        }
        if (bmp) {
            i2c_master_bus_rm_device(bmp);
        }
    }
    if (first == 0 || i2c_master_probe(s_bus, GNSS_MODULE_BMP280, I2C_MS) == ESP_OK) {    /* the module is there */
        s_baro = add(GNSS_MODULE_BMP280);
        st_gnss_start();
    }
    st_motion_start(&SOURCES[first], n);
}

static portMUX_TYPE s_mlock = portMUX_INITIALIZER_UNLOCKED;
static st_motion_t s_motion;                                /* as of the last step */

static void motion_step(void) {
    static st_motion_t now;                                 /* the board task's */
    static unsigned run;
    const bool ran = st_cal_runs(now.cal.step);
    st_motion_step(esp_timer_get_time() / 1000, &now);
    taskENTER_CRITICAL(&s_mlock);
    s_motion = now;
    taskEXIT_CRITICAL(&s_mlock);
    if (now.beep) {
        st_platform_beep(2000, 80);
    }
    if (ran && !st_cal_runs(now.cal.step) && now.cal.step != ST_CAL_OFF) {
        static const char *const IS[] = {"pass", "strong", "not settled", "not steady", "restarted", "weak"};
        ESP_LOGI(TAG, "compass judged: %s, field %.1f uT, spread %.2f uT, angle to gravity %.1f deg, last turn %.1f deg",
                 IS[now.cal.step - ST_CAL_PASS], (double)now.cal.cal.field_ut, (double)now.cal.cal.spread_ut,
                 (double)now.cal.dip_deg, (double)now.cal.round_deg);
    }
    if (now.attitude.run != run) {
        run = now.attitude.run;
        ESP_LOGI(TAG, "motion from %s, start %u", now.source[0] ? now.source : "no sensor", run);
    }
}

static st_motion_t motion_now(void) {
    taskENTER_CRITICAL(&s_mlock);
    st_motion_t m = s_motion;
    taskEXIT_CRITICAL(&s_mlock);
    m.source = m.source ? m.source : "";
    return m;
}

st_attitude_t st_platform_attitude(void) {
    return motion_now().attitude;
}

st_compass_t st_platform_compass(void) {
    return motion_now().compass;
}

void st_platform_motion_source(char out[24]) {
    st_copy(out, 24, motion_now().source);
}

void st_platform_motion_problem(char out[32]) {
    st_copy(out, 32, s_gnss_problem);
}

bool st_platform_motion_calibrate(void) {
    st_motion_ask(ST_MOTION_ZERO);
    return motion_now().source[0];
}

st_cal_t st_platform_cal(void) {
    return motion_now().cal;
}

void st_platform_cal_begin(void) {
    st_motion_ask(ST_MOTION_CAL);
}

void st_platform_cal_save(void) {
    st_motion_ask(ST_MOTION_CAL_SAVE);
}

void st_platform_cal_end(void) {
    st_motion_ask(ST_MOTION_CAL_END);
}

void st_board_motion_raw(char *out, size_t len) {
    const st_motion_t m = motion_now();
    char own[48] = "";
    st_platform_setting(SOURCES[TAB5].zero, own, sizeof own);
    snprintf(out, len, "source=%s acc=%.3f,%.3f,%.3f g gyro=%.2f,%.2f,%.2f dps zero=%.2f,%.2f,%.2f incl=%.1f yaw=%.1f "
             "calibrating=%d run=%u own_zero=%s", m.source[0] ? m.source : "none", (double)m.acc[0], (double)m.acc[1],
             (double)m.acc[2], (double)m.gyro[0], (double)m.gyro[1], (double)m.gyro[2], (double)m.zero[0],
             (double)m.zero[1], (double)m.zero[2], m.attitude.inclination_deg, m.attitude.yaw_deg, (int)m.zeroing,
             m.attitude.run, own[0] ? own : "none");
}

void st_board_compass_raw(char *out, size_t len) {
    const st_motion_t m = motion_now();
    const st_compass_t *c = &m.compass;
    snprintf(out, len, "fitted=%d upright=%d calibrated=%d calibrated_ut=%.1f accuracy=%d field_ut=%.1f bearing=%.1f%s "
             "mag=%.2f,%.2f,%.2f uT step=%d percent=%d spread_ut=%.2f dip_deg=%.1f round_deg=%.1f problem=%s", c->fitted, c->upright, c->calibrated,
             c->calibrated_ut, c->accuracy, c->field_ut, c->bearing_deg, c->bearing_known ? "" : "?", (double)m.mag[0],
             (double)m.mag[1], (double)m.mag[2], (int)m.cal.step, m.cal.percent, (double)m.cal.cal.spread_ut, (double)m.cal.dip_deg,
             (double)m.cal.round_deg, s_gnss_problem[0] ? s_gnss_problem : "none");
}

/* ---- the sound: the speaker, a beep at a time, on its own task ------------------------------------------------- */

#define SOUND_RATE 16000

typedef struct {
    int hz, ms;
} beep_t;

static QueueHandle_t s_beeps;
static esp_codec_dev_handle_t s_speaker;
static int s_volume = 60;

static void sound_task(void *arg) {
    (void)arg;
    static int16_t buf[SOUND_RATE / 50 * 2];               /* 20 ms, stereo */
    beep_t b;
    for (;;) {
        if (xQueueReceive(s_beeps, &b, portMAX_DELAY) != pdTRUE || !s_speaker || s_volume == 0) {
            continue;
        }
        esp_codec_dev_set_out_vol(s_speaker, s_volume);
        int frames = SOUND_RATE * b.ms / 1000, at = 0;
        while (at < frames) {
            int n = SOUND_RATE / 50 < frames - at ? SOUND_RATE / 50 : frames - at;
            for (int i = 0; i < n; i++) {
                float t = (float)(at + i) / SOUND_RATE;
                /* a sine, faded in and out over 5 ms so it does not click */
                float edge = fminf(1.0f, fminf((float)(at + i), (float)(frames - at - i)) / (SOUND_RATE / 200.0f));
                int16_t v = (int16_t)(12000.0f * edge * sinf(2.0f * (float)M_PI * (float)b.hz * t));
                buf[2 * i] = buf[2 * i + 1] = v;
            }
            esp_codec_dev_write(s_speaker, buf, n * 2 * (int)sizeof(int16_t));
            at += n;
        }
    }
}

static void sound_start(void) {
    char v[8];
    if (st_platform_setting("volume", v, sizeof v)) {
        s_volume = atoi(v);
    }
    bsp_feature_enable(BSP_FEATURE_SPEAKER, true);
    s_speaker = bsp_audio_codec_speaker_init();
    if (s_speaker) {
        esp_codec_dev_sample_info_t fs = {.sample_rate = SOUND_RATE, .channel = 2, .bits_per_sample = 16};
        if (esp_codec_dev_open(s_speaker, &fs) != ESP_CODEC_DEV_OK) {
            ESP_LOGW(TAG, "the speaker did not open");
            s_speaker = NULL;
        }
    } else {
        ESP_LOGW(TAG, "no speaker");
    }
    s_beeps = xQueueCreate(4, sizeof(beep_t));
    xTaskCreate(sound_task, "sound", 4096, NULL, 4, NULL);
}

void st_platform_beep(int hz, int ms) {
    beep_t b = {hz, ms};
    if (s_beeps) {
        xQueueSend(s_beeps, &b, 0);
    }
}

void st_platform_set_volume(int percent) {
    char v[8];
    s_volume = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    snprintf(v, sizeof v, "%d", s_volume);
    st_platform_set_setting("volume", v);
}

/* ---- the screen ------------------------------------------------------------------------------------------------ */

void st_platform_set_brightness(int percent) {
    char v[8];
    percent = percent < 10 ? 10 : percent > 100 ? 100 : percent;
    light_to(percent, FADE_IN_MS);
    snprintf(v, sizeof v, "%d", percent);
    st_platform_set_setting("brightness", v);
}

/* ---- the task that reads them --------------------------------------------------------------------------------- */

static void board_task(void *arg) {
    (void)arg;
    TickType_t last = xTaskGetTickCount();
    int n = 0;
    for (;;) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(20));
        motion_step();
        if (n++ % 50 == 0) {
            power_read();
            baro_step();
            clock_step();
        }
    }
}

void st_board_start(void) {
    if (bsp_i2c_init() != ESP_OK) {
        ESP_LOGE(TAG, "the internal I2C bus did not start");
        return;
    }
    s_bus = bsp_i2c_get_handle();
    power_start();
    clock_start();
    motion_start();
    sound_start();
    power_read();
    xTaskCreate(board_task, "board", 4096, NULL, 5, NULL);
}

void st_platform_screen_on(bool on) {
    st_gnss_dark(!on);
    light_to(on ? brightness() : 0, on ? FADE_IN_MS : FADE_OUT_MS);
}

bool st_platform_upside_down(void) {
    char v[4];
    return st_platform_setting("rot", v, sizeof v) && atoi(v) == 3;
}

void st_platform_set_upside_down(bool on) {
    st_platform_set_setting("rot", on ? "3" : "1");
    lv_display_t *d = lv_display_get_default();
    if (d) {
        bsp_display_rotate(d, on ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_90);
    }
}

void st_platform_version(char out[40]) {
    st_copy(out, 40, esp_app_get_description()->version);
}

bool st_platform_card_space(double *free_gb, double *total_gb) {
    uint64_t total = 0, free_bytes = 0;
    if (esp_vfs_fat_info(BSP_SD_MOUNT_POINT, &total, &free_bytes) != ESP_OK) {
        return false;
    }
    *free_gb = (double)free_bytes / 1e9;
    *total_gb = (double)total / 1e9;
    return true;
}
