#include "bt_host.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "bt_host_port.h"

#define TAG "bt_host"

#define SERVED_MAX 3
#define SYNC_TIMEOUT_MS 5000
#define LET_GO_TIMEOUT_MS 6000          // a sharer ends its connections first
#define TURN_MS 1500                    // each advertisement's turn while there are two

void ble_store_config_init(void);       // NimBLE's bonds, in NVS; its header does not say it

static const struct ble_gatt_svc_def * served[SERVED_MAX];
static int served_count = 0;
static const char * shared_name = "OWMC";

static SemaphoreHandle_t gate = NULL;   // the users, and the stack's start and stop
static SemaphoreHandle_t synced = NULL;
static SemaphoreHandle_t seeking = NULL;
static int users = 0;
static bool alone_up = false;
static volatile bool alone_wanted = false;

static SemaphoreHandle_t advert_lock = NULL;    // recursive: a connection's event may ask to advertise again
static struct {
    bool wanted;
    bt_advert_t advert;
} adverts[BT_ADVERT_COUNT];
static int advert_now = -1;
static struct ble_npl_callout turn;


// Made once, by whoever is first at start-up: bt_host_serve, before any task uses it
static void make_once(void) {
    if (gate == NULL) {
        gate = xSemaphoreCreateMutex();
        synced = xSemaphoreCreateBinary();
        seeking = xSemaphoreCreateBinary();
        advert_lock = xSemaphoreCreateRecursiveMutex();
        configASSERT(gate != NULL && synced != NULL && seeking != NULL && advert_lock != NULL);
        xSemaphoreGive(seeking);
    }
}


void bt_host_serve(const struct ble_gatt_svc_def * services) {
    make_once();
    configASSERT(served_count < SERVED_MAX);
    served[served_count++] = services;
}


void bt_host_set_name(const char * name) {
    shared_name = name;
}


/*
----------------------------------------------------
Advertising: one at a time, turn about
----------------------------------------------------
*/

static void advert_turn(bool next);


static int advert_event(struct ble_gap_event * event, void * arg) {
    const int who = (int) (intptr_t) arg;
    if (event->type == BLE_GAP_EVENT_CONNECT) {
        xSemaphoreTakeRecursive(advert_lock, portMAX_DELAY);
        adverts[who].wanted = false;            // the controller stopped it as it connected
        advert_now = advert_now == who ? -1 : advert_now;
        advert_turn(false);
        xSemaphoreGiveRecursive(advert_lock);
    }
    else if (event->type == BLE_GAP_EVENT_ADV_COMPLETE) {
        // Taken off the air by the host itself: it stops advertising while it changes its bonds. Started again
        xSemaphoreTakeRecursive(advert_lock, portMAX_DELAY);
        advert_now = advert_now == who ? -1 : advert_now;
        advert_turn(false);
        xSemaphoreGiveRecursive(advert_lock);
        return 0;
    }
    return adverts[who].advert.event(event, NULL);
}


// The controller takes a random address only while nothing is on the air: set once, unless another is asked for
static int set_random(const uint8_t * address) {
    uint8_t now[6];
    if (ble_hs_id_copy_addr(BLE_ADDR_RANDOM, now, NULL) == 0 && memcmp(now, address, sizeof(now)) == 0) {
        return 0;
    }
    return ble_hs_id_set_rnd(address);
}


static int advert_start(int who) {
    const bt_advert_t * a = &adverts[who].advert;
    int rc = a->own_addr_type == BLE_OWN_ADDR_RANDOM ? set_random(a->random) : 0;
    rc = rc != 0 ? rc : ble_gap_adv_set_data(a->data, a->data_len);
    rc = rc != 0 ? rc : ble_gap_adv_rsp_set_data(a->rsp, a->rsp_len);
    if (rc == 0) {
        struct ble_gap_adv_params params = {
            .conn_mode = BLE_GAP_CONN_MODE_UND,
            .disc_mode = BLE_GAP_DISC_MODE_GEN,
            .itvl_min = BLE_GAP_ADV_ITVL_MS(a->interval_ms),
            .itvl_max = BLE_GAP_ADV_ITVL_MS(a->interval_ms),
        };
        rc = ble_gap_adv_start(a->own_addr_type, NULL, BLE_HS_FOREVER, &params, advert_event, (void *) (intptr_t) who);
    }
    if (rc != 0) {
        ESP_LOGW(TAG, "advertising (%d) failed: %d", who, rc);
    }
    return rc;
}


// advert_lock held. The advertisement on the air is one still wanted; next: the other's turn, if it wants one
static void advert_turn(bool next) {
    int pick = advert_now >= 0 && adverts[advert_now].wanted && !next ? advert_now : -1;
    int count = 0;
    for (int i = 1; i <= BT_ADVERT_COUNT; i++) {
        const int who = (advert_now + i + BT_ADVERT_COUNT) % BT_ADVERT_COUNT;
        count += adverts[who].wanted;
        pick = pick < 0 && adverts[who].wanted ? who : pick;
    }
    if (pick != advert_now) {
        if (advert_now >= 0) {
            ble_gap_adv_stop();
        }
        advert_now = pick >= 0 && advert_start(pick) == 0 ? pick : -1;
    }
    if (count > 1 || (count > 0 && advert_now < 0)) {      // two, or one that did not start: tried again
        ble_npl_callout_reset(&turn, ble_npl_time_ms_to_ticks32(TURN_MS));
    }
}


