/* The skin the station wears, for the loader's pages. It is one of the station's settings, in the app's own area of the
 * flash: read there without writing, and kept in the loader's settings for when another app is in the station's place */
#include <string.h>

#include "app_image.h"
#include "esp_flash.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "loader.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "st_theme.h"

#define STATION "OWMCStation"                   /* its build's name, and where it keeps its settings */
#define STATION_SPACE "station"

static bool station_skin(char *skin, size_t len) {
    char name[32], version[32];
    esp_partition_t p = {.type = ESP_PARTITION_TYPE_DATA, .subtype = ESP_PARTITION_SUBTYPE_DATA_NVS, .erase_size = 0x1000,
                         .label = "app", .readonly = true};
    p.flash_chip = esp_flash_default_chip;
    if (!app_flash_read(name, version) || strcmp(name, STATION) != 0 || !app_flash_settings(&p.address, &p.size) ||
        nvs_flash_init_partition_ptr(&p) != ESP_OK) {
        return false;
    }
    nvs_handle_t h;
    bool ok = nvs_open_from_partition(p.label, STATION_SPACE, NVS_READONLY, &h) == ESP_OK;
    if (ok) {
        ok = nvs_get_str(h, "skin", skin, &len) == ESP_OK;
        nvs_close(h);
    }
    nvs_flash_deinit_partition(p.label);
    return ok;
}

void loader_look(void) {
    char skin[16] = "", kept[16] = "";
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        err = nvs_flash_erase() == ESP_OK ? nvs_flash_init() : err;
    }
    nvs_handle_t h;
    const bool own = err == ESP_OK && nvs_open("loader", NVS_READWRITE, &h) == ESP_OK;
    size_t len = sizeof kept;
    if (own && nvs_get_str(h, "skin", kept, &len) != ESP_OK) {
        kept[0] = 0;
    }
    if (!station_skin(skin, sizeof skin)) {
        memcpy(skin, kept, sizeof skin);
    } else if (own && strcmp(skin, kept) != 0) {
        nvs_set_str(h, "skin", skin);
        nvs_commit(h);
    }
    if (own) {
        nvs_close(h);
    }
    ESP_LOGI("loader", "skin: %s", skin[0] ? skin : "standard, none kept");
    st_theme_use(skin);
}
