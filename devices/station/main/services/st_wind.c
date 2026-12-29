#include "st_wind.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define READINGS_MAX 600                    /* ten minutes at one a second, the most the Kestrel is asked */
#define KEPT_MS (10 * 60 * 1000)
#define RAD (3.14159265358979 / 180)

typedef struct {
    int64_t at;
    float speed, gust, from, line;
} told_t;

static told_t *s_told;                      /* a ring: s_n of them, the newest at s_newest */
static int s_n, s_newest = -1;
static struct {
    st_wind_t w;                            /* known while there is one */
    bool stays;                             /* by hand: no reading takes its place */
    int64_t at;                             /* taken from the Kestrel: readings since then do */
} s_given;
static int s_window;

int st_wind_window(void) {
    if (!s_window) {
        char v[8];
        int m = st_platform_setting("wind_window", v, sizeof v) ? atoi(v) : 2;
        s_window = m == 5 || m == 10 ? m : 2;
    }
    return s_window;
}

void st_wind_set_window(int minutes) {
    char v[8];
    s_window = minutes;
    snprintf(v, sizeof v, "%d", minutes);
    st_platform_set_setting("wind_window", v);
}

static const told_t *told(int back) {       /* the newest first */
    return &s_told[(s_newest - back + READINGS_MAX) % READINGS_MAX];
}

static double apart(double a, double b) {
    return fabs(remainder(a - b, 360));
}

bool st_wind_told(int64_t now, double speed_ms, double gust_ms, double from_deg, double line_deg) {
    if (!s_told) {
        s_told = st_platform_big(READINGS_MAX * sizeof *s_told);
        if (!s_told) {
            return false;
        }
    }
    if (s_n) {
        const told_t *t = told(0);
        if (fabs(t->speed - speed_ms) < 0.05 && fabs(t->gust - gust_ms) < 0.05 && apart(t->from, from_deg) < 0.5) {
            return false;
        }
    }
    s_newest = (s_newest + 1) % READINGS_MAX;
    s_n += s_n < READINGS_MAX;
    s_told[s_newest] = (told_t){now, (float)speed_ms, (float)gust_ms, (float)from_deg, (float)line_deg};
    return true;
}

static void give(const st_wind_t *w, bool stays, int64_t at) {
    s_given.w = *w;
    s_given.w.known = true;
    s_given.w.readings = 0;
    s_given.stays = stays;
    s_given.at = at;
}

void st_wind_by_hand(const st_wind_t *w) {
    give(w, true, 0);
}

void st_wind_taken(int64_t now, const st_wind_t *w) {
    give(w, false, now);
}

void st_wind_follow(void) {
    if (s_given.stays) {
        s_given.stays = false;
        s_given.at = s_n ? told(0)->at - 1 : 0;
    }
}

st_wind_t st_wind_in_use(int64_t now, int window_min) {
    st_wind_t w = {.window_min = window_min};
    if (!s_n || (s_given.w.known && (s_given.stays || told(0)->at <= s_given.at))) {
        w = s_given.w;
        w.window_min = window_min;
        return w;
    }
    double speed = 0, gust = 0, x = 0, y = 0;
    for (int i = 0; i < s_n; i++) {
        const told_t *t = told(i);
        if ((i > 0 && now - t->at > window_min * 60000LL) || (s_given.w.known && t->at <= s_given.at)) {
            break;
        }
        speed += t->speed;
        gust = t->gust > gust ? t->gust : gust;
        x += sin(t->from * RAD);
        y += cos(t->from * RAD);
        w.readings++;
    }
    w.known = true;
    w.speed_ms = speed / w.readings;
    w.gust_ms = gust > w.speed_ms ? gust : w.speed_ms;
    w.from_deg = fmod(atan2(x, y) / RAD + 360, 360);
    w.has_line = true;
    w.line_deg = told(0)->line;
    return w;
}

int st_wind_readings(int64_t now, st_reading_t *out, int max) {
    int n = 0;
    while (n < s_n && n < max && now - told(n)->at <= KEPT_MS) {
        n++;
    }
    for (int i = 0; i < n; i++) {
        const told_t *t = told(n - 1 - i);
        out[i] = (st_reading_t){.ago_min = (now - t->at) / 60000.0, .speed_ms = t->speed, .has_bearing = true,
                                .from_deg = t->from};
    }
    return n;
}
