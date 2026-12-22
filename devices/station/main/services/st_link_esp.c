/*
 * The station's side of the link (components/link_service, link_port.h): it tells the stage sent, takes the rifle's
 * card, and says what became of the stage there. The stage and what the rifle holds are kept in the station's settings, so
 * a restart loses neither.
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "link_port.h"
#include "link_service.h"
#include "ota_update.h"
#include "st_air.h"
#include "st_c6.h"
#include "st_link.h"
#include "st_platform.h"
#include "wifi.h"

static const char *TAG = "st_link";

#define OFFER_MAX 3000                          /* a stage of 15 rows as told; a setting holds 4000 */

static SemaphoreHandle_t s_lock;
static uint32_t s_number;
EXT_RAM_BSS_ATTR static char s_offer[OFFER_MAX];    /* the stage sent last, as it is told; "" none */
static uint32_t s_offer_rev, s_pulled_rev;      /* its version; the one the rifle pulled last */
static bool s_on;                               /* the rifle's card holds that one still */
static char s_stage[80], s_offer_stage[80], s_at[8];
static st_card_size_t s_card = {.rows = 12, .letters = true};
static bool s_card_told;                        /* since this start */
static st_took_t s_took[4];
static int s_took_n;
static uint32_t s_news;

static void set_u32(const char *name, uint32_t v) {
    char t[12];
    snprintf(t, sizeof t, "%" PRIu32, v);
    st_platform_set_setting(name, t);
}

static uint32_t get_u32(const char *name) {
    char t[12];
    return st_platform_setting(name, t, sizeof t) ? (uint32_t)strtoul(t, NULL, 10) : 0;
}

/* What the rifle holds of the station's: "<0|1> <when> <words>" */
static void keep_on(void) {
    char t[100];
    snprintf(t, sizeof t, "%d %s %s", s_on, s_at[0] ? s_at : "-", s_stage);
    st_platform_set_setting("rifle_on", t);
}

void st_link_init(void) {
    char number[8], t[100];
    s_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_lock ? ESP_OK : ESP_ERR_NO_MEM);
    unit_number(number, sizeof number);
    s_number = (uint32_t)strtoul(number, NULL, 10);
    s_offer_rev = get_u32("offer_rev");
    s_pulled_rev = get_u32("pulled_rev");
    if (!st_platform_setting("offer", s_offer, sizeof s_offer)) {
        s_offer[0] = 0;
    }
    if (st_platform_setting("offer_name", t, sizeof t)) {
        st_copy(s_offer_stage, sizeof s_offer_stage, t);
    }
    if (st_platform_setting("rifle_on", t, sizeof t)) {
        s_on = t[0] == '1';
        char *at = t[0] && t[1] ? t + 2 : t, *words = strchr(at, ' ');
        if (words) {
            *words++ = 0;
            st_copy(s_at, sizeof s_at, strcmp(at, "-") ? at : "");
            st_copy(s_stage, sizeof s_stage, words);
        }
    }
    if (st_platform_setting("rifle_card", t, sizeof t)) {       /* "12 A", "10 1" */
        const int rows = atoi(t);
        s_card.rows = rows >= 1 && rows <= OL_ROWS_MAX ? rows : 12;
        s_card.letters = t[0] && t[strlen(t) - 1] == 'A';
    }
}

void st_link_start(void) {
    const esp_err_t err = link_service_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "not started: %s", esp_err_to_name(err));
    } else if (!st_platform_bluetooth()) {
        link_service_awake(false);
    }
}

/* ---- the Bluetooth switch ---------------------------------------------------------------------------------------- */

bool st_platform_bluetooth(void) {
    char v[4];
    return !st_platform_setting("bluetooth", v, sizeof v) || strcmp(v, "0") != 0;
}

/* On a task of its own: letting the radio go waits for it. Taps meanwhile are followed until it stands as asked */
static void bluetooth_task(void *arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        st_air_follow();
        link_service_awake(st_platform_bluetooth());
    }
}

void st_platform_set_bluetooth(bool on) {
    static TaskHandle_t task;
    st_platform_set_setting("bluetooth", on ? "1" : "0");
    if (!task && xTaskCreate(bluetooth_task, "bt_switch", 4096, NULL, 3, &task) != pdPASS) {
        ESP_LOGE(TAG, "Bluetooth stays as it was: no memory");
        task = NULL;
        return;
    }
    xTaskNotifyGive(task);
}

/* ---- what the pages ask ------------------------------------------------------------------------------------------ */

