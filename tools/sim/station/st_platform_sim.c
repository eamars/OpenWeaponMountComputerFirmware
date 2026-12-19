/*
 * The station's platform on a PC (tools/sim): the card is a folder, and what the Tab5 reads from its hardware (the
 * clock, the links, the battery, the wind) comes from a world file, so a screen can be shown in any state.
 *
 * world.json: {"clock": "08:40", "links": {"rifle": "quiet", "kestrel": "live"}, "battery": 82,
 *              "wind": {"speed_ms": 2.0, "gust_ms": 3.5, "from_deg": 290, "readings": 3, "window_min": 2},
 *              "attitude": {"yaw_deg": 24, "inclination_deg": 2}, "north": {"offset_deg": 232, "how": "rifle",
 *              "at": "08:36"}, "keyboard": true, "settings": {"match": "...", "rifle": "..."}}
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "sim_station.h"
#include "st_platform.h"

static char s_card[512] = "card";
static cJSON *s_world;

void sim_station_set(const char *card, const char *world_path) {
    snprintf(s_card, sizeof s_card, "%s", card);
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
    snprintf(out, 8, "%s", cJSON_IsString(c) ? c->valuestring : "");
}

st_link_t st_platform_link(st_link_which_t which) {
    const cJSON *l = get("links", which == ST_LINK_RIFLE ? "rifle" : "kestrel");
    if (!cJSON_IsString(l)) {
        return ST_LINK_OFF;
    }
    return strcmp(l->valuestring, "live") == 0 ? ST_LINK_LIVE : strcmp(l->valuestring, "quiet") == 0 ? ST_LINK_QUIET
                                                                                                         : ST_LINK_OFF;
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
    return w;
}

bool st_platform_setting(const char *name, char *out, size_t len) {
    const cJSON *v = get("settings", name);
    if (!cJSON_IsString(v)) {
        return false;
    }
    snprintf(out, len, "%s", v->valuestring);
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

void st_platform_set_wind(double speed_ms, double gust_ms, double from_deg) {
    cJSON *w = obj("wind");
    put(w, "speed_ms", speed_ms);
    put(w, "gust_ms", gust_ms);
    put(w, "from_deg", from_deg);
}

st_attitude_t st_platform_attitude(void) {
    st_attitude_t a = {0};
    const cJSON *o = get("attitude", NULL);
    if (cJSON_IsObject(o)) {
        a.known = true;
        a.yaw_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "yaw_deg"));
        a.inclination_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "inclination_deg"));
    }
    return a;
}

st_north_t st_platform_north(void) {
    st_north_t n = {0};
    const cJSON *o = get("north", NULL);
    if (cJSON_IsObject(o)) {
        n.set = true;
        n.offset_deg = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "offset_deg"));
        const cJSON *how = cJSON_GetObjectItemCaseSensitive(o, "how"), *at = cJSON_GetObjectItemCaseSensitive(o, "at");
        snprintf(n.how, sizeof n.how, "%s", cJSON_IsString(how) ? how->valuestring : "");
        snprintf(n.at, sizeof n.at, "%s", cJSON_IsString(at) ? at->valuestring : "");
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

bool st_platform_keyboard(void) {
    const cJSON *k = get("keyboard", NULL);
    return !cJSON_IsFalse(k);
}
