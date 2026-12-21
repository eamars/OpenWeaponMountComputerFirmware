/*
 * The agent's interface on the Tab5 (st_api.h): HTTP on port 80 at the station's name on the network. Each request is
 * answered by st_api with the LVGL lock held, so it never meets the screens halfway through a change of the station's
 * data; what the screen must catch up with is posted to the LVGL task, which alone draws (ADR-024).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "st_api.h"
#include "st_data.h"

#define TAG "st_api"
#define BODY_MAX (1024 * 1024 + 64 * 1024)      /* a picture of 1 MB, and room for a refusal to say so */
#define LOCK_MS 5000                            /* the screens' longest redraw is well under this */
#define WAIT_STEP_MS 250                        /* an events request waiting: asked again this often */

static void tell_screen(void *arg) {
    st_data_tell((st_api_screen_t)(intptr_t)arg == ST_API_SCREEN_RESTART);
}

static const char *status_line(int status) {
    switch (status) {
    case 200: return "200 OK";
    case 201: return "201 Created";
    case 400: return "400 Bad Request";
    case 404: return "404 Not Found";
    case 405: return "405 Method Not Allowed";
    case 409: return "409 Conflict";
    case 413: return "413 Payload Too Large";
    case 503: return "503 Service Unavailable";
    default: return "500 Internal Server Error";
    }
}

static esp_err_t send_text(httpd_req_t *req, int status, const char *text) {
    httpd_resp_set_status(req, status_line(status));
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    return httpd_resp_send(req, text, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t serve(httpd_req_t *req) {
    size_t len = req->content_len;
    if (len > BODY_MAX) {
        return send_text(req, 413, "{\"error\": {\"code\": \"too_big\", \"message\": \"a body of at most 1 MB\", "
                                   "\"see\": \"/api/v1\"}}\n");
    }
    char *body = heap_caps_malloc(len + 1, MALLOC_CAP_SPIRAM);
    if (!body) {
        return send_text(req, 503, "{\"error\": {\"code\": \"busy\", \"message\": \"no memory for the body\", "
                                   "\"see\": \"/api/v1\"}}\n");
    }
    for (size_t got = 0; got < len;) {
        int n = httpd_req_recv(req, body + got, len - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (n <= 0) {
            free(body);
            return ESP_FAIL;            /* the agent went away: nothing was done */
        }
        got += (size_t)n;
    }
    body[len] = 0;
    char host[96] = "";
    httpd_req_get_hdr_value_str(req, "Host", host, sizeof host);
    const char *method = http_method_str(req->method);

    st_api_reply_t r;
    int64_t deadline = 0;
    for (;;) {
        if (!lvgl_port_lock(LOCK_MS)) {
            free(body);
            return send_text(req, 503, "{\"error\": {\"code\": \"busy\", \"message\": \"the station is busy: ask "
                                       "again\", \"see\": \"/api/v1\"}}\n");
        }
        r = st_api_handle(method, req->uri, host[0] ? host : NULL, body, len);
        if (r.screen != ST_API_SCREEN_SAME) {
            lv_async_call(tell_screen, (void *)(intptr_t)r.screen);
        }
        lvgl_port_unlock();
        if (r.screen != ST_API_SCREEN_SAME) {
            lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);
        }
        if (!r.wait_s) {
            break;
        }
        int64_t now = esp_timer_get_time() / 1000;
        deadline = deadline ? deadline : now + r.wait_s * 1000LL;
        if (now >= deadline) {
            break;
        }
        free(r.body);                   /* no new event yet: asked again shortly */
        vTaskDelay(pdMS_TO_TICKS(WAIT_STEP_MS));
    }
    free(body);
    char type[48];
    bool text = strncmp(r.type, "text/", 5) == 0 || strcmp(r.type, "application/json") == 0;
    snprintf(type, sizeof type, "%s%s", r.type, text ? "; charset=utf-8" : "");
    httpd_resp_set_status(req, status_line(r.status));
    httpd_resp_set_type(req, type);
    esp_err_t err = httpd_resp_send(req, r.body ? r.body : "", r.body ? (ssize_t)r.len : 0);
    free(r.body);
    ESP_LOGI(TAG, "%s %s -> %d, stack left %u", method, req->uri, r.status,
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
    return err;
}

void st_api_serve(void) {
    st_api_start();
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 24 * 1024;         /* as the LVGL task's, which reads matches too: a match file parsed (cJSON is
                                         * recursive) and its reading worked out. In the PSRAM: the code runs from
                                         * it, so a setting is written from such a stack, as the Kestrel service's */
    cfg.task_caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    cfg.lru_purge_enable = true;
    httpd_handle_t server = NULL;
    esp_err_t err = httpd_start(&server, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "not served: %s", esp_err_to_name(err));
        return;
    }
    static const httpd_method_t METHODS[] = {HTTP_GET, HTTP_PUT, HTTP_POST, HTTP_DELETE};
    for (size_t i = 0; i < sizeof METHODS / sizeof METHODS[0]; i++) {
        httpd_uri_t u = {.uri = "/*", .method = METHODS[i], .handler = serve};
        httpd_register_uri_handler(server, &u);
    }
    ESP_LOGI(TAG, "the agent's interface on port %d", cfg.server_port);
}