static void turn_over(struct ble_npl_event * event) {
    xSemaphoreTakeRecursive(advert_lock, portMAX_DELAY);
    advert_turn(true);
    xSemaphoreGiveRecursive(advert_lock);
}


int bt_host_advertise(bt_advert_who_t who, const bt_advert_t * advert) {
    int rc = 0;
    xSemaphoreTakeRecursive(advert_lock, portMAX_DELAY);
    if (users > 0) {
        if (advert_now == who) {
            ble_gap_adv_stop();                 // what it says may have changed
            advert_now = -1;
        }
        adverts[who].wanted = advert != NULL;
        if (advert != NULL) {
            adverts[who].advert = *advert;
        }
        advert_turn(false);
        rc = advert != NULL && advert_now < 0 ? BLE_HS_EUNKNOWN : 0;
    }
    xSemaphoreGiveRecursive(advert_lock);
    return rc;
}


/*
----------------------------------------------------
Seeking
----------------------------------------------------
*/

bool bt_host_seek(uint32_t wait_ms) {
    return xSemaphoreTake(seeking, pdMS_TO_TICKS(wait_ms)) == pdTRUE;
}


void bt_host_seek_end(void) {
    xSemaphoreGive(seeking);
}


/*
----------------------------------------------------
Pairing by a number
----------------------------------------------------
*/

void bt_host_compare_numbers(bool on) {
    ble_hs_cfg.sm_io_cap = on ? BLE_HS_IO_DISPLAY_YESNO : BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_mitm = on;
}


/*
----------------------------------------------------
Up and down
----------------------------------------------------
*/

static void on_sync(void) {
    xSemaphoreGive(synced);
}


static void on_reset(int reason) {
    ESP_LOGW(TAG, "the host was reset: %d", reason);
}


static void host_task(void * param) {
    nimble_port_run();                          // returns after nimble_port_stop()
    nimble_port_freertos_deinit();
}


static void stop(void) {
    ble_npl_callout_stop(&turn);
    if (nimble_port_stop() == 0) {
        ble_npl_callout_deinit(&turn);
        nimble_port_deinit();
        bt_host_port_down();
    }
    else {
        ESP_LOGE(TAG, "nimble_port_stop failed");
    }
}


static esp_err_t start(const struct ble_gatt_svc_def * alone, const char * alone_name) {
    esp_err_t ret = bt_host_port_up();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "the controller: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = nimble_port_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "nimble_port_init: %s", esp_err_to_name(ret));
        bt_host_port_down();
        return ret;
    }
    // The link's bonds (link.md, Linked once): LE Secure Connections, no code to type. A Kestrel asks for none
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_sc = 1;
    bt_host_compare_numbers(false);
    ble_hs_cfg.sm_our_key_dist = ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    int rc = 0;
    for (int i = 0; i < (alone != NULL ? 1 : served_count) && rc == 0; i++) {
        const struct ble_gatt_svc_def * services = alone != NULL ? alone : served[i];
        rc = ble_gatts_count_cfg(services);
        rc = rc != 0 ? rc : ble_gatts_add_svcs(services);
    }
    rc = rc != 0 ? rc : ble_svc_gap_device_name_set(alone != NULL ? alone_name : shared_name);
    if (rc != 0) {
        ESP_LOGE(TAG, "the services: %d", rc);
        nimble_port_deinit();
        bt_host_port_down();
        return ESP_FAIL;
    }
    ble_store_config_init();
    memset(adverts, 0, sizeof(adverts));
    advert_now = -1;
    ble_npl_callout_init(&turn, nimble_port_get_dflt_eventq(), turn_over, NULL);
    xSemaphoreTake(synced, 0);
    nimble_port_freertos_init(host_task);
    if (xSemaphoreTake(synced, pdMS_TO_TICKS(SYNC_TIMEOUT_MS)) != pdTRUE) {
        ESP_LOGE(TAG, "the host did not start");
        stop();
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}


esp_err_t bt_host_open(const struct ble_gatt_svc_def * alone, const char * alone_name) {
    esp_err_t ret = ESP_ERR_INVALID_STATE;
    if (alone != NULL) {
        alone_wanted = true;
    }
    const TickType_t since = xTaskGetTickCount();
    while (true) {
        xSemaphoreTake(gate, portMAX_DELAY);
        if (alone != NULL ? users == 0 : !alone_up && !alone_wanted) {
            ret = users > 0 ? ESP_OK : start(alone, alone_name);
            if (ret == ESP_OK) {
                users++;
                alone_up = alone != NULL;
            }
            xSemaphoreGive(gate);
            break;
        }
        xSemaphoreGive(gate);
        if (alone == NULL) {
            break;
        }
        if (xTaskGetTickCount() - since > pdMS_TO_TICKS(LET_GO_TIMEOUT_MS)) {
            ret = ESP_ERR_TIMEOUT;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (alone != NULL) {
        alone_wanted = false;                   // from here alone_up keeps the others out
    }
    return ret;
}


void bt_host_close(void) {
    xSemaphoreTake(gate, portMAX_DELAY);
    configASSERT(users > 0);
    if (--users == 0) {
        ble_gap_adv_stop();
        stop();
        alone_up = false;
    }
    xSemaphoreGive(gate);
}


bool bt_host_wanted_alone(void) {
    return alone_wanted;
}
