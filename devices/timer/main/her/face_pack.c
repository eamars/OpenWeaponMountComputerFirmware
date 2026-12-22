#include "face_pack.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define TAG "FacePack"

/* Copied from XiaomanHID (main/common/face_pack.c, GPLv3, the owner's) for the timer's `claude` and `deepseek` partitions (ADR-036) */
#define FACE_PSRAM_LEFT (1024 * 1024)   /* PSRAM kept for the rest of the timer when her pack is copied in */
#define FACE_PACK_MAGIC "XFAC"
#define FACE_PACK_VERSION 4      // 4: her wardrobe (ADR-013); 3, without one, is read alike
#define FACE_PACK_NAME_LEN 32
#define FACE_PACK_MAX_IMAGES 1024

// FORMAT_RUNS: each row's runs of stored pixels (tools/face_bake/bake_board.py, encode_runs), after a table of where each
// row's runs start (h + 1 offsets from the image's start)
enum { FORMAT_RGB565 = 0, FORMAT_RGB565A8 = 1, FORMAT_TEXT = 2, FORMAT_RUNS = 3 };

typedef struct __attribute__((packed)) {
    char magic[4];
    uint32_t version;
    uint32_t count;
} pack_header_t;

// x and y signed, the format in 16 bits and the layer's depth beside it
typedef struct __attribute__((packed)) {
    char name[FACE_PACK_NAME_LEN];
    int16_t x, y;
    uint16_t w, h, format;
    int16_t depth;
    uint32_t offset, size;
} pack_entry3_t;

typedef struct {
    char name[FACE_PACK_NAME_LEN];
    face_image_t image;
    uint32_t offset;                // its place in the partition
    uint8_t *copy;                  // its copy in PSRAM, else NULL (not wanted, or all of her read from flash)
    int8_t group;                   // its layout's index in `groups`
    uint16_t wearers;               // a wardrobe image: face_pack_wear calls not yet let go by face_pack_unwear
} pack_image_t;

static pack_image_t *images = NULL;
static uint32_t image_count = 0;
static const esp_partition_t *face_part;
static SemaphoreHandle_t lock;          // what is in PSRAM: changed by tasks that may read flash, and the screen's (frees)
static const void *all_mapped;          // all of her read from flash (no room in PSRAM at start), else NULL

// The layouts her images are in ("face", "talk", "portrait"; "" for what no layout has: her texts), and whether each
// is wanted in PSRAM. Her texts always are
#define GROUPS_MAX 6
static struct {
    char name[12];
    bool wanted;
} groups[GROUPS_MAX];
static int group_count;

static esp_err_t sync(bool copy, size_t keep_free);

static int group_of(const char *name) {
    const char *slash = strchr(name, '/');
    const size_t len = slash ? (size_t) (slash - name) : 0;
    for (int g = 0; g < group_count; g++) {
        if (strlen(groups[g].name) == len && strncmp(groups[g].name, name, len) == 0) {
            return g;
        }
    }
    if (group_count == GROUPS_MAX || len >= sizeof groups[0].name) {
        return -1;
    }
    memcpy(groups[group_count].name, name, len);
    groups[group_count].name[len] = '\0';
    groups[group_count].wanted = true;
    return group_count++;
}


// A wardrobe image (ADR-013): "<layout>/body@<item>" or "<layout>/headwear@<item>"
static bool of_wardrobe(const char *name) {
    return strchr(name, '@') != NULL;
}


// A layer stored as runs: its table of where each row starts is whole and in order, so no row is read from outside
// the image (a pack comes over Wi-Fi, and a damaged one must show no face, not stop the unit at each start)
static bool runs_whole(const uint8_t *data, uint32_t size, uint32_t h) {
    const uint32_t *rows = (const uint32_t *) data;
    if (size < 4u * (h + 1u) || rows[0] != 4u * (h + 1u) || rows[h] != size) {
        return false;
    }
    for (uint32_t y = 0; y < h; y++) {
        if (rows[y] > rows[y + 1]) {
            return false;
        }
    }
    return true;
}