st_link_t st_platform_link(st_link_which_t which) {
    if (which == ST_LINK_KESTREL) {
        return st_air_link();
    }
    const link_peer_t p = link_service_peer(OL_RIFLE);
    return p.connected && !p.other_link ? ST_LINK_QUIET : ST_LINK_OFF;
}

bool st_platform_rifle_offer(const st_offer_t *o) {
    static ol_stage_t s;                        /* the screens' task */
    static ST_LARGE char told[OFFER_MAX];
    if (!o) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        const bool had = s_offer[0] != 0;
        s_offer[0] = 0;
        xSemaphoreGive(s_lock);
        if (had) {
            st_platform_set_setting("offer", "");
            link_service_changed(OL_STAGE);
        }
        return true;
    }
    if (st_platform_link(ST_LINK_RIFLE) == ST_LINK_OFF || o->n_rows > OL_ROWS_MAX) {
        return false;
    }
    memset(&s, 0, sizeof s);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s.rev = s_offer_rev + 1;                    /* never one twice: counted in the settings, before it is told */
    xSemaphoreGive(s_lock);
    st_copy(s.match, sizeof s.match, o->match);
    st_copy(s.name, sizeof s.name, o->name);
    s.number = o->number;
    s.time_s = o->time_s;
    s.n_rows = o->n_rows;
    for (int i = 0; i < o->n_rows; i++) {
        s.rows[i] = (ol_row_t){.range_m = (float)o->rows[i].range_m, .up_mil = (float)o->rows[i].up_mil,
                               .right_mil = (float)o->rows[i].right_mil,
                               .gust_right_mil = (float)o->rows[i].gust_right_mil, .has_gust = true};
    }
    const size_t n = ol_stage_write(&s, told, sizeof told - 1);
    if (n == 0) {
        return false;
    }
    told[n] = 0;
    char words[80];
    if (o->number >= 0) {
        snprintf(words, sizeof words, "Stage %d%s%s", o->number, o->name[0] ? " \xe2\x80\xa2 " : "", o->name);
    } else {
        st_copy(words, sizeof words, o->name[0] ? o->name : "Practice");
    }
    set_u32("offer_rev", s.rev);
    st_platform_set_setting("offer", told);
    st_platform_set_setting("offer_name", words);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    memcpy(s_offer, told, n + 1);
    s_offer_rev = s.rev;
    st_copy(s_offer_stage, sizeof s_offer_stage, words);
    xSemaphoreGive(s_lock);
    ESP_LOGI(TAG, "%s sent: %d rows, version %" PRIu32, words, s.n_rows, s.rev);
    link_service_changed(OL_STAGE);
    return true;
}

st_took_t st_platform_rifle_took(void) {
    st_took_t t = ST_TOOK_NOTHING;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_took_n > 0) {
        t = s_took[0];
        memmove(s_took, s_took + 1, (size_t)--s_took_n * sizeof s_took[0]);
    }
    xSemaphoreGive(s_lock);
    return t;
}

st_card_size_t st_platform_rifle_card(void) {
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const st_card_size_t c = s_card;
    xSemaphoreGive(s_lock);
    return c;
}

st_rifle_link_t st_platform_rifle(void) {
    st_rifle_link_t r = {0};
    const link_peer_t p = link_service_peer(OL_RIFLE);
    r.linked = p.linked;
    r.connected = p.connected;
    r.forgotten = p.forgotten;
    r.needs_update = p.other_link;
    if (p.linked) {
        snprintf(r.name, sizeof r.name, "HUD-%07" PRIu32, p.number);
        xSemaphoreTake(s_lock, portMAX_DELAY);
        if (s_on) {
            st_copy(r.stage, sizeof r.stage, s_stage);
            st_copy(r.taken_at, sizeof r.taken_at, s_at);
        }
        xSemaphoreGive(s_lock);
    }
    return r;
}

void st_platform_rifle_forget(void) {
    link_service_forget(OL_RIFLE);
}

uint32_t st_platform_rifle_news(void) {
    return link_service_news() + s_news;
}

void st_platform_rifles_look(bool on) {
    link_service_look(on ? OL_RIFLE : OL_KIND_NONE);
}

int st_platform_rifles_near(char names[ST_RIFLES_NEAR][16]) {
    link_found_t f[ST_RIFLES_NEAR];
    const int n = link_service_found(f, ST_RIFLES_NEAR);
    for (int i = 0; i < n; i++) {
        snprintf(names[i], 16, "HUD-%07" PRIu32, f[i].number);
    }
    return n;
}

