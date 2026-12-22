/*
 * The station's platform on the Tab5. The card is the BSP's mount; the station's own settings are in NVS; the
 * battery, the clock, the motion sensor, the sound and the screen's brightness are st_board_esp.c's. The links, the
 * weather and the keyboard are not read yet: until then each says it does not know, and the screens show nothing for
 * it rather than a made-up value. The keyboard not
 * answering, the screen's keypad is shown.
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "bsp/esp-bsp.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include "sys/stat.h"
#include "st_platform.h"
#include "st_weather.h"

#define NVS_SPACE "station"

const char *st_platform_card(void) {
    return BSP_SD_MOUNT_POINT;
}

st_link_t st_platform_link(st_link_which_t which) {
    (void)which;
    return ST_LINK_OFF;
}

bool st_platform_rifle_offer(int stage) {
    (void)stage;
    return false;                       /* no rifle link yet */
}

static st_wind_t s_wind;            /* the wind typed by hand, until the links bring one */

st_wind_t st_platform_wind(void) {
    return s_wind;
}

void st_platform_set_wind(double speed_ms, double gust_ms, double from_deg) {
    s_wind = (st_wind_t){.known = true, .speed_ms = speed_ms, .gust_ms = gust_ms, .from_deg = from_deg};
}

static st_north_t s_north;

st_north_t st_platform_north(void) {
    return s_north;
}

void st_platform_set_north(double offset_deg, const char *how) {
    s_north.set = true;
    s_north.offset_deg = offset_deg;
    st_copy(s_north.how, sizeof s_north.how, how);
    st_platform_clock(s_north.at);
}

void *st_platform_big(size_t size) {
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

bool st_platform_setting(const char *name, char *out, size_t len) {
    nvs_handle_t h;
    if (nvs_open(NVS_SPACE, NVS_READONLY, &h) != ESP_OK) {
        return false;
    }
    size_t n = len;
    bool ok = nvs_get_str(h, name, out, &n) == ESP_OK;
    nvs_close(h);
    return ok;
}

void st_platform_set_setting(const char *name, const char *value) {
    nvs_handle_t h;
    if (nvs_open(NVS_SPACE, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    nvs_set_str(h, name, value);
    nvs_commit(h);
    nvs_close(h);
}

/* ---- the weather, the date, the card's folders ------------------------------------------------------------------ */

static int s_from_kestrel = -1;      /* the weather's source: 1 the Kestrel, 0 by hand, -1 not read yet */

/* A Kestrel's values come with its link (step 6); until then only the latitude, which stays as typed, is known from it */
st_weather_t st_platform_weather(void) {
    if (s_from_kestrel < 0) {
        char v[12];
        s_from_kestrel = st_platform_setting("wx_from", v, sizeof v) && strcmp(v, "kestrel") == 0;
    }
    st_weather_t w = {.age_s = -1, .kestrel = s_from_kestrel == 1};
    for (int i = 0; i < ST_W_N; i++) {
        if (!w.kestrel || i == ST_W_LATITUDE) {
            w.known[i] = w.by_hand[i] = st_weather_by_hand(i, &w.value[i]);
        }
    }
    return w;
}

void st_platform_set_weather_source(bool kestrel) {
    s_from_kestrel = kestrel;
    st_platform_set_setting("wx_from", kestrel ? "kestrel" : "hand");
}

int st_platform_wind_readings(st_reading_t *out, int max) {
    (void)out;
    (void)max;
    return 0;
}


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

void st_platform_host(char out[64]) {
    st_wifi_t w = st_platform_wifi();
    if (strcmp(w.state, "connected") == 0 && w.host[0]) {
        snprintf(out, 64, "%s.local", w.host);
    } else {
        out[0] = 0;
    }
}
