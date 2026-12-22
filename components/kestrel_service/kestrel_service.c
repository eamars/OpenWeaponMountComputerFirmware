#include "kestrel_service.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "esp_timer.h"

#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "common.h"
#include "kestrel_port.h"

// Its buffers and its task's stack in PSRAM where the device allows them there, as the unit has had them
#define HEAPS_CAPS_ATTR EXT_RAM_BSS_ATTR
#if CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM
#define HEAPS_CAPS_ALLOC_DEFAULT_FLAGS MALLOC_CAP_SPIRAM
#else
#define HEAPS_CAPS_ALLOC_DEFAULT_FLAGS (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)
#endif

#define TAG "Kestrel"
#define NVS_NAMESPACE "KESTREL"

// Timeouts, ms
#define KESTREL_SYNC_TIMEOUT_MS         5000
#define KESTREL_CONNECT_TIMEOUT_MS      60000   // long enough to pick the HUD on the Kestrel the first time
#define KESTREL_SUBSCRIBE_TIMEOUT_MS    10000
#define KESTREL_OPEN_TIMEOUT_MS         10000
#define KESTREL_REPLY_TIMEOUT_MS        8000
#define KESTREL_TARGET_TIMEOUT_MS       10000
#define KESTREL_INDICATE_TIMEOUT_MS     2000
#define KESTREL_DISCONNECT_TIMEOUT_MS   2000
#define KESTREL_PHONE_CONNECT_TIMEOUT_MS 15000  // phone mode: the Kestrel answers at once when it advertises
#define KESTREL_SEARCH_MS               8000
#define KESTREL_GATTC_TIMEOUT_MS        3000

#define KESTREL_CHUNK 20                // ATT MTU 23: the Kestrel does not exchange the MTU (ICD H-4)
#define KESTREL_RX_STREAM_BYTES 2048

HEAPS_CAPS_ATTR kestrel_settings_t kestrel_settings;
static const kestrel_settings_t kestrel_settings_default = {
    .mode = KESTREL_MODE_OFF,
};

static TaskHandle_t service_task = NULL;
static SemaphoreHandle_t status_mutex = NULL;
HEAPS_CAPS_ATTR static kestrel_status_t status;
static uint8_t pull_count = KL_TARGET_COUNT;   // the targets the running pull reads
// What the running pull reads: the targets (and one live solution after them), the selected gun, or a live solution
typedef enum {
    PULL_TARGETS,
    PULL_RIFLE,
    PULL_LIVE,
    PULL_GUNS,          // every gun, for picking (ADR-027 step 6)
} pull_kind_t;
static pull_kind_t pull_kind = PULL_TARGETS;
static kestrel_live_listener_t live_listener = NULL;
static kestrel_rifle_listener_t rifle_listener = NULL;
// The rifle read's buffers, used by the service's task only
HEAPS_CAPS_ATTR static uint8_t gun_parts[KL_GUN_PARTS_SIZE];
HEAPS_CAPS_ATTR static uint8_t gun_record[KL_GUN_RECORD_SIZE];
// The guns read for picking (ADR-027 step 6), by slot, held until the next read; the live solution read with them
HEAPS_CAPS_ATTR static uint8_t gun_list[KESTREL_GUN_LIST_MAX][KL_GUN_RECORD_SIZE];
static kl_live_t gun_list_live;
static bool gun_list_live_ok = false;
static kestrel_gun_listed_t gun_listed = NULL;
_Static_assert(KESTREL_GUN_LIST_MAX <= 32, "a bit for each slot in guns_read");
static volatile bool guns_stop = false;     // Stop: the read ends after the gun being read
static bool run_is_guns = false;
static uint32_t keep_slots = 0;
static int keep_in_use = -1;

// Link events from the NimBLE host task to the service task
#define EV_SYNCED       (1 << 0)
#define EV_CONNECTED    (1 << 1)
#define EV_DISCONNECTED (1 << 2)
#define EV_SUBSCRIBED   (1 << 3)
#define EV_CONNECT_FAILED (1 << 4)
#define EV_SEARCH_DONE  (1 << 5)
#define EV_CANCEL       (1 << 8)  // the settings the job started with changed; outside stack_start's clear
static EventGroupHandle_t link_events = NULL;
static StreamBufferHandle_t rx_stream = NULL;
static SemaphoreHandle_t indicate_done = NULL;
static volatile int indicate_status = 0;
static volatile uint16_t conn_handle = BLE_HS_CONN_HANDLE_NONE;

// Phone mode: this unit is the central and talks to the Kestrel's own LiNK service as a GATT client
static bool central = false;
// The settings the running pull or search started with: it uses these, not the page's, and ends when the page's
// change (kestrel_settings_changed)
static kestrel_settings_t run_settings;
static bool run_is_search = false;
static uint16_t peer_svc_end;
static uint16_t peer_out_handle;    // 85920100, indications from the Kestrel
static uint16_t peer_in_handle;     // 85920200, writes to the Kestrel
static uint16_t peer_cccd_handle;
static SemaphoreHandle_t gattc_done = NULL;
static volatile int gattc_status = 0;

// Service requests
#define REQ_PULL   (1 << 0)
#define REQ_SEARCH (1 << 1)
#define REQ_STREAM (1 << 2)
#define REQ_RIFLE  (1 << 3)
#define REQ_LIVE   (1 << 4)
#define REQ_RECEIVE (1 << 5)
#define REQ_GUNS   (1 << 6)
#define REQ_KEEP   (1 << 7)

// Receiving from the Kestrel app (ADR-027 step 5): the unit as a meter, the app as its phone
#define KESTREL_RECEIVE_WAIT_MS (5 * 60 * 1000)    // with no phone connected, the receive ends
static bool run_is_receive = false;     // the running job is a receive: the Kestrel settings do not end it
static bool meter = false;              // the stack is up as a meter (the app's), not as a HUD
static bool erase_pending = false;      // the app asked to erase the meter's guns: the next gun taken replaces them
static kestrel_gun_lookup_t gun_lookup = NULL;
HEAPS_CAPS_ATTR static uint8_t upload[KL_GUN_UPLOAD_SIZE];
static char receive_name[24];           // "ELITE - " + serial (board 27.4)

static char hud_serial[8];              // 7 digits
static char hud_name[16];               // "HUD-" + serial

static const char * const phase_names[KESTREL_PHASE_COUNT] = {
    "start", "connect", "subscribe", "open", "auth", "info", "targets", "rifle", "live", "stop",
};


/*
----------------------------------------------------
Settings
----------------------------------------------------
*/

esp_err_t load_kestrel_settings(void) {
    esp_err_t ret = load_config(NVS_NAMESPACE, &kestrel_settings, &kestrel_settings_default, sizeof(kestrel_settings));
    if (kestrel_settings.mode > KESTREL_MODE_PHONE) {
        kestrel_settings.mode = KESTREL_MODE_OFF;
    }
    kestrel_settings.peer_name[KESTREL_NAME_SIZE - 1] = '\0';
    return ret;
}


void kestrel_settings_reset(void) {
    memcpy(&kestrel_settings, &kestrel_settings_default, sizeof(kestrel_settings));
}


esp_err_t save_kestrel_settings(void) {
    return save_config(NVS_NAMESPACE, &kestrel_settings, sizeof(kestrel_settings));
}


/*
----------------------------------------------------
Status
----------------------------------------------------
*/

const char * kestrel_phase_name(kestrel_phase_t phase) {
    return phase < KESTREL_PHASE_COUNT ? phase_names[phase] : "?";
}


kestrel_status_t kestrel_get_status(void) {
    kestrel_status_t copy;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    copy = status;
    xSemaphoreGive(status_mutex);
    return copy;
}


static void set_status(kestrel_pull_state_t state, const char * fmt, ...) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.state = state;
    va_list args;
    va_start(args, fmt);
    vsnprintf(status.message, sizeof(status.message), fmt, args);
    va_end(args);
    status.sequence++;
    xSemaphoreGive(status_mutex);
    ESP_LOGI(TAG, "%s", status.message);
}


void kestrel_hud_name(char * buf, size_t size) {
    snprintf(buf, size, "%s", hud_name);
}


/*
----------------------------------------------------
GATT: a HUD as the Kestrel expects it (ICD §14.3): Device Information, the HUD service and the LiNK service laid
out as the Kestrel's own; the Kestrel writes to 85920200 and takes indications on 85920100
----------------------------------------------------
*/

typedef enum {
    CHR_TABLE,
    CHR_LINK_OUT,
    CHR_LINK_IN,
    CHR_HUD_OUT,
    CHR_HUD_IN,
} chr_kind_t;

static uint16_t link_out_handle;
static uint16_t hud_out_handle;
HEAPS_CAPS_ATTR static uint8_t table_value[204];        // the Kestrel's own table is padded with ff; a HUD's content is unknown

static const char dis_manufacturer[] = "Kestrel by NK";
static const char dis_model[] = "0750L";
static const char dis_hardware[] = "Rev 1";
static const char dis_firmware[] = "0.26";

#define LINK_UUID(b12, b13) BLE_UUID128_INIT(0x03, 0xdb, 0x7a, 0x21, 0x1d, 0xac, 0x4a, 0xae, 0x83, 0x4b, 0x38, 0x03, \
                                             b12, b13, 0x92, 0x85)
#define HUD_UUID(b12, b13) BLE_UUID128_INIT(0x4e, 0x4b, 0x20, 0x48, 0x55, 0x44, 0x20, 0x4d, 0x41, 0x53, 0x53, 0x20, \
                                            b12, b13, 0x54, 0x41)
static const ble_uuid128_t link_svc_uuid = LINK_UUID(0x00, 0x00);
static const ble_uuid128_t link_table_uuid = LINK_UUID(0xff, 0xff);
static const ble_uuid128_t link_out_uuid = LINK_UUID(0x00, 0x01);
static const ble_uuid128_t link_in_uuid = LINK_UUID(0x00, 0x02);
static const ble_uuid128_t hud_svc_uuid = HUD_UUID(0x00, 0x00);
static const ble_uuid128_t hud_table_uuid = HUD_UUID(0xff, 0xff);
static const ble_uuid128_t hud_out_uuid = HUD_UUID(0x00, 0x01);
static const ble_uuid128_t hud_in_uuid = HUD_UUID(0x00, 0x02);


static int dis_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt * ctxt, void * arg) {
    if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    const char * text = arg;
    return os_mbuf_append(ctxt->om, text, strlen(text)) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}


static int chr_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt * ctxt, void * arg) {
    chr_kind_t kind = (chr_kind_t) (intptr_t) arg;

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        if (kind == CHR_TABLE) {
            return os_mbuf_append(ctxt->om, table_value, sizeof(table_value)) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
        }
        return 0;   // the channels read empty
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint8_t buf[64];
        uint16_t len = 0;
        if (ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof(buf), &len) != 0) {
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (kind == CHR_LINK_IN) {
            if (xStreamBufferSend(rx_stream, buf, len, 0) != len) {
                ESP_LOGW(TAG, "receive buffer full, %u bytes dropped", len);
            }
        }
        else {
            ESP_LOG_BUFFER_HEX_LEVEL(TAG "/hud", buf, len, ESP_LOG_DEBUG);
        }
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}


static const struct ble_gatt_svc_def gatt_services[] = {
    {
        // Device Information first: 16-bit UUIDs before the 128-bit services (ICD §14.3)
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = BLE_UUID16_DECLARE(0x180a),
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = BLE_UUID16_DECLARE(0x2a29), .access_cb = dis_access, .arg = (void *) dis_manufacturer, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = BLE_UUID16_DECLARE(0x2a24), .access_cb = dis_access, .arg = (void *) dis_model, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = BLE_UUID16_DECLARE(0x2a25), .access_cb = dis_access, .arg = (void *) hud_serial, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = BLE_UUID16_DECLARE(0x2a27), .access_cb = dis_access, .arg = (void *) dis_hardware, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = BLE_UUID16_DECLARE(0x2a26), .access_cb = dis_access, .arg = (void *) dis_firmware, .flags = BLE_GATT_CHR_F_READ },
            { 0 },
        },
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &hud_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = &hud_table_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_TABLE, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = &hud_out_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_HUD_OUT,
              .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY | BLE_GATT_CHR_F_INDICATE, .val_handle = &hud_out_handle },
            { .uuid = &hud_in_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_HUD_IN,
              .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP },
            { 0 },
        },
    },
    {
        // The LiNK service, required (ICD §14.1 H-5)
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &link_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = &link_table_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_TABLE, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = &link_out_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_LINK_OUT,
              .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY | BLE_GATT_CHR_F_INDICATE, .val_handle = &link_out_handle },
            { .uuid = &link_in_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_LINK_IN,
              .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP },
            { 0 },
        },
    },
    { 0 },
};


/*
GATT: a Kestrel 5700 as the Kestrel app expects it (ICD §2.1), for receiving guns from the app (ADR-027 step 5):
the LiNK service, Battery, Device Information and the live stream's service with its version only. Firmware 1.60,
the newest the app has offered a 5700AL, so it offers no update
*/
static const char meter_model[] = "5700AL";
static const char meter_hardware[] = "Rev 14";
static const char meter_firmware[] = "1.60";
static const char meter_stream_version[] = "0.09";
#define STREAM_UUID(b12, b13) BLE_UUID128_INIT(0xdb, 0x74, 0x38, 0x02, 0xec, 0x44, 0x4e, 0xb2, 0xa1, 0xde, 0xb4, 0xea, \
                                               b12, b13, 0x29, 0x03)
static const ble_uuid128_t stream_svc_uuid = STREAM_UUID(0x00, 0x00);
static const ble_uuid128_t stream_version_uuid = STREAM_UUID(0x00, 0x02);


