/*
 * The Garmin Xero on the Tab5 (ADR-040): found, paired by a number on both screens, encrypted, and its service opened, so
 * that components/xero can list and read its sessions. The Bluetooth host is shared with the rifle's link and the Kestrel
 * (components/bt_host).
 *
 * The Xero is only ever asked to pair on the pairing page, and only while its broadcast offers it: asked at another time, it
 * restarted. Nothing that names it is logged.
 */
#include "st_xero.h"

#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "bt_host.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include "host/util/util.h"
#include "st_platform.h"
#include "xero_link.h"

static const char *TAG = "st_xero";

#define PRODUCT 4053                            /* a Xero C1 Pro, as its broadcast says */
#define LOOK_FOR_MS 45000                       /* the paired one: it is silent for up to 14 s between its broadcasts */
#define PAIR_FOR_MS (5 * 60 * 1000)             /* one that offers to pair: its page is found on it meanwhile */
#define TURN_MS 10000                           /* one attempt; the rifle's link and the Kestrel have their turn between */
#define BETWEEN_MS 700
#define STEP_MS 5000
#define SECURE_MS 8000
#define NUMBER_MS 40000                         /* Bluetooth itself gives up 30 s after the last word */
#define PACKETS 128
#define PACKET 20                               /* a packet's room: the Xero keeps to Bluetooth's smallest */
#define BUFFERS 6                               /* the Xero's at most, of the dozen all of Bluetooth's users share */
#define STACK 6144

/* Among a step's statuses, beside NimBLE's own */
#define STOPPED 0x9001
#define LOST 0x9002
#define NOT_BONDED 0x9003

typedef enum { JOB_NONE, JOB_PAIR, JOB_READ } job_t;

typedef struct {
    uint16_t len;                               /* 0: the connection is gone */
    uint8_t d[XERO_PACKET_MAX];
} packet_t;

typedef struct {
    xero_file_t file;
    xero_session_t s;
} kept_t;

/* What the pages ask and see, under s_lock */
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static st_xero_status_t s;
static kept_t *s_kept[XERO_FILES_MAX];          /* the newest first, each in s_room */
static job_t s_job;
static bool s_go_on;
static atomic_uint s_asked;                     /* counts what was asked; the task does the last */
static ble_addr_t s_forget;
static bool s_forgets;

/* The task's own */
static TaskHandle_t s_task;
static unsigned s_doing;                        /* of s_asked */
static SemaphoreHandle_t s_step;
static QueueHandle_t s_in;
static kept_t *s_room;
static xero_link_t *s_link;
static volatile int s_status;
static volatile uint16_t s_conn = BLE_HS_CONN_HANDLE_NONE;
static volatile uint32_t s_number;
static volatile bool s_numbered;
static atomic_int s_answer;                     /* the person's: 0 none yet, 1 the same, -1 not */
static ble_addr_t s_heard;                      /* who last said it is a Xero */
static bool s_heard_one;

static uint32_t now_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

/* Something else was asked, or its page was left */
static bool stopped(void) {
    return s_doing != atomic_load(&s_asked) || bt_host_wanted_alone();
}

/* ---- what it says ------------------------------------------------------------------------------------------------- */

static void say(st_xero_state_t state, st_xero_why_t why) {
    taskENTER_CRITICAL(&s_lock);
    if (s_doing == atomic_load(&s_asked)) {     /* else the page has something new under way */
        s.state = state;
        s.why = why;
        s.seq++;
    }
    taskEXIT_CRITICAL(&s_lock);
}

/* The one paired, in the station's settings: "1 a1b2c3d4e5f6 2026-12-30", its address's kind, the address, the day */
static bool paired_with(ble_addr_t *a, char on[11]) {
    char v[40];
    unsigned kind, b[6];
    on[0] = 0;
    if (!st_platform_setting("xero", v, sizeof v) ||
        sscanf(v, "%u %2x%2x%2x%2x%2x%2x %10s", &kind, &b[5], &b[4], &b[3], &b[2], &b[1], &b[0], on) < 7) {
        return false;
    }
    a->type = (uint8_t)kind;
    for (int i = 0; i < 6; i++) {
        a->val[i] = (uint8_t)b[i];
    }
    return true;
}

