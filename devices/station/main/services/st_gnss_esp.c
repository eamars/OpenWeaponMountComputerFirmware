#include "st_gnss.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gnss_receiver.h"
#include "st_board.h"
#include "st_platform.h"

static const char *TAG = "gnss";

/* With its switches RX 1 and TX 1 on: it sends on the bus's G7 and hears on G6 */
#define PORT UART_NUM_1
#define PIN_FROM_IT 7
#define PIN_TO_IT 6

#define S 1000000LL
#define SILENT_US (5 * S)                           /* on that long with no message: its switches are off */
#define AGAIN_US (3 * S)                            /* asked again when it does not do as asked */
#define SLEEP_TRIES 5
#define KEEP_US (5 * S)                             /* a good position stands so long after its last */
#define UNKNOWN 9999
#define LATITUDE_MOVED 0.08                         /* degrees: one near a tenth's edge is not kept anew each second */

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static gnss_receiver_t s_now, s_good;               /* as of the last bytes; its last good position */
static int64_t s_since, s_said, s_good_at;          /* on since; its last message, its last good position; 0 never */
static volatile int s_latitude = UNKNOWN;           /* tenths of a degree */
static volatile bool s_there, s_on, s_dark;

static void send(size_t (*what)(uint8_t *out)) {
    uint8_t out[GNSS_SEND];
    uart_write_bytes(PORT, out, what(out));
}

static void wake(void) {
    const uint8_t any = 0xff;                       /* any byte wakes it; it hears nothing for half a second */
    uart_write_bytes(PORT, &any, 1);
    vTaskDelay(pdMS_TO_TICKS(600));
    send(gnss_receiver_set_up);
    send(gnss_receiver_ask_version);
}

/* What a good position is for: the latitude, kept when it is another, and the time */
static void use(const gnss_receiver_t *now) {
    if (s_latitude == UNKNOWN || fabs(now->latitude_deg - s_latitude / 10.0) > LATITUDE_MOVED) {
        char v[12];
        s_latitude = (int)lround(now->latitude_deg * 10);
        snprintf(v, sizeof v, "%.1f", s_latitude / 10.0);
        st_platform_set_setting("gnss_lat", v);
    }
    if (now->time_known) {
        st_board_clock_told(gnss_receiver_utc(now));
    }
}

static void task(void *arg) {
    (void)arg;
    static uint8_t in[256];
    static gnss_receiver_t now;
    int was = -1, tries = 0;
    int64_t asked = 0, heard = 0;
    for (;;) {
        const int on = s_on && !s_dark;
        const int64_t t = esp_timer_get_time();
        const bool changed = on != was;
        if (changed) {
            was = on;
            tries = 0;
            taskENTER_CRITICAL(&s_lock);
            s_since = t;
            s_said = 0;
            taskEXIT_CRITICAL(&s_lock);
        }
        if (on && (changed || (t - asked > AGAIN_US && t - s_said > AGAIN_US))) {
            wake();
            asked = esp_timer_get_time();
        } else if (!on && (changed || (t - asked > AGAIN_US && heard > asked + S && tries < SLEEP_TRIES))) {
            send(gnss_receiver_sleep);
            asked = t;
            tries++;
        }
        const int n = uart_read_bytes(PORT, in, sizeof in, pdMS_TO_TICKS(100));
        if (n <= 0) {
            continue;
        }
        heard = esp_timer_get_time();
        const unsigned messages = now.messages;
        const bool fix = gnss_receiver_take(&now, in, (size_t)n);
        const bool good = fix && on && gnss_receiver_good(&now);
        taskENTER_CRITICAL(&s_lock);
        s_now = now;
        s_said = now.messages != messages ? heard : s_said;
        if (good) {
            s_good = now;
            s_good_at = heard;
        }
        taskEXIT_CRITICAL(&s_lock);
        if (good) {
            use(&now);
        }
    }
}