static int by_name(const void *a, const void *b) {
    return strcmp(((const pack_image_t *) a)->name, ((const pack_image_t *) b)->name);
}


bool face_pack_there(const char *partition) {
    const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, partition);
    char magic[4];
    return part != NULL && esp_partition_read(part, 0, magic, sizeof magic) == ESP_OK &&
           memcmp(magic, FACE_PACK_MAGIC, sizeof magic) == 0;
}


esp_err_t face_pack_init(const char *partition) {
    const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, partition);
    ESP_RETURN_ON_FALSE(part != NULL, ESP_ERR_NOT_FOUND, TAG, "no `face` partition");

    const void *map = NULL;
    esp_partition_mmap_handle_t handle;
    ESP_RETURN_ON_ERROR(esp_partition_mmap(part, 0, part->size, ESP_PARTITION_MMAP_DATA, &map, &handle), TAG, "mmap");

    const pack_header_t *head = map;
    if (memcmp(head->magic, FACE_PACK_MAGIC, 4) != 0 || head->count == 0 || head->count > FACE_PACK_MAX_IMAGES) {
        ESP_LOGE(TAG, "No face in the `face` partition (write one with idf.py flash or the remote control's /face)");
        esp_partition_munmap(handle);
        return ESP_ERR_INVALID_STATE;
    }
    if (head->version != FACE_PACK_VERSION && head->version != 3) {
        ESP_LOGE(TAG, "The face in the `face` partition is of version %" PRIu32 ", not %d: bake it again "
                 "(tools/face_bake/bake_board.py) and upload it", head->version, FACE_PACK_VERSION);
        esp_partition_munmap(handle);
        return ESP_ERR_INVALID_STATE;
    }

    images = heap_caps_calloc(head->count, sizeof(pack_image_t), MALLOC_CAP_SPIRAM);
    ESP_RETURN_ON_FALSE(images != NULL, ESP_ERR_NO_MEM, TAG, "table");

    uint32_t bytes = 0;
    for (uint32_t i = 0; i < head->count; i++) {
        const pack_entry3_t e = ((const pack_entry3_t *) (head + 1))[i];
        const uint64_t px = (uint64_t) e.w * e.h;
        const uint64_t need = e.format == FORMAT_RGB565A8 ? px * 3 : e.format == FORMAT_RGB565 ? px * 2 : e.size;
        const bool inside = (uint64_t) e.offset + e.size <= part->size && e.size == need && e.format <= FORMAT_RUNS;
        if (!inside || (e.format == FORMAT_RUNS &&
                        (e.offset % 4 != 0 || !runs_whole((const uint8_t *) map + e.offset, e.size, e.h)))) {
            ESP_LOGE(TAG, "Image %" PRIu32 " (%.*s) is damaged", i, FACE_PACK_NAME_LEN, e.name);
            continue;
        }
        pack_image_t *img = &images[image_count++];
        memcpy(img->name, e.name, FACE_PACK_NAME_LEN);
        img->name[FACE_PACK_NAME_LEN - 1] = '\0';
        img->image.x = e.x;
        img->image.y = e.y;
        img->image.depth = e.depth;
        img->image.runs = e.format == FORMAT_RUNS;
        img->image.dsc = (lv_image_dsc_t) {
            .header = {
                .magic = LV_IMAGE_HEADER_MAGIC,
                .cf = e.format == FORMAT_RGB565A8 ? LV_COLOR_FORMAT_RGB565A8 : e.format == FORMAT_RGB565 ?
                      LV_COLOR_FORMAT_RGB565 : LV_COLOR_FORMAT_RAW,
                .w = e.w,
                .h = e.h,
                .stride = (uint32_t) e.w * 2,
            },
            .data_size = e.size,
            .data = (const uint8_t *) map + e.offset,
        };
        img->offset = e.offset;
        img->group = (int8_t) group_of(img->name);
        img->image.dsc.data = NULL;
        if (img->group < 0) {
            ESP_LOGE(TAG, "Image %" PRIu32 " (%s): too many layouts", i, img->name);
            image_count--;
            continue;
        }
        if (!of_wardrobe(img->name)) {
            bytes += e.size;
        }
    }
    // By name: a layer is looked up some twenty times each time her face changes, among five hundred
    qsort(images, image_count, sizeof *images, by_name);
    face_part = part;
    lock = xSemaphoreCreateMutex();
    esp_partition_munmap(handle);

    // Her face is copied into PSRAM: while any flash is mapped, every write to flash (her storage, settings) switches
    // the cache off, PSRAM with it, and the screen stops for each erase (ADR-010). At start all of it, then only her
    // orientation's layouts once she is up (face_pack_keep_only). Read from flash only if it would not leave the rest
    // of the firmware its PSRAM (FACE_PSRAM_LEFT): without it nothing else starts
    const size_t free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    if (free_psram < bytes + FACE_PSRAM_LEFT || sync(true, FACE_PSRAM_LEFT) != ESP_OK) {
        for (uint32_t i = 0; i < image_count; i++) {
            heap_caps_free(images[i].copy);
            images[i].copy = NULL;
        }
        ESP_RETURN_ON_ERROR(esp_partition_mmap(part, 0, part->size, ESP_PARTITION_MMAP_DATA, &all_mapped, &handle), TAG,
                            "mmap");
        for (uint32_t i = 0; i < image_count; i++) {
            images[i].image.dsc.data = (const uint8_t *) all_mapped + images[i].offset;
        }
        ESP_LOGW(TAG, "Face: %" PRIu32 " images, %" PRIu32 " KB, read from flash (%u KB of PSRAM free, %u KB kept for the "
                 "rest): each flash erase stops the screen", image_count, bytes / 1024, (unsigned) (free_psram / 1024),
                 (unsigned) (FACE_PSRAM_LEFT / 1024));
        return ESP_OK;
    }
    ESP_LOGI(TAG, "Face: %" PRIu32 " images, %" PRIu32 " KB, in PSRAM", image_count, bytes / 1024);
    return ESP_OK;
}