void st_platform_rifle_ask(const char *name) {
    const char *dash = strchr(name, '-');
    if (dash) {
        link_service_ask((uint32_t)strtoul(dash + 1, NULL, 10));
    }
}

st_asking_t st_platform_rifle_asking(char name[16]) {
    static const st_asking_t AS[] = {[LINK_ASK_NONE] = ST_ASK_NONE, [LINK_ASK_WAITING] = ST_ASK_WAITING,
                                     [LINK_ASK_BUSY] = ST_ASK_BUSY, [LINK_ASK_REFUSED] = ST_ASK_REFUSED,
                                     [LINK_ASK_FAILED] = ST_ASK_FAILED, [LINK_ASK_DONE] = ST_ASK_DONE};
    uint32_t number = 0;
    const link_ask_t a = link_service_asking(&number);
    snprintf(name, 16, "HUD-%07" PRIu32, number);
    return AS[a];
}

void st_link_state(char *out, size_t len) {
    char s[220];
    link_service_state(s, sizeof s);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    snprintf(out, len, "%s offer=%" PRIu32 " pulled=%" PRIu32 " on=%d card=%d%c told=%d stage=%s", s,
             s_offer[0] ? s_offer_rev : 0, s_pulled_rev, s_on, s_card.rows, s_card.letters ? 'A' : '1', s_card_told, s_stage);
    xSemaphoreGive(s_lock);
}

/* ---- the link's port, in its task --------------------------------------------------------------------------------- */

const link_self_t *link_port_self(void) {
    static link_self_t self = {.kind = OL_STATION, .tells = OL_STAGE, .wants = OL_CARD,
                               .reaches = 1u << OL_RIFLE | 1u << OL_TIMER};
    self.version = esp_app_get_description()->version;
    return &self;
}

bool link_port_blocked(void) {
    ota_status_t s;
    char version[32];
    if (!st_c6_up() || wifi_get_status().state == WIRELESS_STATE_PROVISIONING) {
        return true;
    }
    ota_mode_get_status(&s, version, sizeof version);
    return s.state == OTA_STATUS_INSTALLING;
}

size_t link_port_thing(ol_thing_t thing, char *out, size_t size) {
    size_t n = 0;
    if (thing == OL_STAGE) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        n = strlen(s_offer);
        n = n < size ? n : 0;
        memcpy(out, s_offer, n);
        xSemaphoreGive(s_lock);
    }
    if (n == 0) {
        n = (size_t)snprintf(out, size, "null");
    }
    return n;
}

static void took(st_took_t t) {
    if (s_took_n < (int)(sizeof s_took / sizeof s_took[0])) {
        s_took[s_took_n++] = t;
    }
}

void link_port_told(ol_kind_t from, uint32_t number, ol_thing_t thing, const char *is, size_t len, uint32_t at_ms) {
    (void)number;
    (void)at_ms;
    ol_card_t c;
    if (from != OL_RIFLE || thing != OL_CARD || !ol_card_read(is, len, &c)) {
        return;
    }
    char clock[8], card[8];
    st_platform_clock(clock);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool here = c.has_stage && c.from == s_number;
    const bool was = s_on, resized = c.rows != s_card.rows || c.letters != s_card.letters;
    bool pulled = false;
    if (here && c.rev == s_offer_rev && c.rev != s_pulled_rev) {
        s_pulled_rev = c.rev;
        s_on = pulled = true;
        st_copy(s_stage, sizeof s_stage, s_offer_stage);
        st_copy(s_at, sizeof s_at, clock);
        took(ST_TOOK_OFFER);
    } else {
        s_on = here && c.rev == s_pulled_rev;
        if (s_on != was) {
            took(s_on ? ST_TOOK_BACK : ST_TOOK_LEFT);
        }
    }
    s_card = (st_card_size_t){.rows = c.rows, .letters = c.letters};
    s_card_told = true;
    s_news++;
    const bool changed = pulled || s_on != was;
    xSemaphoreGive(s_lock);
    if (pulled) {
        ESP_LOGI(TAG, "%s is on the rifle", s_stage);
        set_u32("pulled_rev", c.rev);
    }
    if (changed) {
        keep_on();
    }
    if (resized) {
        snprintf(card, sizeof card, "%d %c", c.rows, c.letters ? 'A' : '1');
        st_platform_set_setting("rifle_card", card);
    }
}

/* Nothing reaches out to the station but a shot timer, whose link comes later (ADR-037) */
void link_port_question(bool open, ol_kind_t from, uint32_t number) {
    (void)from;
    (void)number;
    if (open) {
        link_service_answer(false);
    }
}
