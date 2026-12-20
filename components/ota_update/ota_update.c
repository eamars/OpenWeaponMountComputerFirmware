// The update's engine (ADR-015, ADR-026, ADR-029), the same on every device (ADR-035): after Wi-Fi joins, and each
// time a check is asked, it reads the update sources' manifests in order (the local host, then the repository's
// latest published release), and installs the firmware offered once Install is asked. The device's screens follow it
// through ota_port.h; its state is read with ota_mode_get_status() from any task.
#include "ota_update.h"

#include <stdio.h>
#include <string.h>

#include "common.h"
#include "firmware_check.h"
#include "ota_port.h"
#include "wifi.h"

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_ota_ops.h"
#include "json_parser.h"
#include "esp_system.h"
#include "esp_partition.h"
#include "esp_timer.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#if CONFIG_SPIRAM
#define HEAPS_CAPS_ALLOC_DEFAULT_FLAGS MALLOC_CAP_SPIRAM
#else
#define HEAPS_CAPS_ALLOC_DEFAULT_FLAGS MALLOC_CAP_DEFAULT
#endif


#define TAG "OTAMode"

#define OTA_WIFI_WAIT_MS (60 * 60 * 1000)   // waiting for Wi-Fi: one look an hour, so the wait wakes nothing
#define OTA_READ_BUFFER_SIZE 4096
#define OTA_PROGRESS_PERIOD_MS 250

typedef enum {
    OTA_EVENT_MANIFEST_READY = (1 << 0),
    OTA_EVENT_OTA_COMPLETE = (1 << 1),
    OTA_EVENT_USER_CONFIRMED = (1 << 2),
    OTA_EVENT_IS_POWERED_BY_USB = (1 << 3),
} ota_event_e;
static EventGroupHandle_t ota_event_group = NULL;

static TaskHandle_t ota_poller_task_handle;
static TaskHandle_t ota_update_task_handle;

EXT_RAM_BSS_ATTR ota_manifest_t ota_manifest;

// Where the update stands, for the remote control: written by the OTA tasks (and the offer), read by any task
static portMUX_TYPE status_lock = portMUX_INITIALIZER_UNLOCKED;
static ota_status_t status = {.state = OTA_STATUS_WAITING, .step = ""};


static void status_set(ota_status_state_e state, const char * step) {
    int64_t now_us = esp_timer_get_time();
    taskENTER_CRITICAL(&status_lock);
    if (status.state != state) {
        status.since_us = now_us;
    }
    status.state = state;
    status.step = step;
    taskEXIT_CRITICAL(&status_lock);
}


static void status_progress(int read, int size) {
    taskENTER_CRITICAL(&status_lock);
    status.read = read;
    status.size = size;
    taskEXIT_CRITICAL(&status_lock);
}


static void status_result(bool ok, esp_err_t err) {
    taskENTER_CRITICAL(&status_lock);
    status.state = ok ? OTA_STATUS_INSTALLED : OTA_STATUS_FAILED;
    status.step = "";
    status.err = err;
    taskEXIT_CRITICAL(&status_lock);
}


void ota_mode_get_status(ota_status_t * out, char * version, size_t version_size) {
    taskENTER_CRITICAL(&status_lock);
    *out = status;
    taskEXIT_CRITICAL(&status_lock);
    // The manifest is written before the offer and not after it
    const bool offered = out->state >= OTA_STATUS_OFFERED;
    snprintf(version, version_size, "%s", offered ? ota_manifest.version : "");
}


const char * ota_status_state_name(ota_status_state_e state) {
    static const char * const names[] = {"waiting", "checking", "none", "no_answer", "offered", "installing",
                                         "installed", "failed"};
    return (unsigned) state < sizeof(names) / sizeof(names[0]) ? names[state] : "?";
}


const char * ota_check_name(ota_check_e check) {
    static const char * const names[] = {"-", "asked", "wifi_off", "not_set_up"};
    return (unsigned) check < sizeof(names) / sizeof(names[0]) ? names[check] : "?";
}


// The manifest at `url`, or at `host`, `path` and `port`. Without a `url` of its own, a manifest's image is
// downloaded from `host`; a source with no `host` needs manifests with a `url`
typedef struct {
    const char * url;
    const char * host;
    const char * path;
    int port;
} ota_source_t;

