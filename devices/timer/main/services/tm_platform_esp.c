/*
 * What the timer's run and its screens read from the StopWatch (tm_platform.h): the codec's sample clock, its beep,
 * the battery from the power manager, and the run kept in NVS, saved on a task of its own so a write to the flash
 * never holds up the run's task.
 */
#include <stdio.h>
#include <string.h>

#include "common.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "tm_audio.h"
#include "tm_board.h"
#include "wifi_port.h"
#include "firmware_check.h"
#include "her_view.h"
#include "ota_update.h"
#include "tm_display.h"
#include "tm_network.h"
#include "tm_platform.h"

#define BEEP_VOLUME     100
#define KEEP_NS         "tm_run2"       /* its second form: the clock with it */
#define KEEP_STACK      4096            /* in internal RAM: the flash is written from it */
#define KEEP_PRIO       2               /* under the run's and the sound's */
#define BUZZ_DUTY       80

static const char *TAG = "tm_keep";

/* A LiPo's resting voltage to its charge, roughly: 3.40 V empty, 4.15 V full (the timer shows it as a guide) */
#define CELL_EMPTY_MV   3400
#define CELL_FULL_MV    4150

uint64_t tm_platform_samples(void) {
    return tm_audio_samples();
}

void tm_platform_beep(uint32_t hz, uint32_t ms) {
    tm_audio_beep(hz, ms, tm_settings()->loudness == TM_LOUD_HALF ? BEEP_VOLUME / 2 : BEEP_VOLUME, TM_TONE_SQUARE);
}

/* The amplifier on for 80 ms first, the blocks queued, the air: 110 to 120 ms on every drill of a StopWatch */
#define BEEP_LEAD_MS    112

uint32_t tm_platform_beep_lead_ms(void) {
    return BEEP_LEAD_MS;
}

void tm_platform_test_beep(void) {
    tm_platform_beep(tm_beep_hz(), TM_BEEP_MS);
}

void tm_platform_sweep(bool start) {
    if (start) {
        tm_audio_sweep(TM_TONE_MIN_HZ, TM_TONE_MAX_HZ, TM_SWEEP_MS, BEEP_VOLUME);
    } else {
        tm_audio_sweep_stop();
    }
}

int tm_platform_sweep_points(tm_sweep_point_t *out, int max, bool *running) {
    return tm_audio_sweep_points(out, max, running);
}

uint32_t tm_platform_clock_s(void) {
    uint32_t s;
    return tm_board_clock(&s) ? s : 0;
}

void tm_platform_identity(char *name, size_t name_size, char *version, size_t version_size) {
    char number[16];
    unit_number(number, sizeof number);         /* the network's name, known before the network is up */
    snprintf(name, name_size, "%s%s", wifi_port_host_prefix(), number);
    snprintf(version, version_size, "%s", esp_app_get_description()->version);
}

#define USB_MV          4000
#define POWER_READ_MS   1000            /* the power manager asked no more often */
#define CHARGED_LATELY_MS 60000         /* near full the charger works in bursts, up to 16 s apart (measured) */

static struct {
    int64_t at_us, charged_us;
    bool known, usb, charging;
    float pct;
} s_power;

static void power_read(void) {
    int64_t now = esp_timer_get_time();
    if (s_power.at_us && now - s_power.at_us < POWER_READ_MS * 1000) {
        return;
    }
    s_power.at_us = now;
    tm_board_power_t p = tm_board_power();
    s_power.usb = p.pmic && p.vin_mv >= USB_MV;
    if (p.charging) {
        s_power.charged_us = now;
    }
    s_power.charging = s_power.usb && s_power.charged_us && now - s_power.charged_us < CHARGED_LATELY_MS * 1000LL;
    if (!p.pmic || p.battery_mv == 0) {
        s_power.known = false;
        return;
    }
    float pct = (float)((int)p.battery_mv - CELL_EMPTY_MV) * 100.0f / (CELL_FULL_MV - CELL_EMPTY_MV);
    pct = pct < 0 ? 0 : pct > 100 ? 100 : pct;
    s_power.pct = s_power.known ? s_power.pct + (pct - s_power.pct) * 0.1f : pct;
    s_power.known = true;
}

int tm_platform_battery_pct(void) {
    power_read();
    return s_power.known ? (int)(s_power.pct + 0.5f) : -1;
}

bool tm_platform_on_usb(void) {
    power_read();
    return s_power.usb;
}

bool tm_platform_charging(void) {
    power_read();
    return s_power.charging;
}

uint32_t tm_platform_random(void) {
    return esp_random();
}

