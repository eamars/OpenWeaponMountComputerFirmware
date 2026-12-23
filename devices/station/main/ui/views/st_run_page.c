/*
 * 35.14 A stage shot on the move: the way through it in the stage page's place, its places a list beside the stage from
 * above, the magazine its last row; the plans to pick from; the walk, a place at a time; and the shooter's own plan,
 * made on the drawing: a touch on the ground is where they stand, a touch on a target shoots it from there.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_number.h"
#include "st_pictures.h"
#include "st_run.h"
#include "st_squad.h"
#include "st_views.h"

#define STEP (ST_LIST_ROW_H + ST_GAP)
#define DISC 44

static ST_LARGE st_run_t s_runs[ST_RUNS_MAX];            /* the LVGL task's: read again as each page is made */
static int s_n, s_used;
static st_number_t s_mag = {.field = -1};       /* the magazine, typed in its row */

static void runs_read(int stage) {
    s_n = st_run_list(stage, s_runs, ST_RUNS_MAX, &s_used);
}

static const match_stage_t *printed(int stage) {
    return &st_data_match()->stages[stage];
}

static void open_plans(void *arg) {
    st_nav_go(&st_page_run_plans, (int)(intptr_t)arg);
}

static void open_walk(void *arg) {
    st_nav_go(&st_page_run_walk, (int)(intptr_t)arg);
}

static void open_own(void *arg) {
    st_nav_go(&st_page_run_own, (int)(intptr_t)arg);
}

static void open_squad(void *arg) {
    st_nav_go(&st_page_squad, (int)(intptr_t)arg);
}

static lv_obj_t *picture_h(lv_obj_t *scr, int stage, const match_route_t *route, int h) {
    const match_view_opts_t opts = {.fonts = {st_font(24), st_font(32), st_font(40), st_font(48)}, .route = route,
                                    .mark = st_c->accent, .number = st_font(24)};
    lv_obj_t *p = st_panel(scr, ST_DETAIL_X, ST_BODY_Y, ST_DETAIL_W, h);
    match_view_picture(p, printed(stage), &opts);
    return p;
}

static lv_obj_t *picture(lv_obj_t *scr, int stage, const match_route_t *route) {
    return picture_h(scr, stage, route, ST_BODY_ACT_H);
}

