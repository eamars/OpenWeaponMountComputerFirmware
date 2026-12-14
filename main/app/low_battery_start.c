#include "low_battery_start.h"

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"

#include "boot_screen.h"
#include "pmic_axp2101.h"

#define TAG "LowBatteryStart"

#define START_PRESS_PCT     10      // from here a press starts the unit
#define START_AUTO_PCT      30      // on a charger it starts by itself here
#define POLL_MS             250     // how often the wait looks at the charge, the button and the touch
#define DARK_AFTER_MS       30000   // the screen goes dark after this long untouched
#define TOO_LOW_SHOW_MS     3000    // "Too low to start" stays this long
#define NOT_CHARGING_MS     10000   // the battery discharging this long while it waits: the charger is gone

#define LINE_WAIT       "Charging"
#define LINE_READY      "Press to start"
#define LINE_TOO_LOW    "Too low to start"


low_battery_start_e low_battery_start_decide(void) {
    // Only a start from no power: a restart (an update, a skin, a crash) is the firmware's own, and goes on
    if (esp_reset_reason() != ESP_RST_POWERON) {
        return LOW_BATTERY_START_GO;
    }
    const axp2101_status_t status = pmic_get_status();
    const int pct = status.battery_percentage;
    if (!status.valid || pct < 0) {
        return LOW_BATTERY_START_GO;
    }
    const bool key = pmic_powered_on_by_key();
    // A start by a plug-in is on a charger, whatever a bouncing contact reads this moment (the pogo pins: their
    // bounce when pulled out is a plug-in too); if the charger is really gone, the wait finds out
    const bool on_battery = key && status.is_discharging;
    low_battery_start_e decision;
    if (on_battery) {
        // A press from 10% starts it; under 10% it would only run down to the cut at 5%
        decision = pct >= START_PRESS_PCT ? LOW_BATTERY_START_GO : LOW_BATTERY_START_TOO_FLAT;
    }
    else if (pct >= START_AUTO_PCT || (key && pct >= START_PRESS_PCT)) {
        decision = LOW_BATTERY_START_GO;
    }
    else {
        decision = LOW_BATTERY_START_WAIT;
    }
    ESP_LOGI(TAG, "%d%%, %s, by %s: %s", pct, status.is_discharging ? "discharging" : "not discharging",
             key ? "a press" : "a plug-in",
             decision == LOW_BATTERY_START_GO ? "start" : decision == LOW_BATTERY_START_WAIT ? "wait" : "too flat");
    return decision;
}


static void power_off(pmic_power_off_way_e way) {
    pmic_request_power_off(way);
    while (true) {
        vTaskDelay(portMAX_DELAY);
    }
}


static void too_flat(void) {
    const axp2101_status_t status = pmic_get_status();
    boot_screen_charge_show(status.battery_percentage, LINE_TOO_LOW, true, false);
    vTaskDelay(pdMS_TO_TICKS(TOO_LOW_SHOW_MS));
    ESP_LOGW(TAG, "Too flat to start (%d%%): powering off", status.battery_percentage);
    power_off(PMIC_POWER_OFF_TOO_FLAT);
}


static uint32_t inactive_ms(void) {
    lvgl_port_lock(0);
    const uint32_t ms = lv_display_get_inactive_time(NULL);
    lvgl_port_unlock();
    return ms;
}


// Charging on the boot screen until a press from 10% or the charge at 30%; the screen dark when left alone
static void wait_for_charge(void) {
    uint32_t presses = pmic_power_key_presses();
    int64_t now_us = esp_timer_get_time();
    int64_t active_us = now_us;         // the last press or touch
    int64_t too_low_until_us = 0;
    int64_t discharging_since_us = 0;
    bool dark = false;

    while (true) {
        now_us = esp_timer_get_time();
        const axp2101_status_t status = pmic_get_status();
        const int pct = status.battery_percentage;
        if (pct >= START_AUTO_PCT) {
            ESP_LOGI(TAG, "Charged to %d%%: starting", pct);
            break;
        }

        const uint32_t pressed = pmic_power_key_presses();
        if (pressed != presses) {
            presses = pressed;
            active_us = now_us;
            if (pct >= START_PRESS_PCT) {
                ESP_LOGI(TAG, "A press at %d%%: starting", pct);
                break;
            }
            too_low_until_us = now_us + TOO_LOW_SHOW_MS * 1000LL;
        }
        if (inactive_ms() < 2 * POLL_MS) {
            active_us = now_us;
        }

        // The charger taken away, or too weak to charge it: waiting would only run it down
        if (!status.is_discharging) {
            discharging_since_us = 0;
        }
        else if (discharging_since_us == 0) {
            discharging_since_us = now_us;
        }
        else if (now_us - discharging_since_us >= NOT_CHARGING_MS * 1000LL) {
            ESP_LOGW(TAG, "Not charging while it waits (%d%%): powering off", pct);
            power_off(PMIC_POWER_OFF_NOT_CHARGING);
        }

        const bool too_low = now_us < too_low_until_us;
        boot_screen_charge_show(pct, too_low ? LINE_TOO_LOW : pct < START_PRESS_PCT ? LINE_WAIT : LINE_READY, too_low,
                                !status.is_discharging);
        const bool want_dark = !too_low && now_us - active_us >= DARK_AFTER_MS * 1000LL;
        if (want_dark != dark) {
            dark = want_dark;
            boot_screen_set_dark(dark);
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
    boot_screen_charge_done();
}


void low_battery_start_run(low_battery_start_e decision) {
    if (decision == LOW_BATTERY_START_TOO_FLAT) {
        too_flat();
    }
    else if (decision == LOW_BATTERY_START_WAIT) {
        wait_for_charge();
    }
}
