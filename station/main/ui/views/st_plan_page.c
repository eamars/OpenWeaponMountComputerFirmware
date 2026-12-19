/*
 * 35.10 How to shoot: the dope says where each target is for this rifle in this weather; how to shoot it is the
 * shooter's call. Three ways down the left with what each costs, what to dial before the start under them; each shot
 * on the right, its row on the rifle, its dial or its hold. The shooter chooses; the station does the sums.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "st_data.h"
#include "st_holds.h"
#include "st_icons.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_views.h"

#define WW 360
#define RX (ST_X0 + WW + ST_GAP)
#define RW (ST_CW - WW - ST_GAP)

static const int COLS[4] = {64, 224, 144, RW - 64 - 224 - 144};

/* The plan being made: kept until Done */
static struct {
    int stage;
    st_way_t way;
    bool dial[ST_SHOTS_MAX];
    int ring;                   /* the keys' place: -1..-3 a way, 0.. a shot */
} s_p = {.stage = -1};

typedef struct {
    st_shot_t shot;
    double range_m;
    bool known;                 /* its dope worked out */
    st_hold_t dope;
} plan_row_t;

static int rows_of(int stage, plan_row_t *rows) {
    st_shot_t shots[ST_SHOTS_MAX];
    int n = st_data_shots(stage, shots, ST_SHOTS_MAX);
    st_stage_t st;
    st_data_stage(stage, &st);
    st_wind_t w = st_platform_wind();
    double ref = st.n > 0 && st.t[0].has_bearing ? st.t[0].bearing_deg : 0;
    for (int i = 0; i < n; i++) {
        memset(&rows[i], 0, sizeof rows[i]);
        rows[i].shot = shots[i];
        for (int k = 0; k < st.n; k++) {
            const st_target_t *t = &st.t[k];
            if (strcmp(t->t->id, shots[i].target) != 0 || !t->range.set) {
                continue;
            }
            rows[i].range_m = match_range_m(t->range);
            double line = t->has_bearing ? t->bearing_deg : ref;
            rows[i].known = w.known && st_holds_for(rows[i].range_m, w.speed_ms, w.gust_ms, w.from_deg - line,
                                                    &rows[i].dope);
        }
    }
    return n;
}

/* A way sets each shot to dial or hold */
static void apply_way(st_way_t way, int n) {
    for (int i = 0; i < n; i++) {
        s_p.dial[i] = way == ST_WAY_EACH || (way == ST_WAY_ONCE && i == 0);
    }
}

/* The turret stays where it was last dialled; a shot held is the dope less the turret. Each shot's hold, the number
 * of moves and the largest hold. */
static void sums(const plan_row_t *rows, int n, const bool *dial, double *hold, double *turret_at, int *moves,
                 double *most) {
    double turret = 0;
    *moves = 0;
    *most = 0;
    for (int i = 0; i < n; i++) {
        double d = rows[i].known ? round(rows[i].dope.drop * 10) / 10 : 0;
        if (dial[i]) {
            turret = d;
            (*moves)++;
        }
        turret_at[i] = turret;
        hold[i] = round((d - turret) * 10) / 10;
        *most = fmax(*most, fabs(hold[i]));
    }
}

static void way_facts(const plan_row_t *rows, int n, st_way_t way, char *out, int len) {
    bool dial[ST_SHOTS_MAX];
    double hold[ST_SHOTS_MAX], turret[ST_SHOTS_MAX], most;
    int moves;
    for (int i = 0; i < n; i++) {
        dial[i] = way == ST_WAY_EACH || (way == ST_WAY_ONCE && i == 0);
    }
    sums(rows, n, dial, hold, turret, &moves, &most);
    char m[16];
    snprintf(m, sizeof m, moves == 0 ? "no moves" : moves == 1 ? "1 move" : "%d moves", moves);
    if (most > 0) {
        snprintf(out, len, "%s \xe2\x80\xa2 holds to %.1f", m, most);
    } else {
        snprintf(out, len, "%s \xe2\x80\xa2 no holds", m);
    }
}

static void back_tap(void *arg) {
    (void)arg;
    s_p.stage = -1;
    st_nav_back();
}