static void keep_pair(const ble_addr_t *a) {
    char v[40], today[11];
    st_platform_date(today);
    snprintf(v, sizeof v, "%u %02x%02x%02x%02x%02x%02x %s", a->type, a->val[5], a->val[4], a->val[3], a->val[2], a->val[1],
             a->val[0], today);
    st_platform_set_setting("xero", v);
    taskENTER_CRITICAL(&s_lock);
    s.paired = true;
    memcpy(s.paired_on, today, sizeof s.paired_on);
    s.seq++;
    taskEXIT_CRITICAL(&s_lock);
}

/* ---- Bluetooth's events -------------------------------------------------------------------------------------------- */

static void step_done(int status) {
    s_status = status;
    xSemaphoreGive(s_step);
}

/* What the step ended with. Its page left, it ends too */
static int step_wait(uint32_t ms) {
    const uint32_t start = now_ms();
    while (now_ms() - start < ms) {
        if (xSemaphoreTake(s_step, pdMS_TO_TICKS(100)) == pdTRUE) {
            return s_status;
        }
        if (stopped()) {
            return STOPPED;
        }
    }
    return BLE_HS_ETIMEOUT;
}

#define STEP(call, ms) (xSemaphoreTake(s_step, 0), (rc = (call)) == 0 ? (rc = step_wait(ms)) : rc)

/* A Xero that offers to pair ends the search: its product in its maker's data, its options in its service's (the interface
 * document, 2.1) */
static void heard(const struct ble_gap_disc_desc *d) {
    const uint8_t *p = d->data, *end = p + d->length_data;
    bool offers = false;
    while (p + 1 < end && p[0] > 0 && p + 1 + p[0] <= end) {
        const uint8_t type = p[1], n = p[0] - 1, *v = p + 2;
        if (type == BLE_HS_ADV_TYPE_MFG_DATA && n >= 4 && v[0] == 0x87 && v[1] == 0x00 && (v[2] << 8 | v[3]) == PRODUCT) {
            s_heard_one = true;
            s_heard = d->addr;
        } else if (type == BLE_HS_ADV_TYPE_SVC_DATA_UUID16 && n >= 5 && v[0] == 0x1F && v[1] == 0xFE && v[2] == 0) {
            offers = (v[3] & 1) != 0;
        }
        p += 1 + p[0];
    }
    if (offers && s_heard_one && ble_addr_cmp(&d->addr, &s_heard) == 0) {
        ble_gap_disc_cancel();
        step_done(0);
    }
}

static int gap_event(struct ble_gap_event *e, void *arg) {
    (void)arg;
    static packet_t p;                          /* the host's task alone is here */
    switch (e->type) {
    case BLE_GAP_EVENT_DISC:
        heard(&e->disc);
        break;
    case BLE_GAP_EVENT_DISC_COMPLETE:
        step_done(BLE_HS_ETIMEOUT);
        break;
    case BLE_GAP_EVENT_CONNECT:
        s_conn = e->connect.status == 0 ? e->connect.conn_handle : BLE_HS_CONN_HANDLE_NONE;
        step_done(e->connect.status);
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        if (e->disconnect.reason != BLE_HS_HCI_ERR(BLE_ERR_CONN_TERM_LOCAL)) {
            ESP_LOGW(TAG, "it is gone: 0x%x", e->disconnect.reason);
        }
        s_conn = BLE_HS_CONN_HANDLE_NONE;
        p.len = 0;
        xQueueSend(s_in, &p, 0);
        step_done(LOST);
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        step_done(e->enc_change.status);
        break;
    case BLE_GAP_EVENT_PASSKEY_ACTION:
        if (e->passkey.params.action == BLE_SM_IOACT_NUMCMP) {
            s_number = e->passkey.params.numcmp;
            s_numbered = true;
        }
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING:
        return BLE_GAP_REPEAT_PAIRING_IGNORE;   /* a bond is made on the pairing page, and nowhere else */
    case BLE_GAP_EVENT_NOTIFY_RX: {
        const uint16_t n = OS_MBUF_PKTLEN(e->notify_rx.om);
        if (n > 0 && n <= sizeof p.d && ble_hs_mbuf_to_flat(e->notify_rx.om, p.d, sizeof p.d, NULL) == 0) {
            p.len = n;
            if (xQueueSend(s_in, &p, 0) != pdTRUE) {
                ESP_LOGW(TAG, "a packet lost: no room");
            }
        }
        break;
    }
    default:
        break;
    }
    return 0;
}

