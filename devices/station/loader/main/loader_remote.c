/*
 * The loader's remote control over the USB console, as the station's. `help` says what there is (HELP below); rc_run.py's
 * `load` does the whole of it from a PC. For tests: load <i> [percent] (the i-th of `apps`, the card tried as if it
 * stopped answering there), as_on (pass as when switched on, and to the app), snap line <i>, and skin <name> (the list
 * in that skin, and the pages after it, until the loader starts again). A name is the rest of the line, spaces and all.
 */
#include <dirent.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "bsp/esp-bsp.h"
#include "driver/usb_serial_jtag.h"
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
#define FREE_WAIT_MS 3000                       /* the list read again after a file came or went takes a part of it */
#define PUT_WAIT_MS 3000                        /* a PC that sends nothing for this long has gone */

static const char HELP[] =
    "@ok help This is the Tab5's loader. It copies an application from the card's folder apps into the flash and starts "
    "it; the one there before is kept on the card, with its settings. It has no Wi-Fi: this USB port only. From a PC, in "
    "one step: tools/remote_control/rc_run.py load <file.bin> --port <port>. By hand: apps (what is in use and what is "
    "on the card) | load <name> (then state says how it goes) | boot (start the one in use) | put <bytes> <name>.bin "
    "(a whole firmware file, as idf.py merge-bin makes, onto the card: it answers \"@put ready <n>\"; send the file n "
    "bytes at a time, each piece once the one before is answered with \"@put <bytes so far>\"; the last with \"@ok put\" "
    "and the file's SHA-256) | sum <name>.bin | rm <name>.bin | ls [folder] | state | snap | tap <x> <y> [ms] | reboot "
    "(back to this list)";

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

/* The card's list and the flash are read with buffers of their own, so by one at a time: taken once whoever has them is
 * done, else the reply says who */