/* ---- what is kept: the run and the settings, saved on a task of its own ------------------------------------------- */

#define SETTINGS_NS     "tm_cfg"
#define DUE_RUN         (1u << 0)
#define DUE_SETTINGS    (1u << 1)
#define DUE_WIFI        (1u << 2)
#define DUE_FORGET      (1u << 3)
#define DUE_REMOTE      (1u << 4)

static SemaphoreHandle_t s_keep_lock;
static TaskHandle_t s_keep_task;
static tm_kept_t s_keep_asked;          /* the latest asked, under s_keep_lock */
static size_t s_keep_size;
static tm_settings_t s_settings_asked;
static size_t s_settings_size;
static volatile bool s_wifi_asked, s_remote_asked;      /* the latest asked */

static void keep_task(void *arg) {
    (void)arg;
    static tm_kept_t k;
    static tm_settings_t st;
    for (;;) {
        uint32_t due = 0;
        xTaskNotifyWait(0, UINT32_MAX, &due, portMAX_DELAY);
        if (due & DUE_RUN) {
            xSemaphoreTake(s_keep_lock, portMAX_DELAY);
            size_t size = s_keep_size;
            memcpy(&k, &s_keep_asked, size);
            xSemaphoreGive(s_keep_lock);
            esp_err_t err = save_config(KEEP_NS, &k, size);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "the run was not kept: %s", esp_err_to_name(err));
            }
        }
        if (due & DUE_SETTINGS) {
            xSemaphoreTake(s_keep_lock, portMAX_DELAY);
            size_t size = s_settings_size;
            memcpy(&st, &s_settings_asked, size);
            xSemaphoreGive(s_keep_lock);
            esp_err_t err = save_config(SETTINGS_NS, &st, size);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "the settings were not kept: %s", esp_err_to_name(err));
            }
        }
        if (due & DUE_WIFI) {
            tm_network_radio(s_wifi_asked);
        }
        if (due & DUE_FORGET) {
            tm_network_forget();
        }
        if (due & DUE_REMOTE) {
            esp_err_t err = tm_network_set_remote(s_remote_asked);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "the remote control's setting was not kept: %s", esp_err_to_name(err));
            }
        }
    }
}

static bool keep_ready(void) {
    if (!s_keep_task) {
        s_keep_lock = xSemaphoreCreateMutex();
        if (!s_keep_lock || xTaskCreatePinnedToCore(keep_task, "tm_keep", KEEP_STACK, NULL, KEEP_PRIO, &s_keep_task,
                                                    1) != pdPASS) {
            ESP_LOGE(TAG, "no task to keep the run");
            s_keep_task = NULL;
            return false;
        }
    }
    return true;
}

void tm_platform_keep(const tm_kept_t *kept, size_t size) {
    if (!keep_ready()) {
        return;
    }
    xSemaphoreTake(s_keep_lock, portMAX_DELAY);
    memcpy(&s_keep_asked, kept, size);
    s_keep_size = size;
    xSemaphoreGive(s_keep_lock);
    xTaskNotify(s_keep_task, DUE_RUN, eSetBits);
}

bool tm_platform_kept(tm_kept_t *kept) {
    static const tm_kept_t NONE = {0};
    if (load_config_grown(KEEP_NS, kept, &NONE, sizeof *kept, offsetof(tm_kept_t, shot)) != ESP_OK) {
        return false;
    }
    return kept->run != TM_KEPT_NONE || kept->string_no != 0;
}

void tm_platform_settings_save(const tm_settings_t *s, size_t size) {
    if (!keep_ready()) {
        return;
    }
    xSemaphoreTake(s_keep_lock, portMAX_DELAY);
    memcpy(&s_settings_asked, s, size);
    s_settings_size = size;
    xSemaphoreGive(s_keep_lock);
    xTaskNotify(s_keep_task, DUE_SETTINGS, eSetBits);
}

bool tm_platform_settings_load(tm_settings_t *s, const tm_settings_t *defaults, size_t size) {
    return load_config_grown(SETTINGS_NS, s, defaults, size, 8) == ESP_OK;
}

static void ask_apart(uint32_t due) {
    if (keep_ready()) {
        xTaskNotify(s_keep_task, due, eSetBits);
    }
}

