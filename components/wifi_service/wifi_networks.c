#include "wifi_networks.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "wifi_port.h"

#define TAG "WiFiNetworks"
#define KNOWN_MAX 16
#define KNOWN_KEY "known"
#define KNOWN_FORMAT 1
#define TRIES 3                     // a join failing for no clear reason is tried again
#define TRIES_REFUSED 2             // a password refused: once more, as a busy access point refuses a right one too
#define ADDRESS_MS 25000            // let in and given no address, or no word at all: over after this
#define AGAIN_MS 10000              // none of the known ones heard, or none let it in: listen again after this
#define HEARD_US (35 * 1000000LL)   // a network not heard for this long is not shown as heard
#define HEAR_EVERY_US (8 * 1000000LL)
#define HEAR_SOON_US (2 * 1000000LL)

typedef struct {
    char name[33];
    char password[65];
    bool by_itself;
    bool hidden;
} known_t;

// As stored: the last joined first
typedef struct {
    uint32_t format;
    uint32_t n;
    known_t at[KNOWN_MAX];
} known_list_t;

typedef struct {
    char name[33];
    int8_t signal;
    uint8_t security;
    int64_t at_us;
} heard_t;

typedef enum {
    THEN_NOTHING,
    THEN_BEGIN,                     // left to join `trying`
    THEN_CHOOSE,                    // left as it was forgotten: another known one
} then_e;

typedef struct {
    known_list_t known;
    uint8_t fails[KNOWN_MAX];       // since the start or its last join: the one failing least is tried first
    heard_t heard[WIFI_NETWORKS_MAX];
    int n_heard;
    char joined[33];                // with an address; empty: none

    known_t trying;                 // being joined, or joined
    bool by_hand;                   // the user picked it: they are told how it goes
    int tries;
    bool linked;                    // esp_wifi_connect() asked and not over
    bool no_address;                // let in, given no address: dropped here for it
    then_e then;                    // once the radio says it has left

    bool scanning;
    bool choose;                    // the scan running is to pick a known one
    bool phone;                     // the phone's way runs; the provisioning manager has the radio

    wifi_join_e join;
    char join_name[33];
    volatile int64_t hear_next_us;  // when the list in view may ask for another scan
} networks_t;

static networks_t * s;              // only on a device that keeps its networks
static SemaphoreHandle_t lock;      // what other tasks read: known, heard, joined, join


typedef enum { ASK_HEAR, ASK_JOIN, ASK_BY_ITSELF, ASK_FORGET, ASK_PHONE } ask_e;
typedef struct {
    ask_e what;
    bool on;
    bool given;                     // a password typed; else the one kept
    bool hidden;
    char name[33];
    char password[65];
} ask_t;


static void copy(char * out, size_t size, const char * in) {
    strlcpy(out, in ? in : "", size);
}

static void take() {
    xSemaphoreTake(lock, portMAX_DELAY);
}

static void give() {
    xSemaphoreGive(lock);
}


bool wifi_networks_on() {
    return s != NULL;
}


// ---- The kept networks --------------------------------------------------------------------------------------------

static bool known_save() {
    nvs_handle_t h;
    esp_err_t ret = wifi_port_networks_open(&h);
    if (ret == ESP_OK) {
        ret = nvs_set_blob(h, KNOWN_KEY, &s->known, offsetof(known_list_t, at) + s->known.n * sizeof(known_t));
        if (ret == ESP_OK) {
            ret = nvs_commit(h);
        }
        nvs_close(h);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "The networks not kept: %s", esp_err_to_name(ret));
    }
    return ret == ESP_OK;
}

// False when none were ever kept here
static bool known_load() {
    nvs_handle_t h;
    if (wifi_port_networks_open(&h) != ESP_OK) {
        return false;
    }
    size_t size = sizeof(s->known);
    esp_err_t ret = nvs_get_blob(h, KNOWN_KEY, &s->known, &size);
    nvs_close(h);
    if (ret != ESP_OK || s->known.format != KNOWN_FORMAT || s->known.n > KNOWN_MAX ||
        size != offsetof(known_list_t, at) + s->known.n * sizeof(known_t)) {
        memset(&s->known, 0, sizeof(s->known));
        s->known.format = KNOWN_FORMAT;
        return false;
    }
    return true;
}