/* ---- its connection ------------------------------------------------------------------------------------------------- */

static int connect_to(const ble_addr_t *to) {
    static const struct ble_gap_conn_params params = {
        .scan_itvl = BLE_GAP_SCAN_ITVL_MS(100), .scan_window = BLE_GAP_SCAN_WIN_MS(80),
        .itvl_min = BLE_GAP_CONN_ITVL_MS(15), .itvl_max = BLE_GAP_CONN_ITVL_MS(30),
        .latency = 0, .supervision_timeout = BLE_GAP_SUPERVISION_TIMEOUT_MS(4000),
    };
    int rc;
    STEP(ble_gap_connect(BLE_OWN_ADDR_PUBLIC, to, TURN_MS, &params, gap_event, NULL), TURN_MS + 2000);
    if (rc == STOPPED || rc == BLE_HS_ETIMEOUT) {
        if (ble_gap_conn_cancel() == 0) {
            xSemaphoreTake(s_step, pdMS_TO_TICKS(2000));        /* it says so itself, or that it connected after all */
        }
    }
    return rc;
}

/* Connected to the one paired; or, with `to` NULL, to one heard to offer pairing */
static int reach(const ble_addr_t *to, uint32_t for_ms) {
    const struct ble_gap_disc_params look = {.itvl = BLE_GAP_SCAN_ITVL_MS(100), .window = BLE_GAP_SCAN_WIN_MS(60)};
    const uint32_t start = now_ms();
    int rc = BLE_HS_ETIMEOUT;
    s_heard_one = false;
    while (now_ms() - start < for_ms) {
        if (stopped()) {
            return STOPPED;
        }
        if (!bt_host_seek(500)) {
            continue;
        }
        rc = 0;
        if (!to) {
            STEP(ble_gap_disc(BLE_OWN_ADDR_PUBLIC, TURN_MS, &look, gap_event, NULL), TURN_MS + 1000);
            if (rc != 0) {
                ble_gap_disc_cancel();
            }
        }
        rc = rc != 0 ? rc : connect_to(to ? to : &s_heard);
        bt_host_seek_end();
        if (rc == 0 || rc == STOPPED) {
            return rc;
        }
        vTaskDelay(pdMS_TO_TICKS(BETWEEN_MS));
    }
    return rc;
}

