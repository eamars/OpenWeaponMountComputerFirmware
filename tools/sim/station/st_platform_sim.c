/*
 * The station's platform on a PC (tools/sim): the card is a folder, and what the Tab5 reads from its hardware (the
 * clock, the links, the battery, the wind) comes from a world file, so a screen can be shown in any state.
 *
 * world.json: {"clock": "08:40", "links": {"rifle": "quiet", "kestrel": "live"}, "battery": 82,
 *              "wind": {"speed_ms": 2.0, "gust_ms": 3.5, "from_deg": 290, "readings": 3, "window_min": 2,
 *                       "line_deg": 200 (the Kestrel's direction of fire as it read the wind; absent when typed)},
 *              "attitude": {"yaw_deg": 24, "inclination_deg": 2}, "north": {"offset_deg": 232, "how": "typed",
 *              "at": "08:36"}, "compass": {"north_deg": 310 (the yaw's zero, a bearing), "field_ut": 51, "calibrated_ut":
 *              48 (absent: not calibrated), "accuracy": 3} (only with the GNSS module), "cal": {"step": 2 (st_cal_step_t),
 *              "percent": 40, "moved": false, "field_ut": 53, "spread_ut": 0.3} (its routine), "motion": {"from":
 *              "the GNSS module", "problem": "set its switch to 0x69"}, "gnss": {"state": "fix" ("searching", "silent",
 *              "off"), "used": 14, "seen": 22, "latitude_deg": -45.01234, "longitude_deg": 169.01234, "height_m": 42,
 *              "error_m": 3.9, "time": "10:42:07", "pressure_hpa": 1004.6} (only with the GNSS module), "keyboard": true, "settings": {"match": "...",
 *              "rifle": "..."}}
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"
#include "lvgl.h"
#include "sim_station.h"
#include "st_platform.h"
#include "st_record.h"
#include "st_weather.h"

static char s_card[512] = "card";
static cJSON *s_world;

void sim_station_set(const char *card, const char *world_path) {
    st_copy(s_card, sizeof s_card, card);
    FILE *f = fopen(world_path, "rb");
    if (!f) {
        fprintf(stderr, "no world file %s: everything off\n", world_path);
        s_world = cJSON_CreateObject();
        return;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *text = malloc((size_t)n + 1);
    size_t got = fread(text, 1, (size_t)n, f);
    text[got] = 0;
    fclose(f);
    s_world = cJSON_Parse(text);
    free(text);
    if (!s_world) {
        fprintf(stderr, "%s is not JSON: everything off\n", world_path);
        s_world = cJSON_CreateObject();
    }
}

static const cJSON *get(const char *a, const char *b) {
    const cJSON *o = cJSON_GetObjectItemCaseSensitive(s_world, a);
    return b ? cJSON_GetObjectItemCaseSensitive(o, b) : o;
}

const char *st_platform_card(void) {
    return s_card;
}

void st_platform_clock(char out[8]) {
    const cJSON *c = get("clock", NULL);
    st_copy(out, 8, cJSON_IsString(c) ? c->valuestring : "");
}

st_link_t st_platform_link(st_link_which_t which) {
    const cJSON *l = get("links", which == ST_LINK_RIFLE ? "rifle" : "kestrel");
    if (!cJSON_IsString(l)) {
        return ST_LINK_OFF;
    }
    return strcmp(l->valuestring, "live") == 0 ? ST_LINK_LIVE : strcmp(l->valuestring, "quiet") == 0 ? ST_LINK_QUIET
                                                                                                         : ST_LINK_OFF;
}

bool st_platform_rifle_offer(const st_offer_t *offer) {
    (void)offer;
    return st_platform_link(ST_LINK_RIFLE) != ST_LINK_OFF;     /* the sim's {pull} key is the rifle's Pull */
}

st_took_t st_platform_rifle_took(void) {
    return ST_TOOK_NOTHING;
}

/* "rifle_card" in the world: {"rows": 12, "letters": true} */
st_card_size_t st_platform_rifle_card(void) {
    const cJSON *rows = get("rifle_card", "rows");
    return (st_card_size_t){.rows = cJSON_IsNumber(rows) ? rows->valueint : 12,
                            .letters = !cJSON_IsFalse(get("rifle_card", "letters"))};
}