// In order: the first manifest read decides. The device's manifest by name (ota_port_manifest_name()), so no device
// is offered another's firmware
static char local_manifest_path[64];
static char github_manifest_url[160];
static ota_source_t ota_sources[] = {
    {.host = OTA_LOCAL_HOST, .path = local_manifest_path, .port = OTA_MANIFEST_PORT},
    {.url = github_manifest_url},
};

typedef struct {
    char * data;
    int length;
    bool overflow;
} ota_manifest_body_t;


static inline esp_err_t create_ota_event_group() {
    // If not created, then create the event group. This function may be called before the `wifi_init()`. 
    if (ota_event_group == NULL) {
        ota_event_group = xEventGroupCreate();
        if (ota_event_group == NULL) {
            ESP_LOGE(TAG, "Failed to create ota_event_group");
            return ESP_FAIL;
        }
    }
    return ESP_OK;
}

static esp_err_t http_client_event_handler(esp_http_client_event_t *evt)
{
    switch (evt->event_id) {
    case HTTP_EVENT_ERROR:
        ESP_LOGD(TAG, "HTTP_EVENT_ERROR");
        break;
    case HTTP_EVENT_ON_CONNECTED:
        ESP_LOGD(TAG, "HTTP_EVENT_ON_CONNECTED");
        break;
    case HTTP_EVENT_HEADER_SENT:
        ESP_LOGD(TAG, "HTTP_EVENT_HEADER_SENT");
        break;
    case HTTP_EVENT_ON_HEADER:
        ESP_LOGD(TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key, evt->header_value);
        break;
    case HTTP_EVENT_ON_DATA:
        ESP_LOGD(TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
        break;
    case HTTP_EVENT_ON_FINISH:
        ESP_LOGD(TAG, "HTTP_EVENT_ON_FINISH");
        break;
    case HTTP_EVENT_DISCONNECTED:
        ESP_LOGD(TAG, "HTTP_EVENT_DISCONNECTED");
        break;
    case HTTP_EVENT_REDIRECT:
        ESP_LOGD(TAG, "HTTP_EVENT_REDIRECT");
        break;
    case HTTP_EVENT_ON_STATUS_CODE:
    case HTTP_EVENT_ON_HEADERS_COMPLETE:
        // Added in ESP-IDF v6; not used here
        break;
    }
    return ESP_OK;
}

static void ota_event_handler(void* arg, esp_event_base_t event_base,
                          int32_t event_id, void* event_data)
{
    if (event_base == ESP_HTTPS_OTA_EVENT) {
        switch (event_id) {
            case ESP_HTTPS_OTA_START:
                ESP_LOGI(TAG, "OTA started");
                break;
            case ESP_HTTPS_OTA_CONNECTED:
                ESP_LOGI(TAG, "Connected to server");
                break;
            case ESP_HTTPS_OTA_GET_IMG_DESC:
                ESP_LOGI(TAG, "Reading Image Description");
                break;
            case ESP_HTTPS_OTA_VERIFY_CHIP_ID:
                ESP_LOGI(TAG, "Verifying chip id of new image: %d", *(esp_chip_id_t *)event_data);
                break;
            case ESP_HTTPS_OTA_VERIFY_CHIP_REVISION:
                ESP_LOGI(TAG, "Verifying chip revision of new image: %d", *(esp_chip_id_t *)event_data);
                break;
            case ESP_HTTPS_OTA_DECRYPT_CB:
                ESP_LOGI(TAG, "Callback to decrypt function");
                break;
            case ESP_HTTPS_OTA_WRITE_FLASH:
                ESP_LOGD(TAG, "Writing to flash: %d written", *(int *)event_data);
                break;
            case ESP_HTTPS_OTA_UPDATE_BOOT_PARTITION:
                ESP_LOGI(TAG, "Boot partition updated. Next Partition: %d", *(esp_partition_subtype_t *)event_data);
                break;
            case ESP_HTTPS_OTA_FINISH:
                ESP_LOGI(TAG, "OTA finish");
                break;
            case ESP_HTTPS_OTA_ABORT:
                ESP_LOGI(TAG, "OTA abort");
                break;
        }
    }
}

static esp_err_t http_client_init_cb(esp_http_client_handle_t http_client) {
    return ESP_OK;
}


// The final response's body only: a redirect's is skipped
static esp_err_t manifest_event_handler(esp_http_client_event_t *evt) {
    if (evt->event_id != HTTP_EVENT_ON_DATA || esp_http_client_get_status_code(evt->client) != 200) {
        return ESP_OK;
    }
    ota_manifest_body_t * body = evt->user_data;
    if (body->length + evt->data_len > OTA_MANIFEST_MAX_SIZE) {
        body->overflow = true;
        return ESP_OK;
    }
    memcpy(&body->data[body->length], evt->data, evt->data_len);
    body->length += evt->data_len;
    return ESP_OK;
}

// One code point as UTF-8, or its plain-text stand-in: the panel's fonts have ASCII, the degree sign and the
// bullet, so typographic quotes, dashes and the ellipsis would show as boxes
static size_t put_code_point(char * out, uint32_t cp) {
    switch (cp) {
    case 0x2018: case 0x2019: out[0] = '\''; return 1;
    case 0x201C: case 0x201D: out[0] = '"'; return 1;
    case 0x2013: case 0x2014: out[0] = '-'; return 1;
    case 0x2026: memcpy(out, "...", 3); return 3;
    default: break;
    }
    if (cp < 0x80) {
        out[0] = (char) cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char) (0xC0 | (cp >> 6));
        out[1] = (char) (0x80 | (cp & 0x3F));
        return 2;
    }
    out[0] = (char) (0xE0 | (cp >> 12));
    out[1] = (char) (0x80 | ((cp >> 6) & 0x3F));
    out[2] = (char) (0x80 | (cp & 0x3F));
    return 3;
}