tm_wifi_t tm_platform_wifi(void) {
    const tm_network_t n = tm_network();
    tm_wifi_t w = {.known = n.known, .gave_up = n.known && n.ran_out, .remote = tm_network_remote()};
    if (!n.on) {
        w.state = TM_WIFI_OFF;
    } else if (!n.known) {
        w.state = TM_WIFI_SET_UP;
        snprintf(w.code, sizeof w.code, "%s", n.qr);
    } else if (strcmp(n.state, "connected") == 0) {
        w.state = TM_WIFI_JOINED;
    } else {
        w.state = TM_WIFI_JOINING;          /* with its radio on it tries all the time, until it gives up */
    }
    return w;
}

void tm_platform_wifi_on(bool on) {
    s_wifi_asked = on;
    ask_apart(DUE_WIFI);
}

void tm_platform_wifi_forget(void) {
    ask_apart(DUE_FORGET);
}

void tm_platform_remote(bool on) {
    s_remote_asked = on;
    ask_apart(DUE_REMOTE);
}

void tm_platform_shot_line(float line_db) {
    tm_audio_listen(24 * 3600, line_db);
}

float tm_platform_level(void) {
    return tm_audio_level();
}

void tm_platform_brightness(uint8_t percent) {
    tm_display_brightness((uint8_t)(percent * 255 / 100));
}

bool tm_platform_has_skin(uint8_t skin) {
    return skin == TM_SKIN_STANDARD || her_pack_in_flash(skin);
}

void tm_platform_dark(bool dark) {
    tm_display_dark(dark);
}

/* ---- the update ----------------------------------------------------------------------------------------------------- */

tm_update_t tm_platform_update(void) {
    ota_status_t s;
    tm_update_t u = {.percent = -1};
    ota_mode_get_status(&s, u.version, sizeof u.version);
    switch (s.state) {
    case OTA_STATUS_WAITING:
        u.state = s.check == OTA_CHECK_WIFI_OFF ? TM_UPDATE_WIFI_OFF
                  : s.check == OTA_CHECK_NOT_SET_UP ? TM_UPDATE_NOT_SET_UP : TM_UPDATE_IDLE;
        break;
    case OTA_STATUS_CHECKING: u.state = TM_UPDATE_CHECKING; break;
    case OTA_STATUS_NONE: u.state = TM_UPDATE_NONE; break;
    case OTA_STATUS_NO_ANSWER: u.state = TM_UPDATE_NO_ANSWER; break;
    case OTA_STATUS_OFFERED: u.state = TM_UPDATE_OFFERED; break;
    case OTA_STATUS_INSTALLING:
        u.state = TM_UPDATE_INSTALLING;
        u.percent = s.size > 0 ? (int)((int64_t)s.read * 100 / s.size) : -1;
        break;
    case OTA_STATUS_INSTALLED: u.state = TM_UPDATE_INSTALLED; break;
    case OTA_STATUS_FAILED: u.state = TM_UPDATE_FAILED; break;
    }
    return u;
}

bool tm_platform_fell_back(char *version, size_t size) {
    return firmware_check_fell_back(version, size);
}

void tm_platform_update_check(void) {
    ota_mode_check_now();
}

void tm_platform_update_install(void) {
    if (tm_platform_update().state == TM_UPDATE_OFFERED) {
        ota_update_install();
    }
}

/* ---- off and again ---------------------------------------------------------------------------------------------------- */

#define LEAVE_US        300000          /* a kept run or setting asked just before is written by then */

static void leave_cb(void *off) {
    if (off) {
        tm_board_power_off();
    } else {
        esp_restart();
    }
}

static void leave(bool off) {
    firmware_check_restart_asked();         /* asked for: a firmware still proving itself is kept, if it may be */
    const esp_timer_create_args_t args = {.callback = leave_cb, .arg = off ? (void *)1 : NULL, .name = "tm_leave"};
    esp_timer_handle_t t;
    if (esp_timer_create(&args, &t) == ESP_OK) {
        esp_timer_start_once(t, LEAVE_US);
    }
}

void tm_platform_power_off(void) {
    leave(true);
}

void tm_platform_reboot(void) {
    leave(false);
}

/* ---- the buzz ------------------------------------------------------------------------------------------------------- */

static esp_timer_handle_t s_buzz_off;

static void buzz_off_cb(void *arg) {
    (void)arg;
    tm_board_motor(0);
}

void tm_platform_buzz(uint32_t ms) {
    if (!s_buzz_off) {
        const esp_timer_create_args_t args = {.callback = buzz_off_cb, .name = "tm_buzz"};
        if (esp_timer_create(&args, &s_buzz_off) != ESP_OK) {
            return;
        }
    }
    esp_timer_stop(s_buzz_off);
    tm_board_motor(BUZZ_DUTY);
    esp_timer_start_once(s_buzz_off, (uint64_t)ms * 1000);
}
