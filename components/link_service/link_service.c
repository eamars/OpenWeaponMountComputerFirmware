#include "link_service.h"

#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "host/util/util.h"

#include "bt_host.h"
#include "common.h"
#include "link_port.h"

#define TAG "link"
#define NVS_NAMESPACE "LINK"

#define TASK_STACK 6144
#define TASK_PRIORITY 3
#if CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM
#define TASK_CAPS (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#else
#define TASK_CAPS (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)
#endif

#define SLOTS 2                         // connections at a time
#define RX_BYTES (2 * OL_LINE_MAX)
#define TICK_MS 250
#define CONNECT_MS 4000                 // one attempt to reach a linked device; Kestrel's jobs have their turn between
#define AGAIN_MS 1000
#define LOOK_MS 2500                    // one listen for devices to link
#define FOUND_FOR_MS 9000               // one not heard for so long is gone from the list
#define STEP_MS 4000
#define SECURE_MS 8000
#define SECURE_ASK_MS 2000              // whoever reached out encrypts first; a PC in its place may not
#define PIECE_MS 10000                  // a piece not confirmed: the connection is broken
#define QUESTION_MS 30000               // no answer is Not now
#define ASK_MS 45000
#define BUSY_AGAIN_MS 3000
#define SLEEP_WAIT_MS 3000
#define KINDS (OL_SENSOR + 1)
#define LINK_FORGOTTEN (-1)             // among a step's statuses: the other no longer has the bond

// ---- Kept: who this device is linked with, one of each kind. Their bonds are NimBLE's, in its own namespace ----------

typedef struct {
    uint8_t linked;
    uint8_t addr_type;
    uint8_t addr[6];
    uint32_t number;
} kept_t;
static struct { kept_t peer[KINDS]; } kept;
static const struct { kept_t peer[KINDS]; } kept_none;

// ---- The connections -------------------------------------------------------------------------------------------------

// A slot is taken in the Bluetooth host's task as a connection comes, so nothing it brings is missed, and freed by the
// link's task once its end was seen to
typedef struct {
    atomic_bool taken;
    uint16_t conn;
    bool out;                           // this device reached out
    ble_addr_t addr;
    bool encrypted;                     // by a bond made with Link
    bool accepted;                      // Link was pressed: a new bond is taken
    bool open;                          // lines go
    bool ending;
    uint32_t secure_at;                 // reached: when a linked device that has not encrypted by then is asked to
    ol_hello_t other;                   // kind OL_KIND_NONE until it was met
    uint16_t in_handle;                 // out: where this device writes
    int ask_id;                         // reached: the request its owner is asked about
    uint32_t forget_at;                 // 0: not asked to forget
    StreamBufferHandle_t rx;
    ol_session_t * session;
    uint8_t * line;                     // the line being sent, a piece at a time
    size_t line_len, line_at, piece;
    bool in_flight;
    uint32_t sent_ms;
} slot_t;
static slot_t slots[SLOTS];

typedef enum { E_NUDGE, E_CONNECTED, E_GONE, E_SUBSCRIBED, E_ENCRYPTED, E_SENT, E_BYTES } what_t;
typedef struct {
    uint8_t what, slot;
    uint16_t conn;                      // the slot may have been given to the next one meanwhile
    int status;
} event_t;
#define NUDGE_ADVERT 1                  // a nudge's status: something connected and was let go, or never was there
static QueueHandle_t events = NULL;
static TaskHandle_t task = NULL;

// A step of reaching out, waited for by the link's task
static SemaphoreHandle_t step = NULL;
static volatile int step_status = 0;
static volatile uint16_t step_conn = BLE_HS_CONN_HANDLE_NONE;

static SemaphoreHandle_t lock = NULL;   // what the getters read
static atomic_uint news;
static atomic_bool awake = true, ready, host_open;
static atomic_int look = OL_KIND_NONE;
static atomic_int answer;               // 1: Link, 2: Not now
static atomic_int forget;               // a set of kinds, bits 1 << kind
static atomic_uint changed;             // things to tell again
static atomic_uint ask_wanted;          // the number to ask, 0: none
static bool forgotten[KINDS];

typedef struct {
    ble_addr_t addr;
    uint32_t number;
    uint8_t kind;
    int16_t rssi;
    uint32_t heard_ms;
} heard_t;
static heard_t heard[LINK_FOUND_MAX];   // under `lock`

static struct {
    link_ask_t state;
    uint32_t number;
    int slot, id;
    uint32_t until, again;
    bool secure;                        // its owner pressed Link: the bond comes next
} ask = {.slot = -1};
static bool advert_used = false;        // something connected by the advertisement
static int question = -1;               // the slot whose owner is asked here
static uint32_t question_until;
static const link_self_t * self;
static uint32_t self_number;

static uint16_t in_value, out_value;
static ble_uuid128_t service_uuid, in_uuid, out_uuid;


static uint32_t now_ms(void) {
    return (uint32_t) (esp_timer_get_time() / 1000);
}


static bool passed(uint32_t at) {
    return (int32_t) (now_ms() - at) >= 0;
}


static void post(what_t what, int slot, uint16_t conn, int status) {
    const event_t e = {.what = what, .slot = (uint8_t) slot, .conn = conn, .status = status};
    if (xQueueSend(events, &e, 0) != pdTRUE && what != E_NUDGE && what != E_BYTES) {
        ESP_LOGE(TAG, "event %d lost", what);       // every tick looks at what a nudge or bytes would have said
    }
}


static void nudge(void) {
    if (events != NULL) {
        post(E_NUDGE, 0, 0, 0);
    }
}


static void tell_news(void) {
    atomic_fetch_add(&news, 1);
}


static const kept_t * kept_of(const ble_addr_t * addr, ol_kind_t * kind) {
    for (int k = 1; k < KINDS; k++) {
        if (kept.peer[k].linked && kept.peer[k].addr_type == addr->type && memcmp(kept.peer[k].addr, addr->val, 6) == 0) {
            *kind = (ol_kind_t) k;
            return &kept.peer[k];
        }
    }
    return NULL;
}


