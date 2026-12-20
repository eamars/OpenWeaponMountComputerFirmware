#ifndef OTA_MODE_H_
#define OTA_MODE_H_

#include <stdbool.h>

#include "lvgl.h"
#include "settings_ui.h"

#include "ota_update.h"

#ifdef __cplusplus
extern "C" {
#endif


void create_ota_mode_view(lv_obj_t * parent);
void create_ota_prompt_view(lv_obj_t * parent);
void enter_ota_mode(bool enable);
/** @brief True while the OTA tile is shown (an update may be downloading); any task */
bool ota_mode_is_active(void);
/** @brief Version and update's Check for update row: where the check stands; a tap checks, or opens the offer */
void ota_mode_add_check_row(settings_page_t * page);
/** @brief An "Update available" row, hidden until a newer firmware is found (ADR-008): Settings, Version and update */
lv_obj_t * create_settings_update_row(settings_page_t * page);

// Test hooks for the remote control (ADR-008): the offer and the OTA tile with mock data, without a server.
// LVGL lock held. The mock's server does not exist, so installing it fails
void ota_mode_test_mock(bool critical);
void ota_mode_test_offer(bool show);
void ota_mode_test_offer_end(void);
bool ota_mode_test_view(const char * state);    // connecting | downloading | done | failed


#ifdef __cplusplus
}
#endif

#endif  // OTA_MODE_H_