/* Linked while the world has a rifle link at all ("off" is linked and away), unless "rifle_none" */
st_rifle_link_t st_platform_rifle(void) {
    st_rifle_link_t r = {.linked = !cJSON_IsTrue(get("rifle_none", NULL))};
    r.connected = r.linked && st_platform_link(ST_LINK_RIFLE) != ST_LINK_OFF;
    st_copy(r.name, sizeof r.name, "HUD-1234567");
    st_copy(r.stage, sizeof r.stage, "Stage 4 \xe2\x80\xa2 Port holes");
    st_copy(r.taken_at, sizeof r.taken_at, "18:42");
    return r;
}

void st_platform_rifle_forget(void) {
}

uint32_t st_platform_rifle_news(void) {
    return 0;
}

void st_platform_rifles_look(bool on) {
    (void)on;
}

int st_platform_rifles_near(char names[ST_RIFLES_NEAR][16]) {
    st_copy(names[0], 16, "HUD-1234567");
    st_copy(names[1], 16, "HUD-2345678");
    return 2;
}

/* "rifle_asking" in the world: st_asking_t's number */
void st_platform_rifle_ask(const char *name) {
    (void)name;
}

st_asking_t st_platform_rifle_asking(char name[16]) {
    const cJSON *a = get("rifle_asking", NULL);
    st_copy(name, 16, "HUD-1234567");
    return cJSON_IsNumber(a) ? (st_asking_t)a->valueint : ST_ASK_NONE;
}

int st_platform_battery(void) {
    const cJSON *b = get("battery", NULL);
    return cJSON_IsNumber(b) ? b->valueint : -1;
}

st_wind_t st_platform_wind(void) {
    st_wind_t w = {0};
    const cJSON *o = get("wind", NULL);
    if (!cJSON_IsObject(o)) {
        return w;
    }
    w.known = true;
    w.speed_ms = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "speed_ms"));
    w.gust_ms = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "gust_ms"));
    w.from_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "from_deg"));
    w.readings = (int)cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "readings"));
    w.window_min = (int)cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "window_min"));
    const cJSON *line = cJSON_GetObjectItemCaseSensitive(o, "line_deg");
    w.has_line = cJSON_IsNumber(line);
    w.line_deg = w.has_line ? line->valuedouble : 0;
    const cJSON *run = cJSON_GetObjectItemCaseSensitive(o, "aimed_run");
    w.aimed_run = cJSON_IsNumber(run) ? (unsigned)run->valueint : 0;
    return w;
}

bool st_platform_setting(const char *name, char *out, size_t len) {
    const cJSON *v = get("settings", name);
    if (!cJSON_IsString(v)) {
        return false;
    }
    st_copy(out, len, v->valuestring);
    return true;
}

void st_platform_set_setting(const char *name, const char *value) {
    cJSON *settings = cJSON_GetObjectItemCaseSensitive(s_world, "settings");
    if (!settings) {
        settings = cJSON_AddObjectToObject(s_world, "settings");
    }
    cJSON_DeleteItemFromObjectCaseSensitive(settings, name);
    cJSON_AddStringToObject(settings, name, value);
}

static cJSON *obj(const char *key) {
    cJSON *o = cJSON_GetObjectItemCaseSensitive(s_world, key);
    if (!o) {
        o = cJSON_AddObjectToObject(s_world, key);
    }
    return o;
}

static void put(cJSON *o, const char *key, double v) {
    cJSON_DeleteItemFromObjectCaseSensitive(o, key);
    cJSON_AddNumberToObject(o, key, v);
}

void sim_wind_rise(double by) {
    cJSON *w = obj("wind");
    put(w, "speed_ms", cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(w, "speed_ms")) + by);
    put(w, "gust_ms", cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(w, "gust_ms")) + by);
}