static int battery_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt * ctxt, void * arg) {
    if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    const int percent = kestrel_port_battery_percent();
    const uint8_t level = (uint8_t) (percent < 0 ? 0 : percent > 100 ? 100 : percent);
    return os_mbuf_append(ctxt->om, &level, 1) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}


static const struct ble_gatt_svc_def meter_services[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &link_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = &link_table_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_TABLE, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = &link_out_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_LINK_OUT,
              .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_INDICATE, .val_handle = &link_out_handle },
            { .uuid = &link_in_uuid.u, .access_cb = chr_access, .arg = (void *) CHR_LINK_IN,
              .flags = BLE_GATT_CHR_F_WRITE },
            { 0 },
        },
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = BLE_UUID16_DECLARE(0x180f),
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = BLE_UUID16_DECLARE(0x2a19), .access_cb = battery_access, .flags = BLE_GATT_CHR_F_READ },
            { 0 },
        },
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = BLE_UUID16_DECLARE(0x180a),
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = BLE_UUID16_DECLARE(0x2a29), .access_cb = dis_access, .arg = (void *) dis_manufacturer, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = BLE_UUID16_DECLARE(0x2a24), .access_cb = dis_access, .arg = (void *) meter_model, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = BLE_UUID16_DECLARE(0x2a25), .access_cb = dis_access, .arg = (void *) hud_serial, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = BLE_UUID16_DECLARE(0x2a27), .access_cb = dis_access, .arg = (void *) meter_hardware, .flags = BLE_GATT_CHR_F_READ },
            { .uuid = BLE_UUID16_DECLARE(0x2a26), .access_cb = dis_access, .arg = (void *) meter_firmware, .flags = BLE_GATT_CHR_F_READ },
            { 0 },
        },
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &stream_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = &stream_version_uuid.u, .access_cb = dis_access, .arg = (void *) meter_stream_version, .flags = BLE_GATT_CHR_F_READ },
            { 0 },
        },
    },
    { 0 },
};


static int gap_event(struct ble_gap_event * event, void * arg);

// Advertising as a meter the Kestrel app lists (its scan, version 1.4.3): the live stream's service and NK's
// manufacturer data, whose first two bytes are the model code, 10 = 5700AL, one the app sends guns to; the name in
// the scan response. From a fixed random address made from the unit's own: a Kestrel paired with this unit as its
// HUD reconnects to the HUD's address as soon as it sees it (ICD H-1), and would take the link the phone needs
static int start_meter_advertising(void) {
    uint8_t adv[31];
    uint8_t rsp[31];
    size_t a = 0, r = 0;

    adv[a++] = 2; adv[a++] = BLE_HS_ADV_TYPE_FLAGS; adv[a++] = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    adv[a++] = 17; adv[a++] = BLE_HS_ADV_TYPE_COMP_UUIDS128;
    memcpy(&adv[a], stream_svc_uuid.value, 16); a += 16;
    static const uint8_t nk_meter[] = {0xea, 0x00, 0x0a, 0x00, 0xff, 0xff};
    adv[a++] = 1 + sizeof(nk_meter); adv[a++] = BLE_HS_ADV_TYPE_MFG_DATA;
    memcpy(&adv[a], nk_meter, sizeof(nk_meter)); a += sizeof(nk_meter);

    const size_t name_len = strlen(receive_name);
    rsp[r++] = 1 + name_len; rsp[r++] = BLE_HS_ADV_TYPE_COMP_NAME;
    memcpy(&rsp[r], receive_name, name_len); r += name_len;

    // A static random address: the two top bits set; not the public address's bytes
    uint8_t addr[6];
    int rc = ble_hs_id_copy_addr(BLE_ADDR_PUBLIC, addr, NULL);
    if (rc == 0) {
        addr[0] ^= 0x5a;
        addr[5] |= 0xc0;
        rc = ble_hs_id_set_rnd(addr);
    }
    if (rc == 0) {
        rc = ble_gap_adv_set_data(adv, a);
    }
    if (rc == 0) {
        rc = ble_gap_adv_rsp_set_data(rsp, r);
    }
    if (rc == 0) {
        struct ble_gap_adv_params params = {
            .conn_mode = BLE_GAP_CONN_MODE_UND,
            .disc_mode = BLE_GAP_DISC_MODE_GEN,
        };
        rc = ble_gap_adv_start(BLE_OWN_ADDR_RANDOM, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "advertising as a meter failed: %d", rc);
    }
    return rc;
}


// Advertising as a HUD the Kestrel lists and offers as available (ICD §14.3 step 1): the name in the
// advertisement; the HUD service and NK's manufacturer data in the scan response
static int start_advertising(void) {
    uint8_t adv[31];
    uint8_t rsp[31];
    size_t a = 0, r = 0;
    size_t name_len = strlen(hud_name);

    adv[a++] = 2; adv[a++] = BLE_HS_ADV_TYPE_FLAGS; adv[a++] = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    adv[a++] = 1 + name_len; adv[a++] = BLE_HS_ADV_TYPE_COMP_NAME;
    memcpy(&adv[a], hud_name, name_len); a += name_len;

    rsp[r++] = 17; rsp[r++] = BLE_HS_ADV_TYPE_COMP_UUIDS128;
    memcpy(&rsp[r], hud_svc_uuid.value, 16); r += 16;
    static const uint8_t nk_manufacturer[] = {0xea, 0x00, 0x0a, 0x00, 0xff, 0xff, 0xff, 0xff};
    rsp[r++] = 1 + sizeof(nk_manufacturer); rsp[r++] = BLE_HS_ADV_TYPE_MFG_DATA;
    memcpy(&rsp[r], nk_manufacturer, sizeof(nk_manufacturer)); r += sizeof(nk_manufacturer);

    int rc = ble_gap_adv_set_data(adv, a);
    if (rc == 0) {
        rc = ble_gap_adv_rsp_set_data(rsp, r);
    }
    if (rc == 0) {
        struct ble_gap_adv_params params = {
            .conn_mode = BLE_GAP_CONN_MODE_UND,
            .disc_mode = BLE_GAP_DISC_MODE_GEN,
        };
        rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "advertising failed: %d", rc);
    }
    return rc;
}


// A search result: Kestrels advertise NK's company id (0x00ea) and a name (ICD L1-1, "ELITE - <SERIAL>"); a
// HUD uses the same company id, so names starting "HUD-" are left out
// The advertisement and the scan response arrive as separate results, and the company id and the name may be in
// different ones, so each device's pieces are gathered by address and judged when the search ends
#define KESTREL_CANDIDATES_MAX 24
typedef struct {
    ble_addr_t addr;
    int8_t rssi;
    bool nk;            // NK's company id seen
    char name[KESTREL_NAME_SIZE];
} search_candidate_t;
HEAPS_CAPS_ATTR static search_candidate_t candidates[KESTREL_CANDIDATES_MAX];
static int candidate_count = 0;


static void search_result(const struct ble_gap_disc_desc * disc) {
    struct ble_hs_adv_fields fields;
    if (ble_hs_adv_parse_fields(&fields, disc->data, disc->length_data) != 0) {
        return;
    }
    bool nk = fields.mfg_data != NULL && fields.mfg_data_len >= 2 && fields.mfg_data[0] == 0xea &&
              fields.mfg_data[1] == 0x00;

    int slot = -1;
    for (int i = 0; i < candidate_count; i++) {
        if (ble_addr_cmp(&candidates[i].addr, &disc->addr) == 0) {
            slot = i;
        }
    }
    if (slot < 0) {
        if (candidate_count >= KESTREL_CANDIDATES_MAX || (!nk && fields.name == NULL)) {
            return;
        }
        slot = candidate_count++;
        memset(&candidates[slot], 0, sizeof(candidates[slot]));
        candidates[slot].addr = disc->addr;
    }
    candidates[slot].rssi = disc->rssi;
    candidates[slot].nk |= nk;
    if (fields.name != NULL) {
        size_t n = fields.name_len < KESTREL_NAME_SIZE - 1 ? fields.name_len : KESTREL_NAME_SIZE - 1;
        memcpy(candidates[slot].name, fields.name, n);
        candidates[slot].name[n] = '\0';
    }

    // A Kestrel (NK's company id and a name that is not a HUD's) is listed as soon as both are known, so the page
    // fills while the search runs (owner, 2026-11-07); a Kestrel already listed only updates its signal
    const search_candidate_t * c = &candidates[slot];
    if (!c->nk || c->name[0] == '\0' || strncmp(c->name, "HUD-", 4) == 0) {
        return;
    }
    int listed = -1;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    for (int i = 0; i < status.found_count; i++) {
        if (memcmp(status.found[i].addr, c->addr.val, 6) == 0) {
            listed = i;
        }
    }
    bool added = false;
    if (listed >= 0) {
        status.found[listed].rssi = c->rssi;
    }
    else if (status.found_count < KESTREL_FOUND_MAX) {
        int i = status.found_count++;
        status.found[i].addr_type = c->addr.type;
        memcpy(status.found[i].addr, c->addr.val, 6);
        status.found[i].rssi = c->rssi;
        snprintf(status.found[i].name, sizeof(status.found[i].name), "%s", c->name);
        status.found_id++;
        added = true;
    }
    int found = status.found_count;
    xSemaphoreGive(status_mutex);
    if (added) {
        set_status(KESTREL_PULL_RUNNING, "Searching: %d found", found);
    }
}


static int gap_event(struct ble_gap_event * event, void * arg) {
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        search_result(&event->disc);
        break;
    case BLE_GAP_EVENT_DISC_COMPLETE:
        xEventGroupSetBits(link_events, EV_SEARCH_DONE);
        break;
    case BLE_GAP_EVENT_NOTIFY_RX:
        // Phone mode: the Kestrel's frames arrive as indications on 85920100 (NimBLE confirms them)
        if (central && event->notify_rx.attr_handle == peer_out_handle) {
            uint8_t buf[64];
            uint16_t len = 0;
            if (ble_hs_mbuf_to_flat(event->notify_rx.om, buf, sizeof(buf), &len) == 0 &&
                xStreamBufferSend(rx_stream, buf, len, 0) != len) {
                ESP_LOGW(TAG, "receive buffer full, %u bytes dropped", len);
            }
        }
        break;
    case BLE_GAP_EVENT_CONNECT: {
        if (central) {
            // Phone mode: this unit connected out; the status is the connection's
            ESP_LOGI(TAG, "connect: status %d", event->connect.status);
            if (event->connect.status == 0) {
                conn_handle = event->connect.conn_handle;
                xEventGroupClearBits(link_events, EV_DISCONNECTED);
                xEventGroupSetBits(link_events, EV_CONNECTED);
            }
            else {
                xEventGroupSetBits(link_events, EV_CONNECT_FAILED);
            }
            break;
        }
        // As the peripheral, NimBLE reports the connection after asking the central for its features; a Bluetooth
        // 4.0 radio refuses that request from a peripheral (an error status) though the link is up. So the link
        // counts when it exists, whatever the status. The Kestrel may have subscribed before this report, so the
        // subscription is cleared only when a link ends
        struct ble_gap_conn_desc desc;
        bool found = ble_gap_conn_find(event->connect.conn_handle, &desc) == 0;
        bool linked = event->connect.status == 0 || found;
        ESP_LOGI(TAG, "connect event: status 0x%x, %s", event->connect.status, linked ? "connected" : "no link");
        if (found) {
            ESP_LOGI(TAG, "connection interval %.2f ms, latency %u, timeout %u ms", desc.conn_itvl * 1.25,
                     desc.conn_latency, desc.supervision_timeout * 10);
        }
        if (linked) {
            conn_handle = event->connect.conn_handle;
            xEventGroupClearBits(link_events, EV_DISCONNECTED);
            xEventGroupSetBits(link_events, EV_CONNECTED);
        }
        else if (meter) {
            start_meter_advertising();
        }
        else {
            start_advertising();
        }
        break;
    }
    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "disconnected, reason 0x%x", event->disconnect.reason);
        conn_handle = BLE_HS_CONN_HANDLE_NONE;
        xEventGroupClearBits(link_events, EV_CONNECTED | EV_SUBSCRIBED);
        xEventGroupSetBits(link_events, EV_DISCONNECTED);
        xSemaphoreGive(indicate_done);   // a send waiting for a confirmation gives up
        gattc_status = BLE_HS_ENOTCONN;
        xSemaphoreGive(gattc_done);      // and so does a write or a discovery
        break;
    case BLE_GAP_EVENT_CONN_UPDATE: {
        struct ble_gap_conn_desc desc;
        if (ble_gap_conn_find(event->conn_update.conn_handle, &desc) == 0) {
            ESP_LOGI(TAG, "connection interval now %.2f ms (status %d)", desc.conn_itvl * 1.25, event->conn_update.status);
        }
        break;
    }
    case BLE_GAP_EVENT_SUBSCRIBE:
        ESP_LOGI(TAG, "subscribe: handle %u, indicate %d", event->subscribe.attr_handle, event->subscribe.cur_indicate);
        if (event->subscribe.attr_handle == link_out_handle && event->subscribe.cur_indicate) {
            xEventGroupSetBits(link_events, EV_SUBSCRIBED);
        }
        break;
    case BLE_GAP_EVENT_NOTIFY_TX:
        // An indication ends with its confirmation (BLE_HS_EDONE) or an error
        if (event->notify_tx.indication && event->notify_tx.status != 0) {
            indicate_status = event->notify_tx.status;
            xSemaphoreGive(indicate_done);
        }
        break;
    default:
        break;
    }
    return 0;
}


static void on_sync(void) {
    xEventGroupSetBits(link_events, EV_SYNCED);
}


static void host_task(void * param) {
    nimble_port_run();      // returns after nimble_port_stop()
    nimble_port_freertos_deinit();
}


/*
----------------------------------------------------
The LiNK session over the link (ICD §4, §5, §14.2)
----------------------------------------------------
*/