static int known_find(const char * name) {
    for (int i = 0; i < (int) s->known.n; i++) {
        if (strcmp(s->known.at[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static void known_remove(int i) {
    take();
    s->known.n--;
    memmove(&s->known.at[i], &s->known.at[i + 1], (s->known.n - i) * sizeof(known_t));
    memmove(&s->fails[i], &s->fails[i + 1], s->known.n - i);
    memset(&s->known.at[s->known.n], 0, sizeof(known_t));
    give();
}

// Joined: kept, the first of them. The one joined longest ago goes when they are full. Written only when it changed
static void known_joined(const known_t * net) {
    int i = known_find(net->name);
    if (i == 0 && memcmp(&s->known.at[0], net, sizeof(*net)) == 0) {
        s->fails[0] = 0;
        return;
    }
    if (i >= 0 || s->known.n == KNOWN_MAX) {
        known_remove(i >= 0 ? i : KNOWN_MAX - 1);
    }
    take();
    memmove(&s->known.at[1], &s->known.at[0], s->known.n * sizeof(known_t));
    memmove(&s->fails[1], &s->fails[0], s->known.n);
    s->known.at[0] = *net;
    s->fails[0] = 0;
    s->known.n++;
    give();
    known_save();
}

// The radio's own flash keeps a network too: the one the phone gave it, or another application, or the last one joined
// here. Taken away at each start, and when the one it is on is forgotten: forgotten is forgotten
static void radio_forgets() {
    wifi_config_t none = {0};
    esp_err_t ret = esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    if (ret == ESP_OK) {
        ret = esp_wifi_set_config(WIFI_IF_STA, &none);
    }
    ESP_LOG_LEVEL_LOCAL(ret == ESP_OK ? ESP_LOG_INFO : ESP_LOG_ERROR, TAG, "The radio's own copy of a network taken away: %s",
                        esp_err_to_name(ret));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
}

static void from_config(known_t * net, const wifi_sta_config_t * c) {
    memset(net, 0, sizeof(*net));
    memcpy(net->name, c->ssid, sizeof(c->ssid));            // 32 and 64 bytes, not ended when they are full
    memcpy(net->password, c->password, sizeof(c->password));
    net->by_itself = true;
}


bool wifi_networks_load() {
    if (!wifi_port_keeps_networks()) {
        return false;
    }
    if (s == NULL) {
        lock = xSemaphoreCreateMutex();
        s = heap_caps_calloc_prefer(1, sizeof(*s), 2, MALLOC_CAP_SPIRAM, MALLOC_CAP_DEFAULT);
        ESP_ERROR_CHECK(s != NULL && lock != NULL ? ESP_OK : ESP_ERR_NO_MEM);
    }

    // The first start that keeps them: the network the radio has is taken over. Its copy goes only at the next start,
    // when it is seen to have been kept
    if (known_load()) {
        radio_forgets();
    }
    else {
        wifi_config_t c;
        known_t net;
        if (esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK && c.sta.ssid[0] != 0) {
            from_config(&net, &c.sta);
            s->known.at[0] = net;
            s->known.n = 1;
            known_save();
            ESP_LOGI(TAG, "The radio's network taken over: %s", net.name);
        }
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_storage(WIFI_STORAGE_RAM));    // the list is what is kept
    ESP_LOGI(TAG, "%u networks known", (unsigned) s->known.n);
    return s->known.n > 0;
}


// ---- Joining ------------------------------------------------------------------------------------------------------

static void join_is(wifi_join_e join, const char * name) {
    take();
    s->join = join;
    copy(s->join_name, sizeof(s->join_name), name);
    give();
}

static void joined_is(const char * name) {
    take();
    copy(s->joined, sizeof(s->joined), name);
    give();
}

static const heard_t * heard_find(const char * name) {
    for (int i = 0; i < s->n_heard; i++) {
        if (strcmp(s->heard[i].name, name) == 0) {
            return &s->heard[i];
        }
    }
    return NULL;
}

static void begin() {
    wifi_config_t c = {0};
    memcpy(c.sta.ssid, s->trying.name, strnlen(s->trying.name, sizeof(c.sta.ssid)));
    memcpy(c.sta.password, s->trying.password, strnlen(s->trying.password, sizeof(c.sta.password)));
    c.sta.pmf_cfg.capable = true;
    c.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    // With a password, WPA2 at least, unless the network says itself that it is older
    const heard_t * h = heard_find(s->trying.name);
    if (h != NULL && s->trying.password[0] && (h->security == WIFI_AUTH_WEP || h->security == WIFI_AUTH_WPA_PSK)) {
        c.sta.threshold.authmode = h->security;
    }

    s->then = THEN_NOTHING;
    s->no_address = false;
    wifi_set_state(WIRELESS_STATE_CONNECTING);
    esp_err_t ret = esp_wifi_set_config(WIFI_IF_STA, &c);
    memset(&c, 0, sizeof(c));
    if (ret == ESP_OK) {
        ret = esp_wifi_connect();
    }
    s->linked = ret == ESP_OK;
    ESP_LOGI(TAG, "Joining %s%s: %s", s->trying.name, s->by_hand ? ", picked" : "", esp_err_to_name(ret));
    wifi_networks_wait(s->linked ? ADDRESS_MS : AGAIN_MS);
}

// Off the network it is on or is joining, then what `then` says, once the radio says it has left
static void leave(then_e then) {
    s->then = then;
    if (s->linked && esp_wifi_disconnect() == ESP_OK) {
        wifi_networks_wait(ADDRESS_MS);
        return;
    }
    s->linked = false;
    wifi_networks_dropped(WIFI_REASON_ASSOC_LEAVE);
}

static bool scan() {
    if (s->scanning) {
        return true;
    }
    if (s->phone || (s->linked && !s->joined[0])) {
        return false;                       // the radio is busy joining, or the phone's
    }
    esp_err_t ret = esp_wifi_scan_start(NULL, false);
    s->scanning = ret == ESP_OK;
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Not listening: %s", esp_err_to_name(ret));
    }
    return s->scanning;
}

static bool any_by_itself() {
    for (int i = 0; i < (int) s->known.n; i++) {
        if (s->known.at[i].by_itself) {
            return true;
        }
    }
    return false;
}

static void begin_known(int i) {
    s->trying = s->known.at[i];
    s->by_hand = false;
    s->tries = 0;
    begin();
}

// Not on a network, and none picked: listen, then join a known one
static void choose() {
    if (!any_by_itself()) {
        return;
    }
    wifi_window_runs();
    s->choose = true;
    if (!scan()) {
        wifi_networks_wait(AGAIN_MS);
    }
}

// The known one to join: of those heard, the one that failed least, then the strongest; of those that hide their name,
// which can't be heard, the one that failed least
static void pick() {
    const int64_t now = esp_timer_get_time();
    int best = -1, best_signal = 0;
    for (int pass = 0; pass < 2 && best < 0; pass++) {
        for (int i = 0; i < (int) s->known.n; i++) {
            const known_t * k = &s->known.at[i];
            const heard_t * h = heard_find(k->name);
            const bool here = h != NULL && now - h->at_us < HEARD_US;
            if (!k->by_itself || (pass == 0 ? !here : !k->hidden)) {
                continue;
            }
            const int signal = here ? h->signal : -127;
            if (best < 0 || s->fails[i] < s->fails[best] || (s->fails[i] == s->fails[best] && signal > best_signal)) {
                best = i;
                best_signal = signal;
            }
        }
    }
    if (best >= 0) {
        begin_known(best);
    }
    else {
        wifi_networks_wait(AGAIN_MS);
    }
}


void wifi_networks_started() {
    s->linked = s->scanning = s->choose = false;
    joined_is("");
    if (s->phone) {
        return;
    }
    // The one it was on last, without listening first: it is nearly always still there
    if (s->known.n > 0 && s->known.at[0].by_itself) {
        begin_known(0);
    }
    else {
        choose();
    }
}


void wifi_networks_dropped(uint8_t reason) {
    const then_e then = s->then;
    s->linked = false;
    s->then = THEN_NOTHING;
    joined_is("");
    if (s->phone) {
        return;
    }
    if (then == THEN_BEGIN) {
        begin();
        return;
    }
    if (then == THEN_CHOOSE) {
        radio_forgets();
        choose();
        return;
    }
    if (reason == WIFI_REASON_ASSOC_LEAVE && !s->no_address) {
        wifi_networks_wait(0);              // the radio stops: the switch, or the window ran out
        return;
    }

    const bool refused = reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_HANDSHAKE_TIMEOUT ||
                         reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || reason == WIFI_REASON_MIC_FAILURE ||
                         reason == WIFI_REASON_802_1X_AUTH_FAILED;
    const bool given_up = s->no_address;
    s->no_address = false;
    s->tries++;
    wifi_window_runs();
    if (!given_up && s->tries < (refused ? TRIES_REFUSED : TRIES)) {
        begin();
        return;
    }
    if (s->by_hand) {
        join_is(refused ? WIFI_JOIN_REFUSED : reason == WIFI_REASON_NO_AP_FOUND ? WIFI_JOIN_NOT_HEARD : WIFI_JOIN_FAILED,
                s->trying.name);
        s->by_hand = false;
        wifi_set_state(WIRELESS_STATE_DISCONNECTED);
        choose();
        return;
    }
    const int i = known_find(s->trying.name);
    if (i >= 0 && s->fails[i] < UINT8_MAX) {
        s->fails[i]++;
    }
    // Lost just now: another at once. Else a pause, so a network that keeps refusing is not asked without end
    if (i >= 0 && s->fails[i] == 1) {
        choose();
    }
    else {
        wifi_networks_wait(AGAIN_MS);
    }
}


void wifi_networks_addressed() {
    wifi_networks_wait(0);
    s->linked = true;
    if (s->phone) {
        wifi_networks_phone_gives();        // the network's name; it is kept once the manager says it is right
    }
    joined_is(s->trying.name);

    // How strong it is, for a list not listened for yet
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        take();
        heard_t * h = (heard_t *) heard_find(s->trying.name);
        if (h == NULL && s->n_heard < WIFI_NETWORKS_MAX) {
            h = &s->heard[s->n_heard++];
            copy(h->name, sizeof(h->name), s->trying.name);
        }
        if (h != NULL) {
            h->signal = ap.rssi;
            h->security = ap.authmode;
            h->at_us = esp_timer_get_time();
        }
        give();
    }
    if (s->phone) {
        return;
    }
    s->tries = 0;
    known_joined(&s->trying);
    wifi_set_provisioned(true);
    if (s->by_hand) {
        s->by_hand = false;
        join_is(WIFI_JOIN_JOINED, s->trying.name);
    }
}


static int stronger(const void * a, const void * b) {
    return ((const heard_t *) b)->signal - ((const heard_t *) a)->signal;
}

void wifi_networks_heard() {
    if (!s->scanning) {
        return;                             // the provisioning manager's own, or one given up: not ours to read
    }
    s->scanning = false;
    uint16_t n = 0;
    esp_wifi_scan_get_ap_num(&n);
    n = n > 2 * WIFI_NETWORKS_MAX ? 2 * WIFI_NETWORKS_MAX : n;
    wifi_ap_record_t * found = heap_caps_calloc_prefer(n + 1, sizeof(*found), 2, MALLOC_CAP_SPIRAM, MALLOC_CAP_DEFAULT);
    if (found == NULL || esp_wifi_scan_get_ap_records(&n, found) != ESP_OK) {
        n = 0;
        esp_wifi_clear_ap_list();
    }

    const int64_t now = esp_timer_get_time();
    take();
    int kept = 0;
    for (int i = 0; i < s->n_heard; i++) {
        if (now - s->heard[i].at_us < HEARD_US || strcmp(s->heard[i].name, s->joined) == 0) {
            s->heard[kept++] = s->heard[i];
        }
    }
    s->n_heard = kept;
    for (int k = 0; k < n; k++) {
        const char * name = (const char *) found[k].ssid;
        if (name[0] == 0) {
            continue;                       // hidden
        }
        heard_t * h = (heard_t *) heard_find(name);
        if (h != NULL && h->at_us == now && h->signal >= found[k].rssi) {
            continue;                       // several access points of one network: the strongest
        }
        if (h == NULL) {
            if (s->n_heard == WIFI_NETWORKS_MAX) {
                continue;
            }
            h = &s->heard[s->n_heard++];
            copy(h->name, sizeof(h->name), name);
        }
        h->signal = found[k].rssi;
        h->security = found[k].authmode;
        h->at_us = now;
    }
    qsort(s->heard, s->n_heard, sizeof(s->heard[0]), stronger);
    give();
    free(found);
    s->hear_next_us = now + HEAR_EVERY_US;
    ESP_LOGI(TAG, "%d networks heard", s->n_heard);

    if (s->choose) {
        s->choose = false;
        if (!s->linked && !s->phone) {
            pick();
        }
    }
}


void wifi_networks_timer() {
    if (s->phone) {
        return;
    }
    if (s->then != THEN_NOTHING) {          // the radio never said it had left: on without it
        wifi_networks_dropped(WIFI_REASON_ASSOC_LEAVE);
        return;
    }
    if (s->linked && !s->joined[0]) {       // no answer, or let in and no address given
        s->no_address = true;
        if (esp_wifi_disconnect() != ESP_OK) {
            wifi_networks_dropped(WIFI_REASON_UNSPECIFIED);
        }
        return;
    }
    if (!s->linked) {
        s->scanning = false;                // a scan still said to run never ended
        choose();
    }
}


void wifi_networks_expired() {
    s->scanning = s->choose = s->by_hand = false;
    s->then = THEN_NOTHING;
    wifi_networks_wait(0);
    if (s->phone) {
        s->phone = false;
        wifi_phone_stop();
    }
}


// ---- The phone's way ----------------------------------------------------------------------------------------------

void wifi_networks_phone_gives() {
    wifi_config_t c;
    if (esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK && c.sta.ssid[0] != 0) {
        from_config(&s->trying, &c.sta);
        if (!s->joined[0]) {
            join_is(WIFI_JOIN_TRYING, s->trying.name);
        }
    }
}

void wifi_networks_phone_joined() {
    s->tries = 0;
    known_joined(&s->trying);
    wifi_set_provisioned(true);
    join_is(WIFI_JOIN_JOINED, s->trying.name);
}

void wifi_networks_phone_refused(bool password) {
    join_is(password ? WIFI_JOIN_REFUSED : WIFI_JOIN_NOT_HEARD, s->trying.name);
}

void wifi_networks_phone_ended() {
    if (!s->phone) {
        return;
    }
    s->phone = false;
    wifi_phone_stop();
    if (!s->joined[0]) {
        s->linked = false;
        wifi_set_state(WIRELESS_STATE_DISCONNECTED);
        choose();
    }
}

static void phone(bool on) {
    if (!on) {
        // Joined through it: the phone is told so first, and the manager ends the set-up itself
        if (s->phone && !s->joined[0]) {
            wifi_networks_phone_ended();
        }
        return;
    }
    wifi_new_window();
    if (s->phone) {
        return;
    }
    if (s->scanning) {
        esp_wifi_scan_stop();
    }
    s->scanning = s->choose = s->by_hand = s->linked = false;
    s->then = THEN_NOTHING;
    s->phone = true;
    wifi_networks_wait(0);
    joined_is("");
    join_is(WIFI_JOIN_NONE, "");
    if (wifi_phone_start() != ESP_OK) {
        wifi_networks_phone_ended();
    }
}


// ---- What is asked for --------------------------------------------------------------------------------------------

static void join(const ask_t * ask) {
    if (s->phone) {
        return;
    }
    const int i = known_find(ask->name);
    memset(&s->trying, 0, sizeof(s->trying));
    if (i >= 0) {
        s->trying = s->known.at[i];
    }
    copy(s->trying.name, sizeof(s->trying.name), ask->name);
    if (ask->given) {
        copy(s->trying.password, sizeof(s->trying.password), ask->password);
    }
    s->trying.by_itself = ask->on;
    s->trying.hidden = ask->hidden || (i >= 0 && s->trying.hidden);
    s->by_hand = true;
    s->tries = 0;
    s->choose = false;
    join_is(WIFI_JOIN_TRYING, ask->name);
    wifi_new_window();
    if (s->scanning) {
        s->scanning = false;
        esp_wifi_scan_stop();
    }
    wifi_set_state(WIRELESS_STATE_CONNECTING);
    leave(THEN_BEGIN);
}

static void by_itself(const ask_t * ask) {
    const int i = known_find(ask->name);
    if (i < 0) {
        return;
    }
    take();
    s->known.at[i].by_itself = ask->on;
    give();
    if (strcmp(s->trying.name, ask->name) == 0) {
        s->trying.by_itself = ask->on;
    }
    known_save();
    if (ask->on && !s->linked && !s->phone) {
        choose();
    }
}

static void forget(const ask_t * ask) {
    const int i = known_find(ask->name);
    if (i < 0) {
        return;
    }
    known_remove(i);
    known_save();
    wifi_set_provisioned(s->known.n > 0);
    ESP_LOGI(TAG, "%s forgotten", ask->name);
    if (strcmp(s->trying.name, ask->name) == 0) {
        memset(&s->trying, 0, sizeof(s->trying));
        s->by_hand = false;
        join_is(WIFI_JOIN_NONE, "");
        if (s->linked) {
            leave(THEN_CHOOSE);
        }
    }
}

void wifi_networks_asked(void * p) {
    ask_t * ask = p;
    if (s != NULL) {
        switch (ask->what) {
            case ASK_HEAR:
                if (!s->linked && !s->phone && wifi_get_status().expired) {
                    wifi_new_window();      // the list in view: Wi-Fi is wanted again
                }
                else if (!scan()) {
                    s->hear_next_us = esp_timer_get_time() + HEAR_SOON_US;
                }
                break;
            case ASK_JOIN:      join(ask); break;
            case ASK_BY_ITSELF: by_itself(ask); break;
            case ASK_FORGET:    forget(ask); break;
            case ASK_PHONE:     phone(ask->on); break;
        }
    }
    memset(ask, 0, sizeof(*ask));           // a password in it
    free(ask);
}


// ---- Any task -----------------------------------------------------------------------------------------------------

static void send(ask_e what, const char * name, const char * password, bool on, bool hidden) {
    ask_t * ask = s != NULL ? calloc(1, sizeof(*ask)) : NULL;
    if (ask == NULL) {
        return;
    }
    ask->what = what;
    ask->on = on;
    ask->hidden = hidden;
    ask->given = password != NULL;
    copy(ask->name, sizeof(ask->name), name);
    copy(ask->password, sizeof(ask->password), password);
    if (!wifi_send_ask(ask)) {
        memset(ask, 0, sizeof(*ask));
        free(ask);
    }
}

void wifi_request_hear() {
    const int64_t now = esp_timer_get_time();
    if (s != NULL && now >= s->hear_next_us) {
        s->hear_next_us = now + HEAR_EVERY_US;
        send(ASK_HEAR, NULL, NULL, false, false);
    }
}

void wifi_request_join(const char * name, const char * password, bool by_itself, bool hidden) {
    if (s != NULL) {
        join_is(WIFI_JOIN_TRYING, name);    // at once: the page that asks shows it on its next look
        send(ASK_JOIN, name, password, by_itself, hidden);
    }
}

void wifi_request_by_itself(const char * name, bool on) {
    send(ASK_BY_ITSELF, name, NULL, on, false);
}

void wifi_request_forget(const char * name) {
    send(ASK_FORGET, name, NULL, false, false);
}

void wifi_request_phone(bool on) {
    send(ASK_PHONE, NULL, NULL, on, false);
}


wifi_join_e wifi_get_join(char name[33]) {
    name[0] = 0;
    if (s == NULL) {
        return WIFI_JOIN_NONE;
    }
    take();
    const wifi_join_e join = s->join;
    copy(name, 33, s->join_name);
    give();
    return join;
}


static void network_out(wifi_network_t * out, const char * name, const heard_t * h) {
    memset(out, 0, sizeof(*out));
    copy(out->name, sizeof(out->name), name);
    if (h != NULL) {
        out->signal = h->signal;
        out->security = h->security;
    }
    const int i = known_find(name);
    out->known = i >= 0;
    out->by_itself = i >= 0 && s->known.at[i].by_itself;
    out->has_password = i >= 0 && s->known.at[i].password[0] != 0;
    out->joined = strcmp(name, s->joined) == 0;
}

int wifi_get_networks(wifi_network_t * out, int max) {
    if (s == NULL) {
        return 0;
    }
    const int64_t now = esp_timer_get_time();
    int n = 0;
    take();
    if (s->joined[0] && n < max) {
        network_out(&out[n++], s->joined, heard_find(s->joined));
    }
    for (int i = 0; i < s->n_heard && n < max; i++) {
        const heard_t * h = &s->heard[i];
        if (now - h->at_us < HEARD_US && strcmp(h->name, s->joined) != 0) {
            network_out(&out[n++], h->name, h);
        }
    }
    for (int i = 0; i < (int) s->known.n && n < max; i++) {
        const char * name = s->known.at[i].name;
        const heard_t * h = heard_find(name);
        if (strcmp(name, s->joined) != 0 && (h == NULL || now - h->at_us >= HEARD_US)) {
            network_out(&out[n++], name, NULL);
        }
    }
    give();
    return n;
}
