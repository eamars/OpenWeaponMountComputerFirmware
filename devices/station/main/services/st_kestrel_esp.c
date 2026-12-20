/*
 * The station's Kestrel on the Tab5: the unit's Kestrel service (components/kestrel_service), its controller the
 * C6's (kestrel_port_esp.c). Always in phone mode: the station reads a Kestrel 5700 as the phone app does and answers
 * Kestrel LiNK as a Kestrel; it is never a Kestrel's HUD.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "esp_log.h"
#include "kestrel_service.h"
#include "st_card.h"
#include "st_holds.h"
#include "st_kestrel.h"
#include "st_platform.h"

static const char *TAG = "st_kestrel";

typedef enum { JOB_NONE, JOB_SEARCH, JOB_READ, JOB_RECEIVE, JOB_KEEP } job_t;
static volatile job_t s_job;

/* The guns as they arrive, read on the service's task: their values, worked out once */
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static st_gun_t s_guns[ST_KESTREL_GUNS_MAX];
static volatile uint32_t s_guns_seq;

static void on_gun_listed(int slot, const uint8_t *record) {
    if (slot < 0 || slot >= ST_KESTREL_GUNS_MAX) {
        return;
    }
    st_gun_t g = {.slot = slot};
    g.known = st_holds_decode(record, ST_RIFLE_RECORD_SIZE, &g.v);
    taskENTER_CRITICAL(&s_lock);
    s_guns[slot] = g;
    s_guns_seq++;
    taskEXIT_CRITICAL(&s_lock);
}

/* A gun read and kept, or sent from Kestrel LiNK: a rifle on the card, in use */
static esp_err_t on_rifle(const uint8_t *record, size_t len, const kl_live_t *live, kestrel_gun_source_t source,
                          bool replace_kept) {
    (void)live;
    if (replace_kept) {
        st_rifles_remove_all();     /* the app's Override: the rifles kept go to Removed rifles, from where they can
                                     * be put back */
    }
    char name[48];
    if (!st_rifles_keep(record, len, source == KESTREL_GUN_FROM_APP ? "Kestrel LiNK" : "the Kestrel 5700", name,
                        sizeof name)) {
        ESP_LOGW(TAG, "a gun was not kept: its record does not read, or the card did not take it");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "kept %s", name);
    return ESP_OK;
}

/* The kept rifles, for Kestrel LiNK to read as a Kestrel's guns: the one in use first, then by name */
typedef struct {
    char (*names)[48];
    int n, room;
} names_t;

static void named(const char *file, void *ctx) {
    names_t *l = ctx;
    size_t len = strlen(file);
    if (len <= 5 || len - 5 >= 48 || strcmp(file + len - 5, ".json") != 0) {
        return;
    }
    if (l->n == l->room) {
        int room = l->room ? l->room * 2 : 16;
        char (*more)[48] = realloc(l->names, (size_t)room * sizeof *more);
        if (!more) {
            return;
        }
        l->names = more;
        l->room = room;
    }
    memcpy(l->names[l->n], file, len - 5);
    l->names[l->n++][len - 5] = 0;
}

static int by_name(const void *a, const void *b) {
    return strcmp(a, b);
}

static bool gun_lookup(int position, uint8_t record[KL_GUN_RECORD_SIZE], bool *in_use) {
    char folder[200], use[48] = "";
    snprintf(folder, sizeof folder, "%s/rifles", st_platform_card());
    st_platform_setting("rifle", use, sizeof use);
    names_t l = {0};
    st_card_each(folder, named, &l);
    if (l.n > 1) {
        qsort(l.names, (size_t)l.n, sizeof *l.names, by_name);
    }
    for (int i = 0; i < l.n && use[0]; i++) {       /* the one in use first */
        if (strcmp(l.names[i], use) == 0) {
            char first[48];
            memcpy(first, l.names[i], sizeof first);
            memmove(l.names[1], l.names[0], (size_t)i * sizeof *l.names);
            memcpy(l.names[0], first, sizeof first);
        }
    }
    bool ok = false;
    for (int i = 0, n = 0; i < l.n && !ok; i++) {   /* a file without a record is passed over */
        uint8_t r[ST_RIFLE_RECORD_SIZE];
        if (st_rifles_record(l.names[i], r) && n++ == position) {
            memcpy(record, r, sizeof r);
            *in_use = strcmp(l.names[i], use) == 0;
            ok = true;
        }
    }
    free(l.names);
    return ok;
}

