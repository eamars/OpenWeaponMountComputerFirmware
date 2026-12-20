#include "pmic_axp2101.h"

#include "app_cfg.h"
#include "common.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"

// The PMIC service's stored settings: charging (applied by the service) and the idle and power-off timeouts (used by
// low power). The Power page (power_page.c) shows and edits them; the service owns them and loads them at its init.
// Also why the firmware last powered the unit off (ADR-033), saved before it does and read once at the next start.

#define NVS_NAMESPACE "PMG"
#define POWER_OFF_NAMESPACE "PWROFF"

#define TAG "PowerOff"

HEAPS_CAPS_ATTR power_management_config_t power_management_config;
const power_management_config_t default_power_management_config = {
    .vbus_current_limit = PMIC_VBUS_CURRENT_LIMIT_1000MA,  // the running unit shares it with the charge (ADR-009)
    .battery_charge_current = PMIC_BATTERY_CHARGE_CURRENT_500MA,
    .battery_charge_voltage = PMIC_BATTERY_CHARGE_VOLTAGE_4V2,
    .idle_timeout = IDLE_TIMEOUT_5_MIN,
    .sleep_timeout = SLEEP_TIMEOUT_5_HRS,  // a long wait between stages ends idle, not off (ADR-009)
};



esp_err_t save_pmic_config() {
    return save_config(NVS_NAMESPACE, &power_management_config, sizeof(power_management_config));
}


esp_err_t load_pmic_config() {
    return load_config(NVS_NAMESPACE, &power_management_config, &default_power_management_config, sizeof(power_management_config));
}

uint32_t idle_timeout_to_secs(idle_timeout_t timeout) {
    switch (timeout) {
        case IDLE_TIMEOUT_NEVER:
            return 0;
        case IDLE_TIMEOUT_1_MIN:
            return 60;
        case IDLE_TIMEOUT_5_MIN:
            return 300;
        case IDLE_TIMEOUT_10_MIN:
            return 600;
        case IDLE_TIMEOUT_10_SEC:
            return 10;
        default:
            return 0;
    }

    return 0;
}

uint32_t sleep_timeout_to_secs(sleep_timeout_t timeout) {
    switch (timeout) {
        case SLEEP_TIMEOUT_NEVER:
            return 0;
        case SLEEP_TIMEOUT_1_HRS:
            return 60 * 60;
        case SLEEP_TIMEOUT_2_HRS:
            return 60 * 60 * 2;
        case SLEEP_TIMEOUT_5_HRS:
            return 60 * 60 * 5;
        case SLEEP_TIMEOUT_1_MIN:
            return 60;
        default:
            return 0;
    }

    return 0;
}


// Why the firmware last powered the unit off (ADR-033). Zeroed before it is filled, so its CRC covers no stray padding
typedef struct {
    uint32_t uptime_s;
    uint16_t vbat_mv;
    uint8_t way;        // pmic_power_off_way_e
    int8_t soc;         // %, -1 when the gauge gave none
    uint8_t usb;
    uint8_t reserved[3];
} power_off_record_t;

static const power_off_record_t no_power_off_record = {0};

// Set once at start-up, before any task reads it
static char last_power_off_text[80];


static const char *power_off_way_name(uint8_t way) {
    switch (way) {
        case PMIC_POWER_OFF_MENU:
            return "menu";
        case PMIC_POWER_OFF_SLEEP:
            return "sleep";
        case PMIC_POWER_OFF_LOW_BATTERY:
            return "low_battery";
        case PMIC_POWER_OFF_TOO_FLAT:
            return "too_flat";
        case PMIC_POWER_OFF_NOT_CHARGING:
            return "not_charging";
        default:
            return "unknown";
    }
}


esp_err_t pmic_power_off_record_save(pmic_power_off_way_e way, int soc, uint16_t vbat_mv, bool usb) {
    power_off_record_t record;
    memset(&record, 0, sizeof(record));
    record.uptime_s = (uint32_t) (esp_timer_get_time() / 1000000);
    record.vbat_mv = vbat_mv;
    record.way = (uint8_t) way;
    record.soc = (int8_t) (soc < 0 ? -1 : soc > 100 ? 100 : soc);
    record.usb = usb ? 1 : 0;
    return save_config(POWER_OFF_NAMESPACE, &record, sizeof(record));
}


void pmic_power_off_record_take(void) {
    power_off_record_t record;
    if (load_config(POWER_OFF_NAMESPACE, &record, &no_power_off_record, sizeof(record)) != ESP_OK) {
        memset(&record, 0, sizeof(record));
    }
    if (record.way != PMIC_POWER_OFF_NONE) {
        // Read once: a later start must not report it again
        power_off_record_t cleared = no_power_off_record;
        (void) save_config(POWER_OFF_NAMESPACE, &cleared, sizeof(cleared));
    }

    // Only a start from no power follows a power-off; after any other reset a record is from a power-off that did not
    // happen
    if (esp_reset_reason() != ESP_RST_POWERON) {
        last_power_off_text[0] = '\0';
        return;
    }
    if (record.way == PMIC_POWER_OFF_NONE) {
        // The PMIC's own reason is added once it has been read (pmic_power_off_record_note_pmic)
        snprintf(last_power_off_text, sizeof(last_power_off_text), "off=none");
        return;
    }
    snprintf(last_power_off_text, sizeof(last_power_off_text), "off=%s soc=%d vbat=%u usb=%u ran_s=%lu",
             power_off_way_name(record.way), (int) record.soc, (unsigned) record.vbat_mv, (unsigned) record.usb,
             (unsigned long) record.uptime_s);
    ESP_LOGI(TAG, "Powered off by the firmware: %s", last_power_off_text);
}


void pmic_power_off_record_note_pmic(uint8_t pwroff_status) {
    // Only where the firmware did not power off: the PMIC's own reason (reg 0x21, the last power-off's; datasheet
    // 6.13.2.18). "software" here would be a power-off by the firmware whose record failed
    if (strcmp(last_power_off_text, "off=none") != 0) {
        return;
    }
    static const char * const names[8] = {"button", "software", "en_low", "vsys_low", "vbus_high", "dcdc_low",
                                           "dcdc_high", "die_hot"};
    size_t len = strlen(last_power_off_text);
    len += (size_t) snprintf(last_power_off_text + len, sizeof(last_power_off_text) - len, " pmic=");
    bool first = true;
    for (int bit = 0; bit < 8 && len < sizeof(last_power_off_text); bit++) {
        if (pwroff_status & (1u << bit)) {
            len += (size_t) snprintf(last_power_off_text + len, sizeof(last_power_off_text) - len, "%s%s",
                                     first ? "" : "+", names[bit]);
            first = false;
        }
    }
    if (first && len < sizeof(last_power_off_text)) {
        snprintf(last_power_off_text + len, sizeof(last_power_off_text) - len, "-");
    }
    ESP_LOGW(TAG, "The power went without the firmware switching it off: %s", last_power_off_text);
}


const char *pmic_last_power_off(void) {
    return last_power_off_text;
}