// The decoded note (the parser decodes the escapes) fitted to the panel's fonts, in place: a tab becomes a space,
// a carriage return, backspace or form feed is dropped, a character beyond U+FFFF (an emoji) has no glyph and becomes
// one '?', and the rest goes through put_code_point. The result is never longer than the text
static void note_fit_font(char * s) {
    char * out = s;
    for (const unsigned char * in = (const unsigned char *) s; *in != '\0';) {
        uint32_t cp = *in;
        int extra = 0;
        bool broken = cp >= 0x80 && cp < 0xC0;     // a continuation byte with no lead (the parser rejects these)
        if (cp >= 0xF0) {
            cp &= 0x07;
            extra = 3;
        }
        else if (cp >= 0xE0) {
            cp &= 0x0F;
            extra = 2;
        }
        else if (cp >= 0xC0) {
            cp &= 0x1F;
            extra = 1;
        }
        in++;
        for (; extra > 0 && (*in & 0xC0) == 0x80; extra--) {
            cp = (cp << 6) | (*in++ & 0x3F);
        }
        if (broken || extra > 0) {
            *out++ = '?';
        }
        else if (cp == '\t') {
            *out++ = ' ';
        }
        else if (cp == '\r' || cp == '\b' || cp == '\f') {
            continue;
        }
        else {
            out += put_code_point(out, cp > 0xFFFF ? '?' : cp);
        }
    }
    *out = '\0';
}


