/*
 * The loader's remote control over the USB console, as the station's (rc_run.py): state, snap, snap line <i>,
 * tap <x> <y> [ms], ls [folder], apps, load <i> [percent] (the card tried as if it stopped answering there), boot,
 * reboot, as_on (pass as when switched on, and to the app);
 * put <flash offset> <bytes> <name>: a file on the card from the flash (esptool writes it there first), and
 * sum <name>: its size and SHA-256; rm <name>. A name is the rest of the line, spaces and all.
 * skin <name>: the list in that skin, and the pages after it, until the loader starts again.
 */
#include <dirent.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "bsp/esp-bsp.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_lvgl_port.h"
#include "loader.h"
#include "lvgl.h"
#include "psa/crypto.h"
#include "rc_lvgl.h"
#include "rc_pointer.h"
#include "rc_serial.h"
#include "rc_snap.h"
#include "st_boot.h"
#include "st_theme.h"

#define PIECE (32 * 1024)

static char *s_reply;
static size_t s_size;
static rc_line_fn s_write;
static void *s_ctx;
static loader_list_t s_list;

static bool reply(bool ok, const char *f, ...) {
    va_list ap;
    va_start(ap, f);
    vsnprintf(s_reply, s_size, f, ap);
    va_end(ap);
    return ok;
}

static lv_draw_buf_t *s_snap;

static void snap_line(const char *line, void *ctx) {
    (void)ctx;
    s_write(line, s_ctx);
}

static void snap_job(void *arg) {
    (void)arg;
    s_snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
}

static bool cmd_snap(void) {
    if (s_snap) {
        lv_draw_buf_destroy(s_snap);
        s_snap = NULL;
    }
    if (rc_lvgl_run(snap_job, NULL, 2000) != RC_LVGL_RAN || !s_snap) {
        return reply(false, "@err busy");
    }
    const uint32_t w = s_snap->header.w, h = s_snap->header.h;
    const uint32_t n = rc_snap_print(s_snap->data, w, h, s_snap->header.stride, snap_line, NULL);
    return reply(true, "@ok snap %" PRIu32 " %" PRIu32 " lines=%" PRIu32, w, h, n);
}

static bool cmd_tap(int x, int y, int ms) {
    const rc_point_t p[] = {{.x = x, .y = y, .pressed = true, .hold_ms = (uint32_t)ms}, {.x = x, .y = y}};
    if (!lvgl_port_lock(2000)) {
        return reply(false, "@err busy");
    }
    if (rc_pointer_create()) {
        rc_pointer_start(p, 2);
    }
    lvgl_port_unlock();
    return rc_pointer_wait((uint32_t)ms) ? reply(true, "@ok tap %d %d", x, y) : reply(false, "@err busy");
}