/* The Kestrel's, from the world, is kept beside it for Read */
void st_platform_set_wind(const st_wind_t *by_hand) {
    if (!get("wind_kestrel", NULL) && get("wind", NULL)) {
        cJSON_AddItemToObject(s_world, "wind_kestrel", cJSON_Duplicate(get("wind", NULL), true));
    }
    cJSON *w = obj("wind");
    put(w, "speed_ms", by_hand->speed_ms);
    put(w, "gust_ms", by_hand->gust_ms);
    put(w, "from_deg", by_hand->from_deg);
    put(w, "readings", 0);
    put(w, "aimed_run", by_hand->aimed_run);
    cJSON_DeleteItemFromObjectCaseSensitive(w, "line_deg");
    if (by_hand->has_line) {
        cJSON_AddNumberToObject(w, "line_deg", by_hand->line_deg);
    }
}

st_attitude_t st_platform_attitude(void) {
    st_attitude_t a = {0};
    const cJSON *o = get("attitude", NULL);
    if (cJSON_IsObject(o)) {
        const cJSON *run = cJSON_GetObjectItemCaseSensitive(o, "run");
        a.known = true;
        a.run = cJSON_IsNumber(run) ? (unsigned)run->valueint : 1;
        a.yaw_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "yaw_deg"));
        a.inclination_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "inclination_deg"));
    }
    return a;
}

void sim_turn(double by_deg) {
    put(obj("attitude"), "yaw_deg", fmod(st_platform_attitude().yaw_deg + by_deg + 720, 360));
}

/* The motion sensor starts again, as at a restart: another zero, and no north given since */
void sim_motion_restart(double yaw_deg) {
    cJSON *a = obj("attitude"), *c = cJSON_GetObjectItemCaseSensitive(s_world, "compass");
    const st_attitude_t was = st_platform_attitude();
    if (c) {                                            /* the compass still points where it did */
        put(c, "north_deg", fmod(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(c, "north_deg")) + was.yaw_deg -
                                 yaw_deg + 720, 360));
    }
    put(a, "run", was.run + 1);
    put(a, "yaw_deg", yaw_deg);
    cJSON_DeleteItemFromObjectCaseSensitive(s_world, "north");
}

st_compass_t st_platform_compass(void) {
    st_compass_t c = {0};
    const cJSON *o = get("compass", NULL);
    if (cJSON_IsObject(o)) {
        const st_attitude_t a = st_platform_attitude();
        const cJSON *was = cJSON_GetObjectItemCaseSensitive(o, "calibrated_ut");
        c.fitted = true;
        c.upright = fabs(a.inclination_deg) < 70;
        c.calibrated = cJSON_IsNumber(was);
        c.calibrated_ut = c.calibrated ? was->valuedouble : 0;
        c.field_ut = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "field_ut"));
        c.accuracy = c.calibrated ? (int)cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "accuracy")) : 0;
        c.bearing_known = c.upright;
        c.bearing_deg = fmod(a.yaw_deg + cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "north_deg")), 360);
    }
    return c;
}

st_gnss_t st_platform_gnss(void) {
    st_gnss_t g = {0};
    const cJSON *o = get("gnss", NULL);
    if (cJSON_IsObject(o)) {
        static const char *const STATES[] = {"off", "silent", "searching", "fix"};
        const char *state = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, "state"));
        const char *at = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, "time"));
        for (int i = 0; i < 4; i++) {
            g.state = state && strcmp(state, STATES[i]) == 0 ? (st_gnss_state_t)i : g.state;
        }
        g.fitted = true;
        g.on = g.state != ST_GNSS_OFF;
        g.seen = g.state < ST_GNSS_SEARCHING ? 0 : (int)cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "seen"));
        if (g.state == ST_GNSS_FIX) {
            g.used = (int)cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "used"));
            g.latitude_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "latitude_deg"));
            g.longitude_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "longitude_deg"));
            g.height_m = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "height_m"));
            g.error_m = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "error_m"));
            st_copy(g.time, sizeof g.time, at);
        }
    }
    return g;
}

void st_platform_set_gnss(bool on) {
    cJSON *o = obj("gnss");
    cJSON_DeleteItemFromObjectCaseSensitive(o, "state");
    cJSON_AddStringToObject(o, "state", on ? "fix" : "off");
}