// The release note, as long as the manifest has it, up to the buffer and cut with "..." beyond (inside no
// character); a long note used to reject the whole manifest, so no update was offered
static esp_err_t read_note(jparse_ctx_t * jctx, char * note, size_t size) {
    int len = 0;
    if (json_obj_get_strlen(jctx, "note", &len) != OS_SUCCESS) {
        return ESP_FAIL;
    }
    char * text = heap_caps_malloc(len + 1, HEAPS_CAPS_ALLOC_DEFAULT_FLAGS);
    if (text == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (json_obj_get_string(jctx, "note", text, len + 1) != OS_SUCCESS) {
        heap_caps_free(text);
        return ESP_FAIL;
    }
    note_fit_font(text);
    size_t used = strlen(text);
    if (used < size) {
        memcpy(note, text, used + 1);
    }
    else {
        size_t keep = size - 4;
        while (keep > 0 && ((unsigned char) text[keep] & 0xC0) == 0x80) {
            keep--;     // not inside a character's bytes
        }
        memcpy(note, text, keep);
        memcpy(&note[keep], "...", 4);
        ESP_LOGW(TAG, "The note has %u bytes; shown up to %u", (unsigned) used, (unsigned) keep);
    }
    heap_caps_free(text);
    return ESP_OK;
}


static esp_err_t fetch_manifest_from_source(const ota_source_t * source) {
    esp_err_t ret;
    char * manifest_json_raw = NULL;
    jparse_ctx_t jctx;
    bool parsing = false;       // the parser's tokens are freed at the end (they were left allocated)
    ota_manifest_body_t body = {0};

    ESP_LOGI(TAG, "Fetching manifest from %s", source->url ? source->url : source->host);

    manifest_json_raw = heap_caps_calloc(1, OTA_MANIFEST_MAX_SIZE + 1, HEAPS_CAPS_ALLOC_DEFAULT_FLAGS);
    if (!manifest_json_raw) {
        return ESP_ERR_NO_MEM;
    }
    body.data = manifest_json_raw;

    esp_http_client_config_t http_config = {
        .url = source->url,
        .host = source->host,
        .path = source->path,
        .port = source->port,
        .event_handler = manifest_event_handler,
        .user_data = &body,
        .timeout_ms = OTA_HTTP_TIMEOUT,  // longer timeout for slow response servers
        .buffer_size = OTA_HTTP_HEADER_BUFFER_SIZE,
        .buffer_size_tx = OTA_HTTP_HEADER_BUFFER_SIZE,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    esp_http_client_handle_t client_handle = esp_http_client_init(&http_config);
    if (client_handle == NULL) {
        heap_caps_free(manifest_json_raw);
        return ESP_FAIL;
    }

    // GET, following redirects
    ret = esp_http_client_perform(client_handle);
    ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to fetch the manifest");

    int status = esp_http_client_get_status_code(client_handle);
    if (status != 200 || body.overflow || body.length == 0) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "No manifest: HTTP %d, %d bytes%s", status, body.length,
                          body.overflow ? ", too long" : "");
    }
    int byte_read = body.length;
    ESP_LOGI(TAG, "Read %d bytes: %s", byte_read, manifest_json_raw);

    // Decode by json parser
    /* Example JSON file: 
        {
            "version": "1.2.3",
            "path": "/1.2.3/firmware.bin"
        }
    */
    if (json_parse_start(&jctx, manifest_json_raw, byte_read) != OS_SUCCESS) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to decode json string: %s", manifest_json_raw);
    }
    parsing = true;

    // Read manifest_version
    if (json_obj_get_int(&jctx, "manifest_version", &ota_manifest.manifest_version)) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract manifest_version: %s", manifest_json_raw);
    }
    else {
        ESP_LOGI(TAG, "manifest_version: %d", ota_manifest.manifest_version);
    }

    // Read fw_version
    if (json_obj_get_string(&jctx, "version", ota_manifest.version, sizeof(ota_manifest.version)) != OS_SUCCESS) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract version: %s", manifest_json_raw);
    }
    else {
        ESP_LOGI(TAG, "version: %s", ota_manifest.version);
    }

    // Read fw_path
    if (json_obj_get_string(&jctx, "path", ota_manifest.path, sizeof(ota_manifest.path)) != OS_SUCCESS) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract path: %s", manifest_json_raw);
    }
    else {
        ESP_LOGI(TAG, "path: %s", ota_manifest.path);
    }

    // Read the release note
    ret = read_note(&jctx, ota_manifest.note, sizeof(ota_manifest.note));
    ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract note: %s", manifest_json_raw);
    ESP_LOGI(TAG, "note: %s", ota_manifest.note);

    // The image's own address, when the manifest gives one
    int url_length = 0;
    ota_manifest.url[0] = '\0';
    if (json_obj_get_strlen(&jctx, "url", &url_length) == OS_SUCCESS &&
        (url_length >= (int) sizeof(ota_manifest.url) ||
         json_obj_get_string(&jctx, "url", ota_manifest.url, sizeof(ota_manifest.url)) != OS_SUCCESS)) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract url: %s", manifest_json_raw);
    }
    if (ota_manifest.url[0] == '\0' && source->host == NULL) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "This source's manifest needs a url: %s", manifest_json_raw);
    }
    ESP_LOGI(TAG, "url: %s", ota_manifest.url[0] ? ota_manifest.url : "(none)");

    // Read port number
    if (json_obj_get_int(&jctx, "port", &ota_manifest.port)) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract port: %s", manifest_json_raw);
    }
    else {
        ESP_LOGI(TAG, "port: %d", ota_manifest.port);
    }

    // Read ignore version flag
    if (json_obj_get_bool(&jctx, "ignore_version", &ota_manifest.ignore_version)) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract ignore_version: %s", manifest_json_raw);
    }
    else {
        ESP_LOGI(TAG, "ignore_version: %d", ota_manifest.ignore_version);
    }

    // Read type
    if (json_obj_get_int(&jctx, "type", (int *) &ota_manifest.type)) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract type: %s", manifest_json_raw);
    }
    else {
        ESP_LOGI(TAG, "type: %d", ota_manifest.type);
    }

    // Read importance
    if (json_obj_get_int(&jctx, "importance", (int *) &ota_manifest.importance)) {
        ret = ESP_FAIL;
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to extract importance: %s", manifest_json_raw);
    }
    else {
        ESP_LOGI(TAG, "importance: %d", ota_manifest.importance);
    }

    // Copy other attributes
    ota_manifest.host = source->host;
    ota_manifest.initialized = true;

    // if ignore_version is false then we can compare the version, populate update only if the OTA server has newer version
    if (!ota_manifest.ignore_version) {
        // The version that did not start here is not offered again (ADR-029): one tap would install it once more
        if (firmware_check_is_failed_version(ota_manifest.version)) {
            ESP_LOGW(TAG, "%s did not start on this unit: not offered", ota_manifest.version);
            ret = ESP_OK;
            goto finally;
        }
        // Check the current version
        const esp_app_desc_t * app_desc = esp_app_get_description();
        ESP_LOGI(TAG, "Running version: %s", app_desc->version);

        // A version that cannot be read is never offered
        version_t self_version;
        ret = parse_git_describe_version(app_desc->version, &self_version);
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Cannot read the running version %s", app_desc->version);

        // Read the target version
        version_t other_version;
        ret = parse_git_describe_version(ota_manifest.version, &other_version);
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Cannot read the manifest version %s", ota_manifest.version);

        // Compare
        if (compare_version(&self_version, &other_version) >= 0) {
            ESP_LOGI(TAG, "Running version %s is the same as or newer than the manifest's %s: not offered", app_desc->version, ota_manifest.version);
            // don't update
            ret = ESP_OK;
            goto finally;
        }
    }


    // The device's screens show it however busy they are: the offer is never lost
    ota_update_offer();

    // We're done here
    // The rest will be handled within the OTA mode

    ret = ESP_OK;

