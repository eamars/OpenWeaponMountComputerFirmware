/*
 * The station's Xero on a PC (tools/sim): no radio. Board 35.34's four made-up sessions, today's by the world's date. Left to
 * itself, as in the window, it is found after 2 s and its sessions come one after another; {xero:<moment>} among a page's keys
 * puts it at a moment of its work and keeps it there (sim_xero).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "sim_station.h"
#include "st_platform.h"
#include "st_xero.h"

#define LISTED 49

static const float FIRST[] = {308.1f, 309.4f, 314.6f, 311.9f, 315.8f, 312.2f, 317.0f, 313.4f, 310.7f, 314.1f,
                              316.3f, 312.8f, 309.9f, 313.7f, 315.2f, 311.3f, 318.1f, 313.0f, 314.9f, 312.5f};
static const float FEW[] = {309.2f, 317.4f, 313.1f}, ONE[] = {312.4f};
static const float OTHERS[] = {826.4f, 829.9f, 831.2f, 828.0f, 827.1f, 830.6f, 829.3f, 832.0f, 828.8f, 827.7f, 830.1f, 829.5f};
static const float FIVE[] = {830.2f, 832.4f, 829.8f, 831.9f, 830.7f};
static float s_many[100];

static const struct {
    int day, minute;            /* days before today, and the minute of that day */
    const float *v;
    int n;
    float sure;
} MADE[] = {{0, 920, FIRST, 20, 1.18f}, {0, 892, FEW, 3, 10.2f}, {68, 641, OTHERS, 12, 1.06f}, {68, 605, FIVE, 5, 1.39f},
            {441, 545, ONE, 1, 0}, {800, 700, s_many, 100, 0.55f}};
#define N_MADE 6

static st_xero_status_t s = {.paired_on = "2026-12-30"};
static bool s_held;             /* put at a moment by sim_xero */
static uint32_t s_since;

static void to(st_xero_state_t state, st_xero_why_t why, int sessions) {
    s.state = state;
    s.why = why;
    s.sessions = sessions;
    s.listed = sessions ? LISTED : 0;
    s.read = sessions;
    s.seq++;
    s_since = lv_tick_get();
}

void st_xero_status(st_xero_status_t *out) {
    const uint32_t ms = lv_tick_elaps(s_since);
    if (!s_held && s.state == ST_X_LOOKING && ms > 2000) {
        to(ST_X_READING, ST_XF_NONE, 1);
    } else if (!s_held && s.state == ST_X_READING && ms > 700) {
        s.sessions < N_MADE ? to(ST_X_READING, ST_XF_NONE, s.sessions + 1) : to(ST_X_DONE, ST_XF_NONE, N_MADE);
    } else if (!s_held && s.state == ST_X_PAIRING && ms > 3000) {
        s.number = 482913;
        to(ST_X_NUMBER, ST_XF_NONE, 0);
    } else if (!s_held && s.state == ST_X_NUMBER && s.answered && ms > 1000) {
        s.paired = true;
        st_platform_date(s.paired_on);
        to(ST_X_DONE, ST_XF_NONE, 0);
    }
    *out = s;
}

void sim_xero(const char *moment) {
    static const struct {
        const char *word;
        st_xero_state_t state;
        st_xero_why_t why;
        int sessions;
    } AT[] = {{"paired", ST_X_IDLE, ST_XF_NONE, 0}, {"none", ST_X_IDLE, ST_XF_NONE, 0},
              {"looking", ST_X_LOOKING, ST_XF_NONE, 0}, {"reading", ST_X_READING, ST_XF_NONE, 3},
              {"done", ST_X_DONE, ST_XF_NONE, N_MADE}, {"midway", ST_X_FAILED, ST_XF_LOST, N_MADE},
              {"away", ST_X_FAILED, ST_XF_SILENT, 0}, {"forgotten", ST_X_FAILED, ST_XF_FORGOTTEN, 0},
              {"pairing", ST_X_PAIRING, ST_XF_NONE, 0}, {"number", ST_X_NUMBER, ST_XF_NONE, 0},
              {"answered", ST_X_NUMBER, ST_XF_NONE, 0}, {"refused", ST_X_FAILED, ST_XF_REFUSED, 0},
              {"none_offers", ST_X_FAILED, ST_XF_SILENT, 0}, {"empty", ST_X_DONE, ST_XF_NONE, 0}};
    for (size_t i = 0; i < sizeof AT / sizeof AT[0]; i++) {
        if (strcmp(AT[i].word, moment) == 0) {
            s_held = true;
            s.paired = strcmp(moment, "none") != 0;
            s.number = 482913;
            s.answered = strcmp(moment, "answered") == 0;
            to(AT[i].state, AT[i].why, AT[i].sessions);
            return;
        }
    }
    fprintf(stderr, "no such moment of the Xero: %s\n", moment);
}

void st_xero_pair(void) {
    s_held = false;
    s.answered = false;
    to(ST_X_PAIRING, ST_XF_NONE, 0);
}

void st_xero_answer(bool same) {
    s.answered = same;
    if (!same) {
        to(ST_X_FAILED, ST_XF_REFUSED, 0);
    }
    s.seq++;
}

void st_xero_read(bool go_on) {
    s_held = false;
    to(ST_X_LOOKING, ST_XF_NONE, go_on ? s.sessions : 0);
}

/* Days since 1970 of a date, by the calendar's own rule (Howard Hinnant's) */
static int64_t days(int y, int m, int d) {
    y -= m <= 2;
    const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return (int64_t)era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

bool st_xero_session(int i, xero_session_t *out) {
    char today[11];
    int y = 2027, m = 3, d = 6;
    if (i < 0 || i >= s.sessions || i >= N_MADE) {
        return false;
    }
    st_platform_date(today);
    sscanf(today, "%d-%d-%d", &y, &m, &d);
    memset(out, 0, sizeof *out);
    out->when = (days(y, m, d) - MADE[i].day) * 86400 + MADE[i].minute * 60;
    out->shots = MADE[i].n;
    for (int k = 0; k < 100; k++) {
        s_many[k] = FIRST[(k * 7 + k / 20) % 20] + 0.1f * (float)(k % 9);
    }
    double sum = 0, off = 0;
    out->slowest = out->fastest = MADE[i].v[0];
    for (int k = 0; k < out->shots; k++) {
        const float v = MADE[i].v[k];
        out->speed[k] = v;
        sum += v;
        out->slowest = v < out->slowest ? v : out->slowest;
        out->fastest = v > out->fastest ? v : out->fastest;
    }
    out->average = (float)(sum / out->shots);
    for (int k = 0; k < out->shots; k++) {
        off += (out->speed[k] - out->average) * (out->speed[k] - out->average);
    }
    out->sd = (float)sqrt(off / out->shots);
    out->sure = MADE[i].sure;
    return true;
}

void st_xero_stop(void) {
    s_held = false;
    to(ST_X_IDLE, ST_XF_NONE, s.sessions);
}

void st_xero_forget(void) {
    s.paired = false;
    st_xero_stop();
}
