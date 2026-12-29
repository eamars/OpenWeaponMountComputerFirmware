#include "web.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "files.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "loader.h"
#include "net.h"
#include "self.h"

#define TAG "web"
#define REPLY_MAX (24 * 1024)           /* the longest: APPS_MAX applications */
#define QUIET_MAX 3                     /* the server's own waits of 5 s with nothing sent, one after another */
#define NAME_LEN 96

extern const char web_guide[] asm("_binary_web_guide_md_start");
extern const char web_page[] asm("_binary_web_page_html_start");

/* ---- a reply ------------------------------------------------------------------------------------------------------ */

typedef struct {
    char *at;
    size_t n;
} text_t;

static void add(text_t *t, const char *f, ...) {
    va_list ap;
    va_start(ap, f);
    const int n = t->at ? vsnprintf(t->at + t->n, REPLY_MAX - t->n, f, ap) : 0;
    va_end(ap);
    t->n = n < 0 ? t->n : t->n + (size_t)n < REPLY_MAX ? t->n + (size_t)n : REPLY_MAX - 1;
}

/* Words as JSON has them, in their marks */
static void add_words(text_t *t, const char *words) {
    add(t, "\"");
    for (const char *c = words; *c; c++) {
        if (*c == '"' || *c == '\\') {
            add(t, "\\%c", *c);
        } else if ((unsigned char)*c < ' ') {
            add(t, " ");
        } else {
            add(t, "%c", *c);
        }
    }
    add(t, "\"");
}

