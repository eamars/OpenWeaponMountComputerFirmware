#include "app_image.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_flash_partitions.h"
#include "esp_heap_caps.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_rom_md5.h"
#include "esp_timer.h"
#include "st_boot.h"

#define TAG "app"
#define TABLE_AT 0x8000                     /* where every app looks for its partition table */
#define FIRST_AT 0x2000                     /* the bootloader's place: a file may start with it */
#define BLOCK (64 * 1024)                   /* the flash erases this much at once */
#define SECTOR 0x1000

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

static bool desc_words(const uint8_t *start, char name[32], char version[32]) {
    const esp_app_desc_t *d = (const esp_app_desc_t *)(start + DESC_AT);
    if (start[0] != ESP_IMAGE_HEADER_MAGIC || d->magic_word != ESP_APP_DESC_MAGIC_WORD) {
        return false;
    }
    snprintf(name, 32, "%.31s", d->project_name);
    snprintf(version, 32, "%.31s", d->version);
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
            !desc_words(start, out->name, out->version)) {
            snprintf(out->why, sizeof out->why, "no app in it");
        } else if (!table_fit(&t, &out->shortened)) {
            snprintf(out->why, sizeof out->why, "it needs more than the flash has");
        }
    }
    fclose(f);
    return ok;
}

bool app_flash_read(char name[32], char version[32]) {
    static uint8_t raw[ESP_PARTITION_TABLE_MAX_LEN];
    static table_t t;
    uint8_t start[DESC_AT + sizeof(esp_app_desc_t)] __attribute__((aligned(4)));
    if (esp_flash_read(NULL, raw, TABLE_AT, sizeof raw) != ESP_OK || !table_parse(raw, &t)) {
        return false;
    }
    const esp_partition_info_t *app = table_app(&t);
    return app && esp_flash_read(NULL, start, app->pos.offset, sizeof start) == ESP_OK && desc_words(start, name, version);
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

/* The settings of the app in the flash, whole into its file (a new one, then in the old one's place); true also when
 * there are none to keep */
static bool settings_keep(uint8_t *buf) {
    static uint8_t raw[ESP_PARTITION_TABLE_MAX_LEN];
    static table_t t;
    char name[32], version[32], path[160], part[168];
    if (!app_flash_read(name, version) || esp_flash_read(NULL, raw, TABLE_AT, sizeof raw) != ESP_OK ||
        !table_parse(raw, &t)) {
        return true;
    }
    const esp_partition_info_t *p = table_settings(&t);
    if (!p) {
        return true;
    }
    settings_path(path, name);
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
    ESP_LOGI(TAG, "%s's settings: %s", name, ok ? "kept" : "not kept");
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
    uint8_t *buf = heap_caps_malloc(BLOCK + SECTOR, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL), *have = buf + BLOCK;
    FILE *f = fopen(app->path, "rb");
    app_result_t why = APP_DONE;
    if (!buf || !f || !file_table(f, &base, &t) || !table_fit(&t, &shortened)) {
        why = !buf ? APP_MEMORY : !f || ferror(f) ? APP_CARD : APP_FILE;
        goto end;
    }
    setvbuf(f, NULL, _IONBF, 0);
    uint32_t end = base + app->size;
    end = end < ST_LOADER_MAP ? end : ST_LOADER_MAP;
    app_copy_t at = {.total = end - TABLE_AT - SECTOR};
    if (!settings_keep(buf)) {
        why = APP_SETTINGS;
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
    heap_caps_free(buf);
    return why;
}