const face_image_t *face_pack_find(const char *name) {
    uint32_t lo = 0, hi = image_count;      // sorted by name (face_pack_init)
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2;
        const int c = strcmp(images[mid].name, name);
        if (c == 0) {
            return images[mid].image.dsc.data != NULL ? &images[mid].image : NULL;
        }
        if (c < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return NULL;
}


// Whether an image is of this wardrobe item: its name ends in "@<item>"
static bool of_item(const char *name, const char *item) {
    const char *at = strchr(name, '@');
    return at != NULL && strcmp(at + 1, item) == 0;
}


static bool wanted(const pack_image_t *img) {
    return groups[img->group].wanted && (!of_wardrobe(img->name) || img->wearers > 0);
}

// Free the copies no longer wanted (no flash: any task); with `copy`, copy those wanted and missing (reads flash),
// unless PSRAM would keep less than keep_free. Lock held
static esp_err_t sync(bool copy, size_t keep_free) {
    uint32_t need = 0, lo = UINT32_MAX, hi = 0;
    for (uint32_t i = 0; i < image_count && all_mapped == NULL; i++) {
        pack_image_t *img = &images[i];
        if (img->copy != NULL && !wanted(img)) {
            img->image.dsc.data = NULL;
            heap_caps_free(img->copy);
            img->copy = NULL;
        } else if (img->copy == NULL && wanted(img)) {
            need += img->image.dsc.data_size;
            lo = img->offset < lo ? img->offset : lo;
            hi = img->offset + img->image.dsc.data_size > hi ? img->offset + img->image.dsc.data_size : hi;
        }
    }
    if (!copy || need == 0) {
        return ESP_OK;
    }
    if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < need + keep_free) {
        ESP_LOGW(TAG, "No room for %" PRIu32 " KB more of her: %u KB of PSRAM free, %u KB kept for the rest", need / 1024,
                 (unsigned) (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), (unsigned) (keep_free / 1024));
        return ESP_ERR_NO_MEM;
    }
    // Each image a block of its own: freeing a layout leaves no hole too large to fill, and copying one needs none.
    // Only what is copied is mapped, and only while it is
    const void *map = NULL;
    esp_partition_mmap_handle_t handle;
    ESP_RETURN_ON_ERROR(esp_partition_mmap(face_part, lo, hi - lo, ESP_PARTITION_MMAP_DATA, &map, &handle), TAG, "mmap");
    esp_err_t ret = ESP_OK;
    for (uint32_t i = 0; i < image_count && ret == ESP_OK; i++) {
        pack_image_t *img = &images[i];
        if (img->copy != NULL || !wanted(img)) {
            continue;
        }
        img->copy = heap_caps_malloc(img->image.dsc.data_size, MALLOC_CAP_SPIRAM);
        if (img->copy == NULL) {
            ret = ESP_ERR_NO_MEM;
            break;
        }
        memcpy(img->copy, (const uint8_t *) map + (img->offset - lo), img->image.dsc.data_size);
        img->image.dsc.data = img->copy;
    }
    esp_partition_munmap(handle);
    return ret;
}


