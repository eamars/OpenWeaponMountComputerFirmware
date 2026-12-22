// The stage a planning station sent, and this unit's side of the link (components/link_service, link_port.h): it tells
// its card, and takes the station's stages.

#include "station_stage.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "common.h"
#include "link_port.h"
#include "link_service.h"
#include "ota_mode.h"
#include "wifi.h"

#define TAG "station_stage"
#define NVS_NAMESPACE "STATION"

typedef struct {
    uint8_t on_card;                // the card holds `stage`
    uint8_t reserved[3];
    uint32_t pulled_from, pulled_rev;       // the last one pulled, on the card still or not
    station_stage_t stage;
} kept_t;
static const kept_t kept_none = {.stage = {.number = -1, .time_s = -1}};
EXT_RAM_BSS_ATTR static kept_t kept;

static SemaphoreHandle_t lock = NULL;
EXT_RAM_BSS_ATTR static ol_stage_t sent;
static uint32_t sent_from = 0;      // the station it is from; 0: none
static atomic_uint changes;
static atomic_uint asking;          // the station that asks to be linked; 0: none
static atomic_int card_rows;
static atomic_bool card_letters;


static void save(void) {
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_config(NVS_NAMESPACE, &kept, sizeof(kept)));
}


void station_stage_init(void) {
    lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(lock == NULL ? ESP_ERR_NO_MEM : ESP_OK);
    load_config(NVS_NAMESPACE, &kept, &kept_none, sizeof(kept));
}


uint32_t station_stage_changes(void) {
    return atomic_load(&changes);
}


station_sent_t station_stage_sent(ol_stage_t * stage) {
    xSemaphoreTake(lock, portMAX_DELAY);
    station_sent_t is = STATION_SENT_NONE;
    if (sent_from != 0) {
        *stage = sent;
        const bool same = kept.pulled_from == sent_from && kept.pulled_rev == sent.rev;
        is = same ? kept.on_card ? STATION_SENT_ON_CARD : STATION_SENT_PULLED :
             kept.pulled_from == sent_from && kept.stage.number == sent.number &&
             strcmp(kept.stage.name, sent.name) == 0 ? STATION_SENT_AGAIN : STATION_SENT_NEW;
    }
    xSemaphoreGive(lock);
    return is;
}


bool station_stage_on_card(station_stage_t * stage) {
    xSemaphoreTake(lock, portMAX_DELAY);
    const bool on = kept.on_card != 0;
    if (on) {
        *stage = kept.stage;
    }
    xSemaphoreGive(lock);
    return on;
}


void station_stage_pulled(const ol_stage_t * stage) {
    xSemaphoreTake(lock, portMAX_DELAY);
    kept.on_card = 1;
    kept.pulled_from = kept.stage.from = sent_from;
    kept.pulled_rev = kept.stage.rev = stage->rev;
    kept.stage.number = stage->number;
    kept.stage.time_s = stage->time_s;
    snprintf(kept.stage.name, sizeof(kept.stage.name), "%s", stage->name);
    save();
    xSemaphoreGive(lock);
    atomic_fetch_add(&changes, 1);
    link_service_changed(OL_CARD);
}


void station_stage_off_card(void) {
    xSemaphoreTake(lock, portMAX_DELAY);
    const bool was = kept.on_card != 0;
    if (was) {
        kept.on_card = 0;
        save();
    }
    xSemaphoreGive(lock);
    if (was) {
        atomic_fetch_add(&changes, 1);
        link_service_changed(OL_CARD);
    }
}


void station_stage_card_is(int rows, bool letters) {
    atomic_store(&card_rows, rows);
    atomic_store(&card_letters, letters);
    link_service_changed(OL_CARD);
}


uint32_t station_stage_asking(void) {
    return atomic_load(&asking);
}


void station_stage_forget(void) {
    xSemaphoreTake(lock, portMAX_DELAY);
    sent_from = 0;
    xSemaphoreGive(lock);
    atomic_fetch_add(&changes, 1);
}


void station_stage_title(char * out, size_t size, int number, const char * name) {
    const bool named = name != NULL && name[0] != '\0';
    if (number >= 0) {
        snprintf(out, size, "Stage %d%s%s", number, named ? ", " : "", named ? name : "");
    }
    else {
        snprintf(out, size, "%s", named ? name : "Practice");
    }
}


/*
----------------------------------------------------
The link's port
----------------------------------------------------
*/

const link_self_t * link_port_self(void) {
    static link_self_t self = {.kind = OL_RIFLE, .tells = OL_CARD, .wants = OL_STAGE, .reaches = 0};
    self.version = esp_app_get_description()->version;
    return &self;
}


bool link_port_blocked(void) {
    return wifi_get_status().state == WIRELESS_STATE_PROVISIONING || ota_mode_is_active();
}


size_t link_port_thing(ol_thing_t thing, char * out, size_t size) {
    if (thing != OL_CARD) {
        return (size_t) snprintf(out, size, "null");
    }
    station_stage_t held;
    ol_card_t card = {.rows = atomic_load(&card_rows), .letters = atomic_load(&card_letters)};
    card.has_stage = station_stage_on_card(&held);
    if (card.has_stage) {
        card.from = held.from;
        card.rev = held.rev;
    }
    return ol_card_write(&card, out, size);
}


void link_port_told(ol_kind_t from, uint32_t number, ol_thing_t thing, const char * is, size_t len, uint32_t at_ms) {
    if (from != OL_STATION || thing != OL_STAGE) {
        return;
    }
    static EXT_RAM_BSS_ATTR ol_stage_t told;        // the link's task only
    const bool there = len > 0 && ol_stage_read(is, len, &told);
    if (len > 0 && !there) {
        ESP_LOGW(TAG, "a stage that does not read: the one before stands");
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    sent_from = there ? number : 0;
    if (there) {
        sent = told;
    }
    xSemaphoreGive(lock);
    atomic_fetch_add(&changes, 1);
    if (there) {
        ESP_LOGI(TAG, "stage %d (rev %lu), %d rows, %d s", told.number, (unsigned long) told.rev, told.n_rows, told.time_s);
    }
    else {
        ESP_LOGI(TAG, "no stage sent");
    }
}


void link_port_question(bool open, ol_kind_t from, uint32_t number) {
    atomic_store(&asking, open && from == OL_STATION ? number : 0);
    if (open && from != OL_STATION) {
        link_service_answer(false);     // a shot timer's link comes with ADR-037
    }
}