static void done_tap(void *arg) {
    (void)arg;
    plan_row_t rows[ST_SHOTS_MAX];
    int n = rows_of(s_p.stage, rows);
    if (s_p.way != ST_WAY_NONE) {
        st_data_set_plan(s_p.stage, s_p.way, s_p.dial, n);
    }
    s_p.stage = -1;
    st_nav_back();
}

static void way_tap(void *arg) {
    plan_row_t rows[ST_SHOTS_MAX];
    s_p.way = (st_way_t)(intptr_t)arg;
    apply_way(s_p.way, rows_of(s_p.stage, rows));
    st_nav_refresh();
}

static void shot_tap(void *arg) {
    int i = (int)(intptr_t)arg;
    s_p.dial[i] = !s_p.dial[i];             /* a way only sets each shot; any one can be switched */
    st_nav_refresh();
}

static void build(lv_obj_t *scr, int stage) {
    st_rail(scr, ST_PART_MATCH);
    plan_row_t rows[ST_SHOTS_MAX];
    int n = rows_of(stage, rows);
    if (s_p.stage != stage) {
        s_p.stage = stage;
        s_p.way = st_data_plan(stage, s_p.dial, ST_SHOTS_MAX);
        if (s_p.way == ST_WAY_NONE) {
            s_p.way = ST_WAY_ONCE;          /* shown, not kept until Done */
            apply_way(s_p.way, n);
        }
        s_p.ring = -1 - (int)s_p.way;
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    char title[48], sub[96];
    snprintf(title, sizeof title, "How to shoot stage %s", st.s->id);
    snprintf(sub, sizeof sub, "%s", st.s->name ? st.s->name : "");
    if (st.s->rounds >= 0) {
        size_t at = strlen(sub);
        snprintf(sub + at, sizeof sub - at, "%s%d rounds", at ? " \xe2\x80\xa2 " : "", st.s->rounds);
    }
    if (st.s->time.has_s) {
        size_t at = strlen(sub);
        snprintf(sub + at, sizeof sub - at, " \xe2\x80\xa2 %g s", st.s->time.s);
    }
    st_on_tap(st_back(scr, ST_X0, ST_EDGE), back_tap, NULL);
    st_page_title(scr, ST_X0 + 96 + ST_GAP, ST_EDGE, ST_CW - 96 - 240 - 3 * ST_GAP, title, sub, 32);
    lv_obj_t *done = st_card(scr, ST_X0 + ST_CW - 240, ST_EDGE, 240, 96, st_c->main, true);
    st_centred(done, "Done", 30, st_c->on, NULL, st_c->on, ST_CAP);
    st_on_tap(done, done_tap, NULL);

    /* the three ways, each with what it costs */
    for (int i = 0; i < ST_WAYS; i++) {
        lv_obj_t *c = st_card(scr, ST_X0, 128 + i * (96 + ST_GAP), WW, 96, st_c->card, true);
        if ((int)s_p.way == i) {
            lv_obj_align(st_icon(c, &st_icon_check, st_c->ink), LV_ALIGN_LEFT_MID, 14, 0);
        }
        lv_obj_t *col = st_stacked(st_box(c, 14 + 28 + 8, 0, WW - 14 - 28 - 8 - 14, 96), 0);
        lv_obj_set_event_bubble(lv_obj_get_parent(col), true);
        lv_obj_set_style_pad_row(col, 0, 0);
        char facts[48];
        way_facts(rows, n, (st_way_t)i, facts, sizeof facts);
        st_line(col, st_way_names[i], ST_BODY, st_c->ink, 0);
        st_line(col, facts, ST_CAP, st_c->caption, 0);
        st_on_tap(c, way_tap, (void *)(intptr_t)i);
        st_focus_add(c, s_p.ring == -1 - i);
    }
    double hold[ST_SHOTS_MAX], turret[ST_SHOTS_MAX], most;
    int moves;
    sums(rows, n, s_p.dial, hold, turret, &moves, &most);
    int first = -1;
    for (int i = 0; i < n && first < 0; i++) {
        first = s_p.dial[i] ? i : -1;
    }
    lv_obj_t *before = st_stacked(st_box(scr, ST_X0, 464, WW, 176), 20);
    lv_obj_set_style_pad_row(before, 4, 0);
    st_line(before, "Before the start", ST_CAP, st_c->caption, 0);
    char b[24];
    if (first >= 0 && rows[first].known) {
        snprintf(b, sizeof b, "Dial %.1f", turret[first]);
    } else {
        snprintf(b, sizeof b, "Turret at zero");
    }
    st_line(before, b, ST_VALUE, st_c->ink, 0);
    st_line(before, "the rifle can't show it", ST_CAP, st_c->caption, 0);

    /* each shot: its row on the rifle (equal holds share one), the turret, the hold */
    lv_obj_t *list = st_box(scr, RX, 128, RW, 640 - 128);
    lv_obj_set_scrollable(list, n > 5);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    char keys_seen[ST_SHOTS_MAX][24];
    int letters = 0;
    for (int i = 0; i < n; i++) {
        const plan_row_t *r = &rows[i];
        lv_obj_t *row = st_card(list, 0, i * 104, RW, 96, st_c->card, true);
        st_on_tap(row, shot_tap, (void *)(intptr_t)i);
        st_focus_add(row, false);
        int xs[4] = {0, COLS[0], COLS[0] + COLS[1], COLS[0] + COLS[1] + COLS[2]};
        lv_obj_t *cells[4];
        for (int k = 0; k < 4; k++) {
            cells[k] = st_box(row, xs[k], 0, COLS[k], 96);
            lv_obj_set_event_bubble(cells[k], true);
        }
        char wind[16] = "", dope[40], what[40], letter[4] = "\xe2\x80\x93";
        if (r->known) {
            snprintf(wind, sizeof wind, "%c%.1f", r->dope.right ? 'R' : 'L', r->dope.wind);
            char key[24];
            snprintf(key, sizeof key, "%.1f %s", hold[i], wind);
            int at = -1;
            for (int k = 0; k < letters; k++) {
                at = strcmp(keys_seen[k], key) == 0 ? k : at;
            }
            if (at < 0) {
                at = letters;
                st_copy(keys_seen[letters++], sizeof keys_seen[0], key);
            }
            snprintf(letter, sizeof letter, "%c", 'A' + at);
        }
        st_line(st_stacked(cells[0], 16), letter, ST_VALUE, st_c->ink, 0);
        lv_obj_t *c1 = st_stacked(cells[1], 12);
        lv_obj_set_style_pad_row(c1, 0, 0);
        snprintf(what, sizeof what, "%s \xc3\x97%d \xe2\x80\xa2 %.0f m", r->shot.target, r->shot.rounds, r->range_m);
        st_line(c1, what, ST_BODY, st_c->ink, COLS[1] - 24);
        if (r->known) {
            snprintf(dope, sizeof dope, "dope %.1f \xe2\x80\xa2 %s", r->dope.drop, wind);
            st_line(c1, dope, ST_CAP, st_c->caption, 0);
        }
        lv_obj_t *c2 = st_stacked(cells[2], 12);
        if (s_p.dial[i] && r->known) {
            char d[16];
            snprintf(d, sizeof d, "Dial %.1f", turret[i]);
            st_line(c2, d, ST_BODY, st_c->ink, 0);
        } else {
            st_line(c2, "stays", ST_BODY, st_c->caption, 0);
        }
        if (r->known) {
            char h[32];
            if (hold[i] == 0) {
                snprintf(h, sizeof h, "dialled \xe2\x80\xa2 %s", wind);
            } else {
                snprintf(h, sizeof h, "%.1f %s \xe2\x80\xa2 %s", fabs(hold[i]), hold[i] > 0 ? "up" : "down", wind);
            }
            st_line(st_stacked(cells[3], 12), h, ST_VALUE, hold[i] == 0 ? st_c->caption : st_c->ink, COLS[3] - 24);
        }
    }
    const char *keys[] = {"\xe2\x86\x91 \xe2\x86\x93", "the ways, then the shots", "Enter",
                          "pick the way, or dial or hold the shot", "Esc", "back", NULL};
    st_key_strip(scr, keys);
}

static bool key(uint32_t k, int stage) {
    (void)stage;
    if (k == LV_KEY_ESC) {
        s_p.stage = -1;
    }
    return false;
}

const st_page_t st_page_plan = {.name = "plan", .part = ST_PART_MATCH, .build = build, .key = key};