static void let_go(void) {
    if (s_conn != BLE_HS_CONN_HANDLE_NONE && ble_gap_terminate(s_conn, BLE_ERR_REM_USER_CONN_TERM) == 0) {
        for (int i = 0; i < 30 && s_conn != BLE_HS_CONN_HANDLE_NONE; i++) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

/* With the bond kept, and no other. One it has forgotten is deleted: it is no use any more */
static int secure(const ble_addr_t *peer) {
    int rc;
    const struct ble_store_key_sec key = {.peer_addr = *peer};
    struct ble_store_value_sec bond;
    if (ble_store_read_peer_sec(&key, &bond) != 0 || !bond.ltk_present) {
        return NOT_BONDED;                      /* asked now, NimBLE would pair */
    }
    STEP(ble_gap_security_initiate(s_conn), SECURE_MS);
    if (rc == BLE_HS_HCI_ERR(BLE_ERR_PINKEY_MISSING)) {
        ble_store_util_delete_peer(peer);
        return NOT_BONDED;
    }
    return rc;
}

/* Paired by the number on both, which a person says are the same. *asked: it came as far as the number */
static int pair(ble_addr_t *peer, bool *asked) {
    int rc;
    struct ble_gap_conn_desc d;
    *asked = false;
    if (ble_gap_conn_find(s_conn, &d) != 0) {
        return LOST;
    }
    *peer = d.peer_id_addr;
    ble_store_util_delete_peer(peer);
    s_numbered = false;
    atomic_store(&s_answer, 0);
    bt_host_compare_numbers(true);
    xSemaphoreTake(s_step, 0);
    rc = ble_gap_security_initiate(s_conn);
    uint32_t start = now_ms(), wait = NUMBER_MS;
    bool answered = false;
    while (rc == 0) {
        if (xSemaphoreTake(s_step, pdMS_TO_TICKS(100)) == pdTRUE) {
            rc = s_status;
            break;
        }
        if (now_ms() - start > wait) {
            rc = BLE_HS_ETIMEOUT;
        }
        if (s_numbered && !*asked) {
            *asked = true;
            taskENTER_CRITICAL(&s_lock);
            s.number = s_number;
            s.answered = false;
            taskEXIT_CRITICAL(&s_lock);
            say(ST_X_NUMBER, ST_XF_NONE);
        }
        const int answer = stopped() ? -1 : atomic_load(&s_answer);
        if (*asked && !answered && answer != 0) {
            answered = true;
            struct ble_sm_io io = {.action = BLE_SM_IOACT_NUMCMP, .numcmp_accept = answer > 0};
            ble_sm_inject_io(s_conn, &io);
            start = answer > 0 ? start : now_ms();
            wait = answer > 0 ? wait : 2000;    /* a No is told to the Xero, and that is all */
        } else if (!*asked && stopped()) {
            rc = STOPPED;
        }
    }
    bt_host_compare_numbers(false);
    if (rc == 0) {
        vTaskDelay(pdMS_TO_TICKS(500));         /* its keys still come */
        if (ble_gap_conn_find(s_conn, &d) != 0 || !d.sec_state.bonded || !d.sec_state.authenticated) {
            rc = LOST;
        }
    }
    if (rc != 0) {
        ble_store_util_delete_peer(peer);
    }
    return rc;
}

/* ---- its service -------------------------------------------------------------------------------------------------------- */

#define XERO_UUID(low) BLE_UUID128_INIT(0x66, 0x9a, 0x0c, 0x20, 0x00, 0x08, 0x9a, 0x94, 0xe3, 0x11, 0x7b, 0x66, low, 0x28, 0x4e, 0x6a)
static const ble_uuid128_t SERVICE = XERO_UUID(0x00), IN = XERO_UUID(0x10), OUT = XERO_UUID(0x20);
static uint16_t s_first, s_last, s_from_it, s_after_it, s_to_it, s_notify;

static int mtu_done(uint16_t c, const struct ble_gatt_error *e, uint16_t mtu, void *arg) {
    step_done(e->status);
    return 0;
}

static int svc_found(uint16_t c, const struct ble_gatt_error *e, const struct ble_gatt_svc *v, void *arg) {
    if (e->status == 0 && v) {
        s_first = v->start_handle;
        s_last = v->end_handle;
        return 0;
    }
    step_done(e->status == BLE_HS_EDONE ? 0 : e->status);
    return 0;
}

static int chr_found(uint16_t c, const struct ble_gatt_error *e, const struct ble_gatt_chr *v, void *arg) {
    if (e->status == 0 && v) {
        if (s_from_it && !s_after_it) {
            s_after_it = v->def_handle;
        }
        s_from_it = ble_uuid_cmp(&v->uuid.u, &IN.u) == 0 ? v->val_handle : s_from_it;
        s_to_it = ble_uuid_cmp(&v->uuid.u, &OUT.u) == 0 ? v->val_handle : s_to_it;
        return 0;
    }
    step_done(e->status == BLE_HS_EDONE ? 0 : e->status);
    return 0;
}

static int dsc_found(uint16_t c, const struct ble_gatt_error *e, uint16_t chr, const struct ble_gatt_dsc *v, void *arg) {
    if (e->status == 0 && v) {
        if (!s_notify && ble_uuid_u16(&v->uuid.u) == BLE_GATT_DSC_CLT_CFG_UUID16) {
            s_notify = v->handle;
        }
        return 0;
    }
    step_done(e->status == BLE_HS_EDONE ? 0 : e->status);
    return 0;
}

static int written(uint16_t c, const struct ble_gatt_error *e, struct ble_gatt_attr *a, void *arg) {
    step_done(e->status);
    return 0;
}

static int open_service(void) {
    static const uint8_t NOTIFY[] = {1, 0};
    int rc;
    s_first = s_last = s_from_it = s_after_it = s_to_it = s_notify = 0;
    STEP(ble_gattc_exchange_mtu(s_conn, mtu_done, NULL), STEP_MS);     /* it keeps to 23, and may say no */
    STEP(ble_gattc_disc_svc_by_uuid(s_conn, &SERVICE.u, svc_found, NULL), STEP_MS);
    rc = rc == 0 && !s_first ? BLE_HS_ENOENT : rc;
    if (rc == 0) {
        STEP(ble_gattc_disc_all_chrs(s_conn, s_first, s_last, chr_found, NULL), STEP_MS);
        rc = rc == 0 && (!s_from_it || !s_to_it) ? BLE_HS_ENOENT : rc;
    }
    if (rc == 0) {
        STEP(ble_gattc_disc_all_dscs(s_conn, s_from_it, s_after_it ? s_after_it - 1 : s_last, dsc_found, NULL), STEP_MS);
        rc = rc == 0 && !s_notify ? BLE_HS_ENOENT : rc;
    }
    if (rc == 0) {
        STEP(ble_gattc_write_flat(s_conn, s_notify, NOTIFY, sizeof NOTIFY, written, NULL), STEP_MS);
    }
    return rc;
}

/* ---- xero_link's port ------------------------------------------------------------------------------------------------------ */

/* It acknowledges packet after packet, faster than they go out: the ones before go first, so that the Kestrel and the
 * rifle's link, which use the same buffers, find one for what they say */
static bool port_send(void *ctx, const uint8_t *d, size_t n) {
    (void)ctx;
    int rc = BLE_HS_ENOMEM;
    for (int i = 0; i < 200 && rc == BLE_HS_ENOMEM && s_conn != BLE_HS_CONN_HANDLE_NONE; i++) {
        if (os_msys_count() - os_msys_num_free() < BUFFERS) {
            rc = ble_gattc_write_no_rsp_flat(s_conn, s_to_it, d, (uint16_t)n);
        }
        if (rc == BLE_HS_ENOMEM) {
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
    if (rc != 0) {
        ESP_LOGW(TAG, "not sent: 0x%x, %d of %d buffers free, connected %d", rc, os_msys_num_free(), os_msys_count(), s_conn != BLE_HS_CONN_HANDLE_NONE);
    }
    return rc == 0;
}

static int port_receive(void *ctx, uint8_t data[XERO_PACKET_MAX], uint32_t ms) {
    (void)ctx;
    static packet_t p;
    if (stopped()) {
        return -1;
    }
    if (xQueueReceive(s_in, &p, pdMS_TO_TICKS(ms)) != pdTRUE) {
        return 0;
    }
    memcpy(data, p.d, p.len);
    return p.len > 0 ? p.len : -1;
}

static uint32_t port_now(void *ctx) {
    (void)ctx;
    return now_ms();
}

/* ---- the jobs ------------------------------------------------------------------------------------------------------------ */

static void job_pair(void) {
    ble_addr_t before, peer;
    char on[11];
    bool asked;
    const bool had = paired_with(&before, on);
    int rc = reach(NULL, PAIR_FOR_MS);
    if (rc != 0) {
        say(ST_X_FAILED, ST_XF_SILENT);
        return;
    }
    rc = pair(&peer, &asked);
    if (rc == 0) {
        if (had && ble_addr_cmp(&before, &peer) != 0) {
            ble_store_util_delete_peer(&before);
        }
        keep_pair(&peer);
        ESP_LOGI(TAG, "paired");
        say(ST_X_DONE, ST_XF_NONE);
    } else {
        ESP_LOGW(TAG, "not paired: 0x%x", rc);
        say(ST_X_FAILED, asked ? ST_XF_REFUSED : ST_XF_SILENT);
    }
}

/* Read before, on this page: by its id, which stays until the Xero restarts */
static bool have(const xero_file_t *f) {
    for (int i = 0; i < s.sessions; i++) {
        if (s_kept[i]->file.most == f->most && s_kept[i]->file.least == f->least) {
            return true;
        }
    }
    return false;
}

/* A session in its place among the others. One of the same first shot was read before, under another id */
static void keep(const xero_file_t *f, const xero_session_t *is) {
    int at = 0;
    while (at < s.sessions && s_kept[at]->s.when > is->when) {
        at++;
    }
    const bool again = at < s.sessions && s_kept[at]->s.when == is->when;
    kept_t *k = again ? s_kept[at] : &s_room[s.sessions];
    taskENTER_CRITICAL(&s_lock);
    if (s_doing == atomic_load(&s_asked) && s.sessions + !again <= XERO_FILES_MAX) {
        k->file = *f;
        k->s = *is;
        if (!again) {
            memmove(&s_kept[at + 1], &s_kept[at], (size_t)(s.sessions - at) * sizeof *s_kept);
            s_kept[at] = k;
            s.sessions++;
        }
    }
    taskEXIT_CRITICAL(&s_lock);
}

static void counted(int listed, int read) {
    taskENTER_CRITICAL(&s_lock);
    s.listed = listed;
    s.read = read;
    taskEXIT_CRITICAL(&s_lock);
    say(ST_X_READING, ST_XF_NONE);
}

/* Connected to the one paired, and its list; *r says how the asking went once *rc is 0 */
static void list(const ble_addr_t *peer, uint32_t for_ms, const xero_port_t *port, xero_file_t *files, int *n, int *rc, xero_result_t *r) {
    *r = XERO_LOST;
    xQueueReset(s_in);
    *rc = reach(peer, for_ms);
    *rc = *rc != 0 ? *rc : secure(peer);
    *rc = *rc != 0 ? *rc : open_service();
    if (*rc == 0) {
        *r = xero_open(s_link, port);
        *r = *r == XERO_OK ? xero_list(s_link, files, n) : *r;
    }
}

static void job_read(bool go_on) {
    static ST_LARGE xero_file_t files[XERO_FILES_MAX];
    static ST_LARGE xero_session_t is;
    ble_addr_t peer;
    char on[11];
    if (!paired_with(&peer, on)) {
        say(ST_X_FAILED, ST_XF_FORGOTTEN);
        return;
    }
    if (!go_on) {
        taskENTER_CRITICAL(&s_lock);
        s.sessions = s_doing == atomic_load(&s_asked) ? 0 : s.sessions;
        taskEXIT_CRITICAL(&s_lock);
    }
    static const xero_port_t PORT = {.send = port_send, .receive = port_receive, .now_ms = port_now, .packet = PACKET};
    const uint32_t start = now_ms();
    int rc, n = 0, left_out = 0;
    xero_result_t r;
    for (int tries = 0;; tries++) {             /* it may let go as soon as it is reached (1 in 20): reached again, then */
        list(&peer, LOOK_FOR_MS - (now_ms() - start), &PORT, files, &n, &rc, &r);
        if (rc == 0 && r == XERO_OK) {
            break;
        }
        ESP_LOGW(TAG, "no list: 0x%x, %d", rc, r);
        if (rc == NOT_BONDED || tries == 2 || stopped() || now_ms() - start > LOOK_FOR_MS - TURN_MS) {
            say(ST_X_FAILED, rc == NOT_BONDED ? ST_XF_FORGOTTEN : ST_XF_SILENT);
            return;
        }
        let_go();
    }
    const uint32_t listed = now_ms();
    int read = 0;
    counted(n, read);
    for (int i = 0; i < n && (r == XERO_OK || r == XERO_REFUSED || r == XERO_DAMAGED); i++) {
        if (!have(&files[i])) {
            r = xero_read(s_link, &files[i]);
            if (r == XERO_LOST || r == XERO_SILENT) {
                break;
            }
            const bool good = r == XERO_OK && xero_session_read(s_link->file, s_link->in_file, &is) == XERO_FILE_OK;
            if (good) {
                keep(&files[i], &is);
            }
            left_out += !good;
        }
        counted(n, ++read);
    }
    ESP_LOGI(TAG, "%d of %d read, %d left out: listed in %" PRIu32 " ms, read in %" PRIu32 "; stack left %u of %d", read, n,
             left_out, listed - start, now_ms() - listed, (unsigned)uxTaskGetStackHighWaterMark(NULL), STACK);
    xero_close(s_link);
    vTaskDelay(pdMS_TO_TICKS(100));
    say(read == n ? ST_X_DONE : ST_X_FAILED, read == n ? ST_XF_NONE : ST_XF_LOST);
}

static void run(void *arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        taskENTER_CRITICAL(&s_lock);
        s_doing = atomic_load(&s_asked);
        const job_t job = s_job;
        const bool go_on = s_go_on, forgets = s_forgets;
        const ble_addr_t gone = s_forget;
        s_forgets = false;
        taskEXIT_CRITICAL(&s_lock);
        if (job == JOB_NONE && !forgets) {
            continue;
        }
        const esp_err_t err = bt_host_open(NULL, NULL);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Bluetooth: %s", esp_err_to_name(err));
            say(ST_X_FAILED, ST_XF_RADIO);
            continue;
        }
        if (forgets) {
            ble_store_util_delete_peer(&gone);
        }
        if (job == JOB_PAIR) {
            job_pair();
        } else if (job == JOB_READ) {
            job_read(go_on);
        }
        let_go();
        bt_host_close();
    }
}

/* ---- the pages' side -------------------------------------------------------------------------------------------------------- */

static bool ready(void) {
    if (s_task) {
        return true;
    }
    s_step = s_step ? s_step : xSemaphoreCreateBinary();
    s_in = s_in ? s_in : xQueueCreateWithCaps(PACKETS, sizeof(packet_t), MALLOC_CAP_SPIRAM);
    s_room = s_room ? s_room : st_platform_big(XERO_FILES_MAX * sizeof *s_room);
    s_link = s_link ? s_link : st_platform_big(sizeof *s_link);
    /* on the Bluetooth core, as bt_host asks */
    return s_step && s_in && s_room && s_link && xTaskCreatePinnedToCore(run, "xero", STACK, NULL, 4, &s_task, 0) == pdPASS;
}

static void ask(job_t job, bool go_on, st_xero_state_t state) {
    const bool can = (job == JOB_NONE && !s_forgets) || ready();
    taskENTER_CRITICAL(&s_lock);
    s_job = job;
    s_go_on = go_on;
    atomic_fetch_add(&s_asked, 1);
    s.state = can ? state : ST_X_FAILED;
    s.why = can ? ST_XF_NONE : ST_XF_RADIO;
    s.answered = false;
    if (job == JOB_READ && !go_on) {
        s.sessions = s.listed = s.read = 0;
    }
    s.seq++;
    taskEXIT_CRITICAL(&s_lock);
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
}

void st_xero_status(st_xero_status_t *out) {
    static bool looked;
    if (!looked) {
        ble_addr_t a;
        char on[11];
        const bool is = paired_with(&a, on);
        taskENTER_CRITICAL(&s_lock);
        looked = true;
        s.paired = is;
        memcpy(s.paired_on, on, sizeof s.paired_on);
        taskEXIT_CRITICAL(&s_lock);
    }
    taskENTER_CRITICAL(&s_lock);
    *out = s;
    taskEXIT_CRITICAL(&s_lock);
}

void st_xero_pair(void) {
    ask(JOB_PAIR, false, ST_X_PAIRING);
}

void st_xero_answer(bool same) {
    taskENTER_CRITICAL(&s_lock);
    s.answered = same;
    s.seq++;
    taskEXIT_CRITICAL(&s_lock);
    atomic_store(&s_answer, same ? 1 : -1);
}

void st_xero_read(bool go_on) {
    ask(JOB_READ, go_on, ST_X_LOOKING);
}

bool st_xero_session(int i, xero_session_t *out) {
    taskENTER_CRITICAL(&s_lock);
    const bool there = i >= 0 && i < s.sessions;
    if (there) {
        *out = s_kept[i]->s;
    }
    taskEXIT_CRITICAL(&s_lock);
    return there;
}

void st_xero_stop(void) {
    ask(JOB_NONE, false, ST_X_IDLE);
}

void st_xero_forget(void) {
    char on[11];
    ble_addr_t gone = {0};
    const bool is = paired_with(&gone, on);
    st_platform_set_setting("xero", "");
    taskENTER_CRITICAL(&s_lock);
    s_forget = gone;
    s_forgets = is;
    s.paired = false;
    s.paired_on[0] = 0;
    taskEXIT_CRITICAL(&s_lock);
    ask(JOB_NONE, false, ST_X_IDLE);
}
