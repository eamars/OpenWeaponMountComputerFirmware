#include "wifi_known.h"

#include <stddef.h>
#include <string.h>

static size_t size_of(uint32_t n) {
    return offsetof(wifi_known_list_t, at) + n * sizeof(wifi_known_t);
}

bool wifi_known_load(nvs_handle_t h, wifi_known_list_t * out) {
    size_t size = sizeof(*out);
    if (nvs_get_blob(h, WIFI_KNOWN_KEY, out, &size) == ESP_OK && out->format == WIFI_KNOWN_FORMAT &&
        out->n <= WIFI_KNOWN_MAX && size == size_of(out->n)) {
        return true;
    }
    memset(out, 0, sizeof(*out));
    out->format = WIFI_KNOWN_FORMAT;
    return false;
}

esp_err_t wifi_known_save(nvs_handle_t h, const wifi_known_list_t * list) {
    esp_err_t ret = nvs_set_blob(h, WIFI_KNOWN_KEY, list, size_of(list->n));
    return ret == ESP_OK ? nvs_commit(h) : ret;
}
