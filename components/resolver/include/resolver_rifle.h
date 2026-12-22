#ifndef RESOLVER_RIFLE_H_
#define RESOLVER_RIFLE_H_

// The care the resolver needs, the same on every device that uses it (ADR-023, ADR-035). It holds one rifle for every
// solve and serves one caller at a time: here one lock is taken for each call, and the rifle in use is kept, so a
// rifle only looked at, or one that does not decode, leaves it as it was. A device calls these and never resolver_set_rifle()
// or resolver_solve() itself. Any task.

#include "resolver.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief This rifle for every solve from now on, and its numbers. When it does not decode, the one before stays */
esp_err_t resolver_rifle_use(const uint8_t * record, size_t len, resolver_rifle_info_t * info);

/** @brief No rifle in use: resolver_holds() says ESP_ERR_INVALID_STATE */
void resolver_rifle_none(void);

/** @brief A rifle's numbers, the one in use left as it is */
esp_err_t resolver_rifle_look(const uint8_t * record, size_t len, resolver_rifle_info_t * info);

/** @brief Holds for one shot with the rifle in use: resolver_solve(), one caller at a time */
esp_err_t resolver_holds(const resolver_weather_t * weather, const resolver_shot_t * shot, resolver_holds_t * holds);

#ifdef __cplusplus
}
#endif

#endif  // RESOLVER_RIFLE_H_
