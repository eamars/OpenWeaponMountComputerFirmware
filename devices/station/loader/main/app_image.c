#include "app_image.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "bootloader_common.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_flash_partitions.h"
#include "esp_heap_caps.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_rom_md5.h"
#include "esp_timer.h"
#include "psa/crypto.h"
#include "st_boot.h"

#define TAG "app"
#define TABLE_AT 0x8000                     /* where every app looks for its partition table */
#define FIRST_AT 0x2000                     /* the bootloader's place: a file may start with it */
#define BLOCK APP_WORK                      /* the flash erases this much at once */
#define SECTOR 0x1000
#define SHA_LEN 32

uint8_t *app_work(void) {
    static uint8_t *work;                   /* and a sector after it: app_copy's look at what the flash holds */
    if (!work) {
        work = heap_caps_malloc(BLOCK + SECTOR, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    }
    return work;
}

typedef struct {
    esp_partition_info_t row[ESP_PARTITION_TABLE_MAX_ENTRIES];
    int n;
} table_t;

static bool table_parse(const uint8_t *data, table_t *t) {
    memcpy(t->row, data, sizeof t->row);
    return esp_partition_table_verify(t->row, false, &t->n) == ESP_OK && t->n > 0;
}

/* Kept out of the loader's place: a file area that reaches into it is made shorter; an app that does cannot be */
static bool table_fit(table_t *t, bool *shortened) {
    *shortened = false;
    for (int i = 0; i < t->n; i++) {
        esp_partition_info_t *p = &t->row[i];
        if (p->type == PART_TYPE_BOOTLOADER || p->pos.offset + p->pos.size <= ST_LOADER_MAP) {
            continue;
        }
        if (p->type != PART_TYPE_DATA || p->pos.offset >= ST_LOADER_MAP) {
            return false;
        }
        p->pos.size = ST_LOADER_MAP - p->pos.offset;
        *shortened = true;
    }
    if (*shortened) {                       /* its checksum again: the rows, then a row holding their MD5 */
        esp_partition_info_t *sum = &t->row[t->n];
        memset(sum, 0xFF, sizeof t->row - sizeof t->row[0] * (size_t)t->n);
        sum->magic = ESP_PARTITION_MAGIC_MD5;
        md5_context_t c;
        esp_rom_md5_init(&c);
        esp_rom_md5_update(&c, (const uint8_t *)t->row, sizeof t->row[0] * (uint32_t)t->n);
        esp_rom_md5_final((uint8_t *)sum + ESP_PARTITION_MD5_OFFSET, &c);
    }
    return true;
}

static uint32_t table_end(const table_t *t) {
    uint32_t end = 0;
    for (int i = 0; i < t->n; i++) {
        const uint32_t e = t->row[i].pos.offset + t->row[i].pos.size;
        end = e > end ? e : end;
    }
    return end;
}

/* The app a table's flash starts with: its factory app, else its first slot */
static const esp_partition_info_t *table_app(const table_t *t) {
    const esp_partition_info_t *slot = NULL;
    for (int i = 0; i < t->n; i++) {
        const esp_partition_info_t *p = &t->row[i];
        if (p->type == PART_TYPE_APP && (p->subtype == PART_SUBTYPE_FACTORY || !slot)) {
            slot = p;
        }
    }
    return slot;
}

#define DESC_AT (sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t))

/* The one the bootloader would start: the slot an app that updates itself chose, else as table_app */
static const esp_partition_info_t *flash_app(const table_t *t) {
    const esp_partition_info_t *choice = NULL;
    uint32_t slots = 0;
    for (int i = 0; i < t->n; i++) {
        const esp_partition_info_t *p = &t->row[i];
        choice = p->type == PART_TYPE_DATA && p->subtype == PART_SUBTYPE_DATA_OTA ? p : choice;
        slots += p->type == PART_TYPE_APP && (p->subtype & ~PART_SUBTYPE_OTA_MASK) == PART_SUBTYPE_OTA_FLAG;
    }
    esp_ota_select_entry_t two[2];
    if (!choice || !slots || esp_flash_read(NULL, &two[0], choice->pos.offset, sizeof two[0]) != ESP_OK ||
        esp_flash_read(NULL, &two[1], choice->pos.offset + SECTOR, sizeof two[1]) != ESP_OK) {
        return table_app(t);
    }
    const int active = bootloader_common_get_active_otadata(two);
    const uint32_t slot = active < 0 ? 0 : (two[active].ota_seq - 1) % slots;
    for (int i = 0; i < t->n && active >= 0; i++) {
        if (t->row[i].type == PART_TYPE_APP && t->row[i].subtype == PART_SUBTYPE_OTA_FLAG + slot) {
            return &t->row[i];
        }
    }
    return table_app(t);
}

static bool desc_words(const uint8_t *start, app_file_t *out) {
    const esp_app_desc_t *d = (const esp_app_desc_t *)(start + DESC_AT);
    if (start[0] != ESP_IMAGE_HEADER_MAGIC || d->magic_word != ESP_APP_DESC_MAGIC_WORD) {
        return false;
    }
    snprintf(out->name, sizeof out->name, "%.31s", d->project_name);
    snprintf(out->version, sizeof out->version, "%.31s", d->version);
    memcpy(out->id, d->app_elf_sha256, sizeof out->id);
    return true;
}

static bool read_at(FILE *f, long at, void *to, size_t len) {
    return fseek(f, at, SEEK_SET) == 0 && fread(to, 1, len, f) == len;
}

static bool file_table(FILE *f, uint32_t *base, table_t *t) {
    static uint8_t raw[ESP_PARTITION_TABLE_MAX_LEN];
    for (int i = 0; i < 2; i++) {
        *base = i ? FIRST_AT : 0;
        if (read_at(f, (long)(TABLE_AT - *base), raw, sizeof raw) && raw[0] == 0xAA && raw[1] == 0x50 &&
            table_parse(raw, t)) {
            return true;
        }
    }
    return false;
}

bool app_file_read(const char *path, app_file_t *out) {
    static table_t t;
    memset(out, 0, sizeof *out);
    snprintf(out->path, sizeof out->path, "%s", path);
    const char *file = strrchr(path, '/') ? strrchr(path, '/') + 1 : path, *dot = strrchr(file, '.');
    snprintf(out->title, sizeof out->title, "%.*s", (int)(dot ? dot - file : (ptrdiff_t)strlen(file)), file);
    struct stat s;
    FILE *f = stat(path, &s) == 0 ? fopen(path, "rb") : NULL;
    if (!f) {
        return false;
    }
    out->size = (uint32_t)s.st_size;
    bool ok = file_table(f, &out->base, &t);
    if (ok) {
        uint8_t start[DESC_AT + sizeof(esp_app_desc_t)] __attribute__((aligned(4)));
        const esp_partition_info_t *app = table_app(&t);
        if (!app || app->pos.offset < out->base || !read_at(f, (long)(app->pos.offset - out->base), start, sizeof start) ||
            !desc_words(start, out)) {
            snprintf(out->why, sizeof out->why, "There is no application in it");
        } else if (((const esp_image_header_t *)start)->chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID) {
            snprintf(out->why, sizeof out->why, "It is made for another device");
        } else if (!table_fit(&t, &out->shortened)) {
            snprintf(out->why, sizeof out->why, "It needs %.1f MB; there is room for %.1f", table_end(&t) / 1048576.0,
                     ST_LOADER_MAP / 1048576.0);
        }
    }
    fclose(f);
    return ok;
}

/* The image at `at` of a file, as its build made it: its header, each segment after its own header, a checksum that ends
 * on 16 bytes, then the SHA-256 of all before it */
static bool image_whole(FILE *f, uint32_t at, uint32_t size) {
    uint8_t *buf = app_work(), want[SHA_LEN], is[SHA_LEN];
    esp_image_header_t h;
    if (!buf || !read_at(f, (long)at, &h, sizeof h) || h.magic != ESP_IMAGE_HEADER_MAGIC) {
        return false;
    }
    uint32_t len = sizeof h;
    for (int i = 0; i < h.segment_count; i++) {
        esp_image_segment_header_t s;
        if (!read_at(f, (long)(at + len), &s, sizeof s) || s.data_len > size - at - len) {
            return false;
        }
        len += sizeof s + s.data_len;
    }
    len = (len + 16) & ~15u;
    if (!h.hash_appended) {
        return at + len <= size;            /* its length is all it tells */
    }
    if (!read_at(f, (long)(at + len), want, sizeof want) || fseek(f, (long)at, SEEK_SET) != 0) {
        return false;
    }
    psa_hash_operation_t op = PSA_HASH_OPERATION_INIT;
    size_t got = 0;
    psa_crypto_init();
    psa_hash_setup(&op, PSA_ALG_SHA_256);
    for (uint32_t left = len; left;) {
        const size_t n = fread(buf, 1, left < BLOCK ? left : BLOCK, f);
        if (!n) {
            break;
        }
        psa_hash_update(&op, buf, n);
        left -= n;
    }
    return psa_hash_finish(&op, is, sizeof is, &got) == PSA_SUCCESS && memcmp(is, want, sizeof want) == 0;
}

static bool file_whole(FILE *f, const table_t *t, uint32_t base, uint32_t size) {
    const esp_partition_info_t *app = table_app(t);
    return app && app->pos.offset >= base && app->pos.offset - base < size && image_whole(f, app->pos.offset - base, size);
}

bool app_file_whole(const char *path) {
    static table_t t;
    uint32_t base;
    struct stat s;
    FILE *f = stat(path, &s) == 0 ? fopen(path, "rb") : NULL;
    if (!f) {
        return false;
    }
    setvbuf(f, NULL, _IONBF, 0);
    const bool ok = file_table(f, &base, &t) && file_whole(f, &t, base, (uint32_t)s.st_size);
    fclose(f);
    return ok;
}

bool app_flash_read(app_file_t *out) {
    static uint8_t raw[ESP_PARTITION_TABLE_MAX_LEN];
    static table_t t;
    uint8_t start[DESC_AT + sizeof(esp_app_desc_t)] __attribute__((aligned(4)));
    if (esp_flash_read(NULL, raw, TABLE_AT, sizeof raw) != ESP_OK || !table_parse(raw, &t)) {
        return false;
    }
    memset(out, 0, sizeof *out);
    const esp_partition_info_t *app = flash_app(&t);
    return app && esp_flash_read(NULL, start, app->pos.offset, sizeof start) == ESP_OK && desc_words(start, out);
}

static bool blank(const uint8_t *p, size_t len) {
    const uint32_t *w = (const uint32_t *)p;
    for (size_t i = 0; i < len / 4; i++) {
        if (w[i] != 0xFFFFFFFF) {
            return false;
        }
    }
    return true;
}

/* ---- an app's settings, kept on the card while another app is in the flash ---------------------------------------- */

#define SETTINGS_MAX (256 * 1024)

static const esp_partition_info_t *table_settings(const table_t *t) {
    for (int i = 0; i < t->n; i++) {
        const esp_partition_info_t *p = &t->row[i];
        if (p->type == PART_TYPE_DATA && p->subtype == PART_SUBTYPE_DATA_WIFI && p->pos.size <= SETTINGS_MAX) {
            return p;
        }
    }
    return NULL;
}

bool app_flash_settings(uint32_t *at, uint32_t *size) {
    static uint8_t raw[ESP_PARTITION_TABLE_MAX_LEN];
    static table_t t;
    if (esp_flash_read(NULL, raw, TABLE_AT, sizeof raw) != ESP_OK || !table_parse(raw, &t)) {
        return false;
    }
    const esp_partition_info_t *p = table_settings(&t);
    if (p) {
        *at = p->pos.offset;
        *size = p->pos.size;
    }
    return p != NULL;
}

static void settings_path(char out[160], const char *app) {
    snprintf(out, 160, "/sdcard/apps/settings/%.31s.nvs", app);
    for (char *c = strrchr(out, '/') + 1; *c; c++) {
        *c = strchr("\\/:*?\"<>|", *c) ? '-' : *c;
    }
}

bool app_settings_kept(const char *name) {
    char path[160];
    struct stat st;
    settings_path(path, name);
    return stat(path, &st) == 0;
}

/* The settings of the app in the flash, whole into its file (a new one, then in the old one's place); true also when
 * there are none to keep */
static bool settings_keep(uint8_t *buf) {
    static uint8_t raw[ESP_PARTITION_TABLE_MAX_LEN];
    static table_t t;
    char path[160], part[168];
    app_file_t app;
    if (!app_flash_read(&app) || esp_flash_read(NULL, raw, TABLE_AT, sizeof raw) != ESP_OK ||
        !table_parse(raw, &t)) {
        return true;
    }
    const esp_partition_info_t *p = table_settings(&t);
    if (!p) {
        return true;
    }
    settings_path(path, app.name);
    snprintf(part, sizeof part, "%s.part", path);
    mkdir("/sdcard/apps/settings", 0775);
    FILE *f = fopen(part, "wb");
    bool ok = f != NULL;
    for (uint32_t a = 0; ok && a < p->pos.size; a += SECTOR) {
        ok = esp_flash_read(NULL, buf, p->pos.offset + a, SECTOR) == ESP_OK && fwrite(buf, 1, SECTOR, f) == SECTOR;
    }
    ok = f && fclose(f) == 0 && ok;
    if (ok) {
        remove(path);
        ok = rename(part, path) == 0;
    }
    if (!ok) {
        remove(part);
    }
    ESP_LOGI(TAG, "%s's settings: %s", app.name, ok ? "kept" : "not kept");
    return ok;
}

/* An app's settings as they were kept, over those its file brought */
static esp_err_t settings_put(const table_t *t, const char *app, uint8_t *buf) {
    char path[160];
    struct stat st;
    const esp_partition_info_t *p = table_settings(t);
    settings_path(path, app);
    if (!p || stat(path, &st) != 0 || (uint32_t)st.st_size != p->pos.size) {
        return ESP_OK;
    }
    FILE *f = fopen(path, "rb");
    esp_err_t err = f ? esp_flash_erase_region(NULL, p->pos.offset, p->pos.size) : ESP_FAIL;
    for (uint32_t a = 0; err == ESP_OK && a < p->pos.size; a += SECTOR) {
        err = fread(buf, 1, SECTOR, f) == SECTOR ? esp_flash_write(NULL, buf, p->pos.offset + a, SECTOR) : ESP_FAIL;
    }
    if (f) {
        fclose(f);
    }
    ESP_LOGI(TAG, "%s's settings: %s", app, err == ESP_OK ? "put back" : "not put back");
    return err;
}

/* True when the flash holds these bytes already: a copy cut short goes on where it was, and wears nothing twice */
static bool same(uint32_t at, const uint8_t *want, uint32_t len, uint8_t *have) {
    for (uint32_t a = 0; a < len; a += SECTOR) {
        if (esp_flash_read(NULL, have, at + a, SECTOR) != ESP_OK || memcmp(have, want + a, SECTOR) != 0) {
            return false;
        }
    }
    return true;
}

static uint32_t since(int64_t *t) {
    const int64_t now = esp_timer_get_time();
    const uint32_t ms = (uint32_t)((now - *t) / 1000);
    *t = now;
    return ms;
}

/* What the file does not reach of the app's own areas starts as new: its settings and the choice of slot whole, the
 * start of a file area, so none is taken for the last app's */
static esp_err_t clear_rest(const table_t *t, uint32_t end) {
    esp_err_t err = ESP_OK;
    for (int i = 0; i < t->n && err == ESP_OK; i++) {
        const esp_partition_info_t *p = &t->row[i];
        if (p->type != PART_TYPE_DATA || p->pos.offset + p->pos.size <= end) {
            continue;
        }
        uint32_t from = p->pos.offset > end ? p->pos.offset : (end + SECTOR - 1) & ~(uint32_t)(SECTOR - 1);
        uint32_t len = p->pos.offset + p->pos.size - from;
        err = len ? esp_flash_erase_region(NULL, from, len < BLOCK ? len : BLOCK) : ESP_OK;
    }
    return err;
}

app_result_t app_copy(const app_file_t *app, void (*step)(const app_copy_t *at), int stop_at) {
    static table_t t;
    uint32_t base;
    bool shortened;
    uint8_t *buf = app_work(), *have = buf + BLOCK;
    FILE *f = fopen(app->path, "rb");
    app_result_t why = APP_DONE;
    if (!buf || !f || !file_table(f, &base, &t) || !table_fit(&t, &shortened)) {
        why = !buf ? APP_MEMORY : !f || ferror(f) ? APP_CARD : APP_FILE;
        goto end;
    }
    setvbuf(f, NULL, _IONBF, 0);
    if (!file_whole(f, &t, base, app->size)) {  /* known before it takes the place of one that starts */
        why = ferror(f) ? APP_CARD : APP_FILE;
        goto end;
    }
    uint32_t end = base + app->size;
    end = end < ST_LOADER_MAP ? end : ST_LOADER_MAP;
    app_copy_t at = {.total = end - TABLE_AT - SECTOR};
    if (!settings_keep(buf)) {
        why = APP_KEEP;
        goto end;
    }
    int64_t clock = esp_timer_get_time();
    if (esp_flash_erase_region(NULL, TABLE_AT, SECTOR) != ESP_OK) {
        why = APP_FLASH;
        goto end;
    }
    for (uint32_t a = TABLE_AT + SECTOR; a < end && !why;) {
        uint32_t len = BLOCK - a % BLOCK;   /* to the next block's start */
        len = a + len < end ? len : end - a;
        const uint32_t whole = (len + SECTOR - 1) & ~(uint32_t)(SECTOR - 1);
        memset(buf, 0xFF, BLOCK);
        since(&clock);
        const bool cut = stop_at >= 0 && (uint64_t)at.done * 100 >= (uint64_t)at.total * (uint32_t)stop_at;
        if (cut || !read_at(f, (long)(a - base), buf, len)) {
            why = APP_CARD;
            break;
        }
        at.read_ms += since(&clock);
        const bool there = same(a, buf, whole, have);
        if (!there && esp_flash_erase_region(NULL, a, whole) != ESP_OK) {
            why = APP_FLASH;
            break;
        }
        at.erase_ms += since(&clock);
        if (!there && !blank(buf, whole) && esp_flash_write(NULL, buf, a, whole) != ESP_OK) {
            why = APP_FLASH;
            break;
        }
        at.write_ms += since(&clock);
        a += len;
        at.done = a - TABLE_AT - SECTOR;
        step(&at);
    }
    if (!why && (clear_rest(&t, end) != ESP_OK || settings_put(&t, app->name, buf) != ESP_OK ||
                 esp_flash_write(NULL, t.row, TABLE_AT, sizeof t.row) != ESP_OK)) {
        why = APP_FLASH;
    }
    ESP_LOGI(TAG, "%s: %s %d, %lu bytes, read %lu ms, erased %lu ms, written %lu ms", app->path,
             why ? "stopped by" : "copied", why, (unsigned long)at.done, (unsigned long)at.read_ms, (unsigned long)at.erase_ms, (unsigned long)at.write_ms);
end:
    if (f) {
        fclose(f);
    }
    return why;
}

/* ---- the app in the flash, into a file ----------------------------------------------------------------------------- */

/* A stretch of the file: where in the flash it belongs, and where it is read from */
typedef struct {
    uint32_t at, len, from;
} stretch_t;

/* A data area that belongs in the file: not what the app keeps for itself (its settings, its choice of slot, a dump) */
static bool area_kept(const esp_partition_info_t *p) {
    return p->type == PART_TYPE_DATA && p->subtype != PART_SUBTYPE_DATA_WIFI && p->subtype != PART_SUBTYPE_DATA_OTA &&
           p->subtype != ESP_PARTITION_SUBTYPE_DATA_COREDUMP;
}

/* How much of an area is used: up to its last sector with anything in it */
static uint32_t area_used(const esp_partition_info_t *p, uint8_t *buf) {
    uint32_t used = p->pos.size & ~(uint32_t)(SECTOR - 1);
    while (used && esp_flash_read(NULL, buf, p->pos.offset + used - SECTOR, SECTOR) == ESP_OK && blank(buf, SECTOR)) {
        used -= SECTOR;
    }
    return used;
}

/* What a save cut short left, by a card taken out or the power gone: it could not be taken away then */
void app_parts_clear(void) {
    DIR *d = opendir("/sdcard/apps");
    char path[300];
    for (struct dirent *e; d && (e = readdir(d));) {
        const char *dot = strrchr(e->d_name, '.');
        if (dot && strcmp(dot, ".part") == 0) {
            snprintf(path, sizeof path, "/sdcard/apps/%s", e->d_name);
            remove(path);
        }
    }
    if (d) {
        closedir(d);
    }
}

app_result_t app_save(const char *path, void (*step)(const app_copy_t *at)) {
    static uint8_t raw[ESP_PARTITION_TABLE_MAX_LEN];
    static table_t t;
    static stretch_t parts[2 + ESP_PARTITION_TABLE_MAX_ENTRIES];
    esp_image_metadata_t image;
    char part[160];
    if (esp_flash_read(NULL, raw, TABLE_AT, sizeof raw) != ESP_OK || !table_parse(raw, &t)) {
        return APP_FLASH;
    }
    const esp_partition_info_t *runs = flash_app(&t), *first = table_app(&t);
    if (!runs || esp_image_get_metadata(&runs->pos, &image) != ESP_OK || image.image_len > first->pos.size) {
        return APP_FLASH;
    }
    uint8_t *buf = app_work();
    if (!buf) {
        return APP_MEMORY;
    }
    int n = 0;
    parts[n++] = (stretch_t){FIRST_AT, TABLE_AT + SECTOR - FIRST_AT, FIRST_AT};     /* the bootloader and the table */
    parts[n++] = (stretch_t){first->pos.offset, image.image_len, runs->pos.offset};
    for (int i = 0; i < t.n; i++) {
        const uint32_t used = area_kept(&t.row[i]) ? area_used(&t.row[i], buf) : 0;
        if (used) {
            parts[n++] = (stretch_t){t.row[i].pos.offset, used, t.row[i].pos.offset};
        }
    }
    uint32_t end = 0;
    for (int i = 0; i < n; i++) {
        end = parts[i].at + parts[i].len > end ? parts[i].at + parts[i].len : end;
    }
    app_parts_clear();
    snprintf(part, sizeof part, "%s.part", path);
    FILE *f = fopen(part, "wb");
    app_copy_t at = {.total = end - FIRST_AT};
    app_result_t why = f ? APP_DONE : APP_KEEP;
    const int64_t t0 = esp_timer_get_time();
    for (uint32_t a = FIRST_AT; a < end && !why;) {
        const uint32_t len = end - a < BLOCK ? end - a : BLOCK;
        memset(buf, 0xFF, len);
        for (int i = 0; i < n && !why; i++) {
            const uint32_t from = a > parts[i].at ? a : parts[i].at, stop = parts[i].at + parts[i].len;
            const uint32_t to = a + len < stop ? a + len : stop;
            if (from < to && esp_flash_read(NULL, buf + (from - a), parts[i].from + (from - parts[i].at), to - from) != ESP_OK) {
                why = APP_FLASH;
            }
        }
        why = !why && fwrite(buf, 1, len, f) != len ? APP_KEEP : why;
        a += len;
        at.done = a - FIRST_AT;
        step(&at);
    }
    if (f && fclose(f) != 0 && !why) {
        why = APP_KEEP;
    }
    if (!why && rename(part, path) != 0) {
        why = APP_KEEP;
    }
    if (why) {
        remove(part);
    }
    ESP_LOGI(TAG, "%s: %s %d, %lu bytes in %lld ms", path, why ? "not saved," : "saved", why, (unsigned long)at.done,
             (esp_timer_get_time() - t0) / 1000);
    return why;
}