/* A place's number, as on the drawing */
static void disc(lv_obj_t *row, int number) {
    char t[4];
    lv_obj_t *d = st_box(row, 16, (ST_LIST_ROW_H - DISC) / 2, DISC, DISC);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(d, st_c->ink, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_event_bubble(d, true);
    snprintf(t, sizeof t, "%d", number % 100);
    lv_obj_center(st_line(d, t, ST_CAP, st_c->screen, 0));
}

static void targets_words(const match_stage_t *s, const st_run_place_t *p, char *out, size_t len) {
    out[0] = 0;
    for (int k = 0; k < p->n; k++) {
        const size_t at = strlen(out);
        snprintf(out + at, len - at, "%s%s", at ? " " : "", s->targets[p->t[k]].id);
    }
}

static lv_obj_t *place_row(lv_obj_t *list, const match_stage_t *s, const st_run_t *run, const st_run_load_t *load, int i,
                           bool open) {
    char ids[96], words[128];
    lv_obj_t *r = st_card(list, 0, i * STEP, ST_LIST_ROW_W, ST_LIST_ROW_H, open ? st_c->current : st_c->card, open);
    disc(r, i + 1);
    lv_obj_t *mid = st_box(r, 16 + DISC + 12, 0, ST_LIST_ROW_W - 16 - DISC - 12 - 12, ST_LIST_ROW_H);
    lv_obj_set_event_bubble(mid, true);
    lv_obj_t *col = st_stacked(mid, 0);
    lv_obj_set_style_pad_row(col, 2, 0);
    st_line(col, run->p[i].name, ST_BODY, st_c->ink, ST_LIST_ROW_W - 100);
    targets_words(s, &run->p[i], ids, sizeof ids);
    lv_obj_t *line = st_run(col, 8);
    if (load->reload[i]) {
        st_tag_tight(line, "Reload first", ST_CAP);
        snprintf(words, sizeof words, "%d rounds", load->rounds[i]);
    } else if (run->p[i].n == 0) {
        snprintf(words, sizeof words, "nothing shot from here yet");
    } else {
        snprintf(words, sizeof words, "%s \xe2\x80\xa2 %d round%s", ids, load->rounds[i], load->rounds[i] == 1 ? "" : "s");
    }
    st_line(line, words, ST_CAP, st_c->caption, load->reload[i] ? 0 : ST_LIST_ROW_W - 100);
    return r;
}

/* ---- the magazine, the list's last row ----------------------------------------------------------------------------- */

static void mag_open(void *arg) {
    (void)arg;
    st_number_open(&s_mag, 0);
    st_nav_refresh();
}

static void mag_key(uint32_t k) {
    if (st_number_key(&s_mag, k, false)) {
        return;
    }
    if (k == LV_KEY_ENTER && s_mag.typed[0]) {
        if (atoi(s_mag.typed) < 1 || atoi(s_mag.typed) > 200) {
            st_copy(s_mag.refused, sizeof s_mag.refused, "1 to 200");
            st_nav_refresh();
            return;
        }
        st_run_set_magazine(atoi(s_mag.typed));
    }
    if (k == LV_KEY_ENTER || k == LV_KEY_ESC) {
        st_number_open(&s_mag, -1);
        st_nav_refresh();
    }
}

static bool mag_taken(uint32_t k) {
    if (s_mag.field == 0 && (st_number_types(k) || k == LV_KEY_ENTER || k == LV_KEY_ESC)) {
        mag_key(k);
        return true;
    }
    return false;
}

static void mag_kept(char v[16]) {
    const int m = st_run_magazine();
    v[0] = 0;
    if (m > 0) {
        snprintf(v, 16, "%d", m);
    }
}

static void mag_row(lv_obj_t *list, int i, const st_run_load_t *load) {
    char v[16], words[48];
    const bool typing = st_number_typing(&s_mag, 0);
    mag_kept(v);
    lv_obj_t *r = st_card(list, 0, i * STEP, ST_LIST_ROW_W, ST_LIST_ROW_H, typing ? st_c->current : st_c->card, true);
    lv_obj_t *col = st_stacked(r, 16);
    lv_obj_set_style_pad_row(col, 2, 0);
    if (typing) {
        lv_obj_t *line = st_run(col, 12);
        st_line(line, "Magazine", ST_BODY, st_c->ink, 0);
        st_input_within(line, st_number_shown(&s_mag, 0, v), NULL, NULL, ST_BODY, st_number_kept(&s_mag));
        st_line(col, s_mag.refused[0] ? s_mag.refused : "rounds it takes", ST_CAP, st_c->caption, 0);
    } else if (v[0]) {
        snprintf(words, sizeof words, "Magazine %s", v);
        st_line(col, words, ST_BODY, st_c->ink, 0);
        snprintf(words, sizeof words, "%d round%s \xe2\x80\xa2 %d reload%s", load->total, load->total == 1 ? "" : "s",
                 load->reloads, load->reloads == 1 ? "" : "s");
        st_line(col, words, ST_CAP, st_c->caption, 0);
    } else {
        lv_obj_t *line = st_run(col, 12);
        st_line(line, "Magazine", ST_BODY, st_c->ink, 0);
        st_tag(line, "Rounds?", ST_CAP);
        st_line(col, "to say where to reload", ST_CAP, st_c->caption, 0);
    }
    st_on_tap(r, mag_open, NULL);
}

static void mag_pad(lv_obj_t *scr) {
    char v[16];
    mag_kept(v);
    st_number_pad(scr, &s_mag, "Rounds in the magazine", v, "", mag_key);
}

/* ---- in the stage page's place --------------------------------------------------------------------------------------- */

static void make_stage(lv_obj_t *scr, int stage) {
    const match_stage_t *s = printed(stage);
    const int wrong = st_matchbook_button(scr, stage, ST_BODY_Y + ST_BODY_ACT_H), h = ST_BODY_ACT_H - wrong;
    if (s_n == 0) {
        st_on_tap(st_action(scr, 0, 1, "Make a plan", "on the drawing", true), open_own, (void *)(intptr_t)stage);
        st_label(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_ROW_W, "No plan yet", ST_BODY, "where to stand, what to shoot", false);
        picture_h(scr, stage, NULL, h);
        return;
    }
    const st_run_t *run = &s_runs[s_used];
    const st_run_load_t load = st_run_load(s, run, st_run_magazine());
    char sub[32];
    if (s_n == 1) {
        snprintf(sub, sizeof sub, "%s", run->from == ST_RUN_OWN ? "my own" : "one");
    } else if (run->from == ST_RUN_AGENT) {
        snprintf(sub, sizeof sub, "%c of %d", run->title[0], s_n);
    } else {
        snprintf(sub, sizeof sub, "%s of %d", run->from == ST_RUN_OWN ? "my own" : "as printed", s_n);
    }
    if (st_squad_my_time(stage) > 0) {          /* once it is shot, what was shot takes the plans' place */
        st_on_tap(st_action(scr, 0, 2, "Squad", "time and score", false), open_squad, (void *)(intptr_t)stage);
    } else {
        st_on_tap(st_action(scr, 0, 2, "Plans", sub, false), open_plans, (void *)(intptr_t)stage);
    }
    st_on_tap(st_action(scr, 1, 2, "Walk it", "step by step", true), open_walk, (void *)(intptr_t)stage);
    lv_obj_t *list = st_list(scr, ST_BODY_Y, wrong ? ST_BODY_Y + h : st_list_foot(2));
    for (int i = 0; i < run->n; i++) {
        place_row(list, s, run, &load, i, false);
    }
    mag_row(list, run->n, &load);
    st_nav_list(list, s_mag.field == 0 ? lv_obj_get_child(list, run->n) : NULL);
    const match_route_t route = st_run_route(s, run, -1, true);
    picture_h(scr, stage, &route, h);
    char v[16];
    mag_kept(v);
    st_number_pad_typed(&s_mag, v);
}

void st_run_view(lv_obj_t *scr, int stage) {
    char title[96];
    if (!st_nav_again()) {
        st_number_open(&s_mag, -1);
    }
    runs_read(stage);
    st_stage_title(stage, title, sizeof title);
    st_frame(scr, title, ST_FRAME_BACK);
    st_number_body(scr, &s_mag, make_stage, stage);
    mag_pad(scr);
}

bool st_run_view_key(uint32_t k) {
    return mag_taken(k);
}

/* ---- the plans ------------------------------------------------------------------------------------------------------- */

static int s_open;                              /* the plan open */

static void plan_tap(void *arg) {
    s_open = (int)(intptr_t)arg;
    st_nav_refresh();
}

static void use_tap(void *arg) {
    if (st_run_use((int)(intptr_t)arg, &s_runs[s_open])) {
        st_nav_back();
    }
}

static void copy_own(void *arg) {
    const int stage = (int)(intptr_t)arg;
    st_run_own(stage, &s_runs[s_open]);
    st_nav_go(&st_page_run_own, stage);
}

static void own_tap(void *arg) {
    for (int i = 0; i < s_n; i++) {
        if (s_runs[i].from == ST_RUN_OWN && s_runs[s_open].from != ST_RUN_OWN) {
            st_ask("Start your own plan again?", NULL, "Start again", copy_own, arg);
            return;
        }
    }
    if (s_runs[s_open].from == ST_RUN_OWN) {
        st_nav_go(&st_page_run_own, (int)(intptr_t)arg);
    } else {
        copy_own(arg);
    }
}

static void build_plans(lv_obj_t *scr, int stage) {
    char title[64], sub[64], at[24];
    runs_read(stage);
    if (!st_nav_again()) {
        s_open = s_used < 0 ? 0 : s_used;
    }
    s_open = s_open < s_n ? s_open : 0;
    snprintf(title, sizeof title, "Plans \xe2\x80\xa2 %s %s", match_word(st_data_match()), printed(stage)->id);
    st_frame(scr, title, ST_FRAME_BACK);
    if (s_n == 0) {
        return;
    }
    const match_stage_t *s = printed(stage);
    const st_run_t *run = &s_runs[s_open];
    const bool own = run->from == ST_RUN_OWN;
    if (own) {
        snprintf(at, sizeof at, "on the drawing");
    } else if (run->from == ST_RUN_AGENT) {
        snprintf(at, sizeof at, "from %c", run->title[0]);
    } else {
        snprintf(at, sizeof at, "from the printed");
    }
    st_on_tap(st_action(scr, 0, 2, own ? "Change mine" : "Make my own", at, false), own_tap, (void *)(intptr_t)stage);
    if (s_open == s_used) {
        st_centred(st_standing(scr, 1, 2), "In use", ST_BODY, st_c->caption, NULL, st_c->caption, ST_CAP);
    } else {
        st_on_tap(st_action(scr, 1, 2, "Use this plan", NULL, true), use_tap, (void *)(intptr_t)stage);
    }
    lv_obj_t *list = st_list(scr, ST_BODY_Y, run->why[0] ? ST_BODY_Y + 3 * STEP - ST_GAP : st_list_foot(2));
    for (int i = 0; i < s_n; i++) {
        const st_run_load_t load = st_run_load(s, &s_runs[i], st_run_magazine());
        int k = snprintf(sub, sizeof sub, "%d place%s", s_runs[i].n, s_runs[i].n == 1 ? "" : "s");
        if (st_run_magazine() > 0) {
            k += snprintf(sub + k, sizeof sub - (size_t)k, " \xe2\x80\xa2 %d reload%s", load.reloads, load.reloads == 1 ? "" : "s");
        }
        if (s_runs[i].time_s > 0) {
            snprintf(sub + k, sizeof sub - (size_t)k, " \xe2\x80\xa2 about %.1f s", s_runs[i].time_s);
        }
        lv_obj_t *r = st_list_row(list, i, s_runs[i].title, sub, i == s_used, i == s_open);
        st_list_on_tap(r, i == s_open, plan_tap, (void *)(intptr_t)i, s_open == s_used ? NULL : use_tap,
                       (void *)(intptr_t)stage);
    }
    st_nav_list(list, lv_obj_get_child(list, s_open));
    if (run->why[0]) {                          /* the agent's reason, under the list */
        lv_obj_t *why = st_text(scr, ST_CONTENT_X, ST_BODY_Y + 3 * STEP + 8, ST_LIST_ROW_W, run->why, ST_CAP, st_c->caption,
                                LV_TEXT_ALIGN_LEFT, 30);
        lv_label_set_long_mode(why, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(why, 120);
    }
    const match_route_t route = st_run_route(s, run, -1, true);
    picture(scr, stage, &route);
}

static bool key_plans(uint32_t k, int stage) {
    (void)stage;
    if ((k == LV_KEY_UP || k == LV_KEY_DOWN) && s_n > 0) {
        plan_tap((void *)(intptr_t)((s_open + (k == LV_KEY_UP ? s_n - 1 : 1)) % s_n));
        return true;
    }
    return false;
}

const st_page_t st_page_run_plans = {.name = "plans", .build = build_plans, .key = key_plans};

/* ---- the walk -------------------------------------------------------------------------------------------------------- */

static int s_at;                                /* the place stood at */

static void walk_to(void *arg) {
    s_at = (int)(intptr_t)arg;
    st_nav_refresh();
}

static void walk_done(void *arg) {
    (void)arg;
    st_nav_back();
}

static void walk_squad(void *arg) {
    st_nav_go(&st_page_squad, (int)(intptr_t)arg);
}

static void build_walk(lv_obj_t *scr, int stage) {
    char title[64], t[96];
    runs_read(stage);
    if (!st_nav_again()) {
        s_at = 0;
    }
    if (s_n == 0) {
        st_frame(scr, "Walk it", ST_FRAME_BACK);
        return;
    }
    const match_stage_t *s = printed(stage);
    const st_run_t *run = &s_runs[s_used];
    const int magazine = st_run_magazine();
    const st_run_load_t load = st_run_load(s, run, magazine);
    s_at = s_at < run->n ? s_at : 0;
    const st_run_place_t *p = &run->p[s_at];
    snprintf(title, sizeof title, "Walk it \xe2\x80\xa2 place %d of %d", s_at + 1, run->n);
    st_frame(scr, title, ST_FRAME_BACK);
    const bool first = s_at == 0, last = s_at + 1 == run->n;
    const int n = !first + 1 + last;
    if (!first) {
        snprintf(t, sizeof t, "%d, %s", s_at, run->p[s_at - 1].name);
        st_on_tap(st_action(scr, 0, n, "Previous", t, false), walk_to, (void *)(intptr_t)(s_at - 1));
    }
    if (last) {                                 /* walked: the run itself is next */
        st_on_tap(st_action(scr, n - 2, n, "Squad", "time and score", false), walk_squad, (void *)(intptr_t)stage);
        st_on_tap(st_action(scr, n - 1, n, "Done", "the last place", true), walk_done, NULL);
    } else {
        snprintf(t, sizeof t, "%d, %s", s_at + 2, run->p[s_at + 1].name);
        st_on_tap(st_action(scr, n - 1, n, "Next", t, true), walk_to, (void *)(intptr_t)(s_at + 1));
    }
    /* what to do here, large: read standing, at arm's length */
    lv_obj_t *box = st_box(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_W, ST_BODY_ACT_H);
    st_text(box, 0, 0, ST_LIST_W, p->name, 48, st_c->ink, LV_TEXT_ALIGN_LEFT, 58);
    lv_obj_t *col = st_box(box, 0, 58, ST_LIST_W, ST_BODY_ACT_H - 58);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, 4, 0);
    targets_words(s, p, t, sizeof t);
    lv_obj_t *ids = st_text(col, 0, 0, ST_LIST_W, p->n ? t : "nothing to shoot", 48, p->n ? st_c->ink : st_c->caption,
                            LV_TEXT_ALIGN_LEFT, 58);
    lv_obj_set_style_max_height(ids, 3 * 58, 0);
    snprintf(t, sizeof t, "%d round%s here", load.rounds[s_at], load.rounds[s_at] == 1 ? "" : "s");
    lv_obj_t *rounds = st_line(col, t, ST_BODY, st_c->ink, 0);
    lv_obj_set_style_margin_top(rounds, 12, 0);
    if (magazine > 0) {
        snprintf(t, sizeof t, "%d left in the magazine", load.left[s_at]);
        st_line(col, t, ST_BODY, st_c->ink, 0);
    }
    if (!last && load.reload[s_at + 1]) {
        lv_obj_t *line = st_run(col, 10);
        lv_obj_set_style_margin_top(line, 12, 0);
        st_line(line, "Then", ST_BODY, st_c->ink, 0);
        st_tag(line, "reload", ST_BODY);
        snprintf(t, sizeof t, "on the way to %d", s_at + 2);
        st_line(col, t, ST_BODY, st_c->ink, 0);
    }
    const match_route_t route = st_run_route(s, run, s_at, false);
    picture(scr, stage, &route);
}

static bool key_walk(uint32_t k, int stage) {
    (void)stage;
    const int n = s_n > 0 ? s_runs[s_used].n : 0;
    if (k == LV_KEY_RIGHT && s_at + 1 < n) {
        walk_to((void *)(intptr_t)(s_at + 1));
        return true;
    }
    if (k == LV_KEY_LEFT && s_at > 0) {
        walk_to((void *)(intptr_t)(s_at - 1));
        return true;
    }
    return false;
}

const st_page_t st_page_run_walk = {.name = "walk", .build = build_walk, .key = key_walk};

/* ---- the shooter's own ------------------------------------------------------------------------------------------------ */

static ST_LARGE st_run_t s_own;                          /* as it stands, kept at every touch */
static int s_place;                             /* the place open */

static void own_changed(int stage) {
    st_run_own(stage, &s_own);
    st_nav_refresh();
}

static void place_tap(void *arg) {
    s_place = (int)(intptr_t)arg;
    st_nav_refresh();
}

/* A target shot from the open place, or no more; from one place only */
static void target_touched(int target) {
    bool was = false;
    for (int i = 0; i < s_own.n; i++) {
        st_run_place_t *p = &s_own.p[i];
        for (int k = 0; k < p->n; k++) {
            if (p->t[k] == target) {
                memmove(&p->t[k], &p->t[k + 1], (size_t)(p->n - k - 1));
                p->n--;
                was |= i == s_place;
                break;
            }
        }
    }
    st_run_place_t *p = &s_own.p[s_place];
    if (!was && p->n < ST_TARGETS_MAX) {
        p->t[p->n++] = (uint8_t)target;
    }
}

static void named(void) {                       /* "Place 2", but where the matchbook gives the ground a name */
    for (int i = 0; i < s_own.n; i++) {
        int k;
        if (!s_own.p[i].name[0] || sscanf(s_own.p[i].name, "Place %d", &k) == 1) {
            snprintf(s_own.p[i].name, sizeof s_own.p[i].name, "Place %d", i + 1);
        }
    }
}

static void picture_event(lv_event_t *e) {
    const int stage = (int)(intptr_t)lv_event_get_user_data(e);
    lv_point_t at;
    lv_indev_t *finger = lv_indev_active();
    if (!finger) {
        return;
    }
    lv_indev_get_point(finger, &at);
    const match_route_t route = st_run_route(printed(stage), &s_own, s_place, false);
    int target, place;
    match_point_t ground;
    match_view_touched(lv_event_get_target_obj(e), printed(stage), &route, at.x, at.y, &target, &place, &ground);
    if (place >= 0) {
        s_place = place;
        st_nav_refresh();
        return;
    }
    if (target >= 0) {
        if (s_own.n == 0) {
            return;                             /* where from, first */
        }
        target_touched(target);
    } else if (s_own.n > 0 && !s_own.p[s_place].at.set) {
        s_own.p[s_place].at = ground;           /* a place without its ground yet */
    } else if (s_own.n < ST_RUN_PLACES) {       /* another place, after the open one */
        const int to = s_own.n > 0 ? s_place + 1 : 0;
        memmove(&s_own.p[to + 1], &s_own.p[to], sizeof s_own.p[0] * (size_t)(s_own.n - to));
        memset(&s_own.p[to], 0, sizeof s_own.p[0]);
        s_own.p[to].at = ground;
        s_own.n++;
        s_place = to;
        named();
    }
    own_changed(stage);
}

static void remove_tap(void *arg) {
    memmove(&s_own.p[s_place], &s_own.p[s_place + 1], sizeof s_own.p[0] * (size_t)(s_own.n - s_place - 1));
    s_own.n--;
    s_place = s_place > 0 ? s_place - 1 : 0;
    named();
    own_changed((int)(intptr_t)arg);
}

static void reload_tap(void *arg) {
    s_own.p[s_place].reload = !s_own.p[s_place].reload;
    own_changed((int)(intptr_t)arg);
}

static void done_tap(void *arg) {
    (void)arg;
    st_nav_back();
}

static void build_own(lv_obj_t *scr, int stage) {
    char title[64], t[48];
    const match_stage_t *s = printed(stage);
    if (!st_nav_again()) {
        runs_read(stage);
        memset(&s_own, 0, sizeof s_own);
        for (int i = 0; i < s_n; i++) {
            s_own = s_runs[i].from == ST_RUN_OWN ? s_runs[i] : s_own;
        }
        s_place = 0;
    }
    snprintf(title, sizeof title, "My plan \xe2\x80\xa2 %s %s", match_word(st_data_match()), s->id);
    st_frame(scr, title, ST_FRAME_BACK);
    const st_run_load_t load = st_run_load(s, &s_own, st_run_magazine());
    const bool any = s_own.n > 0, reload = any && s_place > 0;
    const int n = 1 + any + reload;
    int left = 0;
    for (uint64_t m = st_run_missing(s, &s_own); m; m &= m - 1) {
        left++;
    }
    if (any) {
        snprintf(t, sizeof t, "place %d", s_place + 1);
        st_on_tap(st_action(scr, 0, n, "Remove", t, false), remove_tap, (void *)(intptr_t)stage);
    }
    if (reload) {
        snprintf(t, sizeof t, "before place %d", s_place + 1);
        st_on_tap(st_action(scr, 1, n, s_own.p[s_place].reload ? "No reload" : "Reload", t, false), reload_tap,
                  (void *)(intptr_t)stage);
    }
    snprintf(t, sizeof t, "%d target%s left", left, left == 1 ? "" : "s");
    st_on_tap(st_action(scr, n - 1, n, "Done", left ? t : "every target shot", any && !left), done_tap, NULL);
    /* the next touch, said above the list: where to stand, then what to shoot from there */
    st_label(scr, ST_CONTENT_X, ST_BODY_Y, ST_LIST_ROW_W, !any ? "Tap where you start" : "Tap its targets", ST_BODY,
             !any ? "on the drawing" : "or the ground, for the next place", false);
    lv_obj_t *list = st_list(scr, ST_BODY_Y + ST_LABEL_H + ST_GAP, st_list_foot(n));
    for (int i = 0; i < s_own.n; i++) {
        lv_obj_t *r = place_row(list, s, &s_own, &load, i, i == s_place);
        lv_obj_set_clickable(r, true);
        st_on_tap(r, place_tap, (void *)(intptr_t)i);
    }
    st_nav_list(list, any ? lv_obj_get_child(list, s_place) : NULL);
    const match_route_t route = st_run_route(s, &s_own, s_place, true);
    lv_obj_t *p = picture(scr, stage, &route);
    lv_obj_set_clickable(p, true);
    lv_obj_add_event_cb(p, picture_event, LV_EVENT_CLICKED, (void *)(intptr_t)stage);
}

static bool key_own(uint32_t k, int stage) {
    (void)stage;
    if ((k == LV_KEY_UP || k == LV_KEY_DOWN) && s_own.n > 0) {
        place_tap((void *)(intptr_t)((s_place + (k == LV_KEY_UP ? s_own.n - 1 : 1)) % s_own.n));
        return true;
    }
    return false;
}

const st_page_t st_page_run_own = {.name = "myplan", .build = build_own, .key = key_own};
