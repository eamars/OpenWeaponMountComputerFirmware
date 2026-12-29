#include "files.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "bsp/esp-bsp.h"
#include "esp_vfs_fat.h"
#include "loader.h"
#include "psa/crypto.h"

#define NAME_MAX_LEN 80
#define ROOM_KEPT (1024 * 1024)         /* left on the card: a settings file and the folder's own */

void files_hex(const uint8_t *bytes, size_t n, char *hex) {
    for (size_t i = 0; i < n; i++) {
        snprintf(hex + 2 * i, 3, "%02x", bytes[i]);
    }
}

bool files_name_ok(const char *name) {
    const size_t n = strlen(name);
    if (n < 5 || n > NAME_MAX_LEN || strcasecmp(name + n - 4, ".bin") != 0 || name[0] == '.' || name[0] == ' ') {
        return false;
    }
    for (const char *c = name; *c; c++) {
        if (*c < ' ' || *c > '~' || strchr("/\\:*?\"<>|", *c)) {
            return false;
        }
    }
    return true;
}

static void path_of(char path[128], const char *name) {
    snprintf(path, 128, APPS_DIR "/%.*s", NAME_MAX_LEN, name);
}

bool files_room(uint64_t *free_bytes, uint64_t *total) {
    return esp_vfs_fat_info(BSP_SD_MOUNT_POINT, total, free_bytes) == ESP_OK;
}

/* The file's start says already that it is no whole firmware: known before all of it has come */
static bool no_table(const uint8_t *start, size_t n) {
    static const size_t AT[] = {0x8000, 0x6000};        /* from the flash's start, or from its bootloader */
    for (size_t i = 0; i < 2 && n >= AT[0] + 2; i++) {
        if (start[AT[i]] == 0xAA && start[AT[i] + 1] == 0x50) {
            return false;
        }
    }
    return true;
}

static const char NO_APP[] = "not kept: it is no whole firmware file, with the partition table and the application in it. "
                             "idf.py merge-bin makes one, build/merged-binary.bin (XiaomanHID's is build/Xiaoman.bin)";

file_result_t files_take_in(const char *name, const file_source_t *from, const uint8_t *sha, file_taken_t *out) {
    char path[128], part[136];
    memset(out, 0, sizeof *out);
    path_of(path, name);
    snprintf(part, sizeof part, "%s.part", path);
    mkdir(APPS_DIR, 0775);
    app_parts_clear();
    uint64_t room, total;
    if (files_room(&room, &total) && room < (uint64_t)from->len + ROOM_KEPT) {
        snprintf(out->why, sizeof out->why, "the card has no room for it: %.1f MB free, it needs %.1f", room / 1048576.0,
                 (from->len + ROOM_KEPT) / 1048576.0);
        return FILE_CARD;
    }
    uint8_t *buf = app_work();
    FILE *f = buf ? fopen(part, "wb") : NULL;
    if (!f) {
        snprintf(out->why, sizeof out->why, "%s", buf ? "the card does not take a file: is it in?" : "not enough memory");
        return FILE_CARD;
    }
    setvbuf(f, NULL, _IONBF, 0);
    psa_hash_operation_t op = PSA_HASH_OPERATION_INIT;
    size_t got = 0;
    psa_crypto_init();
    psa_hash_setup(&op, PSA_ALG_SHA_256);
    loader_receiving(name);
    uint32_t at = 0;
    bool sent = true, kept = true, whole = true;
    while (at < from->len && sent && kept && whole) {
        const size_t n = from->len - at < APP_WORK ? from->len - at : APP_WORK;
        sent = from->read(from->ctx, buf, n);
        whole = at || !sent || !no_table(buf, n);
        kept = sent && whole && fwrite(buf, 1, n, f) == n;
        if (kept) {
            psa_hash_update(&op, buf, n);
            at += n;
            loader_received(at, from->len);
            if (from->kept && at < from->len) {
                from->kept(from->ctx, at);
            }
        }
    }
    psa_hash_finish(&op, out->sha, sizeof out->sha, &got);
    kept = fclose(f) == 0 && kept;
    file_result_t r = FILE_DONE;
    if (!sent) {
        snprintf(out->why, sizeof out->why, "nothing more came after %" PRIu32 " of %" PRIu32 " bytes", at, from->len);
        r = FILE_STOPPED;
    } else if (!whole) {
        snprintf(out->why, sizeof out->why, "%s", NO_APP);
        r = FILE_NO_APP;
    } else if (!kept) {
        snprintf(out->why, sizeof out->why, "the card took %" PRIu32 " of %" PRIu32 " bytes: is it full?", at, from->len);
        r = FILE_CARD;
    } else if (sha && memcmp(sha, out->sha, sizeof out->sha) != 0) {
        char hex[65];
        files_hex(out->sha, sizeof out->sha, hex);
        snprintf(out->why, sizeof out->why, "not kept: not the file it was said to be, its SHA-256 is %s", hex);
        r = FILE_NOT_SAME;
    } else if (!app_file_read(part, &out->app) || out->app.why[0]) {
        snprintf(out->why, sizeof out->why, "%s%s", out->app.why[0] ? "not kept: " : "", out->app.why[0] ? out->app.why : NO_APP);
        r = FILE_NO_APP;
    } else if (!app_file_whole(part)) {
        snprintf(out->why, sizeof out->why, "not kept: the application in it is not whole, a part of the file is missing or "
                 "changed. Build it or copy it again");
        r = FILE_NO_APP;
    } else {
        remove(path);
        if (rename(part, path) != 0) {
            snprintf(out->why, sizeof out->why, "the card did not take it");
            r = FILE_CARD;
        }
    }
    if (r != FILE_DONE) {
        remove(part);
    }
    loader_received(0, 0);
    return r;
}

file_result_t files_sum(const char *name, uint8_t sha[32], uint32_t *size) {
    char path[128];
    path_of(path, name);
    uint8_t *buf = app_work();
    FILE *f = buf ? fopen(path, "rb") : NULL;
    if (!f) {
        return FILE_NONE;
    }
    setvbuf(f, NULL, _IONBF, 0);
    psa_hash_operation_t op = PSA_HASH_OPERATION_INIT;
    size_t n, got = 0;
    *size = 0;
    psa_crypto_init();
    psa_hash_setup(&op, PSA_ALG_SHA_256);
    while ((n = fread(buf, 1, APP_WORK, f)) > 0) {
        psa_hash_update(&op, buf, n);
        *size += n;
    }
    psa_hash_finish(&op, sha, 32, &got);
    const bool ok = !ferror(f);
    fclose(f);
    return ok ? FILE_DONE : FILE_CARD;
}

file_result_t files_rename(const char *name, const char *to) {
    char from_path[128], to_path[128];
    struct stat st;
    path_of(from_path, name);
    path_of(to_path, to);
    if (stat(from_path, &st) != 0) {
        return FILE_NONE;
    }
    if (strcasecmp(name, to) != 0 && stat(to_path, &st) == 0) {
        return FILE_THERE;
    }
    return rename(from_path, to_path) == 0 ? FILE_DONE : FILE_CARD;
}

file_result_t files_remove(const char *name) {
    char path[128];
    struct stat st;
    path_of(path, name);
    if (stat(path, &st) != 0) {
        return FILE_NONE;
    }
    return remove(path) == 0 ? FILE_DONE : FILE_CARD;
}