static ble_addr_t addr_of(const kept_t * k) {
    ble_addr_t a = {.type = k->addr_type};
    memcpy(a.val, k->addr, 6);
    return a;
}


/*
----------------------------------------------------
In the Bluetooth host's task: what comes is passed to the link's task
----------------------------------------------------
*/

static int slot_of(uint16_t conn) {
    for (int i = 0; i < SLOTS; i++) {
        if (atomic_load(&slots[i].taken) && slots[i].conn == conn) {
            return i;
        }
    }
    return -1;
}


static int slot_take(uint16_t conn, bool out) {
    struct ble_gap_conn_desc desc;
    if (ble_gap_conn_find(conn, &desc) != 0) {
        return -1;
    }
    for (int i = 0; i < SLOTS; i++) {
        slot_t * s = &slots[i];
        if (!atomic_load(&s->taken)) {
            const slot_t blank = {.rx = s->rx, .session = s->session, .line = s->line};
            xStreamBufferReset(s->rx);
            *s = blank;
            s->conn = conn;
            s->out = out;
            s->addr = desc.peer_id_addr;
            atomic_store(&s->taken, true);
            return i;
        }
    }
    return -1;
}


static void bytes_in(int i, struct os_mbuf * om, bool * lost) {
    static uint8_t flat[512];               // the host's task only
    uint16_t len = 0;
    *lost = ble_hs_mbuf_to_flat(om, flat, sizeof(flat), &len) != 0 || xStreamBufferSend(slots[i].rx, flat, len, 0) != len;
    post(E_BYTES, i, slots[i].conn, 0);
}


static int access_cb(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt * ctxt, void * arg) {
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    const int i = slot_of(conn);
    bool lost = true;
    if (i >= 0) {
        bytes_in(i, ctxt->om, &lost);
    }
    return lost ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;     // the other ends the connection, and tells it all again
}


static struct ble_gatt_svc_def services[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &service_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = &in_uuid.u, .access_cb = access_cb, .flags = BLE_GATT_CHR_F_WRITE, .val_handle = &in_value },
            { .uuid = &out_uuid.u, .access_cb = access_cb, .flags = BLE_GATT_CHR_F_INDICATE, .val_handle = &out_value },
            { 0 },
        },
    },
    { 0 },
};


static void step_done(int status) {
    step_status = status;
    xSemaphoreGive(step);
}


