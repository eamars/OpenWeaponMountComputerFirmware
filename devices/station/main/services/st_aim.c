#include "st_aim.h"

#include <math.h>
#include <string.h>

#include "st_platform.h"

/* The stages the yaw is lined up with, by their match and id, the newest last: a stage's direction is the yaw and its
 * offset. More than anyone walks between two starts; past it the oldest is lined up again */
#define LINED_MAX 64
typedef struct {
    uint64_t stage;
    double offset;
} lined_t;
static lined_t s_lined[LINED_MAX];
static int s_n;
static unsigned s_run;                      /* the sensor's start they are for */

static double wrap360(double d) {
    return fmod(fmod(d, 360) + 360, 360);
}

static double wrap180(double d) {
    return wrap360(d + 180) - 180;
}

static uint64_t key_of(const char *stage_id) {
    uint64_t h = 14695981039346656037u;                 /* FNV-1a */
    const char *const words[] = {st_data_in_use(), "/", stage_id ? stage_id : ""};
    for (int w = 0; w < 3; w++) {
        for (const char *c = words[w]; *c; c++) {
            h = (h ^ (uint8_t)*c) * 1099511628211u;
        }
    }
    return h;
}

/* The stage's offset, or NULL while the yaw is not lined up with it */
static double *lined(const char *stage_id) {
    const unsigned run = st_platform_attitude().run;
    if (run != s_run) {                                 /* started again: its zero is another */
        s_run = run;
        s_n = 0;
    }
    const uint64_t key = key_of(stage_id);
    for (int i = 0; i < s_n; i++) {
        if (s_lined[i].stage == key) {
            return &s_lined[i].offset;
        }
    }
    return NULL;
}

static void line_up(const char *stage_id, double offset) {
    double *is = lined(stage_id);
    if (is) {
        *is = offset;
        return;
    }
    if (s_n == LINED_MAX) {
        memmove(s_lined, s_lined + 1, (LINED_MAX - 1) * sizeof s_lined[0]);
        s_n--;
    }
    s_lined[s_n++] = (lined_t){key_of(stage_id), offset};
}

/* A north given by hand since the sensor started: it holds for every stage until another is given */
static bool north_given(double *offset, const char **how) {
    static st_north_t n;
    n = st_platform_north();
    *offset = n.offset_deg;
    *how = n.how;
    return n.set && strcmp(n.how, ST_NORTH_COMPASS) != 0;
}

int st_aim_reference(const st_stage_t *st) {
    for (int i = 0; i < st->n; i++) {
        if (st->t[i].has_bearing) {
            return i;
        }
    }
    return -1;
}

/* The yaw counts among the stage's directions: lined up, and it still has one */
static double *counts(const st_stage_t *st) {
    return st->s && st_aim_reference(st) >= 0 ? lined(st->s->id) : NULL;
}

st_aim_t st_aim_what(const st_stage_t *st, int target) {
    const st_compass_t c = st_platform_compass();
    const bool wind = target < 0 || target >= st->n;
    const int ref = st_aim_reference(st);
    double offset;
    const char *how;
    if (!st_platform_attitude().known || (c.fitted && !c.upright)) {
        return ST_AIM_NO_WAY;
    }
    if (counts(st)) {
        return ST_AIM_SET;
    }
    if (ref >= 0) {
        return !wind && st->t[target].has_bearing ? ST_AIM_AS_BEFORE : ST_AIM_OTHER_FIRST;
    }
    if (north_given(&offset, &how)) {
        return ST_AIM_SET;
    }
    if (wind) {
        return ST_AIM_NO_TARGET;
    }
    return c.fitted && !c.bearing_known ? ST_AIM_NO_WAY : ST_AIM_SET;
}

bool st_aim_now(const st_stage_t *st, double *deg) {
    const st_attitude_t a = st_platform_attitude();
    const st_compass_t c = st_platform_compass();
    const double *is = counts(st);
    double offset;
    const char *how;
    if (!a.known || (c.fitted && !c.upright)) {
        return false;
    }
    if (is || north_given(&offset, &how)) {
        *deg = wrap360(a.yaw_deg + (is ? *is : offset));
        return true;
    }
    if (c.fitted) {                                     /* before the yaw counts, the compass's own */
        *deg = c.bearing_deg;
        return c.bearing_known;
    }
    *deg = wrap360(a.yaw_deg);
    return st_aim_reference(st) < 0;
}

bool st_aim_target(int stage, int target) {
    st_stage_t st;
    st_data_stage(stage, &st);
    const st_aim_t what = target >= 0 && target < st.n ? st_aim_what(&st, target) : ST_AIM_NO_WAY;
    if (what != ST_AIM_SET && what != ST_AIM_AS_BEFORE) {
        return false;
    }
    const st_attitude_t a = st_platform_attitude();
    const double *is = counts(&st);
    double deg;
    if (is) {
        deg = a.yaw_deg + *is;
    } else {
        double offset = 0;
        const char *how = NULL;
        const bool given = north_given(&offset, &how);
        if (what == ST_AIM_AS_BEFORE) {
            const double kept = st.t[target].bearing_deg;
            if (given) {                                /* the last given wins: the others turn with this one */
                st_data_turn(stage, a.yaw_deg + offset - kept, how);
            } else {
                offset = kept - a.yaw_deg;
            }
        } else {                                        /* the stage's frame starts */
            const st_compass_t c = st_platform_compass();
            if (!given) {
                offset = c.fitted ? c.bearing_deg - a.yaw_deg : 0;
                how = c.fitted ? ST_NORTH_COMPASS : NULL;
                if (c.fitted) {
                    st_platform_set_north(wrap360(offset), how);
                }
            }
            st_data_turn(stage, 0, how);
        }
        line_up(st.s->id, offset);
        deg = a.yaw_deg + offset;
    }
    return st_data_set_bearing(stage, st.t[target].t->id, deg, true, a.inclination_deg);
}