void st_gnss_start(void) {
    char v[12];
    s_latitude = st_platform_setting("gnss_lat", v, sizeof v) && v[0] ? (int)lround(atof(v) * 10) : UNKNOWN;
    s_on = !(st_platform_setting("gnss_on", v, sizeof v) && strcmp(v, "0") == 0);
    s_there = true;
    const uart_config_t cfg = {.baud_rate = GNSS_BAUD, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                               .stop_bits = UART_STOP_BITS_1, .source_clk = UART_SCLK_DEFAULT};
    if (uart_driver_install(PORT, 2048, 0, 0, NULL, 0) != ESP_OK || uart_param_config(PORT, &cfg) != ESP_OK ||
        uart_set_pin(PORT, PIN_TO_IT, PIN_FROM_IT, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK ||
        xTaskCreate(task, "gnss", 4096, NULL, 3, NULL) != pdPASS) {
        ESP_LOGE(TAG, "its serial line does not start");
    }
}

void st_gnss_dark(bool dark) {
    s_dark = dark;
}

void st_platform_set_gnss(bool on) {
    s_on = on;
    st_platform_set_setting("gnss_on", on ? "1" : "0");
}

bool st_gnss_latitude(double *deg) {
    const int l = s_latitude;
    *deg = l / 10.0;
    return s_there && l != UNKNOWN;
}

st_gnss_t st_platform_gnss(void) {
    st_gnss_t g = {.fitted = s_there, .on = s_on};
    if (!g.fitted || !g.on) {
        return g;
    }
    const int64_t t = esp_timer_get_time();
    taskENTER_CRITICAL(&s_lock);
    const gnss_receiver_t now = s_now, good = s_good;
    const int64_t since = s_since, said = s_said, good_at = s_good_at;
    taskEXIT_CRITICAL(&s_lock);
    if (t - (said > since ? said : since) > SILENT_US) {
        g.state = ST_GNSS_SILENT;
        return g;
    }
    g.seen = said ? now.seen : 0;
    if (good_at < since || t - good_at > KEEP_US) {
        g.state = ST_GNSS_SEARCHING;
        return g;
    }
    g.state = ST_GNSS_FIX;
    g.used = good.used;
    g.latitude_deg = good.latitude_deg;
    g.longitude_deg = good.longitude_deg;
    g.height_m = good.height_m;
    g.error_m = good.error_m;
    if (good.time_known) {
        const time_t utc = (time_t)gnss_receiver_utc(&good);
        struct tm tm;
        localtime_r(&utc, &tm);
        strftime(g.time, sizeof g.time, "%H:%M:%S", &tm);
    }
    return g;
}

void st_gnss_raw(char *out, size_t len) {
    static const char *const STATES[] = {"off", "silent", "searching", "fix"};
    const st_gnss_t g = st_platform_gnss();
    taskENTER_CRITICAL(&s_lock);
    const gnss_receiver_t r = s_now;
    const int64_t since = s_since, good_at = s_good_at;
    taskEXIT_CRITICAL(&s_lock);
    double hpa;
    char lat[12] = "-", press[12] = "-";
    if (st_gnss_latitude(&hpa)) {
        snprintf(lat, sizeof lat, "%.1f", hpa);
    }
    if (st_board_pressure(&hpa)) {
        snprintf(press, sizeof press, "%.2f", hpa);
    }
    snprintf(out, len, "fitted=%d on=%d dark=%d state=%s for_s=%d good_s=%d bytes=%u messages=%u bad=%u version=\"%s\" fix=%d "
             "ok=%d error_m=%.1f used=%d seen=%d strongest=%d,%d,%d,%d,%d,%d dBHz lat=%s time_known=%d jamming=%d spoofing=%d "
             "antenna=%d noise=%d gain=%d hpa=%s", g.fitted, g.on, s_dark, STATES[g.state],
             (int)((esp_timer_get_time() - since) / S), good_at ? (int)((esp_timer_get_time() - good_at) / S) : -1, r.bytes,
             r.messages, r.bad, r.version, r.fix, r.fix_ok, r.error_m, r.used, r.seen, r.strongest[0], r.strongest[1],
             r.strongest[2], r.strongest[3], r.strongest[4], r.strongest[5], lat, r.time_known, r.jamming, r.spoofing,
             r.antenna, r.noise, r.gain, press);
}
