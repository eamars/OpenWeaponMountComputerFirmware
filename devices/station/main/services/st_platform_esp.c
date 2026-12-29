/*
 * The station's platform on the Tab5. The card is the BSP's mount; the station's own settings are in NVS; the
 * battery, the clock, the motion sensor, the sound and the screen's brightness are st_board_esp.c's, the links
 * st_link_esp.c's, the weather st_air_esp.c's and the keyboard st_keyboard_esp.c's.
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "bsp/esp-bsp.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_image_format.h"
#include "nvs.h"
#include "rc_net.h"
#include "sys/stat.h"
#include "st_boot.h"
#include "st_platform.h"

#define NVS_SPACE "station"

const char *st_platform_card(void) {
    return BSP_SD_MOUNT_POINT;
}

static st_north_t s_north;
static unsigned s_north_run;                /* the motion sensor's start it is for: another has another zero */

st_north_t st_platform_north(void) {
    return s_north_run == st_platform_attitude().run ? s_north : (st_north_t){0};
}

void st_platform_set_north(double offset_deg, const char *how) {
    s_north_run = st_platform_attitude().run;
    s_north.set = true;
    s_north.offset_deg = offset_deg;
    st_copy(s_north.how, sizeof s_north.how, how);
    st_platform_clock(s_north.at);
}

void *st_platform_big(size_t size) {
    const size_t line = 128;                    /* whole cache lines, as the PPA writes them (st_platform_shown) */
    return heap_caps_aligned_alloc(line, (size + line - 1) & ~(line - 1), MALLOC_CAP_SPIRAM);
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

bool st_platform_agents(void) {
    char v[4];
    return st_platform_setting("agents", v, sizeof v) && strcmp(v, "1") == 0;
}

bool st_platform_remote(void) {
    char v[4];
    return st_platform_setting("remote_net", v, sizeof v) && strcmp(v, "1") == 0;
}

void st_platform_set_remote(bool on) {
    st_platform_set_setting("remote_net", on ? "1" : "0");
    rc_net_set_enabled(on);
}

void st_platform_set_agents(bool on) {
    st_platform_set_setting("agents", on ? "1" : "0");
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

/* ---- the applications the loader can start ------------------------------------------------ */

int st_platform_apps(char *names, size_t len) {
    static int loader = -1;                     /* in the flash or not: looked for once */
    if (loader < 0) {
        uint8_t first = 0;
        loader = esp_flash_read(NULL, &first, ST_LOADER_APP, 1) == ESP_OK && first == ESP_IMAGE_HEADER_MAGIC;
    }
    if (len) {
        names[0] = 0;
    }
    if (!loader) {
        return -1;
    }
    int n = 0;
    size_t at = 0;
    DIR *d = opendir(BSP_SD_MOUNT_POINT "/apps");
    for (struct dirent *e; d && (e = readdir(d));) {
        const char *dot = strrchr(e->d_name, '.');
        if (!dot || strcasecmp(dot, ".bin") != 0) {
            continue;
        }
        n++;
        if (at < len) {
            at += (size_t)snprintf(names + at, len - at, "%s%.*s", n > 1 ? ", " : "", (int)(dot - e->d_name), e->d_name);
        }
    }
    if (d) {
        closedir(d);
    }
    return n;
}

/* ---- the card's folders ------------------------------------------------------------------ */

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