finally:
    if (parsing) {
        json_parse_end(&jctx);
    }
    esp_http_client_cleanup(client_handle);

    if (manifest_json_raw) {
        heap_caps_free(manifest_json_raw);
    }

    return ret;
}

// The update's own checks: once when Wi-Fi joins at start, then each time Check for update asks (a notification).
// It stays for the unit's life, waiting on the notification between checks
static void ota_poller_task(void *p) {
    // Create OTA event group
    ESP_ERROR_CHECK(create_ota_event_group());

    // Uninitialize the OTA manifest
    memset(&ota_manifest, 0x0, sizeof(ota_manifest));
    ota_manifest.initialized = false;

    while (true) {
        // Wait for wifi to be connected
        while (wifi_wait_for_sta_connected(OTA_WIFI_WAIT_MS) != ESP_OK) {
        }
        xEventGroupSetBits(ota_event_group, OTA_EVENT_MANIFEST_READY);   // the update task may go on
        ESP_LOGI(TAG, "Network connected, will poll OTA source");

        // Nothing is checked once an update is offered or under way: the offer stands
        taskENTER_CRITICAL(&status_lock);
        bool check = status.state < OTA_STATUS_OFFERED;
        taskEXIT_CRITICAL(&status_lock);
        if (check) {
            status_set(OTA_STATUS_CHECKING, "");
            bool answered = false;      // a source's manifest was read
            for (size_t idx = 0; idx < sizeof(ota_sources) / sizeof(ota_sources[0]); idx += 1) {
                if (fetch_manifest_from_source(&ota_sources[idx]) == ESP_OK) {
                    answered = true;
                    break;
                }
            }
            taskENTER_CRITICAL(&status_lock);
            if (status.state == OTA_STATUS_CHECKING) {
                status.state = answered ? OTA_STATUS_NONE : OTA_STATUS_NO_ANSWER;   // nothing newer was offered
            }
            taskEXIT_CRITICAL(&status_lock);
            ESP_LOGI(TAG, "Check done: %s", answered ? "a source answered" : "no source answered");
        }
        ESP_LOGI(TAG, "ota_poller stack: %u of %u bytes never used", (unsigned) uxTaskGetStackHighWaterMark(NULL),
                 (unsigned) OTA_POLLER_TASK_STACK);

        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);    // the next Check for update
    }
}