static esp_err_t send_reply(httpd_req_t *req, const char *status, text_t *t) {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    const esp_err_t err = httpd_resp_send(req, t->at ? t->at : "{}", t->at ? (ssize_t)t->n : 2);
    heap_caps_free(t->at);
    ESP_LOGI(TAG, "%s %.80s -> %.3s, stack left %u", http_method_str(req->method), req->uri, status,
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
    return err;
}

static text_t reply(void) {
    return (text_t){.at = heap_caps_calloc(1, REPLY_MAX, MALLOC_CAP_SPIRAM)};
}

#define ACCEPTED "202 Accepted"
#define BAD "400 Bad Request"
#define NOT_YOURS "403 Forbidden"
#define NO_SUCH "404 Not Found"
#define NOT_THAT "405 Method Not Allowed"
#define CLASH "409 Conflict"
#define NO_ROOM "507 Insufficient Storage"
#define BUSY "503 Service Unavailable"

static esp_err_t refuse(httpd_req_t *req, const char *status, const char *f, ...) __attribute__((format(printf, 3, 4)));

static esp_err_t refuse(httpd_req_t *req, const char *status, const char *f, ...) {
    char words[320];
    va_list ap;
    va_start(ap, f);
    vsnprintf(words, sizeof words, f, ap);
    va_end(ap);
    text_t t = reply();
    add(&t, "{\"error\": ");
    add_words(&t, words);
    add(&t, "}\n");
    return send_reply(req, status, &t);
}

static esp_err_t refuse_busy(httpd_req_t *req) {
    char doing[160];
    loader_load_words(doing, sizeof doing);
    return refuse(req, BUSY, "the card is in use (%s): ask again in a few seconds. GET /state says how far it is", doing);
}

/* A file's result as a status */
static const char *status_of(file_result_t r) {
    return r == FILE_CARD ? NO_ROOM : r == FILE_NONE ? NO_SUCH : r == FILE_THERE ? CLASH : BAD;
}

/* ---- what is asked ------------------------------------------------------------------------------------------------- */

static int hex_of(char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* An address's words as they were: %20 a space, and in a query + too */
static void plain(char *words, bool query) {
    char *to = words;
    for (const char *c = words; *c; c++) {
        if (*c == '%' && hex_of(c[1]) >= 0 && hex_of(c[2]) >= 0) {
            *to++ = (char)(hex_of(c[1]) << 4 | hex_of(c[2]));
            c += 2;
        } else {
            *to++ = query && *c == '+' ? ' ' : *c;
        }
    }
    *to = 0;
}

/* A value of the query; "" when it is not there */
static void query(httpd_req_t *req, const char *key, char *out, size_t size) {
    char all[CONFIG_HTTPD_MAX_URI_LEN];
    out[0] = 0;
    if (httpd_req_get_url_query_str(req, all, sizeof all) == ESP_OK &&
        httpd_query_key_value(all, key, out, size) == ESP_OK) {
        plain(out, true);
    }
}

/* "App", "App.bin": the file it is */
static bool file_of(const char *name, char out[NAME_LEN]) {
    const size_t n = strlen(name);
    const bool bin = n > 4 && strcasecmp(name + n - 4, ".bin") == 0;
    return snprintf(out, NAME_LEN, "%s%s", name, bin ? "" : ".bin") < NAME_LEN && files_name_ok(out);
}

#define NAME_RULE "a name is 1 to 76 plain characters, none of / \\ : * ? \" < > |"

/* A page of another site can make a person's browser send here: its Origin is not this address */
static bool from_elsewhere(httpd_req_t *req) {
    char origin[128], host[96];
    if (httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof origin) != ESP_OK) {
        return false;
    }
    const char *site = strstr(origin, "://");
    return httpd_req_get_hdr_value_str(req, "Host", host, sizeof host) != ESP_OK || !site || strcmp(site + 3, host) != 0;
}

/* ---- the list ------------------------------------------------------------------------------------------------------ */

static void add_app(text_t *t, const app_file_t *a, bool use) {
    char id[17];
    files_hex(a->id, 8, id);
    add(t, "{\"name\": ");
    add_words(t, a->title);
    if (!use) {
        const char *file = strrchr(a->path, '/');
        add(t, ", \"file\": ");
        add_words(t, file ? file + 1 : a->path);
        add(t, ", \"bytes\": %lu", (unsigned long)a->size);
    }
    add(t, ", \"version\": ");
    add_words(t, a->version);
    add(t, ", \"project\": ");
    add_words(t, a->name);
    add(t, ", \"build\": \"%s\"", id);
}

static bool list_read(loader_list_t *l) {
    if (!loader_take_soon()) {
        return false;
    }
    loader_read(l);
    loader_give();
    return true;
}

static loader_list_t *s_list;           /* the server's task alone has it */

static esp_err_t apps_get(httpd_req_t *req) {
    if (!list_read(s_list)) {
        return refuse_busy(req);
    }
    const loader_list_t *l = s_list;
    text_t t = reply();
    uint64_t room = 0, total = 0;
    add(&t, "{\"card\": {\"answers\": %s", l->card ? "true" : "false");
    if (l->card && files_room(&room, &total)) {
        add(&t, ", \"free_mb\": %lu, \"total_mb\": %lu", (unsigned long)(room / 1000000), (unsigned long)(total / 1000000));
    }
    add(&t, "},\n \"in_use\": ");
    if (l->has_use) {
        add_app(&t, &l->use, true);
        add(&t, ", \"on_the_card\": %s}", l->use_saved ? "true" : "false");
    } else {
        add(&t, "null");
    }
    add(&t, ",\n \"apps\": [");
    for (int i = 0; i < l->n; i++) {
        const app_file_t *a = &l->other[i].app;
        add(&t, "%s\n  ", i ? "," : "");
        add_app(&t, a, false);
        add(&t, ", \"settings_kept\": %s", l->other[i].settings ? "true" : "false");
        if (a->why[0]) {
            add(&t, ", \"why\": ");
            add_words(&t, a->why);
        }
        add(&t, "}");
    }
    add(&t, "]}\n");
    return send_reply(req, HTTPD_200, &t);
}

static esp_err_t state_get(httpd_req_t *req) {
    char what[64], last[160], address[16];
    int percent;
    const char *doing = loader_doing(what, &percent, last);
    net_address(address);
    text_t t = reply();
    add(&t, "{\"doing\": \"%s\"", doing);
    if (what[0]) {
        add(&t, ", \"what\": ");
        add_words(&t, what);
        add(&t, ", \"percent\": %d", percent);
    }
    if (last[0]) {
        add(&t, ", \"last\": ");
        add_words(&t, last);
    }
    add(&t, ",\n \"loader\": {\"name\": \"%s.local\", \"address\": \"%s\", \"version\": ", net_name(), address);
    add_words(&t, esp_app_get_description()->version);
    char id[17];
    files_hex(esp_app_get_description()->app_elf_sha256, 8, id);
    add(&t, ", \"build\": \"%s\", \"up_s\": %lld}}\n", id, esp_timer_get_time() / 1000000);
    return send_reply(req, HTTPD_200, &t);
}

/* ---- a file in and out --------------------------------------------------------------------------------------------- */

static bool body_read(void *ctx, uint8_t *to, size_t len) {
    int quiet = 0;
    for (size_t got = 0; got < len;) {
        const int n = httpd_req_recv(ctx, (char *)to + got, len - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++quiet < QUIET_MAX) {
            continue;
        }
        if (n <= 0) {
            return false;
        }
        quiet = 0;
        got += (size_t)n;
    }
    return true;
}

static esp_err_t load_begun(httpd_req_t *req, const app_file_t *app, const char *status, const file_taken_t *in) {
    char title[64], kept[160];
    snprintf(title, sizeof title, "%s", app->title);
    loader_kept_as(s_list, kept);
    if (!loader_load(app, -1)) {
        return refuse_busy(req);
    }
    text_t t = reply();
    add(&t, "{\"loading\": ");
    add_words(&t, title);
    if (in) {
        char hex[65];
        files_hex(in->sha, sizeof in->sha, hex);
        add(&t, ", \"sha256\": \"%s\"", hex);
    }
    if (kept[0]) {                              /* by its name: what loads it again */
        kept[strlen(kept) - 4] = 0;
        add(&t, ", \"kept\": ");
        add_words(&t, strrchr(kept, '/') + 1);
    }
    add(&t, ", \"follow\": \"GET /state\", \"then\": \"the Tab5 restarts into it: the loader answers no more\"}\n");
    return send_reply(req, status, &t);
}

static esp_err_t app_put(httpd_req_t *req, const char *name) {
    char sha_words[80], load[8];
    uint8_t sha[32];
    query(req, "sha256", sha_words, sizeof sha_words);
    query(req, "load", load, sizeof load);
    const size_t n = strlen(sha_words);
    for (size_t i = 0; i < n && n == 64; i += 2) {
        const int high = hex_of(sha_words[i]), low = hex_of(sha_words[i + 1]);
        if (high < 0 || low < 0) {
            sha_words[0] = 'x';
            break;
        }
        sha[i / 2] = (uint8_t)(high << 4 | low);
    }
    if (n && (n != 64 || sha_words[0] == 'x')) {
        return refuse(req, BAD, "sha256 is 64 hexadecimal digits");
    }
    if (!req->content_len) {
        return refuse(req, BAD, "the firmware file is the body, with its Content-Length: curl -T App.bin \"http://%s.local/apps/App.bin\"",
                      net_name());
    }
    if (!loader_take_soon()) {
        return refuse_busy(req);
    }
    static file_taken_t in;
    const file_source_t from = {.read = body_read, .ctx = req, .len = (uint32_t)req->content_len};
    const file_result_t r = files_take_in(name, &from, n ? sha : NULL, &in);
    const bool go = r == FILE_DONE && load[0] && strcmp(load, "0") != 0;
    loader_give();
    if (!go) {
        loader_show();                          /* the list on the screen, with it */
    }
    if (r == FILE_STOPPED) {
        ESP_LOGW(TAG, "%s: %s", name, in.why);
        return ESP_FAIL;                        /* nobody is there to be told */
    }
    if (r != FILE_DONE) {
        return refuse(req, status_of(r), "%s", in.why);
    }
    if (go) {
        if (!list_read(s_list)) {               /* as the list has it: its path is its own name's, not the part's */
            return refuse_busy(req);
        }
        for (int i = 0; i < s_list->n; i++) {
            const char *file = strrchr(s_list->other[i].app.path, '/');
            if (file && strcasecmp(file + 1, name) == 0) {
                return load_begun(req, &s_list->other[i].app, ACCEPTED, &in);
            }
        }
        loader_show();                          /* the very build in use: nothing to load */
    }
    text_t t = reply();
    char hex[65];
    files_hex(in.sha, sizeof in.sha, hex);
    add(&t, "{\"file\": ");
    add_words(&t, name);
    add(&t, ", \"bytes\": %lu, \"sha256\": \"%s\", \"version\": ", (unsigned long)from.len, hex);
    add_words(&t, in.app.version);
    add(&t, ", \"project\": ");
    add_words(&t, in.app.name);
    add(&t, go ? ", \"note\": \"this build is in use already: POST /start starts it\"}\n" : "}\n");
    return send_reply(req, "201 Created", &t);
}

static esp_err_t app_get(httpd_req_t *req, const char *name) {
    char path[128];
    if (!loader_take_soon()) {
        return refuse_busy(req);
    }
    snprintf(path, sizeof path, APPS_DIR "/%s", name);
    uint8_t *buf = app_work();
    FILE *f = buf ? fopen(path, "rb") : NULL;
    if (!f) {
        loader_give();
        return refuse(req, NO_SUCH, "no file %s: GET /apps lists them", name);
    }
    setvbuf(f, NULL, _IONBF, 0);
    httpd_resp_set_type(req, "application/octet-stream");
    esp_err_t err = ESP_OK;
    for (size_t n; err == ESP_OK && (n = fread(buf, 1, APP_WORK, f)) > 0;) {
        err = httpd_resp_send_chunk(req, (const char *)buf, (ssize_t)n);
    }
    err = err == ESP_OK && !ferror(f) ? httpd_resp_send_chunk(req, NULL, 0) : ESP_FAIL;     /* cut short: said by no end */
    fclose(f);
    loader_give();
    return err;
}

static esp_err_t app_delete(httpd_req_t *req, const char *name) {
    if (!loader_take_soon()) {
        return refuse_busy(req);
    }
    const file_result_t r = files_remove(name);
    loader_give();
    if (r != FILE_DONE) {
        return refuse(req, status_of(r), r == FILE_NONE ? "no file %s: GET /apps lists them" : "the card did not let %s go", name);
    }
    loader_show();
    text_t t = reply();
    add(&t, "{\"removed\": ");
    add_words(&t, name);
    add(&t, "}\n");
    return send_reply(req, HTTPD_200, &t);
}

static esp_err_t rename_post(httpd_req_t *req) {
    char app[NAME_LEN], to[NAME_LEN], from_file[NAME_LEN], to_file[NAME_LEN];
    query(req, "app", app, sizeof app);
    query(req, "to", to, sizeof to);
    if (!file_of(app, from_file) || !file_of(to, to_file)) {
        return refuse(req, BAD, "POST /rename?app=<its name>&to=<the new one>: " NAME_RULE);
    }
    if (!loader_take_soon()) {
        return refuse_busy(req);
    }
    const file_result_t r = files_rename(from_file, to_file);
    loader_give();
    if (r != FILE_DONE) {
        return refuse(req, status_of(r), r == FILE_NONE ? "no file %s: GET /apps lists them"
                                                       : r == FILE_THERE ? "%s is not renamed: one of the new name is there already"
                                                                         : "the card did not rename %s", from_file);
    }
    loader_show();
    text_t t = reply();
    add(&t, "{\"file\": ");
    add_words(&t, to_file);
    add(&t, "}\n");
    return send_reply(req, HTTPD_200, &t);
}

/* ---- loading and starting ------------------------------------------------------------------------------------------ */

static esp_err_t load_post(httpd_req_t *req) {
    char app[NAME_LEN], file[NAME_LEN];
    query(req, "app", app, sizeof app);
    if (!file_of(app, file)) {
        return refuse(req, BAD, "POST /load?app=<its name, as GET /apps has it>");
    }
    if (!list_read(s_list)) {
        return refuse_busy(req);
    }
    for (int i = 0; i < s_list->n; i++) {
        const app_file_t *a = &s_list->other[i].app;
        const char *its = strrchr(a->path, '/');
        if (its && strcasecmp(its + 1, file) == 0) {
            return a->why[0] ? refuse(req, CLASH, "%s can't be loaded: %s", a->title, a->why)
                             : load_begun(req, a, ACCEPTED, NULL);
        }
    }
    file[strlen(file) - 4] = 0;
    return s_list->has_use && strcasecmp(s_list->use.title, file) == 0
               ? refuse(req, CLASH, "%s is in use already: POST /start starts it", file)
               : refuse(req, NO_SUCH, "no application %s: GET /apps lists them", file);
}

/* The Tab5 restarts, once the reply is out */
static esp_err_t restart(httpd_req_t *req, bool app) {
    if (!loader_take_soon()) {
        return refuse_busy(req);                /* kept from here: nothing else begins before the restart */
    }
    text_t t = reply();
    if (app && !(loader_read(s_list), s_list->has_use)) {
        heap_caps_free(t.at);
        loader_give();
        return refuse(req, CLASH, "the Tab5 holds no whole application: load one first");
    }
    add(&t, "{\"starting\": ");
    add_words(&t, app ? s_list->use.title : "the loader");
    add(&t, "}\n");
    const esp_err_t err = send_reply(req, HTTPD_200, &t);
    loader_restart(app);
    return err;
}

static esp_err_t loader_put(httpd_req_t *req) {
    const size_t len = req->content_len;
    if (!len || len > self_room()) {
        return refuse(req, BAD, "the body is the loader's own build, devices/station/loader/build/owmc_loader.bin, at most %u bytes",
                      (unsigned)self_room());
    }
    if (!loader_take_soon()) {
        return refuse_busy(req);
    }
    uint8_t *image = heap_caps_malloc(len, MALLOC_CAP_SPIRAM);
    bool written = false;
    const char *why = !image ? "not enough memory" : NULL;
    if (image && !body_read(req, image, len)) {
        heap_caps_free(image);
        loader_give();
        return ESP_FAIL;
    }
    why = why ? why : self_put(image, len, &written);
    heap_caps_free(image);
    if (why) {
        loader_give();
        return refuse(req, written ? "500 Internal Server Error" : BAD, "%s", why);
    }
    text_t t = reply();
    add(&t, "{\"starting\": \"the new loader\"}\n");
    const esp_err_t err = send_reply(req, HTTPD_200, &t);
    loader_restart(false);
    return err;
}

/* ---- the server ---------------------------------------------------------------------------------------------------- */

/* The guide, with this Tab5's number in the names it gives; to a browser the page */
static esp_err_t front(httpd_req_t *req, bool guide) {
    char accept[128] = "";
    httpd_req_get_hdr_value_str(req, "Accept", accept, sizeof accept);     /* cut short when long: its start is enough */
    if (!guide && strstr(accept, "text/html")) {
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        return httpd_resp_sendstr(req, web_page);
    }
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    static const char NUMBER[] = "NUMBER", HOST[] = "HOST";
    char host[96] = "";                         /* asked at its bare address, that; else its own name, never an application's */
    if (httpd_req_get_hdr_value_str(req, "Host", host, sizeof host) != ESP_OK || host[0] < '0' || host[0] > '9') {
        snprintf(host, sizeof host, "%s.local", net_name());
    }
    esp_err_t err = ESP_OK;
    const char *from = web_guide, *const end = web_guide + strlen(web_guide);
    for (const char *c = from; c < end && err == ESP_OK;) {
        const bool number = strncmp(c, NUMBER, sizeof NUMBER - 1) == 0;
        const bool here = !number && strncmp(c, "http://HOST", 11) == 0;
        if (!number && !here) {
            c++;
            continue;
        }
        c += here ? 7 : 0;
        err = c > from ? httpd_resp_send_chunk(req, from, c - from) : ESP_OK;
        err = err ? err : httpd_resp_sendstr_chunk(req, number ? net_number() : host);
        c += number ? sizeof NUMBER - 1 : sizeof HOST - 1;
        from = c;
    }
    err = err || from >= end ? err : httpd_resp_send_chunk(req, from, end - from);
    return err ? err : httpd_resp_send_chunk(req, NULL, 0);
}

static esp_err_t serve(httpd_req_t *req) {
    char path[CONFIG_HTTPD_MAX_URI_LEN + 1];
    snprintf(path, sizeof path, "%s", req->uri);
    path[strcspn(path, "?")] = 0;
    plain(path, false);
    const bool get = req->method == HTTP_GET, put = req->method == HTTP_PUT, post = req->method == HTTP_POST;
    if (!get && from_elsewhere(req)) {
        return refuse(req, NOT_YOURS, "asked for by a page of another site");
    }
    if (get && !strcmp(path, "/")) {
        return front(req, false);
    } else if (get && (!strcmp(path, "/agent") || !strcmp(path, "/llms.txt"))) {
        return front(req, true);
    } else if (get && !strcmp(path, "/state")) {
        return state_get(req);
    } else if (get && !strcmp(path, "/apps")) {
        return apps_get(req);
    } else if (!strncmp(path, "/apps/", 6)) {
        char name[NAME_LEN];
        if (!file_of(path + 6, name)) {
            return refuse(req, BAD, "/apps/<name>.bin: " NAME_RULE);
        }
        return get ? app_get(req, name) : put ? app_put(req, name) : req->method == HTTP_DELETE ? app_delete(req, name)
                   : refuse(req, NOT_THAT, "a file takes GET, PUT and DELETE. To load it: POST /load?app=<name>");
    } else if (post && !strcmp(path, "/load")) {
        return load_post(req);
    } else if (post && !strcmp(path, "/rename")) {
        return rename_post(req);
    } else if (post && (!strcmp(path, "/start") || !strcmp(path, "/restart"))) {
        return restart(req, !strcmp(path, "/start"));
    } else if (put && !strcmp(path, "/loader")) {
        return loader_put(req);
    }
    return refuse(req, NO_SUCH, "no %s %s here: GET /agent is the guide", http_method_str(req->method), path);
}

void web_start(void) {
    static httpd_handle_t server;
    s_list = s_list ? s_list : heap_caps_calloc(1, sizeof *s_list, MALLOC_CAP_SPIRAM);
    if (server || !s_list) {
        return;
    }
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port = WEB_PORT;
    cfg.stack_size = 10 * 1024;                 /* in internal memory: the flash is written and read back from it */
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    cfg.lru_purge_enable = true;
    cfg.max_open_sockets = 5;
    const esp_err_t err = httpd_start(&server, &cfg);
    if (err != ESP_OK) {
        server = NULL;
        ESP_LOGE(TAG, "not served: %s", esp_err_to_name(err));
        return;
    }
    static const httpd_method_t METHODS[] = {HTTP_GET, HTTP_PUT, HTTP_POST, HTTP_DELETE};
    for (size_t i = 0; i < sizeof METHODS / sizeof METHODS[0]; i++) {
        const httpd_uri_t u = {.uri = "/*", .method = METHODS[i], .handler = serve};
        httpd_register_uri_handler(server, &u);
    }
    ESP_LOGI(TAG, "served on port %d", WEB_PORT);
}