static bool take(void) {
    for (int ms = 0; !loader_take(); ms += 20) {
        if (ms >= FREE_WAIT_MS) {
            return reply(false, "@err busy: state says with what");
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return true;
}

static bool list_read(void) {
    if (!take()) {
        return false;
    }
    loader_read(&s_list);
    loader_give();
    return true;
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

/* `len` bytes as they come over the console; false when the PC stopped sending */
static bool receive(uint8_t *to, size_t len) {
    for (size_t got = 0; got < len;) {
        const int n = usb_serial_jtag_read_bytes(to + got, len - got, pdMS_TO_TICKS(PUT_WAIT_MS));
        if (n <= 0) {
            return false;
        }
        got += (size_t)n;
    }
    return true;
}

static void hex_words(const uint8_t sha[32], char hex[65]) {
    for (int i = 0; i < 32; i++) {
        snprintf(hex + 2 * i, 3, "%02x", sha[i]);
    }
}

/* A file from the PC onto the card, whole or not at all: "@put ready <piece>", then each piece answered with how many
 * bytes have come. It is an application's, or it is not kept */
static bool take_file(uint32_t len, const char *name) {
    char path[128], part[136], hex[65];
    uint8_t sha[32];
    size_t got = 0;
    app_file_t app;
    snprintf(path, sizeof path, APPS_DIR "/%s", name);
    snprintf(part, sizeof part, "%s.part", path);
    mkdir(APPS_DIR, 0775);
    app_parts_clear();
    uint8_t *buf = heap_caps_malloc(PIECE, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    FILE *f = buf ? fopen(part, "wb") : NULL;
    if (!f) {
        heap_caps_free(buf);
        return reply(false, "@err the card does not take a file: is it in?");
    }
    setvbuf(f, NULL, _IONBF, 0);
    psa_hash_operation_t op = PSA_HASH_OPERATION_INIT;
    psa_crypto_init();
    psa_hash_setup(&op, PSA_ALG_SHA_256);
    char line[48];
    snprintf(line, sizeof line, "@put ready %d", LOADER_PUT_PIECE);
    s_write(line, s_ctx);
    uint32_t at = 0;
    bool sent = true, kept = true;
    while (at < len && sent && kept) {
        size_t n = 0;
        while (n < PIECE && at + n < len && sent) {
            const size_t left = len - at - n, piece = left < LOADER_PUT_PIECE ? left : LOADER_PUT_PIECE;
            sent = receive(buf + n, piece);
            n += sent ? piece : 0;
            if (sent && n < PIECE && at + n < len) {
                snprintf(line, sizeof line, "@put %" PRIu32, at + (uint32_t)n);
                s_write(line, s_ctx);
            }
        }
        kept = sent && fwrite(buf, 1, n, f) == n;
        psa_hash_update(&op, buf, n);
        at += kept ? n : 0;
        if (kept && at < len) {                 /* the card has it: the next piece */
            snprintf(line, sizeof line, "@put %" PRIu32, at);
            s_write(line, s_ctx);
        }
    }
    psa_hash_finish(&op, sha, sizeof sha, &got);
    kept = fclose(f) == 0 && kept;
    heap_caps_free(buf);
    if (!sent || !kept) {
        remove(part);
        return sent ? reply(false, "@err the card took %" PRIu32 " of %" PRIu32 " bytes: is it full?", at, len)
                    : reply(false, "@err nothing more came after %" PRIu32 " of %" PRIu32 " bytes", at, len);
    }
    if (!app_file_read(part, &app) || app.why[0]) {
        remove(part);
        return app.why[0] ? reply(false, "@err not kept: %s", app.why)
                          : reply(false, "@err not kept: no whole firmware file, which has the partition table and the "
                                         "application in it: idf.py merge-bin makes one");
    }
    remove(path);
    if (rename(part, path) != 0) {
        remove(part);
        return reply(false, "@err the card did not take it");
    }
    hex_words(sha, hex);
    return reply(true, "@ok put %s %" PRIu32 " %s %s/%s", path, len, hex, app.name, app.version);
}

static bool cmd_put(const char *bytes, const char *name) {
    char *end;
    const uint32_t len = strtoul(bytes, &end, 10);
    const size_t n = strlen(name);
    if (*end || !len || n < 5 || n > 80 || strcasecmp(name + n - 4, ".bin") != 0 || strpbrk(name, "/\\:*?\"<>|")) {
        return reply(false, "@err put <bytes> <name>.bin, then the file itself in pieces, each once the one before is "
                            "answered: rc_run.py load does it");
    }
    if (!take()) {
        return false;
    }
    const bool ok = take_file(len, name);
    loader_give();
    loader_list();                              /* the list on the screen, with it */
    return ok;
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
    hex_words(sha, hex);
    return reply(true, "@ok sum %s %u %s", path, (unsigned)all, hex);
}

/* A folder of the card, as the station's: "apps/settings" */
static bool cmd_ls(const char *in) {
    char folder[128];
    snprintf(folder, sizeof folder, "%s%s", in[0] == '/' ? "" : "/sdcard/", in);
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
    if (!list_read()) {
        return false;
    }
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

/* By its name, as `apps` and the page say it, or as its file is called; else the i-th of `apps` */
static bool cmd_load(const char *name) {
    if (!list_read()) {
        return false;
    }
    char title[RC_LINE_MAX + 1], *end;
    snprintf(title, sizeof title, "%s", name);
    char *dot = strrchr(title, '.');
    if (dot && strcasecmp(dot, ".bin") == 0) {
        *dot = 0;
    }
    int pick = -1, stop = -1;
    for (int i = 0; i < s_list.n; i++) {
        pick = strcasecmp(s_list.other[i].app.title, title) == 0 ? i : pick;
    }
    const long i = strtol(name, &end, 10);
    if (pick < 0 && end != name && (!*end || *end == ' ') && i >= 0 && i < s_list.n) {
        pick = (int)i;
        stop = *end ? atoi(end) : -1;
    }
    if (pick < 0) {
        return s_list.has_use && strcasecmp(s_list.use.title, title) == 0
                   ? reply(false, "@err %s is in use already: boot starts it", s_list.use.title)
                   : reply(false, "@err no application %s: apps lists them", title);
    }
    const app_file_t *a = &s_list.other[pick].app;
    if (a->why[0]) {
        return reply(false, "@err %s can't be loaded: %s", a->title, a->why);
    }
    return loader_load(a, stop) ? reply(true, "@ok load %s: state says how it goes, then it starts", a->title)
                                : reply(false, "@err busy: state says with what");
}

static bool cmd_rm(const char *name) {
    char path[128];
    if (!take()) {
        return false;
    }
    snprintf(path, sizeof path, APPS_DIR "/%.80s", name);
    const bool ok = remove(path) == 0;
    loader_give();
    loader_list();
    return ok ? reply(true, "@ok rm %s", path) : reply(false, "@err no file %s: ls lists them", path);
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
    if (!strcmp(c, "help")) {
        return reply(true, "%s", HELP);
    } else if (!strcmp(c, "state")) {
        char load[128];
        loader_load_words(load, sizeof load);
        return reply(true, "@ok loader rot=1 page=%s version=%s int_free=%u up_s=%lld reset=%d load=%s", loader_ui_page(),
                     esp_app_get_description()->version, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                     esp_timer_get_time() / 1000000, esp_reset_reason(), load);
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
    } else if (!strcmp(c, "load") && argc >= 2) {
        return cmd_load(line + (argv[1] - copy));
    } else if (!strcmp(c, "put")) {
        return cmd_put(argc > 1 ? argv[1] : "", argc > 2 ? line + (argv[2] - copy) : "");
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
        return cmd_rm(line + (argv[1] - copy));
    } else if (!strcmp(c, "boot") || !strcmp(c, "as_on") || !strcmp(c, "reboot")) {
        if (!strcmp(c, "boot")) {
            st_boot_ask_app();
        } else {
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
    return reply(false, "@err unknown %s: help says what there is", c);
}

void loader_remote_start(void) {
    static const rc_serial_config_t READER = {.execute = execute, .stack_size = 8192,
                                              .stack_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, .priority = 3,
                                              .read_wait_ms = 100};
    rc_serial_start(&READER);
}