ota_check_e ota_mode_check_now(void) {
    ota_check_e check = OTA_CHECK_ASKED;
    if (!wifi_user_config.wifi_enable) {
        check = OTA_CHECK_WIFI_OFF;
    }
    else if (!wifi_is_provisioned()) {
        check = OTA_CHECK_NOT_SET_UP;
    }
    if (check == OTA_CHECK_ASKED && wifi_is_expired()) {
        wifi_request_enable(true);      // the radio stopped when its time ran out: a new window, for the check
    }
    bool connected = wifi_is_sta_connected();
    int64_t now_us = esp_timer_get_time();

    // The row answers at once: Checking (or Waiting for Wi-Fi) from the tap, before the task wakes
    taskENTER_CRITICAL(&status_lock);
    status.check = check;
    bool ask = check == OTA_CHECK_ASKED && status.state < OTA_STATUS_OFFERED;
    if (ask) {
        status.state = connected ? OTA_STATUS_CHECKING : OTA_STATUS_WAITING;
        status.since_us = now_us;
    }
    taskEXIT_CRITICAL(&status_lock);

    ESP_LOGI(TAG, "Check for update: %s", ota_check_name(check));
    if (ask && ota_poller_task_handle != NULL) {
        xTaskNotifyGive(ota_poller_task_handle);
    }
    return check;
}


void ota_mode_check_again(void) {
    int64_t now_us = esp_timer_get_time();
    taskENTER_CRITICAL(&status_lock);
    bool ask = status.state == OTA_STATUS_NO_ANSWER;
    if (ask) {
        status.state = OTA_STATUS_CHECKING;
        status.since_us = now_us;
    }
    taskEXIT_CRITICAL(&status_lock);
    if (ask && ota_poller_task_handle != NULL) {
        xTaskNotifyGive(ota_poller_task_handle);
    }
}


// The end, either way: the state, then the device's screens
static void show_result(bool ok, const char * reason, esp_err_t err) {
    status_result(ok, err);
    ota_port_result(ok, reason, err);
}