static void hear(const struct ble_gap_disc_desc * d) {
    struct ble_hs_adv_fields f;
    ol_advert_t a;
    if (ble_hs_adv_parse_fields(&f, d->data, d->length_data) != 0 || f.svc_data_uuid128 == NULL ||
        !ol_advert_read(f.svc_data_uuid128, f.svc_data_uuid128_len, &a) || a.kind != atomic_load(&look)) {
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    int at = -1;
    for (int i = 0; i < LINK_FOUND_MAX; i++) {
        const bool gone = heard[i].number == 0 || passed(heard[i].heard_ms + FOUND_FOR_MS);
        if (heard[i].number == a.number) {
            at = i;
            break;
        }
        at = at < 0 && gone ? i : at;
    }
    if (at >= 0) {
        const bool known = heard[at].number == a.number;
        heard[at].rssi = known ? (int16_t) ((3 * heard[at].rssi + d->rssi) / 4) : d->rssi;
        heard[at].addr = d->addr;
        heard[at].number = a.number;
        heard[at].kind = (uint8_t) a.kind;
        heard[at].heard_ms = now_ms();
        if (!known) {
            tell_news();
        }
    }
    xSemaphoreGive(lock);
}


static int gap_event(struct ble_gap_event * event, void * arg) {
    const bool out = arg != NULL;
    int i;
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        hear(&event->disc);
        break;
    case BLE_GAP_EVENT_DISC_COMPLETE:
        step_done(0);
        break;
    case BLE_GAP_EVENT_CONNECT: {
        // As the Kestrel service has it: a connection that came may be reported with an error, and is one if it exists
        struct ble_gap_conn_desc desc;
        const uint16_t conn = event->connect.conn_handle;
        const bool there = event->connect.status == 0 || (!out && ble_gap_conn_find(conn, &desc) == 0);
        i = there ? slot_take(conn, out) : -1;
        if (there && i < 0) {
            ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
        }
        if (out) {
            step_conn = i >= 0 ? conn : BLE_HS_CONN_HANDLE_NONE;
            step_done(i >= 0 ? 0 : event->connect.status != 0 ? event->connect.status : BLE_HS_ENOMEM);
        }
        else {
            post(i >= 0 ? E_CONNECTED : E_NUDGE, i >= 0 ? i : 0, conn, i >= 0 ? 0 : NUDGE_ADVERT);
        }
        break;
    }
    case BLE_GAP_EVENT_DISCONNECT:
        i = slot_of(event->disconnect.conn.conn_handle);
        if (i >= 0) {
            post(E_GONE, i, slots[i].conn, event->disconnect.reason);
            if (slots[i].out) {
                step_done(BLE_HS_ENOTCONN);
            }
        }
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        i = slot_of(event->enc_change.conn_handle);
        if (i >= 0 && slots[i].out) {
            step_done(event->enc_change.status);
        }
        else if (i >= 0) {
            ESP_LOGI(TAG, "encryption: 0x%x", event->enc_change.status);
            post(E_ENCRYPTED, i, slots[i].conn, event->enc_change.status);
        }
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING:
        return BLE_GAP_REPEAT_PAIRING_IGNORE;   // a bond kept is replaced only by Link, which deletes it first
    case BLE_GAP_EVENT_SUBSCRIBE:
        i = slot_of(event->subscribe.conn_handle);
        if (i >= 0 && event->subscribe.attr_handle == out_value && event->subscribe.cur_indicate) {
            post(E_SUBSCRIBED, i, slots[i].conn, 0);
        }
        break;
    case BLE_GAP_EVENT_NOTIFY_TX:
        i = slot_of(event->notify_tx.conn_handle);
        if (i >= 0 && event->notify_tx.indication && event->notify_tx.status != 0) {
            post(E_SENT, i, slots[i].conn, event->notify_tx.status == BLE_HS_EDONE ? 0 : event->notify_tx.status);
        }
        break;
    case BLE_GAP_EVENT_NOTIFY_RX: {
        bool lost = false;
        i = slot_of(event->notify_rx.conn_handle);
        if (i >= 0) {
            bytes_in(i, event->notify_rx.om, &lost);
        }
        if (lost) {
            ble_gap_terminate(event->notify_rx.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        }
        break;
    }
    default:
        break;
    }
    return 0;
}


/*
----------------------------------------------------
Lines out and in, in the link's task
----------------------------------------------------
*/

static void end(slot_t * s, const char * why) {
    if (!s->ending) {
        ESP_LOGI(TAG, "ending the connection: %s", why);
        s->ending = true;
        ble_gap_terminate(s->conn, BLE_ERR_REM_USER_CONN_TERM);
    }
}


static int written(uint16_t conn, const struct ble_gatt_error * error, struct ble_gatt_attr * attr, void * arg) {
    post(E_SENT, (int) (intptr_t) arg, conn, error->status);
    return 0;
}


static void send_piece(slot_t * s) {
    if (s->in_flight || s->line_len == 0 || s->ending) {
        return;
    }
    const size_t room = (size_t) ble_att_mtu(s->conn) - 3, left = s->line_len - s->line_at;
    s->piece = left < room ? left : room;
    int rc;
    if (s->out) {
        rc = ble_gattc_write_flat(s->conn, s->in_handle, &s->line[s->line_at], (uint16_t) s->piece, written,
                                  (void *) (intptr_t) (s - slots));
    }
    else {
        struct os_mbuf * om = ble_hs_mbuf_from_flat(&s->line[s->line_at], (uint16_t) s->piece);
        rc = om != NULL ? ble_gatts_indicate_custom(s->conn, out_value, om) : BLE_HS_ENOMEM;
    }
    if (rc == 0) {
        s->in_flight = true;
        s->sent_ms = now_ms();
    }
    else if (rc != BLE_HS_ENOMEM && rc != BLE_HS_EBUSY) {       // no memory now: the next tick sends it
        end(s, "a piece was not sent");
    }
}


static void pump(slot_t * s) {
    if (s->open && !s->ending) {
        ol_pump(s->session);
        send_piece(s);
    }
}


static bool line_out(void * ctx, const char * line, size_t len) {
    slot_t * s = ctx;
    if (s->line_len != 0) {
        return false;
    }
    memcpy(s->line, line, len);
    s->line_len = len;
    s->line_at = 0;
    return true;
}


static size_t thing_out(void * ctx, ol_thing_t thing, char * out, size_t size) {
    return link_port_thing(thing, out, size);
}


static void met(void * ctx, const ol_hello_t * other) {
    slot_t * s = ctx;
    xSemaphoreTake(lock, portMAX_DELAY);
    s->other = *other;
    xSemaphoreGive(lock);
    // Counted from here: before it has said more than hello, it may be about to ask to be linked anew
    s->secure_at = s->out ? 0 : now_ms() + SECURE_ASK_MS;
    ESP_LOGI(TAG, "met: kind %d, %07" PRIu32 ", %s, link %d", other->kind, other->number, other->version, other->link);
    tell_news();
}


static void told(void * ctx, ol_thing_t thing, const char * is, size_t len, uint32_t at) {
    const slot_t * s = ctx;
    link_port_told(s->other.kind, s->other.number, thing, is, len, now_ms());
}


static void asked(void * ctx, ol_ask_t what, const char * name, int id, uint32_t at) {
    slot_t * s = ctx;
    if (what == OL_ASK_FORGET) {
        ol_answer(s->session, id, NULL);
        s->forget_at = now_ms() + 500;          // the answer goes first
    }
    else if (what != OL_ASK_LINK) {
        ol_answer(s->session, id, "unknown");
    }
    else if (s->encrypted) {
        ol_answer(s->session, id, NULL);
    }
    else if (!atomic_load(&ready) || question >= 0) {
        s->secure_at = 0;                       // it asks to be linked: it has no bond to encrypt with any more
        ol_answer(s->session, id, "busy");
    }
    else {
        s->secure_at = 0;
        question = (int) (s - slots);
        question_until = now_ms() + QUESTION_MS;
        s->ask_id = id;
        atomic_store(&answer, 0);
        link_port_question(true, s->other.kind, s->other.number);
    }
}


static void set_ask(link_ask_t state) {
    xSemaphoreTake(lock, portMAX_DELAY);
    ask.state = state;
    xSemaphoreGive(lock);
    tell_news();
}


static void answered(void * ctx, int id, const char * why) {
    slot_t * s = ctx;
    if (ask.slot != s - slots || id != ask.id) {
        return;
    }
    if (why == NULL) {
        s->accepted = ask.secure = true;
    }
    else if (strcmp(why, "busy") == 0) {
        ask.again = now_ms() + BUSY_AGAIN_MS;
        set_ask(LINK_ASK_BUSY);
    }
    else {
        ask.slot = -1;
        set_ask(LINK_ASK_REFUSED);
        end(s, "not now");
    }
}


static ol_end_t my_end = {.now = now_ms, .send = line_out, .thing = thing_out, .met = met, .told = told, .asked = asked,
                          .answered = answered};


static void open_lines(slot_t * s) {
    ol_open(s->session, &my_end, s);
    s->open = true;
    if (s->encrypted) {
        ol_encrypted(s->session);
    }
    pump(s);
}


/*
----------------------------------------------------
Linked, and not
----------------------------------------------------
*/

static void save_kept(void) {
    ESP_ERROR_CHECK_WITHOUT_ABORT(save_config(NVS_NAMESPACE, &kept, sizeof(kept)));
}


static void keep(const slot_t * s) {
    const ol_kind_t kind = s->other.kind;
    if (kind <= OL_KIND_NONE || kind >= KINDS) {
        return;
    }
    kept_t k = {.linked = 1, .addr_type = s->addr.type, .number = s->other.number};
    memcpy(k.addr, s->addr.val, 6);
    if (kept.peer[kind].linked && memcmp(kept.peer[kind].addr, k.addr, 6) != 0) {
        const ble_addr_t before = addr_of(&kept.peer[kind]);
        ble_store_util_delete_peer(&before);    // one of each kind: the one before is let go
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    kept.peer[kind] = k;
    forgotten[kind] = false;
    xSemaphoreGive(lock);
    save_kept();
    ESP_LOGI(TAG, "linked: kind %d, %07" PRIu32, kind, k.number);
    tell_news();
}


static void drop_kept(ol_kind_t kind) {
    if (!kept.peer[kind].linked) {
        return;
    }
    if (atomic_load(&host_open)) {              // the bond is NimBLE's to delete; without it the kept record is enough:
        const ble_addr_t addr = addr_of(&kept.peer[kind]);      // no bond is used that is not kept here too
        ble_store_util_delete_peer(&addr);
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    memset(&kept.peer[kind], 0, sizeof(kept.peer[kind]));
    forgotten[kind] = false;
    xSemaphoreGive(lock);
    save_kept();
    ESP_LOGI(TAG, "forgotten: kind %d", kind);
    tell_news();
}


/*
----------------------------------------------------
Reaching out: a step at a time
----------------------------------------------------
*/

static int step_wait(uint32_t ms) {
    return xSemaphoreTake(step, pdMS_TO_TICKS(ms)) == pdTRUE ? step_status : BLE_HS_ETIMEOUT;
}


#define STEP(call, ms) (xSemaphoreTake(step, 0), (rc = (call)) == 0 ? (rc = step_wait(ms)) : rc)


static int mtu_done(uint16_t conn, const struct ble_gatt_error * error, uint16_t mtu, void * arg) {
    step_done(error->status);
    return 0;
}


static uint16_t found_start, found_end, found_in, found_out, found_cccd;


static int svc_found(uint16_t conn, const struct ble_gatt_error * error, const struct ble_gatt_svc * svc, void * arg) {
    if (error->status == 0 && svc != NULL) {
        found_start = svc->start_handle;
        found_end = svc->end_handle;
        return 0;
    }
    step_done(error->status == BLE_HS_EDONE ? 0 : error->status);
    return 0;
}


static int chr_found(uint16_t conn, const struct ble_gatt_error * error, const struct ble_gatt_chr * chr, void * arg) {
    if (error->status == 0 && chr != NULL) {
        found_in = ble_uuid_cmp(&chr->uuid.u, &in_uuid.u) == 0 ? chr->val_handle : found_in;
        found_out = ble_uuid_cmp(&chr->uuid.u, &out_uuid.u) == 0 ? chr->val_handle : found_out;
        return 0;
    }
    step_done(error->status == BLE_HS_EDONE ? 0 : error->status);
    return 0;
}


static int dsc_found(uint16_t conn, const struct ble_gatt_error * error, uint16_t chr, const struct ble_gatt_dsc * dsc,
                     void * arg) {
    if (error->status == 0 && dsc != NULL) {
        if (found_cccd == 0 && ble_uuid_u16(&dsc->uuid.u) == BLE_GATT_DSC_CLT_CFG_UUID16) {
            found_cccd = dsc->handle;
        }
        return 0;
    }
    step_done(error->status == BLE_HS_EDONE ? 0 : error->status);
    return 0;
}


static int cccd_written(uint16_t conn, const struct ble_gatt_error * error, struct ble_gatt_attr * attr, void * arg) {
    step_done(error->status);
    return 0;
}


// Open and told what there is: a meeting every 50 ms, four of them skipped by the device reached while it has nothing to
// say, which spares its battery. Gone for 4 s, it is out of reach
static void settle(const slot_t * s) {
    const struct ble_gap_upd_params calm = {
        .itvl_min = BLE_GAP_CONN_ITVL_MS(40), .itvl_max = BLE_GAP_CONN_ITVL_MS(50),
        .latency = 4, .supervision_timeout = BLE_GAP_SUPERVISION_TIMEOUT_MS(4000),
    };
    ble_gap_update_params(s->conn, &calm);
}


// The bond kept with a device, as NimBLE has it; false when it has none
static bool bond_of(const ble_addr_t * addr, struct ble_store_value_sec * bond) {
    const struct ble_store_key_sec key = {.peer_addr = *addr};
    return ble_store_read_peer_sec(&key, bond) == 0;
}


// Connected to addr and its pipes open, or -1. bonded: encrypted with the bond kept, before anything is said
static int reach(const ble_addr_t * addr, bool bonded, int * status) {
    // A meeting every 30 ms while it opens, then calmer (settle). Listening half the time leaves the radio to Wi-Fi and to
    // a Kestrel
    static const struct ble_gap_conn_params params = {
        .scan_itvl = BLE_GAP_SCAN_ITVL_MS(100), .scan_window = BLE_GAP_SCAN_WIN_MS(50),
        .itvl_min = BLE_GAP_CONN_ITVL_MS(30), .itvl_max = BLE_GAP_CONN_ITVL_MS(30),
        .latency = 0, .supervision_timeout = BLE_GAP_SUPERVISION_TIMEOUT_MS(4000),
    };
    int rc;
    const char * at = "connecting";
    step_conn = BLE_HS_CONN_HANDLE_NONE;
    if (!bt_host_seek(0)) {
        *status = BLE_HS_EBUSY;
        return -1;
    }
    STEP(ble_gap_connect(BLE_OWN_ADDR_PUBLIC, addr, CONNECT_MS, &params, gap_event, (void *) 1), CONNECT_MS + 2000);
    if (rc != 0) {
        ble_gap_conn_cancel();
    }
    bt_host_seek_end();
    const int i = step_conn != BLE_HS_CONN_HANDLE_NONE ? slot_of(step_conn) : -1;
    *status = rc;
    if (rc != 0 || i < 0) {
        return -1;
    }
    slot_t * s = &slots[i];
    const uint32_t start = now_ms();
    found_start = found_end = found_in = found_out = found_cccd = 0;
    at = "the packets' size";
    STEP(ble_gattc_exchange_mtu(s->conn, mtu_done, NULL), STEP_MS);
    if (rc == 0 && bonded) {
        // With the bond kept, and no other. A device reached that has forgotten it says so, or NimBLE makes a new bond in
        // its place, which nobody agreed to (its MYNEWT_VAL_BLE_RESTART_PAIR; the station has it off, ADR-040)
        struct ble_store_value_sec before, after;
        at = "the bond";
        rc = bond_of(addr, &before) ? 0 : LINK_FORGOTTEN;
        if (rc == 0) {
            STEP(ble_gap_security_initiate(s->conn), SECURE_MS);
            if (rc == BLE_HS_HCI_ERR(BLE_ERR_PINKEY_MISSING) || !bond_of(addr, &after) ||
                memcmp(after.ltk, before.ltk, sizeof(before.ltk)) != 0) {
                rc = LINK_FORGOTTEN;
                ble_store_util_delete_peer(addr);
            }
        }
        s->encrypted = rc == 0;
    }
    if (rc == 0) {
        at = "the link's service";
        STEP(ble_gattc_disc_svc_by_uuid(s->conn, &service_uuid.u, svc_found, NULL), STEP_MS);
        rc = rc == 0 && found_start == 0 ? BLE_HS_ENOENT : rc;
    }
    if (rc == 0) {
        STEP(ble_gattc_disc_all_chrs(s->conn, found_start, found_end, chr_found, NULL), STEP_MS);
        rc = rc == 0 && (found_in == 0 || found_out == 0) ? BLE_HS_ENOENT : rc;
    }
    if (rc == 0) {
        STEP(ble_gattc_disc_all_dscs(s->conn, found_out, found_end, dsc_found, NULL), STEP_MS);
        rc = rc == 0 && found_cccd == 0 ? BLE_HS_ENOENT : rc;
    }
    if (rc == 0) {
        static const uint8_t indicate[] = {0x02, 0x00};
        at = "listening";
        s->in_handle = found_in;
        STEP(ble_gattc_write_flat(s->conn, found_cccd, indicate, sizeof(indicate), cccd_written, NULL), STEP_MS);
    }
    *status = rc;
    if (rc != 0) {
        ESP_LOGW(TAG, "%s: 0x%x", at, rc);
        end(s, "it did not open");
        return -1;
    }
    ESP_LOGI(TAG, "open in %" PRIu32 " ms, packets of %u", now_ms() - start, ble_att_mtu(s->conn));
    open_lines(s);
    if (bonded) {
        settle(s);
    }
    return i;
}


static int slot_with(ol_kind_t kind) {
    for (int i = 0; i < SLOTS; i++) {
        const slot_t * s = &slots[i];
        ol_kind_t k;
        if (atomic_load(&s->taken) && kept_of(&s->addr, &k) != NULL && k == kind) {
            return i;
        }
    }
    return -1;
}


static bool reaches(int kind) {
    return (self->reaches & (1U << kind)) != 0;
}


static void reach_linked(void) {
    static uint32_t again[KINDS];
    for (int k = 1; k < KINDS; k++) {
        if (!reaches(k) || !kept.peer[k].linked || forgotten[k] || slot_with((ol_kind_t) k) >= 0 || !passed(again[k])) {
            continue;
        }
        const ble_addr_t addr = addr_of(&kept.peer[k]);
        int status;
        const int i = reach(&addr, true, &status);
        again[k] = now_ms() + (status == BLE_HS_EBUSY ? TICK_MS : AGAIN_MS);
        if (i < 0 && status == LINK_FORGOTTEN) {
            ESP_LOGW(TAG, "kind %d has forgotten this device", k);
            xSemaphoreTake(lock, portMAX_DELAY);
            forgotten[k] = true;
            xSemaphoreGive(lock);
        }
        if (i >= 0 || forgotten[k]) {
            tell_news();
        }
    }
}


// The page that lists who can be linked is open: listens, a while at a time
static void listen(void) {
    int rc;
    const struct ble_gap_disc_params params = {.passive = 1, .filter_duplicates = 0, .itvl = BLE_GAP_SCAN_ITVL_MS(100),
                                               .window = BLE_GAP_SCAN_WIN_MS(60)};
    if (!bt_host_seek(0)) {
        return;
    }
    STEP(ble_gap_disc(BLE_OWN_ADDR_PUBLIC, LOOK_MS, &params, gap_event, (void *) 1), LOOK_MS + 1000);
    if (rc != 0) {
        ble_gap_disc_cancel();
    }
    bt_host_seek_end();
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < LINK_FOUND_MAX; i++) {
        if (heard[i].number != 0 && passed(heard[i].heard_ms + FOUND_FOR_MS)) {
            memset(&heard[i], 0, sizeof(heard[i]));
            tell_news();
        }
    }
    xSemaphoreGive(lock);
}


static void ask_end(link_ask_t state) {
    if (ask.slot >= 0) {
        end(&slots[ask.slot], "asking is over");
    }
    ask.slot = -1;
    ask.secure = false;
    set_ask(state);
}


static void ask_go_on(void) {
    const uint32_t wanted = atomic_exchange(&ask_wanted, 0);
    if (wanted != 0 && ask.slot < 0) {
        ble_addr_t addr;
        bool there = false;
        xSemaphoreTake(lock, portMAX_DELAY);
        for (int i = 0; i < LINK_FOUND_MAX; i++) {
            if (heard[i].number == wanted) {
                addr = heard[i].addr;
                there = true;
            }
        }
        ask.number = wanted;
        xSemaphoreGive(lock);
        set_ask(LINK_ASK_WAITING);
        int status = BLE_HS_ENOENT;
        if (there) {
            ble_store_util_delete_peer(&addr);  // a bond of before is no use: the other may have forgotten it
        }
        for (int i = 0; there && i < 3 && ask.slot < 0; i++) {
            ask.slot = reach(&addr, false, &status);
            if (ask.slot < 0) {
                vTaskDelay(pdMS_TO_TICKS(500));
            }
        }
        if (ask.slot < 0) {
            set_ask(LINK_ASK_FAILED);
            return;
        }
        ask.until = now_ms() + ASK_MS;
        ask.id = ol_ask(slots[ask.slot].session, "link");
        pump(&slots[ask.slot]);
    }
    if (ask.slot < 0) {
        return;
    }
    slot_t * s = &slots[ask.slot];
    if (ask.secure) {
        int rc;
        ask.secure = false;
        STEP(ble_gap_security_initiate(s->conn), SECURE_MS);
        if (rc != 0) {
            ESP_LOGW(TAG, "the bond: 0x%x", rc);
            ask_end(LINK_ASK_FAILED);
            return;
        }
        s->encrypted = true;
        keep(s);
        ol_encrypted(s->session);
        pump(s);
        ask.slot = -1;
        settle(s);
        set_ask(LINK_ASK_DONE);
    }
    else if (ask.state == LINK_ASK_BUSY && passed(ask.again)) {
        ask.until = now_ms() + ASK_MS;
        ask.id = ol_ask(s->session, "link");
        ask.again = now_ms() + BUSY_AGAIN_MS;
        pump(s);
    }
    else if (passed(ask.until)) {
        ask_end(LINK_ASK_FAILED);
    }
    if (atomic_load(&look) == OL_KIND_NONE && ask.slot >= 0) {
        ask_end(LINK_ASK_NONE);                 // its page was left
    }
}


/*
----------------------------------------------------
Being reached
----------------------------------------------------
*/

static void advertise(void) {
    static bool on = false, fast = false;
    bool wanted = atomic_load(&ready);
    for (int k = 1; k < KINDS; k++) {
        wanted |= !reaches(k) && kept.peer[k].linked && slot_with((ol_kind_t) k) < 0;
    }
    bool room = false;
    for (int i = 0; i < SLOTS; i++) {
        room |= !atomic_load(&slots[i].taken);
    }
    wanted = wanted && room && atomic_load(&host_open);
    on = on && !advert_used;                    // a connection takes it off the air
    advert_used = false;
    if (wanted == on && (!on || fast == atomic_load(&ready))) {
        return;
    }
    on = wanted;
    fast = atomic_load(&ready);
    if (!wanted) {
        bt_host_advertise(BT_ADVERT_LINK, NULL);
        return;
    }
    // One field beside the flags (link.md). From an address of the link's own: a Kestrel paired with this device as its
    // HUD connects to the HUD's address as soon as it sees it
    bt_advert_t advert = {
        .own_addr_type = BLE_OWN_ADDR_RANDOM,
        .data = {2, BLE_HS_ADV_TYPE_FLAGS, BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
                 1 + OL_ADVERT_SIZE, BLE_HS_ADV_TYPE_SVC_DATA_UUID128},
        .data_len = 5 + OL_ADVERT_SIZE,
        .interval_ms = fast ? 60 : 150,
        .event = gap_event,
    };
    const ol_advert_t me = {.link = OL_LINK_NUMBER, .kind = self->kind, .number = self_number};
    ol_advert_write(&me, &advert.data[5]);
    ble_hs_id_copy_addr(BLE_ADDR_PUBLIC, advert.random, NULL);
    advert.random[0] ^= 0x35;
    advert.random[5] |= 0xc0;
    bt_host_advertise(BT_ADVERT_LINK, &advert);
}


static void question_over(void) {
    slot_t * s = &slots[question];
    const int said = atomic_exchange(&answer, 0);
    if (said == 0 && !passed(question_until) && atomic_load(&ready) && atomic_load(&s->taken)) {
        return;
    }
    if (atomic_load(&s->taken)) {
        s->accepted = said == 1;
        if (s->accepted) {
            ble_store_util_delete_peer(&s->addr);       // linked before, and the other forgot: a new bond now
        }
        ol_answer(s->session, s->ask_id, said == 1 ? NULL : "refused");
        pump(s);
    }
    question = -1;
    link_port_question(false, s->other.kind, s->other.number);
}


/*
----------------------------------------------------
The task
----------------------------------------------------
*/

static void gone(slot_t * s, int reason) {
    const int i = (int) (s - slots);
    ol_kind_t kind;
    ESP_LOGI(TAG, "disconnected: 0x%x", reason);
    if (s->forget_at != 0 && kept_of(&s->addr, &kind) != NULL) {
        drop_kept(kind);                        // it was only waiting for the answer to go
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    atomic_store(&s->taken, false);
    xSemaphoreGive(lock);
    if (question == i) {
        question_over();
    }
    if (ask.slot == i) {
        ask.slot = -1;
        ask.secure = false;
        set_ask(LINK_ASK_FAILED);
    }
    tell_news();
}


static void take_event(const event_t * e) {
    slot_t * s = &slots[e->slot];
    if (e->what == E_NUDGE || !atomic_load(&s->taken) || s->conn != e->conn) {
        advert_used |= e->status == NUDGE_ADVERT;
        return;
    }
    ol_kind_t kind;
    switch (e->what) {
    case E_CONNECTED:
        advert_used = true;
        ESP_LOGI(TAG, "connected: %s", kept_of(&s->addr, &kind) != NULL ? "linked" : "a stranger");
        break;
    case E_SUBSCRIBED:
    case E_BYTES:                               // a linked device may listen since before: both ends remember it does
        if (!s->open) {
            open_lines(s);
        }
        break;
    case E_ENCRYPTED:
        if (e->status != 0) {
            ESP_LOGW(TAG, "not encrypted: 0x%x", e->status);
        }
        else if (s->accepted || kept_of(&s->addr, &kind) != NULL) {
            s->encrypted = true;
            ESP_LOGI(TAG, "encrypted");
            if (s->accepted) {
                keep(s);
            }
            if (s->open) {
                ol_encrypted(s->session);
            }
            tell_news();
        }
        else {
            ble_store_util_delete_peer(&s->addr);       // a bond nobody here pressed Link for
            end(s, "a stranger");
        }
        break;
    case E_SENT:
        s->in_flight = false;
        if (e->status != 0) {
            end(s, "a piece was refused");
            break;
        }
        s->line_at += s->piece;
        if (s->line_at >= s->line_len) {
            s->line_len = 0;
        }
        break;
    case E_GONE:
        gone(s, e->status);
        break;
    default:
        break;
    }
}


static void read_lines(slot_t * s) {
    static uint8_t some[256];               // this task only
    size_t n;
    while (s->open && (n = xStreamBufferReceive(s->rx, some, sizeof(some), 0)) > 0) {
        ol_take(s->session, some, n);
    }
}


static void close_host(void) {
    if (ask.slot >= 0) {
        ask_end(LINK_ASK_NONE);
    }
    for (int i = 0; i < SLOTS; i++) {
        if (atomic_load(&slots[i].taken)) {
            end(&slots[i], "the radio is let go");
        }
    }
    event_t e;
    const uint32_t start = now_ms();
    while (now_ms() - start < 1500 && (atomic_load(&slots[0].taken) || atomic_load(&slots[1].taken))) {
        if (xQueueReceive(events, &e, pdMS_TO_TICKS(50)) == pdTRUE) {
            take_event(&e);
        }
    }
    atomic_store(&host_open, false);
    advertise();                                // off
    bt_host_close();
    for (int i = 0; i < SLOTS; i++) {
        if (atomic_load(&slots[i].taken)) {
            gone(&slots[i], -1);
        }
    }
    ESP_LOGI(TAG, "closed");
    tell_news();
}


static bool wanted_now(void) {
    if (!atomic_load(&awake) || link_port_blocked() || bt_host_wanted_alone()) {
        return false;
    }
    bool use = atomic_load(&ready) || atomic_load(&look) != OL_KIND_NONE || atomic_load(&ask_wanted) != 0;
    for (int k = 1; k < KINDS; k++) {
        use |= kept.peer[k].linked && !forgotten[k];
    }
    return use;
}


static void forget_asked(void) {
    const int kinds = atomic_exchange(&forget, 0);
    for (int k = 1; k < KINDS; k++) {
        if (!(kinds & (1 << k))) {
            continue;
        }
        const int i = slot_with((ol_kind_t) k);
        if (i >= 0 && slots[i].encrypted && ol_ask(slots[i].session, "forget") != 0) {
            slots[i].forget_at = now_ms() + 1500;       // the other hears it first
            pump(&slots[i]);
        }
        else {
            drop_kept((ol_kind_t) k);
            if (i >= 0) {
                end(&slots[i], "forgotten");
            }
        }
    }
    for (int i = 0; i < SLOTS; i++) {
        slot_t * s = &slots[i];
        ol_kind_t kind;
        if (atomic_load(&s->taken) && s->forget_at != 0 && passed(s->forget_at)) {
            s->forget_at = 0;
            if (kept_of(&s->addr, &kind) != NULL) {
                drop_kept(kind);
            }
            end(s, "forgotten");
        }
    }
}


static void task_fn(void * arg) {
    uint32_t open_again = 0;
    while (true) {
        event_t e;
        if (xQueueReceive(events, &e, pdMS_TO_TICKS(TICK_MS)) == pdTRUE) {
            do {
                take_event(&e);
            } while (xQueueReceive(events, &e, 0) == pdTRUE);
        }
        const bool want = wanted_now();
        if (want && !atomic_load(&host_open) && passed(open_again)) {
            if (bt_host_open(NULL, NULL) == ESP_OK) {
                atomic_store(&host_open, true);
                ESP_LOGI(TAG, "open");
            }
            open_again = now_ms() + AGAIN_MS;
        }
        else if (!want && atomic_load(&host_open)) {
            close_host();
        }
        forget_asked();                         // works with the radio off too
        if (!atomic_load(&host_open)) {
            continue;
        }
        const uint32_t things = atomic_exchange(&changed, 0);
        for (int i = 0; i < SLOTS; i++) {
            slot_t * s = &slots[i];
            if (!atomic_load(&s->taken)) {
                continue;
            }
            read_lines(s);
            if (things != 0 && s->open) {
                ol_changed(s->session, (ol_thing_t) things);
            }
            pump(s);
            if (s->in_flight && passed(s->sent_ms + PIECE_MS)) {
                end(s, "no answer");
            }
            ol_kind_t kind;
            if (s->secure_at != 0 && passed(s->secure_at)) {
                s->secure_at = 0;
                if (!s->encrypted && kept_of(&s->addr, &kind) != NULL) {
                    ble_gap_security_initiate(s->conn);
                }
            }
        }
        if (question >= 0) {
            question_over();
        }
        advertise();
        ask_go_on();
        if (atomic_load(&look) != OL_KIND_NONE && ask.slot < 0) {
            listen();
        }
        else {
            reach_linked();
        }
    }
}


/*
----------------------------------------------------
From any task
----------------------------------------------------
*/

esp_err_t link_service_start(void) {
    char number[8];
    self = link_port_self();
    unit_number(number, sizeof(number));
    self_number = (uint32_t) strtoul(number, NULL, 10);
    my_end.kind = self->kind;
    my_end.number = self_number;
    my_end.version = self->version;
    my_end.tells = self->tells;
    my_end.wants = self->wants;
    service_uuid.u.type = in_uuid.u.type = out_uuid.u.type = BLE_UUID_TYPE_128;
    memcpy(service_uuid.value, ol_uuid_service, 16);
    memcpy(in_uuid.value, ol_uuid_in, 16);
    memcpy(out_uuid.value, ol_uuid_out, 16);

    load_config(NVS_NAMESPACE, &kept, &kept_none, sizeof(kept));
    events = xQueueCreate(32, sizeof(event_t));
    step = xSemaphoreCreateBinary();
    lock = xSemaphoreCreateMutex();
    bool ok = events != NULL && step != NULL && lock != NULL;
    for (int i = 0; i < SLOTS; i++) {
        slots[i].rx = xStreamBufferCreateWithCaps(RX_BYTES, 1, MALLOC_CAP_SPIRAM);
        slots[i].session = heap_caps_malloc(sizeof(ol_session_t), MALLOC_CAP_SPIRAM);
        slots[i].line = heap_caps_malloc(OL_LINE_MAX, MALLOC_CAP_SPIRAM);
        ok = ok && slots[i].rx != NULL && slots[i].session != NULL && slots[i].line != NULL;
    }
    if (!ok) {
        return ESP_ERR_NO_MEM;
    }
    bt_host_serve(services);
    // On the Bluetooth core, as whoever opens the Bluetooth host (bt_host.h)
    return xTaskCreatePinnedToCoreWithCaps(task_fn, "link", TASK_STACK, NULL, TASK_PRIORITY, &task,
                                           CONFIG_BT_NIMBLE_PINNED_TO_CORE, TASK_CAPS) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}


void link_service_awake(bool on) {
    atomic_store(&awake, on);
    nudge();
    const uint32_t start = now_ms();
    while (!on && atomic_load(&host_open) && now_ms() - start < SLEEP_WAIT_MS) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (!on && atomic_load(&host_open)) {
        ESP_LOGE(TAG, "still open %d ms after the idle", SLEEP_WAIT_MS);
    }
}


void link_service_changed(ol_thing_t thing) {
    atomic_fetch_or(&changed, thing);
    nudge();
}


link_peer_t link_service_peer(ol_kind_t kind) {
    link_peer_t p = {0};
    if (lock == NULL || kind <= OL_KIND_NONE || kind >= KINDS) {
        return p;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    p.linked = kept.peer[kind].linked;
    p.number = kept.peer[kind].number;
    p.forgotten = forgotten[kind];
    const int i = p.linked ? slot_with(kind) : -1;
    if (i >= 0 && slots[i].encrypted && slots[i].other.kind == kind) {
        p.connected = true;
        p.other_link = slots[i].other.link != OL_LINK_NUMBER;
        memcpy(p.version, slots[i].other.version, sizeof(p.version));
    }
    xSemaphoreGive(lock);
    return p;
}


uint32_t link_service_news(void) {
    return atomic_load(&news);
}


void link_service_forget(ol_kind_t kind) {
    atomic_fetch_or(&forget, 1 << kind);
    nudge();
}


void link_service_ready(bool on) {
    atomic_store(&ready, on);
    nudge();
}


void link_service_answer(bool link) {
    atomic_store(&answer, link ? 1 : 2);
    nudge();
}


void link_service_look(ol_kind_t kind) {
    if (lock == NULL || atomic_exchange(&look, kind) == (int) kind) {
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    memset(heard, 0, sizeof(heard));
    if (ask.slot < 0) {
        ask.state = LINK_ASK_NONE;
    }
    xSemaphoreGive(lock);
    nudge();
}


int link_service_found(link_found_t * out, int max) {
    int n = 0;
    if (lock == NULL) {
        return 0;                               // not started yet
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < LINK_FOUND_MAX; i++) {
        if (heard[i].number == 0) {
            continue;
        }
        int at = n < max ? n++ : max;           // the nearest first
        while (at > 0 && out[at - 1].rssi < heard[i].rssi) {
            if (at < max) {
                out[at] = out[at - 1];
            }
            at--;
        }
        if (at < max) {
            out[at] = (link_found_t) {.number = heard[i].number, .rssi = (int8_t) heard[i].rssi};
        }
    }
    xSemaphoreGive(lock);
    return n;
}


void link_service_ask(uint32_t number) {
    atomic_store(&ask_wanted, number);
    nudge();
}


link_ask_t link_service_asking(uint32_t * number) {
    if (lock == NULL) {
        return LINK_ASK_NONE;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    const link_ask_t state = ask.state;
    if (number != NULL) {
        *number = ask.number;
    }
    xSemaphoreGive(lock);
    return state;
}


void link_service_state(char * out, size_t size) {
    static const char * const names[KINDS] = {"", "rifle", "station", "timer", "sensor"};
    int n = snprintf(out, size, "open=%d air=%d ready=%d look=%d ask=%d stack=%u", atomic_load(&host_open),
                     atomic_load(&host_open) && ble_gap_adv_active(), atomic_load(&ready), atomic_load(&look), ask.state,
                     task != NULL ? (unsigned) uxTaskGetStackHighWaterMark(task) : 0);
    for (int k = 1; k < KINDS && n < (int) size; k++) {
        const link_peer_t p = link_service_peer((ol_kind_t) k);
        if (p.linked) {
            n += snprintf(out + n, size - (size_t) n, " %s=%07" PRIu32 ":%s", names[k], p.number,
                          p.connected ? "connected" : p.forgotten ? "forgotten" : "away");
        }
    }
    for (int i = 0; i < SLOTS && n < (int) size; i++) {
        const slot_t * s = &slots[i];
        if (atomic_load(&s->taken)) {
            n += snprintf(out + n, size - (size_t) n, " conn%u=%s%s%s%s", s->conn, s->out ? "out" : "in", s->open ? ",open" : "",
                          s->encrypted ? ",encrypted" : "", s->ending ? ",ending" : "");
        }
    }
    link_found_t f[LINK_FOUND_MAX];
    const int found = link_service_found(f, LINK_FOUND_MAX);
    for (int i = 0; i < found && n < (int) size; i++) {
        n += snprintf(out + n, size - (size_t) n, " found=%07" PRIu32 "@%d", f[i].number, f[i].rssi);
    }
}
