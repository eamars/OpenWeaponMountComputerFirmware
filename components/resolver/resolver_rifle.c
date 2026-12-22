#include "resolver_rifle.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static uint8_t in_use[RESOLVER_RECORD_SIZE];
static bool any_in_use = false;


static SemaphoreHandle_t lock(void) {
    static StaticSemaphore_t memory;
    static SemaphoreHandle_t mutex = NULL;
    static portMUX_TYPE making = portMUX_INITIALIZER_UNLOCKED;
    portENTER_CRITICAL(&making);
    if (mutex == NULL) {
        mutex = xSemaphoreCreateMutexStatic(&memory);   // the first caller may be any task: no order at the start
    }
    portEXIT_CRITICAL(&making);
    return mutex;
}


// The resolver holds another rifle than the one in use, or a part of one: the one in use put back. Lock held
static void put_back(void) {
    if (any_in_use) {
        resolver_rifle_info_t info;
        resolver_set_rifle(in_use, sizeof(in_use), &info);      // it decoded when it was taken
    }
}


esp_err_t resolver_rifle_use(const uint8_t * record, size_t len, resolver_rifle_info_t * info) {
    if (len != RESOLVER_RECORD_SIZE) {
        return ESP_ERR_INVALID_SIZE;
    }
    xSemaphoreTake(lock(), portMAX_DELAY);
    const esp_err_t ret = resolver_set_rifle(record, len, info);
    if (ret == ESP_OK) {
        memcpy(in_use, record, sizeof(in_use));
        any_in_use = true;
    }
    else {
        put_back();
    }
    xSemaphoreGive(lock());
    return ret;
}


void resolver_rifle_none(void) {
    xSemaphoreTake(lock(), portMAX_DELAY);
    any_in_use = false;
    xSemaphoreGive(lock());
}


esp_err_t resolver_rifle_look(const uint8_t * record, size_t len, resolver_rifle_info_t * info) {
    xSemaphoreTake(lock(), portMAX_DELAY);
    const esp_err_t ret = resolver_set_rifle(record, len, info);
    put_back();
    xSemaphoreGive(lock());
    return ret;
}


esp_err_t resolver_holds(const resolver_weather_t * weather, const resolver_shot_t * shot, resolver_holds_t * holds) {
    xSemaphoreTake(lock(), portMAX_DELAY);
    const esp_err_t ret = any_in_use ? resolver_solve(weather, shot, holds) : ESP_ERR_INVALID_STATE;
    xSemaphoreGive(lock());
    return ret;
}