static bool cmd_put(uint32_t from, uint32_t len, const char *name) {
    char path[128];
    snprintf(path, sizeof path, APPS_DIR "/%.80s", name);
    mkdir(APPS_DIR, 0775);
    uint8_t *buf = heap_caps_malloc(PIECE, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    FILE *f = buf ? fopen(path, "wb") : NULL;
    const int64_t t0 = esp_timer_get_time();
    bool ok = f != NULL;
    for (uint32_t at = 0; ok && at < len; at += PIECE) {
        const uint32_t n = len - at < PIECE ? len - at : PIECE;
        ok = esp_flash_read(NULL, buf, from + at, n) == ESP_OK && fwrite(buf, 1, n, f) == n;
    }
    ok = f && fclose(f) == 0 && ok;
    heap_caps_free(buf);
    return ok ? reply(true, "@ok put %s %" PRIu32 " in %lld ms", path, len, (esp_timer_get_time() - t0) / 1000)
              : reply(false, "@err not written");
}

static bool cmd_sum(const char *name) {
    char path[128];
    snprintf(path, sizeof path, APPS_DIR "/%.80s", name);
    uint8_t *buf = heap_caps_malloc(PIECE, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL), sha[32];
    FILE *f = buf ? fopen(path, "rb") : NULL;
    if (!f) {
        heap_caps_free(buf);
        return reply(false, "@err no file");
    }
    psa_hash_operation_t op = PSA_HASH_OPERATION_INIT;
    size_t n, all = 0, got = 0;
    psa_crypto_init();
    psa_hash_setup(&op, PSA_ALG_SHA_256);
    while ((n = fread(buf, 1, PIECE, f)) > 0) {
        psa_hash_update(&op, buf, n);
        all += n;
    }
    psa_hash_finish(&op, sha, sizeof sha, &got);
    fclose(f);
    heap_caps_free(buf);
    char hex[65];
    for (int i = 0; i < 32; i++) {
        snprintf(hex + 2 * i, 3, "%02x", sha[i]);
    }
    return reply(true, "@ok sum %s %u %s", path, (unsigned)all, hex);
}

static bool cmd_ls(const char *folder) {
    DIR *d = opendir(folder);
    if (!d) {
        return reply(false, "@err no folder %s", folder);
    }
    int at = snprintf(s_reply, s_size, "@ok ls %s:", folder);
    for (struct dirent *e; (e = readdir(d)) && at < (int)s_size - 64;) {
        at += snprintf(s_reply + at, s_size - (size_t)at, " %.60s", e->d_name);
    }
    closedir(d);
    return true;
}

static bool cmd_apps(void) {
    loader_read(&s_list);
    int at = snprintf(s_reply, s_size, "@ok apps n=%d use=%s/%s/%s%s", s_list.n, s_list.has_use ? s_list.use.title : "-",
                      s_list.use.name, s_list.use.version, !s_list.has_use || s_list.use_saved ? "" : "/not_saved");
    for (int i = 0; i < s_list.n && at < (int)s_size - 200; i++) {
        const app_file_t *a = &s_list.other[i].app;
        at += snprintf(s_reply + at, s_size - (size_t)at, " %d=%s/%s/%s/%" PRIu32 "%s%s%s", i, a->title, a->name, a->version,
                       a->size, a->shortened ? "/shortened" : "", s_list.other[i].settings ? "/settings" : "",
                       a->why[0] ? "/cannot" : "");
    }
    return true;
}

static bool execute(const char *line, char *out, size_t size, rc_line_fn write, void *ctx) {
    char copy[RC_LINE_MAX + 1], *argv[5] = {0}, *save;
    int argc = 0;
    s_reply = out;
    s_size = size;
    s_write = write;
    s_ctx = ctx;
    snprintf(copy, sizeof copy, "%s", line);
    for (char *w = strtok_r(copy, " ", &save); w && argc < 5; w = strtok_r(NULL, " ", &save)) {
        argv[argc++] = w;
    }
    const char *c = argc ? argv[0] : "";
    if (!strcmp(c, "state")) {
        return reply(true, "@ok loader rot=1 page=%s version=%s int_free=%u up_s=%lld reset=%d", loader_ui_page(),
                     esp_app_get_description()->version,
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), esp_timer_get_time() / 1000000, esp_reset_reason());
    } else if (!strcmp(c, "snap") && argc == 1) {
        return cmd_snap();
    } else if (!strcmp(c, "snap") && argc == 3 && s_snap) {
        return rc_snap_print_line(s_snap->data, s_snap->header.w, s_snap->header.h, s_snap->header.stride,
                                  strtoul(argv[2], NULL, 10), snap_line, NULL)
                   ? reply(true, "@ok snap line %s", argv[2]) : reply(false, "@err no such line");
    } else if (!strcmp(c, "tap") && argc >= 3) {
        return cmd_tap(atoi(argv[1]), atoi(argv[2]), argc > 3 ? atoi(argv[3]) : 60);
    } else if (!strcmp(c, "ls")) {
        return cmd_ls(argc > 1 ? argv[1] : APPS_DIR);
    } else if (!strcmp(c, "apps")) {
        return cmd_apps();
    } else if (!strcmp(c, "load") && (argc == 2 || argc == 3)) {
        loader_read(&s_list);
        const int i = atoi(argv[1]);
        if (i < 0 || i >= s_list.n || s_list.other[i].app.why[0]) {
            return reply(false, "@err no such app");
        }
        loader_load(&s_list.other[i].app, argc == 3 ? atoi(argv[2]) : -1);
        return reply(true, "@ok load %s", s_list.other[i].app.title);
    } else if (!strcmp(c, "put") && argc >= 4) {
        return cmd_put(strtoul(argv[1], NULL, 0), strtoul(argv[2], NULL, 0), line + (argv[3] - copy));
    } else if (!strcmp(c, "sum") && argc >= 2) {
        return cmd_sum(line + (argv[1] - copy));
    } else if (!strcmp(c, "skin") && argc == 2) {
        if (!lvgl_port_lock(2000)) {
            return reply(false, "@err busy");
        }
        st_theme_use(argv[1]);
        lvgl_port_unlock();
        loader_list();
        return reply(true, "@ok skin %d", (int)st_theme_skin());
    } else if (!strcmp(c, "rm") && argc >= 2) {
        char path[128];
        snprintf(path, sizeof path, APPS_DIR "/%.80s", line + (argv[1] - copy));
        return remove(path) == 0 ? reply(true, "@ok rm %s", path) : reply(false, "@err no file");
    } else if (!strcmp(c, "boot") || !strcmp(c, "as_on") || !strcmp(c, "reboot")) {
        if (strcmp(c, "boot")) {
            st_boot_ask_loader();
        }
        if (!strcmp(c, "as_on")) {
            REG_WRITE(ST_BOOT_TEST_REG, ST_BOOT_TEST_AS_ON);
        }
        const esp_timer_create_args_t t = {.callback = (esp_timer_cb_t)esp_restart, .name = "restart"};
        esp_timer_handle_t h;
        if (esp_timer_create(&t, &h) == ESP_OK) {
            esp_timer_start_once(h, 100000);    /* once the reply is out */
        }
        return reply(true, "@ok %s", c);
    }
    return reply(false, "@err unknown");
}

void loader_remote_start(void) {
    static const rc_serial_config_t READER = {.execute = execute, .stack_size = 8192,
                                              .stack_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, .priority = 3,
                                              .read_wait_ms = 100};
    rc_serial_start(&READER);
}
