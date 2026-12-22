#include "st_plan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_card.h"
#include "st_platform.h"

void st_plan_path(char *path, size_t len, const char *match, const char *file) {
    const bool own = strncmp(match, "own/", 4) == 0;
    snprintf(path, len, "%s/%s%s/%s", st_platform_card(), own ? "" : "matches/", match, file);
}

cJSON *st_plan_read(const char *match) {
    char path[256];
    size_t n;
    st_plan_path(path, sizeof path, match, "plan.json");
    char *text = st_card_read(path, &n);
    cJSON *plan = text ? cJSON_Parse(text) : NULL;
    free(text);
    return plan || st_card_exists(path) ? plan : cJSON_CreateObject();
}

bool st_plan_write(const char *match, const cJSON *plan) {
    char path[256];
    st_plan_path(path, sizeof path, match, "plan.json");
    char *text = cJSON_Print(plan);
    const bool ok = text && st_card_write(path, text, strlen(text));
    cJSON_free(text);
    return ok;
}

bool st_plan_rifle_differs(const cJSON *was, const cJSON *stage) {
    static const char *const GIVEN[] = {"added", "changed", "plan"};
    for (int i = 0; i < 3; i++) {
        const cJSON *a = cJSON_GetObjectItemCaseSensitive(was, GIVEN[i]);
        const cJSON *b = cJSON_GetObjectItemCaseSensitive(stage, GIVEN[i]);
        if ((a || b) && !cJSON_Compare(a, b, true)) {
            return true;
        }
    }
    return false;
}

void st_plan_touch(cJSON *stage) {
    cJSON *record = cJSON_GetObjectItemCaseSensitive(stage, "record");
    if (cJSON_GetObjectItemCaseSensitive(record, "sent") && !cJSON_GetObjectItemCaseSensitive(record, "touched")) {
        cJSON_AddTrueToObject(record, "touched");
    }
}