static void ota_update_task(void *p) {
    // Create OTA event group
    ESP_ERROR_CHECK(create_ota_event_group());

    // Wait for manifest to be downloaded
    xEventGroupWaitBits(ota_event_group, OTA_EVENT_MANIFEST_READY | OTA_EVENT_USER_CONFIRMED, pdFALSE, pdTRUE, portMAX_DELAY);

    // -------------------------------------
    esp_err_t ret;

    // Register event. This runs once the user confirmed the update, so a failure is shown, not a reboot (ADR-005 C1)
    ret = esp_event_handler_register(ESP_HTTPS_OTA_EVENT, ESP_EVENT_ANY_ID, ota_event_handler, NULL);
    if (ret != ESP_OK) {
        show_result(false, "The update could not start.", ret);
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "esp_event_handler_register failed");
    }

    esp_http_client_config_t http_config = {
        .event_handler = http_client_event_handler,
        .keep_alive_enable = true,
        .timeout_ms = OTA_HTTP_TIMEOUT,
        .buffer_size = OTA_READ_BUFFER_SIZE,    // each read of the image; the default 512 B made it 28 KB/s
        .buffer_size_tx = OTA_HTTP_HEADER_BUFFER_SIZE,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    if (ota_manifest.url[0] != '\0') {
        http_config.url = ota_manifest.url;
    }
    else {
        http_config.host = ota_manifest.host;
        http_config.path = ota_manifest.path;
        http_config.port = ota_manifest.port;
    }

    // Determine the target partition
    const esp_partition_t *ota_partition = esp_ota_get_next_update_partition(NULL);
    ESP_LOGI(TAG, "OTA will be written to partition %s", ota_partition->label);

    esp_https_ota_config_t ota_config = {
        .http_config = &http_config,
        .http_client_init_cb = http_client_init_cb,
        .partition = {
            .staging = ota_partition,
            .final = NULL,  // use staging partition
            .finalize_with_copy = false,
        },
        // Erase the partition in one go at the start: erasing each 4 KB sector as the download reached it
        // took half the update's time (42 s, now 22 s, for 2.4 MB). The erase runs at the first read
        .bulk_flash_erase = true,
    };

    // ESP-IDF writes no update while the running firmware is still to prove itself (ADR-029). An offer taken shows it
    // reached an update source, so it is kept now rather than the install failing
    firmware_check_keep_now();

    status_set(OTA_STATUS_INSTALLING, "connecting");
    ota_port_show("Connecting", -1, 0);
    esp_https_ota_handle_t https_ota_handle = NULL;
    ret = esp_https_ota_begin(&ota_config, &https_ota_handle);
    if (ret != ESP_OK) {
        show_result(false, "The update server did not answer.", ret);
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "esp_https_ota_begin failed");
    }

    // Read application size
    int ota_size = esp_https_ota_get_image_size(https_ota_handle);
    ESP_LOGI(TAG, "OTA Size: %d", ota_size);

    // Download the new application header
    esp_app_desc_t app_desc;
    memset(&app_desc, 0x0, sizeof(app_desc));
    ret = esp_https_ota_get_img_desc(https_ota_handle, &app_desc);
    if (ret != ESP_OK) {
        show_result(false, "The firmware's header could not be read.", ret);
        ESP_GOTO_ON_ERROR(ret, abort, TAG, "esp_https_ota_get_img_desc failed");
    }

    // We don't need to verify the target app header,
    ESP_LOGI(TAG, "Declared image version: %s, actual image version: %s", ota_manifest.version, app_desc.version);

    // The partition is erased at the first read (several seconds): "Preparing" until data arrives
    status_set(OTA_STATUS_INSTALLING, "preparing");
    status_progress(0, ota_size);
    ota_port_show("Preparing", 0, ota_size);
    bool downloading = false;

    // esp_https_ota_perform returns after every read: ESP_ERR_HTTPS_OTA_IN_PROGRESS while data is
    // still coming, ESP_OK once the whole image is read, any other code on a failure. Reads follow each other
    // with a 1 ms pause (a 20 ms pause after each 512 B read held the download to 28 KB/s), which still lets
    // the lower-priority tasks run (the screen, the idle tasks' watchdog) when data keeps coming. The screen
    // shows the progress a few times a second
    int64_t shown_us = 0;
    while (1) {
        ret = esp_https_ota_perform(https_ota_handle);
        if (ret != ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
            break;
        }
        const int read_now = esp_https_ota_get_image_len_read(https_ota_handle);
        if (read_now > 0) {
            status_set(OTA_STATUS_INSTALLING, "downloading");
        }
        status_progress(read_now, ota_size);

        // The screens a few times a second
        int64_t now_us = esp_timer_get_time();
        if (now_us - shown_us >= OTA_PROGRESS_PERIOD_MS * 1000) {
            int read = esp_https_ota_get_image_len_read(https_ota_handle);
            const char * step = NULL;
            if (!downloading && read > 0) {
                step = "Downloading";
                downloading = true;
            }
            ota_port_show(step, read, ota_size);
            shown_us = now_us;
        }
        vTaskDelay(1);
    }

    if (ret != ESP_OK || !esp_https_ota_is_complete_data_received(https_ota_handle)) {
        ret = (ret == ESP_OK) ? ESP_FAIL : ret;
        show_result(false, "The download stopped.", ret);
        ESP_GOTO_ON_ERROR(ret, abort, TAG, "esp_https_ota_perform failed");
    }

    // The whole amount read (the last progress may have been skipped, shown only a few times a second)
    status_set(OTA_STATUS_INSTALLING, "checking");
    status_progress(esp_https_ota_get_image_len_read(https_ota_handle), ota_size);
    ota_port_show("Checking", esp_https_ota_get_image_len_read(https_ota_handle), ota_size);

    // Validates the image and frees the handle, whether it succeeds or not
    ret = esp_https_ota_finish(https_ota_handle);
    https_ota_handle = NULL;
    if (ret != ESP_OK) {
        show_result(false, "The firmware did not pass its check.", ret);
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "esp_https_ota_finish failed");
    }

    // Set the next boot partition
    ret = esp_ota_set_boot_partition(ota_partition);
    if (ret != ESP_OK) {
        show_result(false, "The new firmware could not be selected.", ret);
        ESP_GOTO_ON_ERROR(ret, finally, TAG, "Failed to set boot partition");
    }
    show_result(true, NULL, ESP_OK);
    goto finally;

