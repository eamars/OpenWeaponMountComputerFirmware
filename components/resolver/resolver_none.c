#include "resolver.h"

// The stand-in, in a build without the resolver (ADR-023): it says there is none, and the stage card is not shown


bool resolver_present(void) {
    return false;
}


esp_err_t resolver_set_rifle(const uint8_t * record, size_t len, resolver_rifle_info_t * info) {
    return ESP_ERR_NOT_SUPPORTED;
}


esp_err_t resolver_solve(const resolver_weather_t * weather, const resolver_shot_t * shot, resolver_holds_t * holds) {
    return ESP_ERR_NOT_SUPPORTED;
}
