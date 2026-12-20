#ifndef OTA_UPDATE_H_
#define OTA_UPDATE_H_

// The update's engine, the same on every device (ADR-015, ADR-035): its sources, its manifest, its state, its two
// tasks. A device's screens follow it through ota_port.h.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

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
#define OTA_LOCAL_MANIFEST_FOLDER "/p1/"           // the device's manifest by name (ota_port_manifest_name())
#define OTA_GITHUB_REPOSITORY "eamars/OpenWeaponMountComputerFirmware"
#define OTA_GITHUB_RELEASE_URL "https://github.com/" OTA_GITHUB_REPOSITORY "/releases/latest/download/"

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


// The manifest found: written before the offer and not after it
extern ota_manifest_t ota_manifest;

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Starts the update's tasks: the check once Wi-Fi joins, and the install once asked. Once, at start-up */
void ota_update_start(void);

/** @brief The offer's Install: the update task downloads and installs the firmware offered; any task */
void ota_update_install(void);

/** @brief The manifest in ota_manifest offered: the device's screens told, then the state; any task */
void ota_update_offer(void);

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
#ifdef __cplusplus
}
#endif

#endif  // OTA_UPDATE_H_
