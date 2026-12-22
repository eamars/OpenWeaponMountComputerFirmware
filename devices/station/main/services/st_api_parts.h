/*
 * What the agent's interface is made of, for its own files only (st_api.h is what the station calls): st_api.c has the
 * replies, the paths and the events; st_api_match.c the matches on the card; st_api_stage.c a stage's four parts.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "cJSON.h"
#include "st_api.h"

#define API_PATH_LEN 320        /* a file on the card */

#if defined(__GNUC__)
#define PRINTF_LIKE(f, a) __attribute__((format(printf, f, a)))
#else
#define PRINTF_LIKE(f, a)
#endif

#define NAME_SIZE 128

/* A request's path in the table (st_api_paths.json), and the values in it */
typedef struct {
    const cJSON *e;             /* the table's entry */
    const char *tpl;
    char name[NAME_SIZE], id[24], file[NAME_SIZE], date[16];
} route_t;

/* ---- st_api.c ---- */

/* snprintf, saying whether it all fitted: paths and words here are bounded (a match's name at most 64 characters, a
 * path's room API_PATH_LEN), so nothing is cut in use */
bool PRINTF_LIKE(3, 4) api_fmt(char *out, size_t size, const char *f, ...);

/* A path on the card: its folder, then the rest as `f` says */
void PRINTF_LIKE(3, 4) api_card_path(char *out, size_t size, const char *f, ...);

void api_now_iso(char out[20]);

void api_add_now(cJSON *o, const char *key);

void api_in_use(char out[96]);

cJSON *api_read_json(const char *path);

bool api_write_json(const char *path, const cJSON *j);

cJSON *api_obj(cJSON *o, const char *key);

const char *api_str(const cJSON *o, const char *key);

/* A stage's id as text: the file may give a number */
void api_id_of(const cJSON *stage, char out[24]);

cJSON *api_find_stage(const cJSON *match, const char *sid);

cJSON *api_strings(const char *const *list, int n);

char *api_names(const char *folder, const char *suffix, bool desc, int *n);

st_api_reply_t api_json(int status, cJSON *o);

/* {"error": {code, message, ...more, see}}: what went wrong, and where to read how it goes right */
st_api_reply_t api_error(int status, const char *code, const char *message, const char *see, cJSON *more);

st_api_reply_t api_errorf(int status, const char *code, const char *see, cJSON *more, const char *fmt, ...);

cJSON *api_table(void);

void api_event(const char *kind, const char *by, const char *match, const char *stage, cJSON *more);

/* ---- st_api_match.c ---- */

st_api_reply_t api_list_matches(void);

st_api_reply_t api_list_removed(void);

/* The match st_data holds: the one in use, or `name` borrowed in its place until api_give_back() */
bool api_hold(const char *name, char *problem, int len);

void api_give_back(void);

st_api_reply_t api_restore(const char *file);

/* The body as JSON: {} when empty; NULL, with the reply, when it is not JSON */
cJSON *api_json_body(const char *body, size_t len, st_api_reply_t *bad);

/* /api/v1/matches/NAME and below */
st_api_reply_t api_match_paths(const char *method, const route_t *r, const char *body, size_t len);

/* ---- st_api_stage.c ---- */

bool api_known(const char *id, const char *const *ids, int n);

/* The interface's `added`, from what the station keeps (plan.json) */
cJSON *api_added_of(const cJSON *ps);

cJSON *api_plan_of(const char *name);

st_api_reply_t api_record_refused(void);

cJSON *api_stage_view(const char *name, const char *sid, const cJSON *printed);

bool api_check_added(const cJSON *body, const cJSON *printed, st_api_reply_t *bad);

/* The additions written into the station's record, whole; the `added` before them returned, NULL when the card did not take
 * them or the record there can't be read */
cJSON *api_write_added(const char *name, const char *sid, const cJSON *body, const cJSON *printed);