void st_kestrel_start(void) {
    load_kestrel_settings();
    kestrel_settings.mode = KESTREL_MODE_PHONE;     /* in memory: the station is only ever a phone, or a Kestrel */
    kestrel_set_rifle_listener(on_rifle);
    kestrel_set_gun_lookup(gun_lookup);
    kestrel_set_gun_listed_listener(on_gun_listed);
    esp_err_t err = kestrel_service_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "the Kestrel service did not start: %s", esp_err_to_name(err));
    }
}

static int bits(uint32_t v) {
    int n = 0;
    for (; v; v &= v - 1) {
        n++;
    }
    return n;
}

void st_kestrel_status(st_kestrel_status_t *out) {
    const kestrel_status_t s = kestrel_get_status();
    memset(out, 0, sizeof *out);
    bool running = s.state == KESTREL_PULL_RUNNING;
    switch (running ? s_job : JOB_NONE) {
    case JOB_SEARCH: out->state = ST_K_SEARCHING; break;
    case JOB_READ: out->state = ST_K_READING; break;
    case JOB_RECEIVE: out->state = ST_K_RECEIVING; break;
    default:
        out->state = s.state == KESTREL_PULL_FAILED ? ST_K_FAILED : s.state == KESTREL_PULL_DONE ? ST_K_DONE : running
                     ? ST_K_READING : ST_K_IDLE;
        break;
    }
    out->seq = s.sequence + s.guns_id * 7 + s.found_id * 13 + s.received_id * 17 + s.kept_id * 19 + s_guns_seq * 23;
    st_copy(out->message, sizeof out->message, s.message);
    st_copy(out->kestrel, sizeof out->kestrel, kestrel_settings.peer_name);
    out->found = s.found_count > ST_KESTREL_FOUND_MAX ? ST_KESTREL_FOUND_MAX : s.found_count;
    for (int i = 0; i < out->found; i++) {
        st_copy(out->found_names[i], sizeof out->found_names[i], s.found[i].name);
    }
    out->guns = s.guns_count;
    out->read = bits(s.guns_read);
    out->selected = s.guns_selected;
    out->all = s.guns_all;
    kestrel_receive_name(out->receive_name, sizeof out->receive_name);
    out->received = s.received_id;
    st_copy(out->received_name, sizeof out->received_name, s.received_name);
}

bool st_kestrel_search(void) {
    if (kestrel_request_search() != ESP_OK) {
        return false;
    }
    s_job = JOB_SEARCH;
    return true;
}

bool st_kestrel_pick(int found) {
    return kestrel_choose(found) == ESP_OK;
}

bool st_kestrel_read_guns(void) {
    taskENTER_CRITICAL(&s_lock);
    memset(s_guns, 0, sizeof s_guns);
    s_guns_seq++;
    taskEXIT_CRITICAL(&s_lock);
    if (kestrel_request_guns() != ESP_OK) {
        return false;
    }
    s_job = JOB_READ;
    return true;
}

bool st_kestrel_gun(int slot, st_gun_t *out) {
    if (slot < 0 || slot >= ST_KESTREL_GUNS_MAX) {
        return false;
    }
    taskENTER_CRITICAL(&s_lock);
    *out = s_guns[slot];
    taskEXIT_CRITICAL(&s_lock);
    return out->known;
}

bool st_kestrel_keep(uint32_t slots, int in_use) {
    if (kestrel_keep_guns(slots, in_use) != ESP_OK) {
        return false;
    }
    s_job = JOB_KEEP;
    return true;
}

bool st_kestrel_receive(void) {
    if (kestrel_request_receive() != ESP_OK) {
        return false;
    }
    s_job = JOB_RECEIVE;
    return true;
}

void st_kestrel_stop(void) {
    if (s_job == JOB_READ) {
        kestrel_stop_guns();
    } else if (s_job == JOB_RECEIVE) {
        kestrel_stop_receive();
    }
}