abort:
    // A failure after esp_https_ota_begin: close the connection, free the handle and drop the partial image
    // (ADR-005 B14)
    esp_https_ota_abort(https_ota_handle);

finally:
    ESP_LOGI(TAG, "OTA Complete: %s", esp_err_to_name(ret));
    ESP_LOGI(TAG, "ota_updater stack: %u of %u bytes never used", (unsigned) uxTaskGetStackHighWaterMark(NULL),
             (unsigned) OTA_UPDATE_TASK_STACK);
    vTaskDelete(NULL);   // safely remove this task
}


void ota_update_offer(void) {
    bool critical = ota_manifest.importance > OTA_IMPORTANCE_NORMAL;
    taskENTER_CRITICAL(&status_lock);
    bool asked = status.check == OTA_CHECK_ASKED;
    taskEXIT_CRITICAL(&status_lock);
    // The offer exists on the screens before the state says offered
    ota_port_offer(critical || asked);      // asked for by Check for update: the offer is the answer
    status_set(OTA_STATUS_OFFERED, "");
}


void ota_update_install(void) {
    xEventGroupSetBits(ota_event_group, OTA_EVENT_USER_CONFIRMED);
}


void ota_update_start(void) {
    snprintf(local_manifest_path, sizeof(local_manifest_path), OTA_LOCAL_MANIFEST_FOLDER "%s",
             ota_port_manifest_name());
    snprintf(github_manifest_url, sizeof(github_manifest_url), OTA_GITHUB_RELEASE_URL "%s", ota_port_manifest_name());

    // Create the task to poll for OTA update
    BaseType_t rtos_return;
    ota_port_checkpoint("ota_poller_create begin");
    rtos_return = xTaskCreateWithCaps(
        ota_poller_task,
        "ota_poller",
        OTA_POLLER_TASK_STACK,
        NULL,
        OTA_POLLER_TASK_PRIORITY,
        &ota_poller_task_handle,
        HEAPS_CAPS_ALLOC_DEFAULT_FLAGS
    );
    if (rtos_return != pdPASS) {
        ESP_LOGE(TAG, "Failed to allocate memory for ota_poller_task");
        ota_port_checkpoint("ota_poller_create failed");
        ESP_ERROR_CHECK(ESP_FAIL);
    }
    ota_port_checkpoint("ota_poller_create end");

    // Create the task to perform OTA update
    ota_port_checkpoint("ota_updater_create begin");
    rtos_return = xTaskCreate(
        ota_update_task,
        "ota_updater",
        OTA_UPDATE_TASK_STACK,
        NULL,
        OTA_UPDATE_TASK_PRIORITY,
        &ota_update_task_handle
    );
    if (rtos_return != pdPASS) {
        ESP_LOGE(TAG, "Failed to allocate memory for ota_update_task");
        ota_port_checkpoint("ota_updater_create failed");
        ESP_ERROR_CHECK(ESP_FAIL);
    }
    ota_port_checkpoint("ota_updater_create end");
}
