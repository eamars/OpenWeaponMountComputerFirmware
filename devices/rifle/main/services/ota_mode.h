#ifndef OTA_MODE_H_
#define OTA_MODE_H_

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "lvgl.h"
#include "settings_ui.h"

typedef enum {
    OTA_IMPORTANCE_NORMAL = 0,
    OTA_IMPORTANCE_CRITICAL = 1
} ota_importance_e;

typedef enum {
    OTA_PACKAGE_TYPE_FIRMWARE = 0,
    OTA_PACKAGE_TYPE_DATA = 1,
    OTA_PACKAGE_TYPE_PARTITION_TABLE = 2,
    OTA_PACKAGE_TYPE_BOOTLOADER = 3,
} ota_package_type_e;


typedef struct {
    bool initialized;
    const char *host;       // where `path` is downloaded from when there is no `url`
    int manifest_version;
    char version[32];
    char path[128];
    char url[256];          // the image's address, when the manifest gives one; empty otherwise
    char note[1024];        // the release note, cut beyond this
    int port;
    bool ignore_version;
    ota_package_type_e type;
    ota_importance_e importance;
} ota_manifest_t;

#define OTA_MANIFEST_PORT 8080
#define OTA_HTTP_TIMEOUT 20 * 1000  // 20s
#define OTA_HTTP_HEADER_BUFFER_SIZE 2048    // GitHub's redirects carry addresses of about 900 bytes
#define OTA_MANIFEST_MAX_SIZE 4096

// The local host (scripts/ota_host.py) is asked first; the repository's latest published release next (ADR-015)
#define OTA_LOCAL_HOST "owmc_update.local"     // by host, path and port: the URL parser rejects its underscore
#define OTA_LOCAL_MANIFEST_PATH "/p1/manifest.json"
#define OTA_GITHUB_REPOSITORY "eamars/OpenWeaponMountComputerFirmware"
#define OTA_GITHUB_MANIFEST_URL "https://github.com/" OTA_GITHUB_REPOSITORY "/releases/latest/download/manifest.json"

#define OTA_POLLER_TASK_STACK 8192     // PSRAM. An HTTPS check uses about 4.6 KB
#define OTA_POLLER_TASK_PRIORITY 4

#define OTA_UPDATE_TASK_STACK 7168     // internal RAM. An HTTPS update uses about 4.7 KB
#define OTA_UPDATE_TASK_PRIORITY 7

// Where the update stands, as the screens show it
typedef enum {
    OTA_STATUS_WAITING = 0,     // for the network
    OTA_STATUS_CHECKING,        // asking the update sources
    OTA_STATUS_NONE,            // a source answered: nothing newer
    OTA_STATUS_NO_ANSWER,       // no source answered
    OTA_STATUS_OFFERED,         // a newer firmware found, not installed
    OTA_STATUS_INSTALLING,      // after Install: `step` says which part
    OTA_STATUS_INSTALLED,       // restart to run it
    OTA_STATUS_FAILED,          // the running firmware stays; `err` says why
} ota_status_state_e;

// What a Check for update found when it was asked (ADR-026): it asked the update's task, or why it could not
typedef enum {
    OTA_CHECK_NOT_ASKED = 0,
    OTA_CHECK_ASKED,
    OTA_CHECK_WIFI_OFF,
    OTA_CHECK_NOT_SET_UP,
} ota_check_e;

typedef struct {
    ota_status_state_e state;
    ota_check_e check;          // the last Check for update
    int64_t since_us;           // when the state began (esp_timer), for the seconds a check takes
    const char * step;          // while installing: connecting, preparing, downloading or checking; "" otherwise
    int read;                   // bytes of the firmware read
    int size;                   // its size; 0 until known, or when the server sent none
    esp_err_t err;              // the failure's code
} ota_status_t;


#ifdef __cplusplus
extern "C" {
#endif


void create_ota_mode_view(lv_obj_t * parent);
void create_ota_prompt_view(lv_obj_t * parent);
void enter_ota_mode(bool enable);
/** @brief True while the OTA tile is shown (an update may be downloading); any task */
bool ota_mode_is_active(void);
/** @brief Where the update stands, and the version offered ("" when none); any task */
void ota_mode_get_status(ota_status_t * status, char * version, size_t version_size);
const char * ota_status_state_name(ota_status_state_e state);
const char * ota_check_name(ota_check_e check);
/**
 * @brief Check for update, from its row or the remote control; any task. With Wi-Fi on and set up, it asks the update's
 * task to check now (it checks once Wi-Fi has joined); nothing is asked while an update is offered or under way
 */
ota_check_e ota_mode_check_now(void);

/**
 * @brief A check that no source answered, asked again by the firmware itself (ADR-029). Not the user's Check for
 * update: an offer it finds shows as one found at start does. Does nothing in any other state
 */
void ota_mode_check_again(void);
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