/* The wind given at a stage, in the yaw's own degrees where it counts: whatever turns the stage's directions then turns
 * the wind with them. `line`: the reference's */
static void give_wind(st_wind_t w, double from, double line, const double *offset) {
    w.known = true;
    w.has_line = true;
    w.aimed_run = offset ? st_platform_attitude().run : 0;
    w.from_deg = wrap360(from - (offset ? *offset : 0));
    w.line_deg = wrap360(line - (offset ? *offset : 0));
    st_platform_set_wind(&w);
}

bool st_aim_wind(int stage) {
    st_stage_t st;
    st_data_stage(stage, &st);
    if (st_aim_what(&st, ST_AIM_WIND) != ST_AIM_SET) {
        return false;
    }
    double offset;
    const char *how;
    const double yaw = st_platform_attitude().yaw_deg, *is = counts(&st);
    if (is) {
        give_wind(st_platform_wind(), yaw + *is, st.t[st_aim_reference(&st)].bearing_deg, is);
    } else {                                            /* north given, no target yet: its line is taken to be north */
        north_given(&offset, &how);
        give_wind(st_platform_wind(), yaw + offset, 0, &offset);
    }
    return true;
}

void st_aim_wind_at(int stage, double right_deg) {
    st_stage_t st;
    st_data_stage(stage, &st);
    st_wind_t w = st_platform_wind();
    const int ref = st_aim_reference(&st);
    if (ref < 0) {                                      /* on the line it was read against, or from north */
        const st_wind_t now = st_aim_wind_for(&st, w);
        w.from_deg = wrap360((now.has_line ? now.line_deg : 0) + right_deg);
        w.line_deg = now.line_deg;
        w.has_line = now.has_line;
        w.aimed_run = 0;
        w.known = true;
        st_platform_set_wind(&w);
        return;
    }
    const double line = st.t[ref].bearing_deg;
    if (st.north && !counts(&st)) {                     /* a bearing, for every stage's */
        w.known = true;
        w.from_deg = wrap360(line + right_deg);
        w.has_line = false;
        w.aimed_run = 0;
        st_platform_set_wind(&w);
    } else {
        give_wind(w, line + right_deg, line, counts(&st));
    }
}

void st_aim_type(int stage, int target, double deg) {
    st_stage_t st;
    st_data_stage(stage, &st);
    if (target < 0 || target >= st.n) {
        return;
    }
    const int ref = st_aim_reference(&st);
    double offset;
    const char *how;
    if (ref < 0) {                                      /* the stage's frame starts, with a north given or without */
        const bool given = north_given(&offset, &how);
        st_data_turn(stage, 0, given ? how : NULL);
        if (given) {
            line_up(st.s->id, offset);
        }
    }
    st_data_set_bearing(stage, st.t[target].t->id, st.north || ref < 0 ? deg : st.t[ref].bearing_deg + deg, false, 0);
}

void st_aim_north(double this_way_deg) {
    const st_attitude_t a = st_platform_attitude();
    const match_t *m = st_data_match();
    if (!a.known) {
        return;
    }
    const double offset = this_way_deg - a.yaw_deg;
    st_platform_set_north(wrap360(offset), ST_NORTH_TYPED);
    lined_t kept[LINED_MAX];
    int n = 0;
    for (int i = 0; m && i < m->n_stages; i++) {
        double *is = lined(m->stages[i].id);
        if (is && n < LINED_MAX) {
            st_data_turn(i, offset - *is, ST_NORTH_TYPED);
            *is = offset;                               /* two stages of one number are one here */
            kept[n++] = (lined_t){key_of(m->stages[i].id), offset};
        }
    }
    memcpy(s_lined, kept, (size_t)n * sizeof kept[0]);  /* another match's stages, not here to be turned, line up again */
    s_n = n;
}

st_wind_t st_aim_wind_for(const st_stage_t *st, st_wind_t w) {
    const int ref = st_aim_reference(st);
    const double *is = counts(st);
    double offset;
    if (w.aimed_run && w.aimed_run == st_platform_attitude().run) {
        const st_north_t n = st_platform_north();
        if (is || (ref < 0 && n.set)) {
            offset = is ? *is : n.offset_deg;
            w.from_deg = wrap360(w.from_deg + offset);
            w.has_line = false;
            return w;
        }
    }
    if (ref >= 0 && (w.has_line || !st->north)) {
        w.from_deg = wrap360(st->t[ref].bearing_deg + w.from_deg - (w.has_line ? w.line_deg : 0));
        w.has_line = false;
    }
    return w;
}

bool st_aim_wind_bearing(const st_wind_t *w, double *deg) {
    *deg = w->from_deg;
    if (!w->aimed_run) {
        return true;
    }
    const st_north_t n = st_platform_north();
    if (w->aimed_run != st_platform_attitude().run || !n.set) {
        *deg = wrap180(w->from_deg - w->line_deg);
        return false;
    }
    *deg = wrap360(w->from_deg + n.offset_deg);
    return true;
}
