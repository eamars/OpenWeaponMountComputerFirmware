#include "self.h"

#include <string.h>

#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_flash_partitions.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "psa/crypto.h"
#include "st_boot.h"

#define TAG "self"
#define BLOCK (64 * 1024)
#define SHA_LEN 32
#define TRIES 3

size_t self_room(void) {
    return ST_LOADER_APP_SIZE;
}

static const char *wrong(const uint8_t *image, size_t len) {
    const esp_image_header_t *h = (const esp_image_header_t *)image;
    const esp_app_desc_t *d = (const esp_app_desc_t *)(image + sizeof *h + sizeof(esp_image_segment_header_t));
    if (len > ST_LOADER_APP_SIZE) {
        return "it is larger than the loader's place";
    }
    if (len < BLOCK || h->magic != ESP_IMAGE_HEADER_MAGIC || d->magic_word != ESP_APP_DESC_MAGIC_WORD ||
        strncmp(d->project_name, esp_app_get_description()->project_name, sizeof d->project_name) != 0) {
        return "it is not the loader: that is devices/station/loader/build/owmc_loader.bin";
    }
    if (h->chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID || !h->hash_appended) {
        return "it is not a build for the Tab5";
    }
    uint8_t sha[SHA_LEN];
    size_t got = 0;
    if (psa_crypto_init() != PSA_SUCCESS ||
        psa_hash_compute(PSA_ALG_SHA_256, image, len - SHA_LEN, sha, sizeof sha, &got) != PSA_SUCCESS ||
        memcmp(sha, image + len - SHA_LEN, SHA_LEN) != 0) {
        return "it is not whole: its own SHA-256 is another";
    }
    return NULL;
}

static bool put(const uint8_t *image, size_t len) {
    for (size_t at = 0; at < len; at += BLOCK) {
        const size_t n = len - at < BLOCK ? len - at : BLOCK;
        if (esp_flash_erase_region(NULL, ST_LOADER_APP + at, BLOCK) != ESP_OK ||
            esp_flash_write(NULL, image + at, ST_LOADER_APP + at, n) != ESP_OK) {
            return false;
        }
    }
    const esp_partition_pos_t place = {.offset = ST_LOADER_APP, .size = ST_LOADER_APP_SIZE};
    esp_image_metadata_t is;
    return esp_image_verify(ESP_IMAGE_VERIFY, &place, &is) == ESP_OK && is.image_len == len;
}

const char *self_put(const uint8_t *image, size_t len, bool *written) {
    *written = false;
    const char *why = wrong(image, len);
    if (why) {
        return why;
    }
    *written = true;
    for (int i = 0; i < TRIES; i++) {
        if (put(image, len)) {
            ESP_LOGI(TAG, "another loader in place: %u bytes, try %d", (unsigned)len, i + 1);
            return NULL;
        }
        ESP_LOGE(TAG, "try %d: the flash did not take it", i + 1);
    }
    return "the flash did not take it, and the loader there is no longer whole: send it again before the Tab5 is switched "
           "off. If it goes off, its application still starts, and a cable brings the loader back";
}
