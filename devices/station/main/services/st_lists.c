#include "st_lists.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "st_card.h"
#include "st_data.h"
#include "st_plan.h"

static cJSON *file_of(const char *folder) {
    char path[256];
    size_t n;
    st_plan_path(path, sizeof path, folder, "match.json");
    char *text = st_card_read(path, &n);
    cJSON *file = text ? cJSON_ParseWithLength(text, n) : NULL;
    free(text);
    return file;
}

/* Written, and read again where it is in use; the file let go */
static bool kept(const char *folder, cJSON *file) {
    char path[256], name[96], problem[160];
    st_copy(name, sizeof name, folder);                     /* the caller's may be the loaded one's */
    st_plan_path(path, sizeof path, name, "match.json");
    char *text = cJSON_Print(file);
    bool ok = text && st_card_write(path, text, strlen(text));
    cJSON_free(text);
    cJSON_Delete(file);
    if (ok && strcmp(st_data_in_use(), name) == 0) {
        ok = st_data_load(name, problem, sizeof problem);
    }
    return ok;
}

static cJSON *target_new(int number) {
    char id[16];
    snprintf(id, sizeof id, "T%d", number);
    cJSON *t = cJSON_CreateObject();
    cJSON_AddStringToObject(t, "id", id);
    cJSON_AddStringToObject(t, "look", "plate");
    return t;
}

bool st_lists_new(void) {
    static const char *const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char date[11], folder[64], path[256], name[32], problem[160];
    st_platform_date(date);
    int k = 1;
    do {                                                    /* the day's first is <date>_targets, the next -2 */
        snprintf(folder, sizeof folder, k > 1 ? "%s_targets-%d" : "%s_targets", date[0] ? date : "0000", k);
        st_plan_path(path, sizeof path, folder, "match.json");
    } while (st_card_exists(path) && ++k < 100);
    const int month = date[0] ? atoi(date + 5) : 0;
    char day[16];
    if (month >= 1 && month <= 12) {
        snprintf(day, sizeof day, "%d %s", atoi(date + 8), MONTHS[month - 1]);
    } else {
        st_copy(day, sizeof day, "Targets");                /* the clock not set */
    }
    snprintf(name, sizeof name, k > 1 ? "%s, %d" : "%s", day, k);

    cJSON *file = cJSON_CreateObject(), *stage = cJSON_CreateObject();
    cJSON_AddStringToObject(file, "format", "owmc-match/2");
    cJSON *match = cJSON_AddObjectToObject(file, "match");
    cJSON_AddStringToObject(match, "name", name);
    if (date[0]) {
        cJSON_AddStringToObject(match, "date", date);
    }
    cJSON_AddTrueToObject(match, "by_hand");
    cJSON_AddItemToArray(cJSON_AddArrayToObject(file, "stages"), stage);
    cJSON_AddStringToObject(stage, "id", "1");
    cJSON_AddItemToArray(cJSON_AddArrayToObject(stage, "targets"), target_new(1));
    cJSON_AddFalseToObject(stage, "steps_complete");
    cJSON_AddStringToObject(stage, "brief", "Targets typed on the station.");

    snprintf(path, sizeof path, "%s/matches", st_platform_card());
    st_card_mkdir(path);
    snprintf(path, sizeof path, "%s/matches/%s", st_platform_card(), folder);
    st_card_mkdir(path);
    return kept(folder, file) && st_data_use(folder, problem, sizeof problem);
}

/* The list in use as its file stands, its targets in *targets; NULL when what is in use is no list */
static cJSON *in_use(cJSON **targets) {
    cJSON *file = st_data_match() && st_data_match()->by_hand ? file_of(st_data_in_use()) : NULL;
    *targets = cJSON_GetObjectItemCaseSensitive(
        cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(file, "stages"), 0), "targets");
    return file;
}

/* One on the rifle goes again, one waiting for its Pull waits as it is now */
static bool changed(cJSON *file) {
    return kept(st_data_in_use(), file) && st_data_touched(0);
}

bool st_lists_add(void) {
    cJSON *targets, *file = in_use(&targets), *t;
    int last = 0;
    cJSON_ArrayForEach(t, targets) {
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(t, "id");
        const int number = cJSON_IsString(id) && id->valuestring[0] ? atoi(id->valuestring + 1) : 0;
        last = number > last ? number : last;
    }
    if (!targets || cJSON_GetArraySize(targets) >= ST_LIST_TARGETS_MAX) {
        cJSON_Delete(file);
        return false;
    }
    cJSON_AddItemToArray(targets, target_new(last + 1));
    return changed(file);
}

bool st_lists_remove(int i) {
    cJSON *targets, *file = in_use(&targets), *t = cJSON_GetArrayItem(targets, i);
    if (!t || cJSON_GetArraySize(targets) < 2) {            /* the last one stays: there is always a target to type */
        cJSON_Delete(file);
        return false;
    }
    st_data_forget_target(0, cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(t, "id")));
    cJSON_DeleteItemFromArray(targets, i);
    return changed(file);
}

bool st_lists_size(int i, double mm) {
    cJSON *targets, *file = in_use(&targets), *t = cJSON_GetArrayItem(targets, i);
    if (!t) {
        cJSON_Delete(file);
        return false;
    }
    cJSON_DeleteItemFromObjectCaseSensitive(t, "w_mm");
    if (mm > 0) {
        cJSON_AddNumberToObject(t, "w_mm", mm);
    }
    return changed(file);
}

bool st_lists_rename(const char *folder, const char *name) {
    cJSON *file = file_of(folder), *match = cJSON_GetObjectItemCaseSensitive(file, "match");
    if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(match, "by_hand")) || !name[0]) {
        cJSON_Delete(file);
        return false;
    }
    cJSON_ReplaceItemInObjectCaseSensitive(match, "name", cJSON_CreateString(name));
    return kept(folder, file);
}