bool st_platform_module_value(st_weather_value_t which, double *out) {
    const cJSON *v = get("gnss", which == ST_W_PRESSURE ? "pressure_hpa" : which == ST_W_LATITUDE ? "latitude_deg" : "-");
    *out = cJSON_IsNumber(v) ? round(v->valuedouble * 10) / 10 : 0;
    return cJSON_IsNumber(v);
}

st_north_t st_platform_north(void) {
    st_north_t n = {0};
    const cJSON *o = get("north", NULL);
    if (cJSON_IsObject(o)) {
        n.set = true;
        n.offset_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "offset_deg"));
        const cJSON *how = cJSON_GetObjectItemCaseSensitive(o, "how"), *at = cJSON_GetObjectItemCaseSensitive(o, "at");
        st_copy(n.how, sizeof n.how, cJSON_IsString(how) ? how->valuestring : "");
        st_copy(n.at, sizeof n.at, cJSON_IsString(at) ? at->valuestring : "");
    }
    return n;
}

void st_platform_set_north(double offset_deg, const char *how) {
    cJSON *n = obj("north");
    put(n, "offset_deg", offset_deg);
    cJSON_DeleteItemFromObjectCaseSensitive(n, "how");
    cJSON_AddStringToObject(n, "how", how);
    char now[8];
    st_platform_clock(now);
    cJSON_DeleteItemFromObjectCaseSensitive(n, "at");
    cJSON_AddStringToObject(n, "at", now);
}

bool st_platform_shown(uint16_t *px) {
    lv_draw_buf_t *all = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
    if (!all) {
        return false;
    }
    for (uint32_t y = 0; y < all->header.h; y++) {
        memcpy(px + y * all->header.w, all->data + y * all->header.stride, all->header.w * 2);
    }
    lv_draw_buf_destroy(all);
    return true;
}

const uint16_t *st_platform_screen(int *right, int *down) {
    static uint16_t *px;
    px = px ? px : malloc(1280 * 720 * 2);
    *right = 1;
    *down = 1280;
    return px && st_platform_shown(px) ? px : NULL;
}

void *st_platform_big(size_t size) {
    return malloc(size);
}

bool st_platform_keyboard(void) {
    const cJSON *k = get("keyboard", NULL);
    return !cJSON_IsFalse(k);
}

void st_platform_keyboard_light(uint32_t rgb) {
    (void)rgb;
}

bool st_platform_key(uint32_t *key) {
    (void)key;
    return false;                       /* the PC's own keys go to st_nav_key directly */
}

/* ---- the weather, the wind's readings, the date, the card's folders ------------------------------------------- */

static const char *const WEATHER_KEYS[ST_W_N] = {"temperature_c", "pressure_hpa", "humidity_pc", "latitude_deg"};

st_weather_t st_platform_weather(void) {
    st_weather_t w = {0};
    const cJSON *o = get("weather", NULL);
    if (!cJSON_IsObject(o)) {
        w.age_s = -1;
        return w;
    }
    const cJSON *src = cJSON_GetObjectItemCaseSensitive(o, "source");
    w.kestrel = !cJSON_IsString(src) || strcmp(src->valuestring, "hand") != 0;
    const cJSON *dev = cJSON_GetObjectItemCaseSensitive(o, "device");
    st_copy(w.device, sizeof w.device, cJSON_IsString(dev) ? dev->valuestring : "Kestrel");
    const cJSON *age = cJSON_GetObjectItemCaseSensitive(o, "age_s");
    w.age_s = cJSON_IsNumber(age) ? age->valueint : -1;
    w.meter = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "meter"));
    const cJSON *hand = cJSON_GetObjectItemCaseSensitive(o, "by_hand");
    for (int i = 0; i < ST_W_N; i++) {
        const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, WEATHER_KEYS[i]);
        w.known[i] = cJSON_IsNumber(v);
        w.value[i] = w.known[i] ? v->valuedouble : 0;
        const cJSON *h;
        cJSON_ArrayForEach(h, hand) {
            if (cJSON_IsString(h) && strcmp(h->valuestring, WEATHER_KEYS[i]) == 0) {
                w.by_hand[i] = true;
            }
        }
        double typed;
        if ((!w.kestrel || i == ST_W_LATITUDE) && st_weather_by_hand(i, &typed)) {
            w.known[i] = w.by_hand[i] = true;           /* typed on the page: over the world's */
            w.value[i] = typed;
        }
    }
    st_weather_from_module(&w);
    return w;
}

