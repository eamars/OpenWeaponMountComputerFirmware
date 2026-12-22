#include "st_squad.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "st_run.h"

const char *const st_zone_names[ST_ZONES] = {"A", "C", "D", "Miss", "No-shoot", "Procedural"};
static const char *const ZONE_KEYS[ST_ZONES] = {"a", "c", "d", "miss", "no_shoot", "procedural"};

static int whole(const cJSON *o, const char *key, int otherwise) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? v->valueint : otherwise;
}

static void read_one(const cJSON *of, const char *name, st_shooter_t *s) {
    memset(s, 0, sizeof *s);
    st_copy(s->name, sizeof s->name, name);
    const cJSON *o = cJSON_GetObjectItemCaseSensitive(of, name), *time = cJSON_GetObjectItemCaseSensitive(o, "time_s");
    s->time_s = cJSON_IsNumber(time) ? time->valuedouble : 0;
    s->hits = whole(o, "hits", -1);
    const cJSON *zones = cJSON_GetObjectItemCaseSensitive(o, "zones");
    s->scored = cJSON_IsObject(zones);
    s->major = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "major"));
    for (int i = 0; i < ST_ZONES; i++) {
        s->zone[i] = whole(zones, ZONE_KEYS[i], 0);
    }
}

int st_squad(int stage, st_shooter_t *out, int max) {
    const cJSON *names = cJSON_GetObjectItemCaseSensitive(st_data_record(), "squad"), *n;
    const cJSON *of = st_data_beside(stage, "squad", false);
    int count = 0;
    bool me = false;
    cJSON_ArrayForEach(n, names) {
        if (cJSON_IsString(n) && count < max) {
            me |= strcmp(n->valuestring, ST_SQUAD_ME) == 0;
            read_one(of, n->valuestring, &out[count++]);
        }
    }
    if (!me && count < max) {
        read_one(of, ST_SQUAD_ME, &out[count++]);
    }
    return count;
}

/* The names as an array of the record's, "Me" among them */
static cJSON *names_of(void) {
    cJSON *record = st_data_record(), *names = cJSON_GetObjectItemCaseSensitive(record, "squad");
    if (record && !cJSON_IsArray(names)) {
        cJSON_DeleteItemFromObjectCaseSensitive(record, "squad");
        names = cJSON_AddArrayToObject(record, "squad");
        cJSON_AddItemToArray(names, cJSON_CreateString(ST_SQUAD_ME));
    }
    return names;
}

static int at_of(const cJSON *names, const char *name) {
    int i = 0;
    const cJSON *n;
    cJSON_ArrayForEach(n, names) {
        if (cJSON_IsString(n) && strcmp(n->valuestring, name) == 0) {
            return i;
        }
        i++;
    }
    return -1;
}

bool st_squad_add(const char *name) {
    cJSON *names = names_of();
    if (!names || !name[0] || at_of(names, name) >= 0 || cJSON_GetArraySize(names) >= ST_SQUAD_MAX) {
        return false;
    }
    cJSON_AddItemToArray(names, cJSON_CreateString(name));
    return st_data_keep();
}

bool st_squad_remove(const char *name) {
    cJSON *names = names_of();
    const int i = at_of(names, name);
    if (i < 0 || strcmp(name, ST_SQUAD_ME) == 0) {
        return false;
    }
    cJSON_DeleteItemFromArray(names, i);
    return st_data_keep();
}

bool st_squad_set(int stage, const st_shooter_t *s) {
    cJSON *of = st_data_beside(stage, "squad", true);
    cJSON_DeleteItemFromObjectCaseSensitive(of, s->name);
    if (s->time_s > 0 || s->hits >= 0 || s->scored) {
        cJSON *o = cJSON_AddObjectToObject(of, s->name);
        if (s->time_s > 0) {
            cJSON_AddNumberToObject(o, "time_s", s->time_s);
        }
        if (s->hits >= 0) {
            cJSON_AddNumberToObject(o, "hits", s->hits);
        }
        if (s->scored) {
            cJSON *zones = cJSON_AddObjectToObject(o, "zones");
            for (int i = 0; i < ST_ZONES; i++) {
                cJSON_AddNumberToObject(zones, ZONE_KEYS[i], s->zone[i]);
            }
            cJSON_AddBoolToObject(o, "major", s->major);
        }
    }
    return st_data_keep();
}

double st_squad_my_time(int stage) {
    st_shooter_t me;
    read_one(st_data_beside(stage, "squad", false), ST_SQUAD_ME, &me);
    return me.time_s;
}

int st_squad_rounds(int stage) {
    if (!st_data_has_stage(stage)) {
        return 0;
    }
    const match_stage_t *s = &st_data_match()->stages[stage];
    if (s->rounds > 0) {
        return s->rounds;
    }
    int n = 0;
    if (st_run_stage(stage)) {
        for (int i = 0; i < s->n_targets; i++) {
            n += s->targets[i].role != MATCH_ROLE_NO_SHOOT ? st_run_rounds(s, i) : 0;
        }
    }
    return n;
}

int st_squad_points(const st_shooter_t *s) {
    const int lost = 10 * (s->zone[ST_ZONE_MISS] + s->zone[ST_ZONE_NO_SHOOT] + s->zone[ST_ZONE_PROCEDURAL]);
    const int won = 5 * s->zone[ST_ZONE_A] + (s->major ? 4 : 3) * s->zone[ST_ZONE_C] + (s->major ? 2 : 1) * s->zone[ST_ZONE_D];
    return won > lost ? won - lost : 0;
}

double st_squad_hit_factor(const st_shooter_t *s) {
    return s->time_s > 0 ? st_squad_points(s) / s->time_s : 0;
}
