/* The rifle in use: its name kept in the station's settings, its values in the card's rifles/<name>.json (35.5). */
#include <stdio.h>
#include <stdlib.h>

#include "cJSON.h"
#include "st_holds.h"
#include "st_platform.h"

bool st_holds_rifle(char *name, int name_len, char *line, int line_len) {
    char in_use[64], path[256];
    if (!st_platform_setting("rifle", in_use, sizeof in_use)) {
        return false;
    }
    snprintf(path, sizeof path, "%s/rifles/%s.json", st_platform_card(), in_use);
    FILE *f = fopen(path, "rb");
    if (!f) {
        return false;
    }
    char buf[2048];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    cJSON *r = cJSON_Parse(buf);
    if (!r) {
        return false;
    }
    snprintf(name, name_len, "%s", in_use);
    double v = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(r, "velocity_ms"));
    double zero = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(r, "zero_m"));
    snprintf(line, line_len, "%.0f m/s \xe2\x80\xa2 zero %.0f m", v, zero);
    cJSON_Delete(r);
    return true;
}