/* The world's wind again; nothing to wait for */
void st_platform_read_wind(void) {
    const cJSON *k = get("wind_kestrel", NULL);
    if (k) {
        cJSON_DeleteItemFromObjectCaseSensitive(s_world, "wind");
        cJSON_AddItemToObject(s_world, "wind", cJSON_Duplicate(k, true));
    }
}

st_read_t st_platform_read_wind_state(void) {
    return ST_READ_IDLE;
}

/* A PC writes nothing down: a card rehearsed on is compared whole afterwards */
void st_record_log(const char *line) {
    (void)line;
}

void st_platform_set_weather_source(bool kestrel) {
    cJSON *o = obj("weather");
    cJSON_DeleteItemFromObjectCaseSensitive(o, "source");
    cJSON_AddStringToObject(o, "source", kestrel ? "kestrel" : "hand");
}

/* A wind meter's ten minutes, a reading each second, as the boards draw it (station_boards.py _wind_record) */
static int meter_readings(st_reading_t *out, int max) {
    int n = 0;
    for (int i = 0; i < 601 && n < max; i++) {
        double t = i / 5.0;             /* the boards' 121 points, every 5 s, made every second */
        int k = (int)lround(t);
        double s = 2.2 + 0.5 * sin(t / 10.0) + 0.3 * sin(t / 3.4 + 1) +
                   ((k == 28 || k == 29 || k == 66 || k == 104 || k == 105) && fabs(t - k) < 0.3 ? 1.2 : 0);
        double d = 290 + 12 * sin(t / 16.0) + 5 * sin(t / 4.6);
        out[n++] = (st_reading_t){.ago_min = 10 - t / 12, .speed_ms = s, .has_bearing = true, .from_deg = d};
    }
    return n;
}

int st_platform_wind_readings(st_reading_t *out, int max) {
    const cJSON *o = get("weather", NULL);
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "meter"))) {
        return meter_readings(out, max);
    }
    const cJSON *r, *list = get("readings", NULL);
    int n = 0;
    cJSON_ArrayForEach(r, list) {
        if (n >= max || cJSON_GetArraySize(r) < 2) {
            break;
        }
        const cJSON *b = cJSON_GetArrayItem(r, 2);
        out[n++] = (st_reading_t){.ago_min = cJSON_GetArrayItem(r, 0)->valuedouble,
                                  .speed_ms = cJSON_GetArrayItem(r, 1)->valuedouble,
                                  .has_bearing = cJSON_IsNumber(b),
                                  .from_deg = cJSON_IsNumber(b) ? b->valuedouble : 0};
    }
    return n;
}

/* A PC's snaps are the same wherever they are drawn: its time zone is UTC */
void st_platform_when(int64_t utc, char date[11], char clock[6]) {
    const time_t t = (time_t)utc;
    const struct tm *tm = gmtime(&t);
    strftime(date, 11, "%Y-%m-%d", tm);
    strftime(clock, 6, "%H:%M", tm);
}

void st_platform_date(char out[11]) {
    const cJSON *d = get("date", NULL);
    st_copy(out, 11, cJSON_IsString(d) ? d->valuestring : "");
}

#ifdef _WIN32
#include <direct.h>
#include <windows.h>

void st_platform_each(const char *folder, void (*fn)(const char *name, void *ctx), void *ctx) {
    char pattern[600];
    snprintf(pattern, sizeof pattern, "%s/*", folder);
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA(pattern, &f);
    if (h == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (f.cFileName[0] != '.') {
            fn(f.cFileName, ctx);
        }
    } while (FindNextFileA(h, &f));
    FindClose(h);
}