esp_err_t face_pack_wear(const char *item, size_t keep_free) {
    xSemaphoreTake(lock, portMAX_DELAY);
    uint32_t found = 0;
    for (uint32_t i = 0; i < image_count; i++) {
        if (of_item(images[i].name, item)) {
            images[i].wearers++;
            found++;
        }
    }
    esp_err_t ret = found ? sync(true, keep_free) : ESP_ERR_NOT_FOUND;
    if (ret != ESP_OK && found) {
        for (uint32_t i = 0; i < image_count; i++) {
            if (of_item(images[i].name, item)) {
                images[i].wearers--;
            }
        }
        sync(false, 0);             // what was copied of it goes again
    }
    xSemaphoreGive(lock);
    return ret;
}


void face_pack_unwear(const char *item) {
    xSemaphoreTake(lock, portMAX_DELAY);
    for (uint32_t i = 0; i < image_count; i++) {
        if (of_item(images[i].name, item) && images[i].wearers > 0) {
            images[i].wearers--;
        }
    }
    sync(false, 0);
    xSemaphoreGive(lock);
}


// Whether a layout is one of `layouts`; her texts always are
static bool named(int g, const char *const *layouts, int n) {
    if (!groups[g].name[0]) {
        return true;
    }
    for (int i = 0; i < n; i++) {
        if (strcmp(groups[g].name, layouts[i]) == 0) {
            return true;
        }
    }
    return false;
}


esp_err_t face_pack_load(const char *const *layouts, int n, size_t keep_free) {
    if (lock == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    bool was[GROUPS_MAX];
    for (int g = 0; g < group_count; g++) {
        was[g] = groups[g].wanted;
        groups[g].wanted = was[g] || named(g, layouts, n);
    }
    const esp_err_t ret = sync(true, keep_free);
    if (ret != ESP_OK) {
        for (int g = 0; g < group_count; g++) {
            groups[g].wanted = was[g];
        }
        sync(false, 0);
    }
    xSemaphoreGive(lock);
    return ret;
}


void face_pack_keep_only(const char *const *layouts, int n) {
    if (lock == NULL) {
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int g = 0; g < group_count; g++) {
        groups[g].wanted = named(g, layouts, n);
    }
    sync(false, 0);
    xSemaphoreGive(lock);
}


const char *face_pack_text(const char *name) {
    // A few texts are asked for (her faces); each is copied once, with its end
    static struct {
        char name[32];
        char *text;
    } kept[4];
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; i++) {
        if (kept[i].text != NULL && strcmp(kept[i].name, name) == 0) {
            return kept[i].text;
        }
    }
    const face_image_t *t = face_pack_find(name);
    if (t == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; i++) {
        if (kept[i].text == NULL) {
            char *text = heap_caps_malloc(t->dsc.data_size + 1, MALLOC_CAP_SPIRAM);
            if (text == NULL) {
                return NULL;
            }
            memcpy(text, t->dsc.data, t->dsc.data_size);
            text[t->dsc.data_size] = '\0';
            snprintf(kept[i].name, sizeof kept[i].name, "%s", name);
            kept[i].text = text;
            return text;
        }
    }
    return NULL;
}
