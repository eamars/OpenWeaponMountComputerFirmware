/*
 * The station's platform on the Tab5. The card is the BSP's mount; the station's own settings are in NVS. The links,
 * the battery, the clock, the motion sensor, the weather and the keyboard are not read yet (step 5 brings them up on a Tab5): until
 * then each says it does not know, and the screens show nothing for it rather than a made-up value. The keyboard not
 * answering, the screen's keypad is shown.
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "bsp/esp-bsp.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include "sys/stat.h"
#include "st_platform.h"

#define NVS_SPACE "station"

const char *st_platform_card(void) {
    return BSP_SD_MOUNT_POINT;
}

void st_platform_clock(char out[8]) {
    out[0] = 0;
}

st_link_t st_platform_link(st_link_which_t which) {
    (void)which;
    return ST_LINK_OFF;
}

bool st_platform_rifle_offer(int stage) {
    (void)stage;
    return false;                       /* no rifle link yet */
}

int st_platform_battery(void) {
    return -1;
}

static st_wind_t s_wind;            /* the wind typed by hand, until the links bring one */

st_wind_t st_platform_wind(void) {
    return s_wind;
}

void st_platform_set_wind(double speed_ms, double gust_ms, double from_deg) {
    s_wind = (st_wind_t){.known = true, .speed_ms = speed_ms, .gust_ms = gust_ms, .from_deg = from_deg};
}

st_attitude_t st_platform_attitude(void) {
    return (st_attitude_t){0};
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

bool st_platform_keyboard(void) {
    return false;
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

st_weather_t st_platform_weather(void) {
    return (st_weather_t){.age_s = -1};
}

void st_platform_set_weather_source(bool kestrel) {
    (void)kestrel;
}

int st_platform_wind_readings(st_reading_t *out, int max) {
    (void)out;
    (void)max;
    return 0;
}

void st_platform_date(char out[11]) {
    out[0] = 0;
}

int st_platform_list(const char *folder, char names[][64], int max) {
    DIR *d = opendir(folder);
    int n = 0;
    struct dirent *e;
    while (d && (e = readdir(d)) && n < max) {
        if (e->d_name[0] != '.') {
            st_copy(names[n++], 64, e->d_name);
        }
    }
    if (d) {
        closedir(d);
    }
    return n;
}

bool st_platform_mkdir(const char *folder) {
    return mkdir(folder, 0775) == 0 || errno == EEXIST;
}

void st_platform_host(char out[64]) {
    out[0] = 0;
}
