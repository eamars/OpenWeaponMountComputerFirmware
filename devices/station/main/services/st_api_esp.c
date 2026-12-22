/*
 * The agent's interface on the Tab5 (st_api.h): HTTP on port 80 at the station's name on the network. Each request is
 * answered by st_api with the LVGL lock held, so it never meets the screens halfway through a change of the station's
 * data; what the screen must catch up with is posted to the LVGL task, which alone draws (ADR-024).
 */
#include <stdatomic.h>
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
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "st_api.h"
#include "st_data.h"

#define TAG "st_api"
#define BODY_MAX (1024 * 1024 + 64 * 1024)      /* a picture of 1 MB, and room for a refusal to say so */
#define QUIET_MAX 3                         /* an agent that stops sending keeps every other one waiting */
#define LOCK_MS 5000                            /* the screens' longest redraw is well under this */
#define WAIT_STEP_MS 250                        /* an events request waiting: asked again this often */
#define WAITS_MAX 4                             /* of the server's 7 connections, so 3 are left for the rest */
#define HOST_LEN 96

static void tell_screen(void *arg) {
    st_data_tell((st_api_screen_t)(intptr_t)arg == ST_API_SCREEN_RESTART);
}

static const char *status_line(int status) {
    switch (status) {
    case 200: return "200 OK";
    case 201: return "201 Created";
    case 400: return "400 Bad Request";
    case 403: return "403 Forbidden";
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

static esp_err_t send_busy(httpd_req_t *req, const char *message) {
    char text[160];
    snprintf(text, sizeof text, "{\"error\": {\"code\": \"busy\", \"message\": \"%s\", \"see\": \"/api/v1\"}}\n",
             message);
    return send_text(req, 503, text);
}

/* The request put to st_api in step with the screens; false when the screens did not let go in time */
static bool ask(httpd_req_t *req, const char *host, const char *body, size_t len, st_api_reply_t *r) {
    if (!lvgl_port_lock(LOCK_MS)) {
        return false;
    }
    *r = st_api_handle(http_method_str(req->method), req->uri, host[0] ? host : NULL, body, len);
    if (r->screen != ST_API_SCREEN_SAME) {
        lv_async_call(tell_screen, (void *)(intptr_t)r->screen);
    }
    lvgl_port_unlock();
    if (r->screen != ST_API_SCREEN_SAME) {
        lvgl_port_task_wake(LVGL_PORT_EVENT_USER, NULL);
    }
    return true;
}

/* The reply sent, and its body freed */
static esp_err_t answer(httpd_req_t *req, st_api_reply_t *r) {
    char type[48];
    bool text = strncmp(r->type, "text/", 5) == 0 || strcmp(r->type, "application/json") == 0;
    snprintf(type, sizeof type, "%s%s", r->type, text ? "; charset=utf-8" : "");
    httpd_resp_set_status(req, status_line(r->status));
    httpd_resp_set_type(req, type);
    esp_err_t err = httpd_resp_send(req, r->body ? r->body : "", r->body ? (ssize_t)r->len : 0);
    free(r->body);
    ESP_LOGI(TAG, "%s %s -> %d, stack left %u", http_method_str(req->method), req->uri, r->status,
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
    return err;
}

/* An events request with nothing to tell yet. The server has one task for every request, so a wait is held on a task of
 * its own, and the others are answered meanwhile */
typedef struct {
    httpd_req_t *req;                   /* the server's copy, ours until completed; NULL: free */
    int64_t deadline_ms;
    char host[HOST_LEN];
} waiting_t;

static QueueHandle_t s_waits;           /* waiting_t, from the server's task */
static atomic_int s_waiting;            /* in the queue or held */
static httpd_handle_t s_server;         /* NULL while not served */
static atomic_bool s_stopping;          /* the requests held are answered now */

static void wait_task(void *arg) {
    (void)arg;
    waiting_t held[WAITS_MAX] = {0};
    int n = 0;
    for (;;) {
        waiting_t w;
        while (n < WAITS_MAX && xQueueReceive(s_waits, &w, n ? 0 : portMAX_DELAY) == pdTRUE) {
            held[n++] = w;
        }
        vTaskDelay(pdMS_TO_TICKS(WAIT_STEP_MS));
        for (int i = 0; i < n;) {
            st_api_reply_t r = {0};
            if (!ask(held[i].req, held[i].host, "", 0, &r)) {
                send_busy(held[i].req, "the station is busy: ask again");
            } else if (r.wait_s && !atomic_load(&s_stopping) && esp_timer_get_time() / 1000 < held[i].deadline_ms) {
                free(r.body);           /* no new event yet: asked again shortly */
                i++;
                continue;
            } else {
                answer(held[i].req, &r);
            }
            httpd_req_async_handler_complete(held[i].req);
            held[i] = held[--n];
            atomic_fetch_sub(&s_waiting, 1);
        }
    }
}

/* Hands an events request to the wait task; false when it can hold no more, and the empty reply is sent at once */
static bool hold(httpd_req_t *req, const char *host, int wait_s) {
    const bool off = !s_waits || atomic_load(&s_stopping);
    if (off || atomic_fetch_add(&s_waiting, 1) >= WAITS_MAX) {
        atomic_fetch_sub(&s_waiting, off ? 0 : 1);
        return false;
    }
    waiting_t w = {.deadline_ms = esp_timer_get_time() / 1000 + wait_s * 1000LL};
    snprintf(w.host, sizeof w.host, "%s", host);
    if (httpd_req_async_handler_begin(req, &w.req) != ESP_OK) {
        atomic_fetch_sub(&s_waiting, 1);
        return false;
    }
    xQueueSend(s_waits, &w, portMAX_DELAY);     /* room for every one counted */
    return true;
}

static esp_err_t serve(httpd_req_t *req) {
    size_t len = req->content_len;
    if (len > BODY_MAX) {
        return send_text(req, 413, "{\"error\": {\"code\": \"too_big\", \"message\": \"a body of at most 1 MB\", "
                                   "\"see\": \"/api/v1\"}}\n");
    }
    char *body = heap_caps_malloc(len + 1, MALLOC_CAP_SPIRAM);
    if (!body) {
        return send_busy(req, "no memory for the body");
    }
    int quiet = 0;                      /* waits of the server's own 5 s with nothing sent, one after another */
    for (size_t got = 0; got < len;) {
        int n = httpd_req_recv(req, body + got, len - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++quiet < QUIET_MAX) {
            continue;
        }
        quiet = n > 0 ? 0 : quiet;
        if (n <= 0) {
            free(body);
            return ESP_FAIL;            /* the agent went away, or stopped sending: nothing was done */
        }
        got += (size_t)n;
    }
    body[len] = 0;
    char host[HOST_LEN] = "";
    httpd_req_get_hdr_value_str(req, "Host", host, sizeof host);

    st_api_reply_t r = {0};
    bool asked = ask(req, host, body, len, &r);
    free(body);
    if (!asked) {
        return send_busy(req, "the station is busy: ask again");
    }
    if (r.wait_s && hold(req, host, r.wait_s)) {
        free(r.body);
        return ESP_OK;
    }
    return answer(req, &r);
}

void st_api_stop(void) {
    if (!s_server) {
        return;
    }
    atomic_store(&s_stopping, true);
    while (atomic_load(&s_waiting) > 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    httpd_stop(s_server);
    s_server = NULL;
    atomic_store(&s_stopping, false);
    ESP_LOGI(TAG, "the agent's interface stopped");
}

void st_api_serve(void) {
    if (s_server) {
        return;
    }
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 24 * 1024;         /* as the LVGL task's, which reads matches too: a match file parsed (cJSON is
                                         * recursive) and its reading worked out. In the PSRAM: the code runs from
                                         * it, so a setting is written from such a stack, as the Kestrel service's */
    cfg.task_caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    cfg.lru_purge_enable = true;
    const bool first = !s_waits;
    s_waits = first ? xQueueCreate(WAITS_MAX, sizeof(waiting_t)) : s_waits;
    if (first && s_waits && xTaskCreateWithCaps(wait_task, "api_wait", 8192, NULL, 4, NULL,
                                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        vQueueDelete(s_waits);
        s_waits = NULL;                 /* events are then answered at once, empty */
    }
    esp_err_t err = httpd_start(&s_server, &cfg);
    if (err != ESP_OK) {
        s_server = NULL;
        ESP_LOGE(TAG, "not served: %s", esp_err_to_name(err));
        return;
    }
    static const httpd_method_t METHODS[] = {HTTP_GET, HTTP_PUT, HTTP_POST, HTTP_DELETE,
                                             HTTP_PATCH, HTTP_OPTIONS};     /* these two told what a path takes */
    for (size_t i = 0; i < sizeof METHODS / sizeof METHODS[0]; i++) {
        httpd_uri_t u = {.uri = "/*", .method = METHODS[i], .handler = serve};
        httpd_register_uri_handler(s_server, &u);
    }
    ESP_LOGI(TAG, "the agent's interface on port %d", cfg.server_port);
}