static kl_deframer_t deframer;
static uint8_t rx_chunk[64];
static size_t rx_len = 0;
static size_t rx_pos = 0;
static bool encrypted = false;
HEAPS_CAPS_ATTR static uint8_t tx_frame[KL_FRAME_MAX];


static uint32_t now_ms(void) {
    return (uint32_t) (esp_timer_get_time() / 1000);
}


/*
Phone mode, GATT client: find the Kestrel's LiNK service (ICD §2.1), its two channels and the CCCD, subscribe to
indications, and write frames in 20-byte chunks with write-with-response (ICD L1-3)
*/

static bool gattc_wait(void) {
    if (xSemaphoreTake(gattc_done, pdMS_TO_TICKS(KESTREL_GATTC_TIMEOUT_MS)) != pdTRUE) {
        return false;
    }
    return gattc_status == 0;
}


static int svc_found(uint16_t conn, const struct ble_gatt_error * error, const struct ble_gatt_svc * service, void * arg) {
    if (error->status == 0 && service != NULL) {
        peer_svc_end = service->end_handle;
        *(uint16_t *) arg = service->start_handle;
        return 0;
    }
    gattc_status = error->status == BLE_HS_EDONE ? 0 : error->status;
    xSemaphoreGive(gattc_done);
    return 0;
}


static int chr_found(uint16_t conn, const struct ble_gatt_error * error, const struct ble_gatt_chr * chr, void * arg) {
    if (error->status == 0 && chr != NULL) {
        if (ble_uuid_cmp(&chr->uuid.u, &link_out_uuid.u) == 0) {
            peer_out_handle = chr->val_handle;
        }
        else if (ble_uuid_cmp(&chr->uuid.u, &link_in_uuid.u) == 0) {
            peer_in_handle = chr->val_handle;
        }
        return 0;
    }
    gattc_status = error->status == BLE_HS_EDONE ? 0 : error->status;
    xSemaphoreGive(gattc_done);
    return 0;
}


static int dsc_found(uint16_t conn, const struct ble_gatt_error * error, uint16_t chr_val_handle,
                     const struct ble_gatt_dsc * dsc, void * arg) {
    if (error->status == 0 && dsc != NULL) {
        if (peer_cccd_handle == 0 && ble_uuid_u16(&dsc->uuid.u) == BLE_GATT_DSC_CLT_CFG_UUID16) {
            peer_cccd_handle = dsc->handle;
        }
        return 0;
    }
    gattc_status = error->status == BLE_HS_EDONE ? 0 : error->status;
    xSemaphoreGive(gattc_done);
    return 0;
}


static int write_done(uint16_t conn, const struct ble_gatt_error * error, struct ble_gatt_attr * attr, void * arg) {
    gattc_status = error->status;
    xSemaphoreGive(gattc_done);
    return 0;
}


static esp_err_t client_subscribe(void) {
    uint16_t svc_start = 0;
    peer_out_handle = peer_in_handle = peer_cccd_handle = 0;

    xSemaphoreTake(gattc_done, 0);
    if (ble_gattc_disc_svc_by_uuid(conn_handle, &link_svc_uuid.u, svc_found, &svc_start) != 0 || !gattc_wait() ||
        svc_start == 0) {
        ESP_LOGW(TAG, "LiNK service not found (%d)", gattc_status);
        return ESP_ERR_NOT_FOUND;
    }
    if (ble_gattc_disc_all_chrs(conn_handle, svc_start, peer_svc_end, chr_found, NULL) != 0 || !gattc_wait() ||
        peer_out_handle == 0 || peer_in_handle == 0) {
        ESP_LOGW(TAG, "LiNK channels not found (%d)", gattc_status);
        return ESP_ERR_NOT_FOUND;
    }
    if (ble_gattc_disc_all_dscs(conn_handle, peer_out_handle, peer_svc_end, dsc_found, NULL) != 0 || !gattc_wait() ||
        peer_cccd_handle == 0) {
        ESP_LOGW(TAG, "LiNK CCCD not found (%d)", gattc_status);
        return ESP_ERR_NOT_FOUND;
    }
    static const uint8_t indicate[] = {0x02, 0x00};
    if (ble_gattc_write_flat(conn_handle, peer_cccd_handle, indicate, sizeof(indicate), write_done, NULL) != 0 ||
        !gattc_wait()) {
        ESP_LOGW(TAG, "subscribe failed (%d)", gattc_status);
        return ESP_FAIL;
    }
    return ESP_OK;
}


static esp_err_t client_send_frame(const uint8_t * frame, size_t len) {
    for (size_t off = 0; off < len; off += KESTREL_CHUNK) {
        size_t n = len - off < KESTREL_CHUNK ? len - off : KESTREL_CHUNK;
        xSemaphoreTake(gattc_done, 0);
        if (ble_gattc_write_flat(conn_handle, peer_in_handle, &frame[off], n, write_done, NULL) != 0 || !gattc_wait()) {
            ESP_LOGW(TAG, "write failed: %d", gattc_status);
            return ESP_FAIL;
        }
    }
    return ESP_OK;
}


static esp_err_t send_frame(const uint8_t * frame, size_t len) {
    if (central) {
        return client_send_frame(frame, len);
    }
    for (size_t off = 0; off < len; off += KESTREL_CHUNK) {
        size_t n = len - off < KESTREL_CHUNK ? len - off : KESTREL_CHUNK;
        struct os_mbuf * om = ble_hs_mbuf_from_flat(&frame[off], n);
        if (om == NULL) {
            return ESP_ERR_NO_MEM;
        }
        xSemaphoreTake(indicate_done, 0);
        indicate_status = 0;
        int rc = ble_gatts_indicate_custom(conn_handle, link_out_handle, om);
        if (rc != 0) {
            ESP_LOGW(TAG, "indicate failed: %d", rc);
            return ESP_FAIL;
        }
        if (xSemaphoreTake(indicate_done, pdMS_TO_TICKS(KESTREL_INDICATE_TIMEOUT_MS)) != pdTRUE ||
            indicate_status != BLE_HS_EDONE) {
            ESP_LOGW(TAG, "indication not confirmed: %d", indicate_status);
            return ESP_ERR_TIMEOUT;
        }
    }
    return ESP_OK;
}


static esp_err_t send_packet(uint16_t type, const uint8_t * payload, uint16_t len) {
    size_t n = kl_build_frame(type, payload, len, encrypted, tx_frame, sizeof(tx_frame));
    if (n == 0) {
        return ESP_ERR_INVALID_SIZE;
    }
    return send_frame(tx_frame, n);
}


static esp_err_t send_ack(uint16_t op) {
    uint8_t payload[2] = {op & 0xff, op >> 8};
    return send_packet(KL_TYPE_ACK, payload, sizeof(payload));
}


static esp_err_t send_command(uint16_t op, const uint8_t * args, uint16_t len) {
    uint8_t payload[2 + 32];
    if (len > sizeof(payload) - 2) {
        return ESP_ERR_INVALID_SIZE;
    }
    payload[0] = op & 0xff;
    payload[1] = op >> 8;
    if (len > 0) {
        memcpy(&payload[2], args, len);
    }
    return send_packet(KL_TYPE_COMMAND, payload, 2 + len);
}


// The next packet the Kestrel sends; valid until the next call
static esp_err_t recv_packet(uint32_t timeout_ms, kl_packet_t * packet) {
    uint32_t deadline = now_ms() + timeout_ms;
    while (true) {
        while (rx_pos < rx_len) {
            if (kl_deframer_push(&deframer, rx_chunk[rx_pos++])) {
                if (kl_parse_body(deframer.body, deframer.len, encrypted, packet) == ESP_OK) {
                    return ESP_OK;
                }
                ESP_LOGW(TAG, "undecodable frame, %u bytes", (unsigned) deframer.len);
            }
        }
        if (xEventGroupGetBits(link_events) & (EV_DISCONNECTED | EV_CANCEL)) {
            return ESP_ERR_INVALID_STATE;
        }
        int32_t left = (int32_t) (deadline - now_ms());
        if (left <= 0) {
            return ESP_ERR_TIMEOUT;
        }
        rx_len = xStreamBufferReceive(rx_stream, rx_chunk, sizeof(rx_chunk), pdMS_TO_TICKS(left < 200 ? left : 200));
        rx_pos = 0;
    }
}


// Wait for a packet of this type (and, for COMMAND and ACK, this opcode); others are skipped, as in the
// reference client's handshake
static esp_err_t expect(uint16_t type, int32_t op, uint32_t timeout_ms, kl_packet_t * packet) {
    uint32_t deadline = now_ms() + timeout_ms;
    while (true) {
        int32_t left = (int32_t) (deadline - now_ms());
        if (left <= 0) {
            return ESP_ERR_TIMEOUT;
        }
        esp_err_t ret = recv_packet(left, packet);
        if (ret != ESP_OK) {
            return ret;
        }
        if (packet->type == type && (op < 0 || (packet->len >= 2 && kl_u16(packet->payload) == op))) {
            return ESP_OK;
        }
    }
}