bool st_platform_mkdir(const char *folder) {
    return _mkdir(folder) == 0 || GetLastError() == ERROR_ALREADY_EXISTS;
}

bool st_platform_rmdir(const char *folder) {
    return _rmdir(folder) == 0;
}

bool st_platform_is_folder(const char *path) {
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>

void st_platform_each(const char *folder, void (*fn)(const char *name, void *ctx), void *ctx) {
    DIR *d = opendir(folder);
    struct dirent *e;
    while (d && (e = readdir(d))) {
        if (e->d_name[0] != '.') {
            fn(e->d_name, ctx);
        }
    }
    if (d) {
        closedir(d);
    }
}

bool st_platform_mkdir(const char *folder) {
    return mkdir(folder, 0775) == 0 || errno == EEXIST;
}

bool st_platform_rmdir(const char *folder) {
    return rmdir(folder) == 0;
}

bool st_platform_is_folder(const char *path) {
    struct stat s;
    return stat(path, &s) == 0 && S_ISDIR(s.st_mode);
}
#endif

void st_platform_host(char out[64]) {
    const cJSON *h = get("host", NULL);
    st_copy(out, 64, cJSON_IsString(h) ? h->valuestring : "");
}

/* ---- the station's own hardware: stand-ins, from the world's battery and the settings ---------------------------- */

static bool setting_is(const char *name, const char *value, bool otherwise) {
    char v[16];
    return st_platform_setting(name, v, sizeof v) ? strcmp(v, value) == 0 : otherwise;
}

st_power_t st_platform_power(void) {
    st_power_t p = {0};
    int b = st_platform_battery();
    p.known = b >= 0;
    p.percent = b;
    p.pack_mv = b >= 0 ? 2 * (3300 + b * (4150 - 3300) / 100) : 0;
    p.on_battery = !cJSON_IsFalse(get("on_battery", NULL));
    p.current_ma = p.on_battery ? -620 : 0;
    p.fast_charge = setting_is("fast_charge", "1", false);
    p.usb_out = setting_is("usb_out", "1", true);
    return p;
}

void st_platform_set_fast_charge(bool on) {
    st_platform_set_setting("fast_charge", on ? "1" : "0");
}

void st_platform_power_pretend(int percent) {
    (void)percent;
}

bool st_platform_upside_down(void) {
    return setting_is("rot", "3", false);
}

void st_platform_set_upside_down(bool on) {
    st_platform_set_setting("rot", on ? "3" : "1");
}

bool st_platform_agents(void) {
    return setting_is("agents", "1", false);
}

void st_platform_set_agents(bool on) {
    st_platform_set_setting("agents", on ? "1" : "0");
}

void st_platform_set_usb_out(bool on) {
    st_platform_set_setting("usb_out", on ? "1" : "0");
}

static bool s_bluetooth = true, s_kestrel = true;

bool st_platform_bluetooth(void) {
    return s_bluetooth;
}

void st_platform_set_bluetooth(bool on) {
    s_bluetooth = on;
}

bool st_platform_kestrel_wanted(void) {
    return s_kestrel;
}

void st_platform_set_kestrel_wanted(bool on) {
    s_kestrel = on;
}

bool st_platform_remote(void) {
    return false;
}

void st_platform_set_remote(bool on) {
    (void)on;
}

void st_platform_switch_off(st_off_t why) {
    (void)why;
}

void st_platform_power_regs(char *out, size_t len) {
    snprintf(out, len, "none on a PC");
}

bool st_platform_set_time(int year, int month, int day, int hour, int minute, const char *how) {
    (void)year;
    (void)month;
    (void)day;
    (void)hour;
    (void)minute;
    st_platform_set_setting("time_from", how);
    return true;
}

void st_platform_time_source(char out[16]) {
    if (!st_platform_setting("time_from", out, 16)) {
        st_copy(out, 16, "the Kestrel");
    }
}

void st_platform_motion_source(char out[24]) {
    const cJSON *from = get("motion", "from");
    st_copy(out, 24, cJSON_IsString(from) ? from->valuestring :
            cJSON_IsObject(get("compass", NULL)) ? "the GNSS module" : "the station");
}

void st_platform_motion_problem(char out[32]) {
    const cJSON *p = get("motion", "problem");
    st_copy(out, 32, cJSON_IsString(p) ? p->valuestring : "");
}

st_cal_t st_platform_cal(void) {
    const cJSON *step = get("cal", "step"), *field = get("cal", "field_ut"), *spread = get("cal", "spread_ut"), *dip = get("cal", "dip_deg"),
                *round = get("cal", "round_deg");
    st_cal_t c = {.moved = cJSON_IsTrue(get("cal", "moved"))};
    if (cJSON_IsNumber(step)) {
        c.step = (st_cal_step_t)step->valueint;
        c.percent = (int)cJSON_GetNumberValue(get("cal", "percent"));
        c.cal.known = true;
        c.cal.field_ut = cJSON_IsNumber(field) ? (float)field->valuedouble : 53;
        c.cal.spread_ut = cJSON_IsNumber(spread) ? (float)spread->valuedouble : 0.3f;
        c.dip_deg = cJSON_IsNumber(dip) ? (float)dip->valuedouble : 0;
        c.round_deg = cJSON_IsNumber(round) ? (float)round->valuedouble : c.step == ST_CAL_PASS ? 4 : 0;
    }
    return c;
}

void sim_cal(int step, int percent) {
    put(obj("cal"), "step", step);
    put(obj("cal"), "percent", percent);
}

void st_platform_cal_begin(void) {
    sim_cal(ST_CAL_STILL, 0);
}

void st_platform_cal_save(void) {
    sim_cal(ST_CAL_OFF, 0);
}

void st_platform_cal_end(void) {
    sim_cal(ST_CAL_OFF, 0);
}

bool st_platform_motion_calibrate(void) {
    return true;
}

void st_platform_beep(int hz, int ms) {
    (void)hz;
    (void)ms;
}

void st_platform_set_volume(int percent) {
    char v[8];
    snprintf(v, sizeof v, "%d", percent);
    st_platform_set_setting("volume", v);
}

void st_platform_set_brightness(int percent) {
    char v[8];
    snprintf(v, sizeof v, "%d", percent);
    st_platform_set_setting("brightness", v);
}

void st_platform_screen_on(bool on) {
    (void)on;
}

void st_platform_version(char out[40]) {
    st_copy(out, 40, "v1.5.0 (PC)");
}

int st_platform_apps(char *names, size_t len) {
    snprintf(names, len, "M5Stack demo, Planning station, Range logger");
    return 3;
}

void st_platform_open_apps(void) {
}

bool st_platform_card_space(double *free_gb, double *total_gb) {
    *free_gb = 12.4;
    *total_gb = 15.9;
    return true;
}

/* ---- Wi-Fi and the update: as the settings sim_wifi and sim_update say (a snap's world), connected and up to date
 * by default. sim_wifi "new": on, nothing joined yet. A password with "wrong" in it is refused, a network named "none"
 * is not heard, and "slow" stays at joining ------------------------------------------------------------------------ */

static st_network_t s_nets[] = {
    {"Range house", 3, true, "WPA2", true, true, true}, {"Workshop", 3, true, "WPA2", true, true, false},
    {"Neighbour 5", 2, true, "WPA2", false, true, false}, {"Clubhouse guest", 1, false, "Open", false, true, false},
    {"Old phone", 0, true, "", true, false, false},
};
#define NETS ((int)(sizeof s_nets / sizeof s_nets[0]))
static bool s_gone[NETS];
static st_join_t s_join;
static char s_join_name[33];
static bool s_phone;

static void wifi_kept(char out[16]) {
    if (!st_platform_setting("sim_wifi", out, 16)) {
        st_copy(out, 16, "connected");
    }
}

st_wifi_t st_platform_wifi(void) {
    st_wifi_t w = {0};
    wifi_kept(w.state);
    const bool none = strcmp(w.state, "new") == 0;
    w.rests = strcmp(w.state, "rests") == 0;
    w.on = !w.rests && strcmp(w.state, "off") != 0;
    w.set_up = !none;
    if (s_phone) {
        st_copy(w.state, sizeof w.state, "setting up");
        st_copy(w.setup_name, sizeof w.setup_name, "OWMC_STATION_1234567");
        st_copy(w.pop, sizeof w.pop, "48213907");
    } else if (none) {
        st_copy(w.state, sizeof w.state, "not connected");
    } else if (w.rests) {
        st_copy(w.state, sizeof w.state, "off");
    }
    st_copy(w.host, sizeof w.host, "owmc-station-1234567");
    for (int i = 0; i < NETS; i++) {
        if (s_nets[i].joined && strcmp(w.state, "connected") == 0) {
            st_copy(w.name, sizeof w.name, s_nets[i].name);
            st_copy(w.address, sizeof w.address, "10.0.0.24");
        }
    }
    return w;
}

void st_platform_wifi_rest(bool rest) {
    st_platform_set_setting("sim_wifi", rest ? "rests" : "connected");
}

void st_platform_wifi_on(bool on) {
    st_platform_set_setting("sim_wifi", on ? "connected" : "off");
}

int st_platform_networks(st_network_t *out, int max) {
    char kept[16];
    wifi_kept(kept);
    int n = 0;
    for (int i = 0; i < NETS && n < max; i++) {
        if (s_gone[i] || (strcmp(kept, "new") == 0 && !s_nets[i].strength)) {
            continue;
        }
        out[n] = s_nets[i];
        if (strcmp(kept, "new") == 0) {
            out[n].known = out[n].joined = false;
        }
        n++;
    }
    return n;
}

void st_platform_networks_hear(void) {
}

void st_platform_network_join(const char *name, const char *password, bool by_itself, bool hidden) {
    (void)hidden;
    st_copy(s_join_name, sizeof s_join_name, name);
    s_join = password && strstr(password, "wrong") ? ST_JOIN_PASSWORD : strcmp(name, "none") == 0 ? ST_JOIN_NOT_HEARD
           : password && strstr(password, "slow") ? ST_JOIN_WORKING : ST_JOIN_DONE;
    for (int i = 0; i < NETS && s_join == ST_JOIN_DONE; i++) {
        const bool it = strcmp(s_nets[i].name, name) == 0;
        s_nets[i].joined = it;
        if (it) {
            s_nets[i].known = true;
            s_nets[i].by_itself = by_itself;
            st_platform_set_setting("sim_wifi", "connected");
        }
    }
}

st_join_t st_platform_network_joining(char name[33]) {
    st_copy(name, 33, s_join_name);
    return s_join;
}

void st_platform_network_by_itself(const char *name, bool on) {
    for (int i = 0; i < NETS; i++) {
        if (strcmp(s_nets[i].name, name) == 0) {
            s_nets[i].by_itself = on;
        }
    }
}

void st_platform_network_forget(const char *name) {
    for (int i = 0; i < NETS; i++) {
        if (strcmp(s_nets[i].name, name) == 0) {
            s_nets[i].known = s_nets[i].joined = false;
            s_gone[i] = !s_nets[i].strength;
        }
    }
}

void st_platform_wifi_phone(bool on) {
    s_phone = on;
}

st_update_t st_platform_update(void) {
    st_update_t u = {0};
    st_platform_setting("sim_fell_back", u.fell_back, sizeof u.fell_back);
    if (!st_platform_setting("sim_update", u.state, sizeof u.state)) {
        st_copy(u.state, sizeof u.state, "none");
    }
    if (strcmp(u.state, "offered") == 0 || strcmp(u.state, "installing") == 0 || strcmp(u.state, "installed") == 0) {
        st_copy(u.version, sizeof u.version, "v1.6.0");
    }
    if (strcmp(u.state, "installing") == 0) {
        st_copy(u.step, sizeof u.step, "downloading");
        u.read = 2310 * 1024;
        u.size = 5913 * 1024;
    }
    return u;
}

void st_platform_update_check(void) {
    st_platform_set_setting("sim_update", "offered");
}

void st_platform_update_install(void) {
    st_platform_set_setting("sim_update", "installing");
}

void st_platform_restart(void) {
}