// ICD §5.3 from step 5 (a HUD link has no privacy status, §14.2 H-10)
static esp_err_t authenticate(void) {
    kl_packet_t p;
    uint8_t nonce[16];
    uint8_t proof[36];
    esp_err_t ret;

    static const uint8_t request_auth_args[] = {0x00};
    if ((ret = send_command(KL_OP_REQUEST_AUTH, request_auth_args, sizeof(request_auth_args))) != ESP_OK) return ret;
    if ((ret = expect(KL_TYPE_COMMAND, KL_OP_AUTH_DATA, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;
    if (p.len < 2 + 16) return ESP_ERR_INVALID_RESPONSE;
    memcpy(nonce, &p.payload[2], 16);
    if ((ret = send_ack(KL_OP_AUTH_DATA)) != ESP_OK) return ret;
    if ((ret = kl_auth_response(nonce, proof)) != ESP_OK) return ret;
    if ((ret = send_packet(KL_TYPE_RESPONSE, proof, sizeof(proof))) != ESP_OK) return ret;
    if ((ret = expect(KL_TYPE_ACK, KL_OP_AUTH_DATA, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;

    if ((ret = expect(KL_TYPE_COMMAND, KL_OP_REQUEST_AUTH, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;
    if ((ret = send_ack(KL_OP_REQUEST_AUTH)) != ESP_OK) return ret;
    esp_fill_random(nonce, sizeof(nonce));
    if ((ret = send_command(KL_OP_AUTH_DATA, nonce, sizeof(nonce))) != ESP_OK) return ret;
    while (true) {
        if ((ret = expect(KL_TYPE_RESPONSE, -1, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;
        if (p.len >= 32) break;
    }
    bool verified = kl_auth_verify(p.payload, p.len, nonce);
    if ((ret = send_ack(KL_OP_AUTH_DATA)) != ESP_OK) return ret;
    if (!verified) {
        return ESP_ERR_INVALID_CRC;
    }
    encrypted = true;
    return ESP_OK;
}


// The stop-and-wait exchange for one command (ICD §4.1): RESPONSEs are ACKed with the command's opcode, the
// Kestrel's COMMANDs with their own; ends on the COMMAND `done_op`, whose packet is returned. `timeout_ms` runs from
// the command and again from each RESPONSE: an answer in parts (a gun, three) goes on while its parts arrive
static esp_err_t exchange(uint16_t op, const uint8_t * args, uint16_t len, uint16_t done_op, uint32_t timeout_ms,
                          kl_packet_t * done, uint8_t * responses, size_t responses_size, size_t * responses_len,
                          uint16_t * nack_reason) {
    esp_err_t ret = send_command(op, args, len);
    if (ret != ESP_OK) {
        return ret;
    }
    if (responses_len != NULL) {
        *responses_len = 0;
    }
    uint32_t deadline = now_ms() + timeout_ms;
    while (true) {
        int32_t left = (int32_t) (deadline - now_ms());
        if (left <= 0) {
            return ESP_ERR_TIMEOUT;
        }
        kl_packet_t p;
        if ((ret = recv_packet(left, &p)) != ESP_OK) {
            return ret;
        }
        if (p.type == KL_TYPE_NACK && p.len >= 2 && kl_u16(p.payload) == op) {
            *nack_reason = p.len >= 4 ? kl_u16(&p.payload[2]) : 0xffff;
            return ESP_ERR_NOT_SUPPORTED;
        }
        if (p.type == KL_TYPE_RESPONSE) {
            if (responses != NULL && *responses_len < responses_size) {
                size_t n = p.len < responses_size - *responses_len ? p.len : responses_size - *responses_len;
                memcpy(&responses[*responses_len], p.payload, n);
                *responses_len += n;
            }
            if ((ret = send_ack(op)) != ESP_OK) return ret;
            deadline = now_ms() + timeout_ms;
        }
        else if (p.type == KL_TYPE_COMMAND && p.len >= 2) {
            uint16_t pushed = kl_u16(p.payload);
            if (pushed == done_op) {
                *done = p;      // the caller reads it before the ACK below overwrites nothing it uses
                return ESP_OK;
            }
            if ((ret = send_ack(pushed)) != ESP_OK) return ret;
        }
    }
}


/*
----------------------------------------------------
A pull
----------------------------------------------------
*/

static uint32_t phase_start_ms;
static uint32_t phase_ms[KESTREL_PHASE_COUNT];
static kestrel_phase_t current_phase;   // the phase running now, which a failure ends

static void phase_done(kestrel_phase_t phase) {
    uint32_t now = now_ms();
    phase_ms[phase] = now - phase_start_ms;
    ESP_LOGI(TAG, "phase %s: %" PRIu32 " ms", phase_names[phase], phase_ms[phase]);
    phase_start_ms = now;
    current_phase = phase + 1;
}


// Wait for link events, keeping the unit awake (a pull is the user's action, and the first connection can take
// a while)
static bool wait_link(EventBits_t bits, uint32_t timeout_ms) {
    uint32_t deadline = now_ms() + timeout_ms;
    while (true) {
        int32_t left = (int32_t) (deadline - now_ms());
        if (left <= 0) {
            return false;
        }
        // What else ends the wait: a cancel and a lost link. Neither ends the wait for the disconnect that closes
        // the link cleanly, and a link lost earlier does not end the wait for the next one
        EventBits_t ends = 0;
        if (!(bits & EV_DISCONNECTED)) {
            ends = EV_CANCEL | (bits == EV_CONNECTED ? 0 : EV_DISCONNECTED);
        }
        EventBits_t got = xEventGroupWaitBits(link_events, bits | ends, pdFALSE, pdFALSE,
                                              pdMS_TO_TICKS(left < 1000 ? left : 1000));
        if (got & bits) {
            return true;
        }
        if (got & ends) {
            return false;
        }
        kestrel_port_activity();
    }
}


static esp_err_t stack_start(void) {
    const struct ble_gatt_svc_def * services = meter ? meter_services : gatt_services;
    xEventGroupClearBits(link_events, 0xff);
    xStreamBufferReset(rx_stream);
    conn_handle = BLE_HS_CONN_HANDLE_NONE;

    esp_err_t ret = kestrel_port_bt_up();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Bluetooth controller: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = nimble_port_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "nimble_port_init: %s", esp_err_to_name(ret));
        kestrel_port_bt_down();
        return ret;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    int rc = ble_gatts_count_cfg(services);
    if (rc == 0) {
        rc = ble_gatts_add_svcs(services);
    }
    if (rc == 0) {
        rc = ble_svc_gap_device_name_set(meter ? receive_name : hud_name);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "GATT setup failed: %d", rc);
        nimble_port_deinit();
        kestrel_port_bt_down();
        return ESP_FAIL;
    }
    nimble_port_freertos_init(host_task);

    if (!wait_link(EV_SYNCED, KESTREL_SYNC_TIMEOUT_MS)) {
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}


static void stack_stop(void) {
    ble_gap_conn_cancel();      // a connect attempt or a search a cancel cut short; nothing if none
    ble_gap_disc_cancel();
    if (conn_handle != BLE_HS_CONN_HANDLE_NONE) {
        ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        wait_link(EV_DISCONNECTED, KESTREL_DISCONNECT_TIMEOUT_MS);
    }
    ble_gap_adv_stop();
    if (nimble_port_stop() == 0) {
        nimble_port_deinit();
        kestrel_port_bt_down();
    }
    else {
        ESP_LOGE(TAG, "nimble_port_stop failed");
    }
}


// The selected gun's slot (ICD §7.7): answered with one RESPONSE
static esp_err_t read_active_gun(uint16_t * slot) {
    static const uint8_t args[] = {0x00, 0x00, 0x00};
    kl_packet_t p;
    esp_err_t ret = send_command(KL_OP_GET_ACTIVE_GUN, args, sizeof(args));
    if (ret == ESP_OK) {
        ret = expect(KL_TYPE_RESPONSE, -1, KESTREL_REPLY_TIMEOUT_MS, &p);
    }
    if (ret == ESP_OK && p.len < 4) {
        ret = ESP_ERR_INVALID_RESPONSE;
    }
    if (ret == ESP_OK) {
        *slot = kl_u16(&p.payload[2]);
        ret = send_ack(KL_OP_GET_ACTIVE_GUN);
    }
    return ret;
}


// One live solution, as Stream reads it (ICD §7.8); `ok` false when the Kestrel had none to give (no numbers in it,
// or it refused). The link stays usable either way
static void read_live(kl_live_t * live, bool * ok) {
    kl_packet_t p;
    uint16_t nack_reason = 0;
    const uint8_t live_args[] = {0x00, 0x00};
    *ok = false;
    esp_err_t ret = exchange(KL_OP_GET_REMOTE_SOLN, live_args, sizeof(live_args), KL_OP_SET_REMOTE_SOLN,
                             KESTREL_REPLY_TIMEOUT_MS, &p, NULL, 0, NULL, &nack_reason);
    if (ret == ESP_OK) {
        ret = kl_decode_remote_solution(&p, live);
        if (ret == ESP_OK) {
            ret = send_ack(KL_OP_SET_REMOTE_SOLN);
        }
    }
    if (ret == ESP_OK && isfinite(live->elevation_mil) && isfinite(live->wind1_mil)) {
        *ok = true;
    }
    else {
        ESP_LOGW(TAG, "no live solution: %s (nack 0x%x)", esp_err_to_name(ret), nack_reason);
    }
}


// A rifle read (ADR-023): the selected gun's record, then one live solution to compare the unit's holds with. Only
// the selected slot is read, so the Kestrel's selection stays (ICD B-1); it is read again after, to show it did
static esp_err_t read_rifle(kl_live_t * live, bool * live_ok) {
    kl_packet_t p;
    uint16_t nack_reason = 0;
    uint16_t slot = 0;
    uint16_t slot_after = 0;
    size_t parts_len = 0;

    esp_err_t ret = read_active_gun(&slot);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "rifle: selected slot not read: %s", esp_err_to_name(ret));
        return ret;
    }
    const uint8_t gun_args[] = {(uint8_t) (slot & 0xff), (uint8_t) (slot >> 8)};
    ret = exchange(KL_OP_GET_GUN, gun_args, sizeof(gun_args), KL_OP_EOD, KESTREL_TARGET_TIMEOUT_MS, &p, gun_parts,
                   sizeof(gun_parts), &parts_len, &nack_reason);
    if (ret == ESP_OK) {
        ret = send_ack(KL_OP_EOD);
    }
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "rifle: slot %u not read: %s (nack 0x%x)", slot, esp_err_to_name(ret), nack_reason);
        return ret;
    }
    if ((ret = kl_join_gun_record(gun_parts, parts_len, gun_record)) != ESP_OK) {
        ESP_LOGW(TAG, "rifle: slot %u: %u bytes in its parts, not a gun record", slot, (unsigned) parts_len);
        return ret;
    }
    if (read_active_gun(&slot_after) == ESP_OK) {
        ESP_LOGI(TAG, "rifle: slot %u read; selected slot after the read: %u", slot, slot_after);
    }

    // One live solution; a Kestrel with none to give still gives its rifle
    read_live(live, live_ok);
    return ESP_OK;
}


// One gun (ICD §6.1 0x0087), into the list when `store`; ESP_ERR_NOT_FOUND past the Kestrel's last gun (NACK 0x0b).
// The Kestrel selects the gun read (B-1)
static esp_err_t read_gun_slot(uint16_t slot, bool store) {
    kl_packet_t p;
    uint16_t nack_reason = 0;
    size_t parts_len = 0;
    const uint8_t args[] = {(uint8_t) (slot & 0xff), (uint8_t) (slot >> 8)};
    esp_err_t ret = exchange(KL_OP_GET_GUN, args, sizeof(args), KL_OP_EOD, KESTREL_TARGET_TIMEOUT_MS, &p, gun_parts,
                             sizeof(gun_parts), &parts_len, &nack_reason);
    if (ret == ESP_ERR_NOT_SUPPORTED && nack_reason == KL_NACK_REJECTED) {
        return ESP_ERR_NOT_FOUND;
    }
    if (ret == ESP_OK) {
        ret = send_ack(KL_OP_EOD);
    }
    if (ret == ESP_OK) {
        ret = kl_join_gun_record(gun_parts, parts_len, gun_record);
    }
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "guns: slot %u not read: %s (nack 0x%x)", slot, esp_err_to_name(ret), nack_reason);
        return ret;
    }
    if (store && slot < KESTREL_GUN_LIST_MAX) {
        memcpy(gun_list[slot], gun_record, KL_GUN_RECORD_SIZE);
        if (gun_listed != NULL) {
            gun_listed(slot, gun_list[slot]);      // its numbers, before the list says it is there
        }
        xSemaphoreTake(status_mutex, portMAX_DELAY);
        status.guns_read |= 1U << slot;
        status.guns_count = slot + 1 > status.guns_count ? slot + 1 : status.guns_count;
        status.guns_id++;
        xSemaphoreGive(status_mutex);
    }
    return ESP_OK;
}


static int guns_read_count(void) {
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const int n = __builtin_popcount(status.guns_read);
    xSemaphoreGive(status_mutex);
    return n;
}


// Every gun for picking (ADR-027 step 6): the selected one first so it shows at once, every other slot in order until
// the Kestrel has no more, then the selected one again so the Kestrel is left on it (B-1), then one live solution.
// A gun that fails to read ends the read with what was read; the selected one is still read again if the link holds
static esp_err_t read_guns(kl_live_t * live, bool * live_ok, bool * stopped) {
    uint16_t selected = 0;
    esp_err_t ret = read_active_gun(&selected);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "guns: selected slot not read: %s", esp_err_to_name(ret));
        return ret;
    }
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.guns_reading = true;
    status.guns_id++;
    xSemaphoreGive(status_mutex);

    int last = -1;          // the slot read last: the gun the Kestrel is on now
    bool have_selected = false;
    if (selected < KESTREL_GUN_LIST_MAX) {
        set_status(KESTREL_PULL_RUNNING, "Reading the guns");
        ret = read_gun_slot(selected, true);
        if (ret == ESP_OK) {
            have_selected = true;
            last = selected;
            xSemaphoreTake(status_mutex, portMAX_DELAY);
            status.guns_selected = (int8_t) selected;
            status.guns_id++;
            xSemaphoreGive(status_mutex);
        }
        else if (ret != ESP_ERR_NOT_FOUND) {
            return ret;
        }
    }

    bool all = false;
    bool more = false;
    ret = ESP_OK;
    uint16_t slot = 0;
    for (; slot < KESTREL_GUN_LIST_MAX; slot++) {
        if (guns_stop) {
            *stopped = true;
            break;
        }
        if (have_selected && slot == selected) {
            continue;
        }
        set_status(KESTREL_PULL_RUNNING, "Reading the guns (%d read)", guns_read_count());
        ret = read_gun_slot(slot, true);
        if (ret == ESP_ERR_NOT_FOUND) {
            all = true;
            ret = ESP_OK;
            break;
        }
        if (ret != ESP_OK) {
            break;
        }
        last = slot;
    }
    if (slot == KESTREL_GUN_LIST_MAX && ret == ESP_OK && !*stopped) {
        // The list is full: one more read says whether the Kestrel has a gun past it
        esp_err_t past = read_gun_slot(KESTREL_GUN_LIST_MAX, false);
        if (past == ESP_OK) {
            more = true;
            last = KESTREL_GUN_LIST_MAX;
        }
        all = past == ESP_ERR_NOT_FOUND;
    }

    // The Kestrel back on its gun
    bool restored = have_selected ? last == selected : last < 0;
    if (have_selected && !restored && read_gun_slot(selected, false) == ESP_OK) {
        restored = true;
    }
    ESP_LOGI(TAG, "guns: %d read, selected slot %d, %s%s, the Kestrel %s on its gun", guns_read_count(),
             have_selected ? selected : -1, all ? "all" : "not all", more ? ", more than the list holds" : "",
             restored ? "left" : "NOT left");
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.guns_all = all;
    status.guns_more = more;
    status.guns_restored = restored;
    status.guns_id++;
    xSemaphoreGive(status_mutex);
    if (ret == ESP_OK && !*stopped) {
        read_live(live, live_ok);
    }
    return ret;
}


// Phone mode's link, shared by a pull and the stream: the picked Kestrel connected to, as the phone app does
static bool phone_connect(const kestrel_settings_t * to) {
    xEventGroupClearBits(link_events, EV_CONNECTED | EV_CONNECT_FAILED | EV_DISCONNECTED);
    ble_addr_t peer = {.type = to->peer_addr_type};
    memcpy(peer.val, to->peer_addr, sizeof(peer.val));
    int rc = ble_gap_connect(BLE_OWN_ADDR_PUBLIC, &peer, KESTREL_PHONE_CONNECT_TIMEOUT_MS, NULL, gap_event, NULL);
    EventBits_t got = rc == 0 ? xEventGroupWaitBits(link_events, EV_CONNECTED | EV_CONNECT_FAILED | EV_CANCEL,
                                                    pdFALSE, pdFALSE,
                                                    pdMS_TO_TICKS(KESTREL_PHONE_CONNECT_TIMEOUT_MS + 2000)) : 0;
    if (!(got & EV_CONNECTED)) {
        ESP_LOGW(TAG, "connect: rc %d", rc);
        return false;
    }
    return true;
}


// The phone link starts with GetPrivacyStatus, as the vendor app and the reference client do (ICD §5.3 1-4)
static esp_err_t phone_open(void) {
    kl_packet_t p;
    if (send_command(KL_OP_GET_PRIVACY_STATUS, NULL, 0) != ESP_OK ||
        expect(KL_TYPE_RESPONSE, -1, KESTREL_REPLY_TIMEOUT_MS, &p) != ESP_OK) {
        return ESP_ERR_INVALID_RESPONSE;
    }
    // 00: privacy off, every read works without the PIN (ICD §5.4); the owner keeps it off, so no PIN is sent
    ESP_LOGI(TAG, "privacy status %02x", p.len > 0 ? p.payload[0] : 0xff);
    return send_ack(KL_OP_GET_PRIVACY_STATUS);
}


static void run_pull(int count) {
    kl_live_t live;
    bool live_ok = false;
    kl_target_t targets[KL_TARGET_COUNT];
    bool numbered = false;
    uint32_t target_max_ms = 0;
    const char * failure = NULL;
    esp_err_t ret;
    kl_packet_t p;
    uint16_t nack_reason = 0;
    bool stack_up = false;

    memset(phase_ms, 0, sizeof(phase_ms));
    current_phase = KESTREL_PHASE_START;
    uint32_t start_ms = now_ms();
    phase_start_ms = start_ms;
    encrypted = false;
    kl_deframer_reset(&deframer);
    rx_len = rx_pos = 0;

    central = run_settings.mode == KESTREL_MODE_PHONE;
    set_status(KESTREL_PULL_RUNNING, "Starting Bluetooth");
    kestrel_port_checkpoint("kestrel: before BLE start");
    kl_self_test();

    if ((ret = stack_start()) != ESP_OK) {
        failure = "Bluetooth did not start";
        goto stop;
    }
    stack_up = true;
    kestrel_port_checkpoint("kestrel: BLE started");
    phase_done(KESTREL_PHASE_START);

    if (!central) {
        // HUD mode: advertise as the Kestrel's HUD; the Kestrel connects and subscribes
        if (start_advertising() != 0) {
            failure = "Advertising failed";
            goto stop;
        }
        set_status(KESTREL_PULL_RUNNING, "Waiting for the Kestrel (%s)", hud_name);
        if (!wait_link(EV_CONNECTED, KESTREL_CONNECT_TIMEOUT_MS)) {
            failure = "Kestrel not found: on, in HUD Connect, this unit paired?";
            goto stop;
        }
        phase_done(KESTREL_PHASE_CONNECT);

        set_status(KESTREL_PULL_RUNNING, "Connected");
        if (!wait_link(EV_SUBSCRIBED, KESTREL_SUBSCRIBE_TIMEOUT_MS)) {
            failure = "Kestrel connected but did not subscribe";
            goto stop;
        }
        phase_done(KESTREL_PHASE_SUBSCRIBE);

        // The Kestrel opens every HUD connection with FreeToCommunicate (ICD §14.2 H-8)
        if ((ret = expect(KL_TYPE_COMMAND, KL_OP_FREE_TO_COMMUNICATE, KESTREL_OPEN_TIMEOUT_MS, &p)) != ESP_OK ||
            send_ack(KL_OP_FREE_TO_COMMUNICATE) != ESP_OK) {
            failure = "No opening from the Kestrel";
            goto stop;
        }
        phase_done(KESTREL_PHASE_OPEN);
    }
    else {
        // Phone mode: connect to the Kestrel picked on the Kestrel page, as the phone app does
        set_status(KESTREL_PULL_RUNNING, "Connecting to %s", run_settings.peer_name);
        if (!phone_connect(&run_settings)) {
            failure = "Kestrel not found: on, normal Bluetooth mode, phone app closed?";
            goto stop;
        }
        phase_done(KESTREL_PHASE_CONNECT);

        set_status(KESTREL_PULL_RUNNING, "Connected");
        if (client_subscribe() != ESP_OK) {
            failure = "Kestrel's LiNK service not found";
            goto stop;
        }
        phase_done(KESTREL_PHASE_SUBSCRIBE);

        if (phone_open() != ESP_OK) {
            failure = "No answer from the Kestrel";
            goto stop;
        }
        phase_done(KESTREL_PHASE_OPEN);
    }

    set_status(KESTREL_PULL_RUNNING, "Authenticating");
    if ((ret = authenticate()) != ESP_OK) {
        failure = ret == ESP_ERR_INVALID_CRC ? "Kestrel failed authentication" : "Authentication did not finish";
        goto stop;
    }
    phase_done(KESTREL_PHASE_AUTH);

    if (pull_kind == PULL_LIVE) {
        current_phase = KESTREL_PHASE_LIVE;
        set_status(KESTREL_PULL_RUNNING, "Reading the Kestrel");
        read_live(&live, &live_ok);
        if (!live_ok) {
            failure = "Kestrel has no solution now";
            goto stop;
        }
        phase_done(KESTREL_PHASE_LIVE);
        goto stop;
    }

    if (pull_kind == PULL_RIFLE) {
        current_phase = KESTREL_PHASE_RIFLE;
        set_status(KESTREL_PULL_RUNNING, "Reading the rifle");
        if ((ret = read_rifle(&live, &live_ok)) != ESP_OK) {
            failure = ret == ESP_ERR_INVALID_RESPONSE ? "Rifle not read whole" : "Rifle not read";
            goto stop;
        }
        phase_done(KESTREL_PHASE_RIFLE);
        goto stop;
    }

    if (pull_kind == PULL_GUNS) {
        current_phase = KESTREL_PHASE_RIFLE;
        bool stopped = false;
        ret = read_guns(&live, &live_ok, &stopped);
        if (!stopped && ret != ESP_OK) {
            failure = guns_read_count() > 0 ? "The read stopped before the last gun" : "Guns not read";
            goto stop;
        }
        phase_done(KESTREL_PHASE_RIFLE);
        goto stop;
    }

    // TgtInfo: its byte 6 is the designator, 0 = A to J, 1 = 1 to 10 (ICD §7.4)
    uint8_t info[64];
    size_t info_len = 0;
    static const uint8_t tgt_info_args[] = {KL_SETTINGS_TGT_INFO};
    ret = exchange(KL_OP_GET_SETTINGS, tgt_info_args, sizeof(tgt_info_args), KL_OP_EOD, KESTREL_REPLY_TIMEOUT_MS,
                   &p, info, sizeof(info), &info_len, &nack_reason);
    if (ret != ESP_OK || send_ack(KL_OP_EOD) != ESP_OK) {
        failure = "Target Card settings not read";
        goto stop;
    }
    numbered = info_len > 6 && info[6] == 1;
    phase_done(KESTREL_PHASE_INFO);

    // Each target: CalcFullSolution with the Target Card arguments only, [t][t][ff][00] (ICD §6.1, SAFE)
    for (int t = 0; t < count; t++) {
        set_status(KESTREL_PULL_RUNNING, "Reading target %d/%d", t + 1, count);
        uint32_t target_start = now_ms();
        const uint8_t args[] = {(uint8_t) t, (uint8_t) t, 0xff, 0x00};
        ret = exchange(KL_OP_CALC_FULL_SOLN, args, sizeof(args), KL_OP_SET_FULL_SOLN, KESTREL_TARGET_TIMEOUT_MS,
                       &p, NULL, 0, NULL, &nack_reason);
        if (ret == ESP_OK) {
            ret = kl_decode_full_solution(&p, &targets[t]);
            ESP_LOG_BUFFER_HEX_LEVEL(TAG, p.payload, p.len, ESP_LOG_DEBUG);
            if (ret == ESP_OK) {
                ret = send_ack(KL_OP_SET_FULL_SOLN);
            }
        }
        if (ret != ESP_OK) {
            failure = ret == ESP_ERR_NOT_SUPPORTED ? "Kestrel refused a target" : "Target not read";
            ESP_LOGW(TAG, "target %d: %s (nack 0x%x)", t, esp_err_to_name(ret), nack_reason);
            goto stop;
        }
        uint32_t took = now_ms() - target_start;
        target_max_ms = took > target_max_ms ? took : target_max_ms;
        ESP_LOGI(TAG, "target %d: range %" PRIu32 " cm, elevation %.2f, wind %.2f / %.2f mil, %" PRIu32 " ms", t,
                 targets[t].range_cm, targets[t].elevation_mil, targets[t].wind1_mil, targets[t].wind2_mil, took);
    }
    phase_done(KESTREL_PHASE_TARGETS);

    // One live solution after the targets, for its weather (ADR-023); a pull does not fail without it
    current_phase = KESTREL_PHASE_LIVE;
    read_live(&live, &live_ok);
    phase_done(KESTREL_PHASE_LIVE);

stop:
    // A read of the guns that was stopped says so, whatever the stop made fail
    const bool guns_stopped = pull_kind == PULL_GUNS && guns_stop;
    if (guns_stopped) {
        failure = NULL;
    }
    // A pull cut short by a settings change says so, not what the cut made fail (a pull that finished keeps its result)
    if (failure != NULL && (xEventGroupGetBits(link_events) & EV_CANCEL)) {
        failure = "Pull cancelled: the Kestrel settings changed";
    }
    if (failure != NULL && current_phase < KESTREL_PHASE_STOP) {
        phase_done(current_phase);      // the time spent in the phase that failed
    }
    if (stack_up || failure == NULL) {
        set_status(KESTREL_PULL_RUNNING, "Disconnecting");
    }
    stack_stop();
    phase_done(KESTREL_PHASE_STOP);
    kestrel_port_checkpoint("kestrel: BLE stopped");

    uint32_t total = now_ms() - start_ms;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    memcpy(status.phase_ms, phase_ms, sizeof(phase_ms));
    status.total_ms = total;
    status.target_max_ms = target_max_ms;
    if (pull_kind == PULL_GUNS) {
        gun_list_live = live;
        gun_list_live_ok = failure == NULL && !guns_stopped && live_ok;
    }
    if (failure == NULL && !guns_stopped && live_ok && live_listener != NULL) {
        live_listener(&live, pull_kind == PULL_LIVE ? KESTREL_LIVE_ASKED : KESTREL_LIVE_READ);
    }
    if (pull_kind != PULL_TARGETS) {
        // A rifle or live read never touches the targets' result
        xSemaphoreGive(status_mutex);
        if (guns_stopped) {
            set_status(KESTREL_PULL_IDLE, "Read stopped");
        }
        else if (failure != NULL) {
            set_status(KESTREL_PULL_FAILED, "%s", failure);
        }
        else if (pull_kind == PULL_GUNS) {
            const int n = guns_read_count();
            if (n == 0) {
                set_status(KESTREL_PULL_DONE, "No guns on the Kestrel");
            }
            else {
                set_status(KESTREL_PULL_DONE, "Read %d gun%s in %.1f s", n, n == 1 ? "" : "s", total / 1000.0);
            }
        }
        else if (pull_kind == PULL_RIFLE) {
            if (rifle_listener != NULL &&
                rifle_listener(gun_record, sizeof(gun_record), live_ok ? &live : NULL, KESTREL_GUN_FROM_5700,
                               false) != ESP_OK) {
                set_status(KESTREL_PULL_FAILED, "The unit cannot use this gun");
            }
            else {
                set_status(KESTREL_PULL_DONE, "Read the rifle in %.1f s", total / 1000.0);
            }
        }
        else {
            set_status(KESTREL_PULL_DONE, "Read the Kestrel in %.1f s", total / 1000.0);
        }
        return;
    }
    if (failure == NULL) {
        status.have_result = true;
        status.numbered = numbered;
        status.target_count = (uint8_t) count;
        status.result_id++;
        memcpy(status.targets, targets, sizeof(targets));
    }
    xSemaphoreGive(status_mutex);

    if (failure == NULL) {
        set_status(KESTREL_PULL_DONE, "Read %d target%s in %.1f s", count, count == 1 ? "" : "s", total / 1000.0);
    }
    else {
        set_status(KESTREL_PULL_FAILED, "%s", failure);
    }
}


/*
----------------------------------------------------
Receiving from the Kestrel app (ADR-027 step 5): the unit as a meter, the app as its phone. The app reads a
meter's settings, serial and guns, then sends a gun with SetGun (library: docs/decoded_session_trace.txt, ICD §6.4)
----------------------------------------------------
*/

// The settings records as a meter sent them (ICD §7.4, 2026-10-31): static configuration, not its state
static const uint8_t settings_gun_transfer[] = {0x00, 0x00, 0x00, 0x00, 0x1e, 0x13, 0x00};
static const uint8_t settings_tgt_info[] = {0x00, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x01, 0x00};
static const uint8_t settings_bal_info[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x96, 0x43, 0x00, 0xa0, 0x8c, 0x45, 0x0a, 0xd7, 0x23, 0x3c, 0x00, 0x00, 0x00,
    0x40, 0x5c, 0x8f, 0x22, 0x40, 0x33, 0x33, 0xcb, 0x41, 0xac, 0xe2, 0xa5, 0x3e, 0x90, 0x65, 0xc2, 0x42, 0x5c, 0x8f,
    0x22, 0x40, 0x9a, 0x99, 0xe4, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2c, 0x42, 0x00, 0x00, 0x00, 0x00, 0x66,
    0x66, 0x18, 0x42, 0x00, 0x00, 0x80, 0x3f, 0x48, 0xe1, 0xb6, 0x42, 0x48, 0xe1, 0xb6, 0x41, 0x9a, 0x29, 0x9d, 0x45,
    0x00, 0x00, 0xb4, 0xc2, 0x00, 0x00, 0xb4, 0x42, 0x52, 0x38, 0x36, 0xc2, 0x00, 0x00, 0x70, 0x42, 0x5c, 0x2f, 0xcb,
    0x43, 0x7b, 0x74, 0x87, 0x44, 0x00, 0x00, 0xfa, 0xc4, 0x00, 0xc0, 0x0f, 0x46, 0xcd, 0x88, 0x99, 0xc5, 0x66, 0x16,
    0x67, 0x46, 0x00, 0x00, 0x00, 0x00, 0xe5, 0xd0, 0xb2, 0x41, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0xc0, 0x40,
};
_Static_assert(sizeof(settings_bal_info) == 152, "BalInfoSettings is 152 bytes (ICD §7.4)");


static esp_err_t send_nack(uint16_t op, uint16_t reason) {
    const uint8_t payload[4] = {op & 0xff, op >> 8, reason & 0xff, reason >> 8};
    return send_packet(KL_TYPE_NACK, payload, sizeof(payload));
}


// One RESPONSE of a reply, which the app ACKs with the command's opcode (ICD §4.1 X-2)
static esp_err_t meter_respond(uint16_t op, const uint8_t * data, uint16_t len) {
    kl_packet_t p;
    esp_err_t ret = send_packet(KL_TYPE_RESPONSE, data, len);
    return ret == ESP_OK ? expect(KL_TYPE_ACK, op, KESTREL_REPLY_TIMEOUT_MS, &p) : ret;
}


// The end of a reply of several parts: EOD, which the app ACKs (X-4)
static esp_err_t meter_end(void) {
    kl_packet_t p;
    esp_err_t ret = send_command(KL_OP_EOD, NULL, 0);
    return ret == ESP_OK ? expect(KL_TYPE_ACK, KL_OP_EOD, KESTREL_REPLY_TIMEOUT_MS, &p) : ret;
}


// ICD §5.3 from the Kestrel's side, once the app has asked for it (step 5): the meter's challenge and the app's proof,
// then the app's challenge and the meter's proof; every frame after the app's last ACK is encrypted
static esp_err_t meter_authenticate(void) {
    kl_packet_t p;
    uint8_t nonce[16];
    uint8_t proof[36];
    esp_err_t ret;

    if ((ret = send_ack(KL_OP_REQUEST_AUTH)) != ESP_OK) return ret;
    esp_fill_random(nonce, sizeof(nonce));
    if ((ret = send_command(KL_OP_AUTH_DATA, nonce, sizeof(nonce))) != ESP_OK) return ret;
    if ((ret = expect(KL_TYPE_ACK, KL_OP_AUTH_DATA, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;
    if ((ret = expect(KL_TYPE_RESPONSE, -1, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;
    if (!kl_auth_verify(p.payload, p.len, nonce)) {
        send_nack(KL_OP_AUTH_DATA, KL_NACK_REJECTED);
        return ESP_ERR_INVALID_CRC;
    }
    if ((ret = send_ack(KL_OP_AUTH_DATA)) != ESP_OK) return ret;

    static const uint8_t request_auth_args[] = {0x00};
    if ((ret = send_command(KL_OP_REQUEST_AUTH, request_auth_args, sizeof(request_auth_args))) != ESP_OK) return ret;
    if ((ret = expect(KL_TYPE_ACK, KL_OP_REQUEST_AUTH, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;
    if ((ret = expect(KL_TYPE_COMMAND, KL_OP_AUTH_DATA, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;
    if (p.len < 2 + 16) return ESP_ERR_INVALID_RESPONSE;
    memcpy(nonce, &p.payload[2], 16);
    if ((ret = send_ack(KL_OP_AUTH_DATA)) != ESP_OK) return ret;
    if ((ret = kl_auth_response(nonce, proof)) != ESP_OK) return ret;
    if ((ret = send_packet(KL_TYPE_RESPONSE, proof, sizeof(proof))) != ESP_OK) return ret;
    if ((ret = expect(KL_TYPE_ACK, KL_OP_AUTH_DATA, KESTREL_REPLY_TIMEOUT_MS, &p)) != ESP_OK) return ret;
    encrypted = true;
    ESP_LOGI(TAG, "receive: the app authenticated");
    return ESP_OK;
}


// A gun as the app sends it after SetGun: its parts, each ACKed with SetGun's opcode, then EOD. Kept as a rifle read
// from a Kestrel is; a wrong checksum is refused (ICD §8 0x06)
static esp_err_t meter_take_gun(void) {
    size_t len = 0;
    uint16_t next_part = 0;
    bool whole = true;
    set_status(KESTREL_PULL_RUNNING, "Receiving");
    while (true) {
        kl_packet_t p;
        esp_err_t ret = recv_packet(KESTREL_REPLY_TIMEOUT_MS, &p);
        if (ret != ESP_OK) {
            return ret;
        }
        if (p.type == KL_TYPE_RESPONSE) {
            // [u16 part number][the record's bytes]
            if (p.len < 2 || kl_u16(p.payload) != next_part || len + p.len - 2 > sizeof(upload)) {
                whole = false;
            }
            else {
                memcpy(&upload[len], &p.payload[2], p.len - 2);
                len += p.len - 2;
                next_part++;
            }
            if ((ret = send_ack(KL_OP_SET_GUN)) != ESP_OK) {
                return ret;
            }
            continue;
        }
        if (p.type != KL_TYPE_COMMAND || p.len < 2 || kl_u16(p.payload) != KL_OP_EOD) {
            continue;
        }
        ret = whole ? kl_gun_record_from_upload(upload, len, gun_record) : ESP_ERR_INVALID_SIZE;
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "receive: a gun of %u bytes in %u parts not taken: %s", (unsigned) len, next_part,
                     esp_err_to_name(ret));
            if (len >= 8) {
                ESP_LOG_BUFFER_HEX_LEVEL(TAG, upload, 8, ESP_LOG_WARN);
                ESP_LOG_BUFFER_HEX_LEVEL(TAG, &upload[len - 8], 8, ESP_LOG_WARN);
            }
            return send_nack(KL_OP_EOD, KL_NACK_CHECKSUM);
        }
        if ((ret = send_ack(KL_OP_EOD)) != ESP_OK) {
            return ret;
        }
        // Its name: record offset 382, 12 ASCII, NUL padded (ICD §7.5 part 1 +167)
        char name[KL_GUN_NAME_SIZE];
        memcpy(name, &gun_record[382], KL_GUN_NAME_SIZE - 1);
        name[KL_GUN_NAME_SIZE - 1] = '\0';
        ESP_LOGI(TAG, "receive: gun %s received", name);
        if (rifle_listener != NULL &&
            rifle_listener(gun_record, sizeof(gun_record), NULL, KESTREL_GUN_FROM_APP, erase_pending) != ESP_OK) {
            // It arrived whole but the unit cannot use it: not counted, and the app's erase still waits for the first
            // gun that is taken
            set_status(KESTREL_PULL_RUNNING, "Cannot use %s", name);
            return ESP_OK;
        }
        erase_pending = false;
        xSemaphoreTake(status_mutex, portMAX_DELAY);
        status.received_id++;
        strlcpy(status.received_name, name, sizeof(status.received_name));
        xSemaphoreGive(status_mutex);
        set_status(KESTREL_PULL_RUNNING, "Received %s", name);
        return ESP_OK;
    }
}


// One of the app's commands, answered as a meter answers it. `args` is a copy: answering reads further packets
static esp_err_t meter_answer(uint16_t op, const uint8_t * args, size_t args_len) {
    esp_err_t ret;
    switch (op) {
    case KL_OP_GET_PRIVACY_STATUS: {
        static const uint8_t privacy_off[] = {0x00};
        if ((ret = send_ack(op)) != ESP_OK) return ret;
        return meter_respond(op, privacy_off, sizeof(privacy_off));
    }
    case KL_OP_REQUEST_AUTH:
        return meter_authenticate();
    case KL_OP_GET_SETTINGS: {
        const uint8_t kind = args_len > 0 ? args[0] : 0xff;
        const uint8_t * record = kind == KL_SETTINGS_GUN_TRANSFER ? settings_gun_transfer :
                                 kind == KL_SETTINGS_TGT_INFO ? settings_tgt_info :
                                 kind == KL_SETTINGS_BAL_INFO ? settings_bal_info : NULL;
        const uint16_t len = kind == KL_SETTINGS_GUN_TRANSFER ? sizeof(settings_gun_transfer) :
                             kind == KL_SETTINGS_TGT_INFO ? sizeof(settings_tgt_info) : sizeof(settings_bal_info);
        if (record == NULL) {
            return send_nack(op, KL_NACK_NOT_AVAILABLE);
        }
        if ((ret = send_ack(op)) != ESP_OK || (ret = meter_respond(op, record, len)) != ESP_OK) return ret;
        return meter_end();
    }
    case KL_OP_GET_SERIAL:
        if ((ret = send_ack(op)) != ESP_OK) return ret;
        return meter_respond(op, (const uint8_t *) hud_serial, strlen(hud_serial));
    case KL_OP_GET_NAME:
        if ((ret = send_ack(op)) != ESP_OK) return ret;
        return meter_respond(op, (const uint8_t *) receive_name, strlen(receive_name));
    case KL_OP_GET_REMOTE_SOLN:
        return send_nack(op, KL_NACK_NO_SOLUTION);      // as a meter with no solution to give
    case KL_OP_START_STOP_STREAMING:
        return send_ack(op);
    case KL_OP_SET_WEZ:
        // The hit probability's setting for the gun just sent: acknowledged as a meter does; the unit has no WEZ
        ESP_LOGI(TAG, "receive: SetWez acknowledged, not kept");
        return send_ack(op);
    case KL_OP_GET_ACTIVE_GUN: {
        // [u16 0][u16 slot]: the rifle in use's place among the kept ones (ICD §7.7)
        uint16_t slot = 0;
        bool in_use = false;
        for (int i = 0; gun_lookup != NULL && gun_lookup(i, gun_record, &in_use); i++) {
            if (in_use) {
                slot = (uint16_t) i;
                break;
            }
        }
        const uint8_t reply[4] = {0x00, 0x00, slot & 0xff, slot >> 8};
        if ((ret = send_ack(op)) != ESP_OK) return ret;
        return meter_respond(op, reply, sizeof(reply));
    }
    case KL_OP_GET_GUN: {
        // The kept rifles are the meter's guns, in the list's order; past the last, NACK 0x0b (ICD §6.1)
        const uint16_t slot = args_len >= 2 ? kl_u16(args) : 0xffff;
        bool in_use = false;
        if (gun_lookup == NULL || !gun_lookup(slot, gun_record, &in_use)) {
            return send_nack(op, KL_NACK_REJECTED);
        }
        kl_split_gun_record(gun_record, slot, gun_parts);
        if ((ret = send_ack(op)) != ESP_OK ||
            (ret = meter_respond(op, &gun_parts[0], 219)) != ESP_OK ||
            (ret = meter_respond(op, &gun_parts[219], 219)) != ESP_OK ||
            (ret = meter_respond(op, &gun_parts[438], 6)) != ESP_OK) {
            return ret;
        }
        return meter_end();
    }
    case KL_OP_ERASE_GUNS:
        // Every gun (ffff): the app's Override, before it sends its own. The kept rifles go only when the first gun
        // arrives whole, so a send that fails leaves them as they were. Any other argument is logged and changes nothing
        if (args_len >= 2 && kl_u16(args) == 0xffff) {
            erase_pending = true;
            ESP_LOGI(TAG, "receive: EraseGuns all: the first gun taken replaces the kept rifles");
        }
        else {
            ESP_LOGI(TAG, "receive: EraseGuns %02x %02x: nothing changed", args_len > 0 ? args[0] : 0,
                     args_len > 1 ? args[1] : 0);
        }
        return send_ack(op);
    case KL_OP_SET_GUN:
        ESP_LOGI(TAG, "receive: SetGun %02x %02x %02x %02x %02x %02x", args_len > 0 ? args[0] : 0,
                 args_len > 1 ? args[1] : 0, args_len > 2 ? args[2] : 0, args_len > 3 ? args[3] : 0,
                 args_len > 4 ? args[4] : 0, args_len > 5 ? args[5] : 0);
        if ((ret = send_ack(op)) != ESP_OK) return ret;
        return meter_take_gun();
    case KL_OP_EOD:
        return send_ack(op);
    default:
        // Anything else, the update's commands included: no such command on this meter
        ESP_LOGI(TAG, "receive: command 0x%04x refused", op);
        return send_nack(op, KL_NACK_UNSUPPORTED);
    }
}


// One connection with the app: each command answered, until the link ends, the receive is stopped or a step fails
static esp_err_t meter_serve(void) {
    erase_pending = false;      // an erase asked on an earlier connection does not carry over
    uint32_t received = kestrel_get_status().received_id;
    uint32_t quiet_since_ms = now_ms();
    while (true) {
        // The user is at the phone, so the unit stays awake: for as long as with no phone at all after the link began
        // or the last gun came. The app stays connected and asks on, so the link alone is no sign of anyone there;
        // past that the unit idles as its setting says, and the idle ends the receive
        const uint32_t now_received = kestrel_get_status().received_id;
        if (now_received != received) {
            received = now_received;
            quiet_since_ms = now_ms();
        }
        if (now_ms() - quiet_since_ms < KESTREL_RECEIVE_WAIT_MS) {
            kestrel_port_activity();
        }
        kl_packet_t p;
        esp_err_t ret = recv_packet(1000, &p);
        if (ret == ESP_ERR_TIMEOUT) {
            continue;
        }
        if (ret != ESP_OK) {
            return ret;
        }
        if (p.type != KL_TYPE_COMMAND || p.len < 2) {
            continue;       // an ACK or a NACK the meter is not waiting for
        }
        const uint16_t op = kl_u16(p.payload);
        uint8_t args[8];
        const size_t args_len = p.len - 2 < sizeof(args) ? p.len - 2 : sizeof(args);
        memcpy(args, &p.payload[2], args_len);
        if ((ret = meter_answer(op, args, args_len)) != ESP_OK) {
            ESP_LOGW(TAG, "receive: command 0x%04x: %s", op, esp_err_to_name(ret));
            return ret;
        }
    }
}


static void run_receive(void) {
    const char * failure = NULL;
    bool stopped = false;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const uint32_t received_before = status.received_id;
    xSemaphoreGive(status_mutex);

    meter = true;
    central = false;
    set_status(KESTREL_PULL_RUNNING, "Starting Bluetooth");
    if (stack_start() != ESP_OK) {
        failure = "Bluetooth did not start";
        goto stop;
    }

    uint32_t wait_start = now_ms();
    while (true) {
        encrypted = false;
        kl_deframer_reset(&deframer);
        rx_len = rx_pos = 0;
        if (start_meter_advertising() != 0) {
            failure = "Advertising failed";
            break;
        }
        set_status(KESTREL_PULL_RUNNING, "Waiting for the phone...");
        const int32_t left = KESTREL_RECEIVE_WAIT_MS - (int32_t) (now_ms() - wait_start);
        if (left <= 0 || !wait_link(EV_CONNECTED, (uint32_t) left)) {
            stopped = xEventGroupGetBits(link_events) & EV_CANCEL;
            failure = stopped ? NULL : "No phone connected in 5 minutes";
            break;
        }
        set_status(KESTREL_PULL_RUNNING, "Connected");
        if (wait_link(EV_SUBSCRIBED, KESTREL_SUBSCRIBE_TIMEOUT_MS)) {
            meter_serve();
        }
        if (xEventGroupGetBits(link_events) & EV_CANCEL) {
            stopped = true;
            break;
        }
        // The link ended (or is ended here after a step failed): after a gun the receive is done; before one, the
        // phone is waited for again
        if (conn_handle != BLE_HS_CONN_HANDLE_NONE) {
            ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
            wait_link(EV_DISCONNECTED, KESTREL_DISCONNECT_TIMEOUT_MS);
        }
        if (kestrel_get_status().received_id != received_before) {
            break;
        }
        wait_start = now_ms();
    }

stop:
    set_status(KESTREL_PULL_RUNNING, "Disconnecting");
    stack_stop();
    meter = false;
    const kestrel_status_t s = kestrel_get_status();
    if (s.received_id != received_before) {
        set_status(KESTREL_PULL_DONE, "Received %s", s.received_name);
    }
    else if (failure != NULL) {
        set_status(KESTREL_PULL_FAILED, "%s", failure);
    }
    else {
        set_status(KESTREL_PULL_IDLE, "%s", stopped ? "Receiving stopped" : "Nothing received");
    }
}


// Phone mode: list the Kestrels advertising nearby, for the user to pick theirs
static void run_search(void) {
    // A new search starts from an empty list, at once
    candidate_count = 0;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.found_count = 0;
    status.found_id++;
    xSemaphoreGive(status_mutex);

    central = true;
    set_status(KESTREL_PULL_RUNNING, "Searching for Kestrels");
    if (stack_start() != ESP_OK) {
        stack_stop();
        set_status(KESTREL_PULL_FAILED, "Bluetooth did not start");
        return;
    }
    struct ble_gap_disc_params params = {
        .passive = 0,           // the scan response may carry the name
        .filter_duplicates = 1,
    };
    int rc = ble_gap_disc(BLE_OWN_ADDR_PUBLIC, KESTREL_SEARCH_MS, &params, gap_event, NULL);
    if (rc == 0) {
        wait_link(EV_SEARCH_DONE, KESTREL_SEARCH_MS + 2000);
    }
    else {
        ESP_LOGW(TAG, "search failed: %d", rc);
    }
    stack_stop();

    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.found_id++;      // the list's end state ("none found") shows too
    int found = status.found_count;
    xSemaphoreGive(status_mutex);
    ESP_LOGI(TAG, "search: %d devices heard, %d Kestrel(s)", candidate_count, found);
    if (xEventGroupGetBits(link_events) & EV_CANCEL) {
        set_status(KESTREL_PULL_IDLE, "Search cancelled: the Kestrel mode changed");
    }
    else if (found == 0) {
        set_status(KESTREL_PULL_FAILED, "No Kestrel found: on, normal Bluetooth mode, phone app closed?");
    }
    else {
        set_status(KESTREL_PULL_IDLE, "Search done, %d found: pick yours", found);
    }
}


/*
----------------------------------------------------
The stream (ADR-020): the Kestrel's live solution, read about once a second for as long as the level's Stream
foreground is shown and the unit is awake. HUD mode: the unit advertises, the Kestrel connects, and after a dropped
link it comes back by itself. On a device that streams as a phone (kestrel_stream_as_phone(); the planning station,
ADR-035) it connects to the picked Kestrel, and looks for it again after a dropped link; a job asked for meanwhile has
the radio first, and the stream comes back after it
----------------------------------------------------
*/

#define KESTREL_STREAM_PERIOD_MS 1000
#define KESTREL_STREAM_REPLY_TIMEOUT_MS 3000    // a solution took 0.9 to 1.2 s on the bench (ADR-020 step 1)
#define KESTREL_STREAM_RETRY_MS 2000            // after a link that did not open, before advertising again
#define KESTREL_STREAM_LOOK_MS 10000            // as a phone: a Kestrel not found is looked for again after this
#define KESTREL_STREAM_AGAIN_MS 5000            // a wanted stream that could not run is tried again this often
#define KESTREL_STREAM_STOP_TIMEOUT_MS 5000     // an idle waits this long for Bluetooth to stop

static volatile bool stream_wanted = false;     // the Stream foreground is shown
static volatile bool stream_suspended = false;  // the unit is idle
static volatile bool stream_running = false;    // run_stream() has the radio
static bool stream_phone = false;               // the device streams in phone mode too
static volatile bool job_waiting = false;       // a job was asked for: the stream lets the radio go
HEAPS_CAPS_ATTR static kestrel_stream_t stream; // under status_mutex


// The state and its message; counted and logged only when they change, so a state that lasts is said once
static void set_stream(kestrel_stream_state_t state, const char * fmt, ...) {
    char message[sizeof(stream.message)];
    va_list args;
    va_start(args, fmt);
    vsnprintf(message, sizeof(message), fmt, args);
    va_end(args);

    xSemaphoreTake(status_mutex, portMAX_DELAY);
    const bool changed = stream.state != state || strcmp(stream.message, message) != 0;
    if (changed) {
        stream.state = state;
        memcpy(stream.message, message, sizeof(stream.message));
        stream.sequence++;
    }
    xSemaphoreGive(status_mutex);
    if (changed) {
        ESP_LOGI(TAG, "stream: %s", message);
    }
}


kestrel_stream_t kestrel_stream_get(void) {
    kestrel_stream_t copy;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    copy = stream;
    xSemaphoreGive(status_mutex);
    return copy;
}


uint32_t kestrel_stream_now_ms(void) {
    return now_ms();
}


// Why the stream may not run now, or NULL: the mode it works in, and the same radio rule as a pull's
static const char * stream_blocked(void) {
    if (stream_phone && kestrel_settings.mode == KESTREL_MODE_PHONE) {
        if (kestrel_settings.peer_name[0] == '\0') {
            return "No Kestrel picked";
        }
    }
    else if (kestrel_settings.mode != KESTREL_MODE_HUD) {
        return "Stream needs Kestrel mode HUD";
    }
    return kestrel_port_radio_blocked();
}


static bool stream_stopping(void) {
    return !stream_wanted || stream_suspended || job_waiting || (xEventGroupGetBits(link_events) & EV_CANCEL) != 0;
}


// As wait_link(), but waiting is not use of the unit: a stream waits for the Kestrel for as long as it is shown, and
// the unit must still go idle meanwhile
static bool stream_wait(EventBits_t bits, uint32_t timeout_ms) {
    const EventBits_t ends = EV_CANCEL | (bits == EV_CONNECTED ? 0 : EV_DISCONNECTED);
    EventBits_t got = xEventGroupWaitBits(link_events, bits | ends, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms));
    return (got & bits) != 0 && (got & ends) == 0;
}


static void run_stream(void) {
    const char * failure = stream_blocked();
    kl_packet_t p;
    uint16_t nack_reason = 0;
    uint8_t counter = 0;
    const kestrel_settings_t to = kestrel_settings;

    if (failure != NULL) {
        set_stream(KESTREL_STREAM_OFF, "%s", failure);
        return;
    }
    if (job_waiting) {
        return;
    }
    xEventGroupClearBits(link_events, EV_CANCEL);
    central = to.mode == KESTREL_MODE_PHONE;
    stream_running = true;
    set_stream(KESTREL_STREAM_WAITING, "Starting Bluetooth");
    kestrel_port_checkpoint("kestrel: before BLE start");
    if (stack_start() != ESP_OK) {
        failure = "Bluetooth did not start";
        goto stop;
    }
    kestrel_port_checkpoint("kestrel: BLE started");

    while (failure == NULL && !stream_stopping()) {
        // Every connection starts afresh, authentication included (ICD H-12)
        encrypted = false;
        kl_deframer_reset(&deframer);
        rx_len = rx_pos = 0;
        xStreamBufferReset(rx_stream);
        if (central) {
            set_stream(KESTREL_STREAM_WAITING, "Looking for %s", to.peer_name);
            if (!phone_connect(&to)) {
                xEventGroupWaitBits(link_events, EV_CANCEL, pdFALSE, pdFALSE, pdMS_TO_TICKS(KESTREL_STREAM_LOOK_MS));
                failure = stream_blocked();
                continue;
            }
        }
        else {
            int rc = start_advertising();
            if (rc != 0 && rc != BLE_HS_EALREADY) {
                failure = "Advertising failed";
                break;
            }
            set_stream(KESTREL_STREAM_WAITING, "Waiting for the Kestrel (%s)", hud_name);
            while (!stream_wait(EV_CONNECTED, 1000)) {
                if (stream_stopping() || (failure = stream_blocked()) != NULL) {
                    goto stop;
                }
            }
        }

        set_stream(KESTREL_STREAM_LINKING, "Kestrel connected");
        const char * stalled = NULL;
        esp_err_t open_ret = ESP_OK;
        if (central) {
            if ((open_ret = client_subscribe()) != ESP_OK) {
                stalled = "no LiNK service";
            }
            else if ((open_ret = phone_open()) != ESP_OK) {
                stalled = "no answer";
            }
            else if ((open_ret = authenticate()) != ESP_OK) {
                stalled = "authentication";
            }
        }
        else if (!stream_wait(EV_SUBSCRIBED, KESTREL_SUBSCRIBE_TIMEOUT_MS)) {
            stalled = "no subscription";
        }
        else if ((open_ret = expect(KL_TYPE_COMMAND, KL_OP_FREE_TO_COMMUNICATE, KESTREL_OPEN_TIMEOUT_MS, &p)) != ESP_OK ||
                 (open_ret = send_ack(KL_OP_FREE_TO_COMMUNICATE)) != ESP_OK) {
            stalled = "no FreeToCommunicate";
        }
        else if ((open_ret = authenticate()) != ESP_OK) {
            stalled = "authentication";
        }
        if (stalled != NULL) {
            // Close what there is of the link, and let the Kestrel come again
            ESP_LOGW(TAG, "stream: the link did not open: %s (%s)", stalled, esp_err_to_name(open_ret));
            if (conn_handle != BLE_HS_CONN_HANDLE_NONE) {
                ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
                stream_wait(EV_DISCONNECTED, KESTREL_DISCONNECT_TIMEOUT_MS);
            }
            if (!stream_stopping()) {
                vTaskDelay(pdMS_TO_TICKS(KESTREL_STREAM_RETRY_MS));
            }
            continue;
        }

        // The live solution (ICD §7.8), as the vendor app's live screen polls it: one request, one record
        while (!stream_stopping() && (failure = stream_blocked()) == NULL) {
            const uint32_t poll_start = now_ms();
            const uint8_t args[] = {0x00, counter++};
            kl_live_t live;
            esp_err_t ret = exchange(KL_OP_GET_REMOTE_SOLN, args, sizeof(args), KL_OP_SET_REMOTE_SOLN,
                                     KESTREL_STREAM_REPLY_TIMEOUT_MS, &p, NULL, 0, NULL, &nack_reason);
            if (ret == ESP_OK) {
                ret = kl_decode_remote_solution(&p, &live);
                if (ret == ESP_OK) {
                    ret = send_ack(KL_OP_SET_REMOTE_SOLN);
                }
            }
            if (ret == ESP_OK && (!isfinite(live.elevation_mil) || !isfinite(live.wind1_mil))) {
                // A record with no numbers in it, as while a value is edited on the Kestrel (ICD §7.8): not a reading
                set_stream(KESTREL_STREAM_NO_SOLUTION, "Kestrel has no solution now");
            }
            else if (ret == ESP_OK) {
                xSemaphoreTake(status_mutex, portMAX_DELAY);
                stream.reading = live;
                stream.reading_ms = now_ms();
                stream.have_reading = true;
                stream.readings++;
                stream.sequence++;
                xSemaphoreGive(status_mutex);
                set_stream(KESTREL_STREAM_LIVE, "Live");
                if (live_listener != NULL) {
                    live_listener(&live, KESTREL_LIVE_STREAM);
                }
                ESP_LOGD(TAG, "stream: %.1f m, elevation %.2f, wind %.2f / %.2f mil, %" PRIu32 " ms",
                         (double) live.range_m, (double) live.elevation_mil, (double) live.wind1_mil,
                         (double) live.wind2_mil, now_ms() - poll_start);
            }
            else if (ret == ESP_ERR_NOT_SUPPORTED) {
                // The Kestrel refuses: the selected gun is off (ICD: NACK 0x0c)
                ESP_LOGD(TAG, "stream: refused, reason 0x%x", nack_reason);
                set_stream(KESTREL_STREAM_NO_SOLUTION, "Kestrel has no solution now");
            }
            else if (xEventGroupGetBits(link_events) & EV_DISCONNECTED) {
                xSemaphoreTake(status_mutex, portMAX_DELAY);
                stream.drops++;
                xSemaphoreGive(status_mutex);
                break;      // the link again: advertised for, or connected to
            }
            else if (!stream_stopping()) {
                // The link is up, and no solution came that could be read
                ESP_LOGW(TAG, "stream: no reading (%s)", esp_err_to_name(ret));
                set_stream(KESTREL_STREAM_BUSY, "Kestrel is not answering");
            }
            const int32_t rest = (int32_t) KESTREL_STREAM_PERIOD_MS - (int32_t) (now_ms() - poll_start);
            if (rest > 0 && !stream_stopping()) {
                vTaskDelay(pdMS_TO_TICKS(rest));
            }
        }
    }

stop:
    stack_stop();
    kestrel_port_checkpoint("kestrel: BLE stopped");
    stream_running = false;
    set_stream(KESTREL_STREAM_OFF, "%s", failure != NULL ? failure : stream_suspended ? "Asleep" : "Off");
}


void kestrel_stream_set(bool wanted) {
    stream_wanted = wanted;
    if (!wanted && stream_running) {
        xEventGroupSetBits(link_events, EV_CANCEL);
    }
    else if (wanted && service_task != NULL) {
        xTaskNotify(service_task, REQ_STREAM, eSetBits);
    }
}


void kestrel_stream_as_phone(bool allowed) {
    stream_phone = allowed;
}


void kestrel_stream_suspend(bool suspended) {
    stream_suspended = suspended;
    if (suspended) {
        kestrel_stop_receive();     // the unit idles: no phone is being waited for
    }
    if (!suspended) {
        if (stream_wanted && service_task != NULL) {
            xTaskNotify(service_task, REQ_STREAM, eSetBits);
        }
        return;
    }
    // Returns once the radio is off, as the Wi-Fi's suspend does: the unit sleeps after this
    const uint32_t start_ms = now_ms();
    while (stream_running && now_ms() - start_ms < KESTREL_STREAM_STOP_TIMEOUT_MS) {
        xEventGroupSetBits(link_events, EV_CANCEL);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (stream_running) {
        ESP_LOGE(TAG, "stream: Bluetooth still up %d ms after the idle", KESTREL_STREAM_STOP_TIMEOUT_MS);
    }
}


// Keep (ADR-027 step 6): the picked guns as rifles, the one to use last so it is in use; its holds checked against the
// live solution read with the guns when it is the gun selected on the Kestrel
static void run_keep(void) {
    const kestrel_status_t s = kestrel_get_status();
    int kept = 0;
    for (int slot = 0; slot < KESTREL_GUN_LIST_MAX && rifle_listener != NULL; slot++) {
        if ((keep_slots & s.guns_read & (1U << slot)) && slot != keep_in_use &&
            rifle_listener(gun_list[slot], KL_GUN_RECORD_SIZE, NULL, KESTREL_GUN_FROM_5700, false) == ESP_OK) {
            kept++;
        }
    }
    if (rifle_listener != NULL && keep_in_use >= 0 && (s.guns_read & (1U << keep_in_use))) {
        const bool check = keep_in_use == s.guns_selected && gun_list_live_ok;
        if (rifle_listener(gun_list[keep_in_use], KL_GUN_RECORD_SIZE, check ? &gun_list_live : NULL,
                           KESTREL_GUN_FROM_5700, false) == ESP_OK) {
            kept++;
        }
    }
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.kept_count = (uint8_t) kept;
    status.kept_id++;
    xSemaphoreGive(status_mutex);
    ESP_LOGI(TAG, "keep: %d rifle%s kept, slot %d in use", kept, kept == 1 ? "" : "s", keep_in_use);
    set_status(KESTREL_PULL_DONE, "Kept %d rifle%s", kept, kept == 1 ? "" : "s");
}


static void service_task_fn(void * param) {
    while (true) {
        uint32_t requests = 0;
        // A wanted stream that is not running (the mode, Wi-Fi set-up, a failure) is tried again by itself
        const bool again = stream_wanted && !stream_suspended;
        xTaskNotifyWait(0, UINT32_MAX, &requests, again ? pdMS_TO_TICKS(KESTREL_STREAM_AGAIN_MS) : portMAX_DELAY);
        if (requests & ~REQ_STREAM) {
            if (job_waiting) {
                xEventGroupClearBits(link_events, EV_CANCEL);   // it ended the stream, not this job
            }
            job_waiting = false;
        }
        if (requests & REQ_SEARCH) {
            run_search();
        }
        else if (requests & REQ_RECEIVE) {
            run_receive();
        }
        else if (requests & REQ_KEEP) {
            run_keep();
        }
        else if (requests & (REQ_PULL | REQ_RIFLE | REQ_LIVE | REQ_GUNS)) {
            pull_kind = (requests & REQ_GUNS) ? PULL_GUNS : (requests & REQ_RIFLE) ? PULL_RIFLE :
                        (requests & REQ_LIVE) ? PULL_LIVE : PULL_TARGETS;
            run_pull(pull_count);
        }
        if (stream_wanted && !stream_suspended) {
            run_stream();       // returns when the stream is let go, the unit idles, or it may not run
        }
    }
}


static esp_err_t radio_allowed(void) {
    // One job has the radio at a time, and a stream keeps it for as long as it is shown; as a phone it gives way
    if (stream_running && !central) {
        set_status(KESTREL_PULL_FAILED, "Not while Stream is on");
        return ESP_ERR_INVALID_STATE;
    }
    // The device's own reasons: on the unit, BLE with a phone on its access point is the unstable mix (Espressif),
    // and an update needs the radio
    const char * blocked = kestrel_port_radio_blocked();
    if (blocked != NULL) {
        set_status(KESTREL_PULL_FAILED, "%s", blocked);
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}


// A job is about to be asked for: a stream running as a phone, or about to, lets the radio go for it
static void ask_radio(void) {
    if (stream_phone) {
        job_waiting = true;
        if (stream_running) {
            xEventGroupSetBits(link_events, EV_CANCEL);
        }
    }
}


// The job takes the settings as they are now; a change from here on cancels it
static void start_job(bool search) {
    run_settings = kestrel_settings;
    run_is_search = search;
    run_is_receive = false;
    run_is_guns = false;
    xEventGroupClearBits(link_events, EV_CANCEL);
    ask_radio();
    set_status(KESTREL_PULL_RUNNING, "Starting");
}


void kestrel_settings_changed(void) {
    if (stream_running && central && !job_waiting) {
        xEventGroupSetBits(link_events, EV_CANCEL);     // the stream starts again with the Kestrel picked now
        xTaskNotify(service_task, REQ_STREAM, eSetBits);
    }
    // A receive uses none of the Kestrel settings
    if (kestrel_get_status().state != KESTREL_PULL_RUNNING || run_is_receive) {
        return;
    }
    // A search lists Kestrels for phone mode, so picking one while it runs is fine; a pull is for one Kestrel
    bool same = kestrel_settings.mode == run_settings.mode &&
                (run_is_search || (kestrel_settings.peer_addr_type == run_settings.peer_addr_type &&
                                   memcmp(kestrel_settings.peer_addr, run_settings.peer_addr,
                                          sizeof(run_settings.peer_addr)) == 0));
    if (!same) {
        ESP_LOGI(TAG, "settings changed: cancelling the %s", run_is_search ? "search" : "pull");
        xEventGroupSetBits(link_events, EV_CANCEL);
    }
}


esp_err_t kestrel_request_search(void) {
    if (kestrel_get_status().state == KESTREL_PULL_RUNNING) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t ret = radio_allowed();
    if (ret != ESP_OK) {
        return ret;
    }
    start_job(true);
    xTaskNotify(service_task, REQ_SEARCH, eSetBits);
    return ESP_OK;
}


esp_err_t kestrel_choose(int index) {
    kestrel_status_t s = kestrel_get_status();
    if (index < 0 || index >= s.found_count) {
        return ESP_ERR_INVALID_ARG;
    }
    kestrel_settings.peer_addr_type = s.found[index].addr_type;
    memcpy(kestrel_settings.peer_addr, s.found[index].addr, sizeof(kestrel_settings.peer_addr));
    snprintf(kestrel_settings.peer_name, sizeof(kestrel_settings.peer_name), "%s", s.found[index].name);
    ESP_LOGI(TAG, "phone mode: %s picked", kestrel_settings.peer_name);
    kestrel_settings_changed();
    return save_kestrel_settings();
}


// What refuses a pull, and a rifle read, which runs as one
static esp_err_t pull_allowed(void) {
    if (kestrel_settings.mode == KESTREL_MODE_OFF) {
        set_status(KESTREL_PULL_FAILED, "Kestrel is off in the settings");
        return ESP_ERR_INVALID_STATE;
    }
    if (kestrel_get_status().state == KESTREL_PULL_RUNNING) {
        return ESP_ERR_INVALID_STATE;
    }
    if (kestrel_settings.mode == KESTREL_MODE_PHONE && kestrel_settings.peer_name[0] == '\0') {
        set_status(KESTREL_PULL_FAILED, "Pick your Kestrel on the Kestrel page");
        return ESP_ERR_INVALID_STATE;
    }
    return radio_allowed();
}


esp_err_t kestrel_request_pull(int count) {
    if (count < 1 || count > KL_TARGET_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t ret = pull_allowed();
    if (ret != ESP_OK) {
        return ret;
    }
    pull_count = (uint8_t) count;
    start_job(false);
    xTaskNotify(service_task, REQ_PULL, eSetBits);
    return ESP_OK;
}


void kestrel_set_rifle_listener(kestrel_rifle_listener_t listener) {
    rifle_listener = listener;
}


esp_err_t kestrel_request_rifle(void) {
    esp_err_t ret = pull_allowed();
    if (ret != ESP_OK) {
        return ret;
    }
    start_job(false);
    xTaskNotify(service_task, REQ_RIFLE, eSetBits);
    return ESP_OK;
}


esp_err_t kestrel_request_guns(void) {
    esp_err_t ret = pull_allowed();
    if (ret != ESP_OK) {
        return ret;
    }
    start_job(false);
    run_is_guns = true;
    guns_stop = false;
    gun_list_live_ok = false;
    xSemaphoreTake(status_mutex, portMAX_DELAY);
    status.guns_count = 0;
    status.guns_read = 0;
    status.guns_selected = -1;
    status.guns_reading = false;
    status.guns_all = false;
    status.guns_more = false;
    status.guns_restored = false;
    status.guns_id++;
    xSemaphoreGive(status_mutex);
    xTaskNotify(service_task, REQ_GUNS, eSetBits);
    return ESP_OK;
}


void kestrel_stop_guns(void) {
    const kestrel_status_t s = kestrel_get_status();
    if (!run_is_guns || s.state != KESTREL_PULL_RUNNING) {
        return;
    }
    guns_stop = true;
    if (!s.guns_reading) {
        xEventGroupSetBits(link_events, EV_CANCEL);     // still connecting: nothing to put back
    }
}


bool kestrel_gun_list_record(int slot, uint8_t record[KL_GUN_RECORD_SIZE]) {
    if (slot < 0 || slot >= KESTREL_GUN_LIST_MAX || !(kestrel_get_status().guns_read & (1U << slot))) {
        return false;
    }
    memcpy(record, gun_list[slot], KL_GUN_RECORD_SIZE);
    return true;
}


esp_err_t kestrel_keep_guns(uint32_t slots, int in_use) {
    const kestrel_status_t s = kestrel_get_status();
    if (s.state == KESTREL_PULL_RUNNING) {
        return ESP_ERR_INVALID_STATE;
    }
    if (slots == 0 || (slots & ~s.guns_read) != 0 || in_use < 0 || in_use >= KESTREL_GUN_LIST_MAX ||
        !(slots & (1U << in_use))) {
        return ESP_ERR_INVALID_ARG;
    }
    keep_slots = slots;
    keep_in_use = in_use;
    ask_radio();
    set_status(KESTREL_PULL_RUNNING, "Keeping the rifles");
    xTaskNotify(service_task, REQ_KEEP, eSetBits);
    return ESP_OK;
}


void kestrel_set_gun_listed_listener(kestrel_gun_listed_t listener) {
    gun_listed = listener;
}


void kestrel_set_live_listener(kestrel_live_listener_t listener) {
    live_listener = listener;
}


esp_err_t kestrel_request_live(void) {
    esp_err_t ret = pull_allowed();
    if (ret != ESP_OK) {
        return ret;
    }
    start_job(false);
    xTaskNotify(service_task, REQ_LIVE, eSetBits);
    return ESP_OK;
}


void kestrel_set_gun_lookup(kestrel_gun_lookup_t lookup) {
    gun_lookup = lookup;
}


esp_err_t kestrel_request_receive(void) {
    if (kestrel_get_status().state == KESTREL_PULL_RUNNING) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t ret = radio_allowed();
    if (ret != ESP_OK) {
        return ret;
    }
    start_job(false);
    run_is_receive = true;
    xTaskNotify(service_task, REQ_RECEIVE, eSetBits);
    return ESP_OK;
}


void kestrel_stop_receive(void) {
    if (run_is_receive && kestrel_get_status().state == KESTREL_PULL_RUNNING) {
        xEventGroupSetBits(link_events, EV_CANCEL);
    }
}


void kestrel_receive_name(char * buf, size_t size) {
    snprintf(buf, size, "%s", receive_name);
}


esp_err_t kestrel_service_init(void) {
    status_mutex = xSemaphoreCreateMutex();
    link_events = xEventGroupCreate();
    indicate_done = xSemaphoreCreateBinary();
    gattc_done = xSemaphoreCreateBinary();
    rx_stream = xStreamBufferCreate(KESTREL_RX_STREAM_BYTES, 1);
    if (status_mutex == NULL || link_events == NULL || indicate_done == NULL || gattc_done == NULL || rx_stream == NULL) {
        return ESP_ERR_NO_MEM;
    }
    memset(table_value, 0xff, sizeof(table_value));

    // The name the Kestrel lists: "HUD-" and the unit's number, so it stays the same
    unit_number(hud_serial, sizeof(hud_serial));
    snprintf(hud_name, sizeof(hud_name), "HUD-%s", hud_serial);
    snprintf(receive_name, sizeof(receive_name), "ELITE - %s", hud_serial);
    snprintf(status.message, sizeof(status.message), "No pull yet");

    // On the Bluetooth core: NimBLE's port takes events out of its queue under a critical section built on a lock
    // it makes for that call, which keeps out only tasks on the same core. Stopping the stack from the other core
    // while the host takes an event (a connection arriving as a cancelled pull stops) failed its assert
    // (npl_freertos_eventq_remove, 2026-11-07). The host, the controller and the timer that feeds them run on this core
    BaseType_t ok = xTaskCreatePinnedToCoreWithCaps(service_task_fn, "kestrel", KESTREL_SERVICE_TASK_STACK, NULL,
                                                    KESTREL_SERVICE_TASK_PRIORITY, &service_task,
                                                    CONFIG_BT_NIMBLE_PINNED_TO_CORE, HEAPS_CAPS_ALLOC_DEFAULT_FLAGS);
    return ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
