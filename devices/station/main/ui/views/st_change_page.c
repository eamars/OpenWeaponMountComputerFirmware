/*
 * 35.7 Changing a stage at the match, in 35.18's frame: the targets, a tap pulls one or puts it back; the shot order,
 * one shot picked; its target and rounds; and why, picked from four. Done keeps the change beside the match file; Add
 * a shot puts one after the picked; As printed puts the stage back, after asking; Back leaves it as it was.
 */
#include <stdio.h>
#include <string.h>

#include "st_data.h"
#include "st_frame.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_views.h"

#define NAME_W 176                              /* each row's name at its left */
#define X0 (ST_CONTENT_X + NAME_W + ST_GAP)     /* the rows beside the names */
#define ROW_W (ST_CONTENT_X + ST_CONTENT_W - X0)
#define TW ((ROW_W - 4 * ST_GAP) / 5)
#define TARGETS_Y ST_BODY_Y
#define ORDER_Y (TARGETS_Y + 96 + ST_GAP)
#define BAR_Y (ORDER_Y + 96 + ST_GAP)
#define WHY_Y (BAR_Y + 96 + ST_GAP)             /* its foot above the actions */

/* The change being made: a copy of the stage's order, worked on until Done */
static struct {
    int stage;
    st_shot_t shots[ST_SHOTS_MAX];
    int n;
    char pulled[ST_TARGETS_MAX][12];
    int n_pulled;
    int picked;
    int reason;
    bool edited;                /* something changed here, not yet kept */
} s_c = {.stage = -1};

/* The page's parts, each made again alone when a tap changes what it shows (st_nav_part) */
static struct {
    int actions, targets, order, bar, why;
} s_part;

static void again(int a, int b, int c, int d) {
    int parts[4] = {a, b, c, d};
    for (int i = 0; i < 4; i++) {
        st_nav_part_again(parts[i]);
    }
}

static bool is_pulled(const char *id) {
    for (int i = 0; i < s_c.n_pulled; i++) {
        if (strcmp(s_c.pulled[i], id) == 0) {
            return true;
        }
    }
    return false;
}

static void start(int stage) {
    s_c.stage = stage;
    s_c.n = st_data_shots(stage, s_c.shots, ST_SHOTS_MAX);
    st_stage_t st;
    st_data_stage(stage, &st);
    s_c.n_pulled = 0;
    for (int i = 0; i < st.n; i++) {
        if (st.t[i].pulled) {
            st_copy(s_c.pulled[s_c.n_pulled++], sizeof s_c.pulled[0], st.t[i].t->id);
        }
    }
    s_c.picked = 0;
    s_c.reason = 0;
    s_c.edited = false;
}

/* Pull a target: its shots go to the target before it that stays, and say what they were */
static void pull(const char *id) {
    st_stage_t st;
    st_data_stage(s_c.stage, &st);
    const char *instead = NULL;
    for (int i = 0; i < st.n; i++) {
        if (strcmp(st.t[i].t->id, id) == 0) {
            break;
        }
        if (!is_pulled(st.t[i].t->id)) {
            instead = st.t[i].t->id;
        }
    }
    for (int i = 0; i < st.n && !instead; i++) {
        if (strcmp(st.t[i].t->id, id) != 0 && !is_pulled(st.t[i].t->id)) {
            instead = st.t[i].t->id;
        }
    }
    st_copy(s_c.pulled[s_c.n_pulled++], sizeof s_c.pulled[0], id);
    for (int k = 0; k < s_c.n && instead; k++) {
        if (strcmp(s_c.shots[k].target, id) == 0) {
            if (!s_c.shots[k].was[0]) {
                st_copy(s_c.shots[k].was, sizeof s_c.shots[k].was, id);
            }
            st_copy(s_c.shots[k].target, sizeof s_c.shots[k].target, instead);
            s_c.picked = k;
        }
    }
}

/* Put a pulled target back: the shots that were its own are its again */
static void put_back(const char *id) {
    for (int i = 0; i < s_c.n_pulled; i++) {
        if (strcmp(s_c.pulled[i], id) == 0) {
            memmove(&s_c.pulled[i], &s_c.pulled[i + 1], sizeof s_c.pulled[0] * (size_t)(s_c.n_pulled - i - 1));
            s_c.n_pulled--;
            break;
        }
    }
    for (int k = 0; k < s_c.n; k++) {
        if (strcmp(s_c.shots[k].was, id) == 0) {
            st_copy(s_c.shots[k].target, sizeof s_c.shots[k].target, id);
            s_c.shots[k].was[0] = 0;
        }
    }
}

static void pull_tap(void *arg) {
    s_c.edited = true;
    st_stage_t st;
    st_data_stage(s_c.stage, &st);
    const char *id = st.t[(intptr_t)arg].t->id;
    if (is_pulled(id)) {
        put_back(id);
    } else {
        pull(id);
    }
    again(s_part.targets, s_part.order, s_part.bar, s_part.actions);
}

static void shot_tap(void *arg) {
    s_c.picked = (int)(intptr_t)arg;
    again(s_part.order, s_part.bar, s_part.actions, -1);
}

static void target_tap(void *arg) {
    s_c.edited = true;
    st_shot_t *sh = &s_c.shots[s_c.picked];
    const char *id = arg;
    if (strcmp(sh->target, id) != 0) {
        if (!sh->was[0]) {
            st_copy(sh->was, sizeof sh->was, sh->target);
        }
        st_copy(sh->target, sizeof sh->target, id);
        if (strcmp(sh->was, id) == 0) {
            sh->was[0] = 0;
        }
    }
    again(s_part.order, s_part.bar, -1, -1);
}

static void rounds_tap(void *arg) {
    s_c.edited = true;
    st_shot_t *sh = &s_c.shots[s_c.picked];
    int d = (int)(intptr_t)arg;
    sh->rounds = sh->rounds + d < 1 ? 1 : sh->rounds + d > 99 ? 99 : sh->rounds + d;
    again(s_part.order, s_part.bar, -1, -1);
}

static void add_tap(void *arg) {
    (void)arg;
    if (s_c.n >= ST_SHOTS_MAX) {
        return;
    }
    s_c.edited = true;
    int at = s_c.picked + 1;
    memmove(&s_c.shots[at + 1], &s_c.shots[at], sizeof s_c.shots[0] * (size_t)(s_c.n - at));
    s_c.shots[at] = s_c.shots[s_c.picked];
    s_c.shots[at].was[0] = 0;
    snprintf(s_c.shots[at].label, sizeof s_c.shots[at].label, "Added");
    s_c.n++;
    s_c.picked = at;
    again(s_part.order, s_part.bar, s_part.actions, -1);
}

static void reason_tap(void *arg) {
    s_c.reason = (int)(intptr_t)arg;
    st_nav_part_again(s_part.why);
}

static void done_tap(void *arg) {
    (void)arg;
    const char *pulled[ST_TARGETS_MAX];
    for (int i = 0; i < s_c.n_pulled; i++) {
        pulled[i] = s_c.pulled[i];
    }
    st_data_set_change(s_c.stage, pulled, s_c.n_pulled, s_c.shots, s_c.n, s_c.reason);
    s_c.stage = -1;
    st_nav_back();
}

static void as_printed(void *arg) {
    (void)arg;
    st_data_clear_change(s_c.stage);
    s_c.stage = -1;
    st_nav_back();
}

/* As printed: what was changed is lost, so it asks; with nothing changed, it only goes back */
static void printed_tap(void *arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(s_c.stage, &st);
    if (!st.changed && !s_c.edited) {
        as_printed(NULL);
        return;
    }
    char title[64];
    snprintf(title, sizeof title, "Put stage %s back as printed?", st.s->id);
    st_ask(title, "The change made at the match is lost.", "As printed", as_printed, NULL);
}

/* A row's name, at its left beside it */
static lv_obj_t *caption(lv_obj_t *scr, int y, const char *words) {
    lv_obj_t *b = st_box(scr, ST_CONTENT_X, y, NAME_W, 96);
    lv_obj_t *l = st_line(b, words, ST_CAP, st_c->caption, NAME_W);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    return b;
}

/* As printed, Add a shot, then Done: the change kept, the page's next step */
static void make_actions(lv_obj_t *scr, int arg) {
    (void)arg;
    char after[24];
    st_on_tap(st_action(scr, 0, 3, "As printed", NULL, false), printed_tap, NULL);
    snprintf(after, sizeof after, "after %d", s_c.picked + 1);
    st_on_tap(st_action(scr, 1, 3, "Add a shot", after, false), add_tap, NULL);
    st_on_tap(st_action(scr, 2, 3, "Done", NULL, true), done_tap, NULL);
}

/* the targets: a tap pulls one, or puts it back */
static void make_targets(lv_obj_t *scr, int arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(s_c.stage, &st);
    caption(scr, TARGETS_Y, "Targets");
    for (int i = 0; i < st.n && i < 5; i++) {
        const st_target_t *t = &st.t[i];
        bool pulled = is_pulled(t->t->id);
        lv_obj_t *b = st_card(scr, X0 + i * (TW + ST_GAP), TARGETS_Y, TW, 96, st_c->card, true);
        lv_obj_t *words = st_stacked(b, 16);
        lv_obj_set_style_pad_row(words, 0, 0);
        lv_obj_t *id = st_line(words, t->t->id, ST_VALUE, pulled ? st_c->caption : st_c->ink, 0);
        if (pulled) {
            lv_obj_set_style_text_decor(id, LV_TEXT_DECOR_STRIKETHROUGH, 0);
            st_line(words, "pulled", ST_CAP, st_c->caption, 0);
        } else if (t->range.set) {
            char r[16];
            snprintf(r, sizeof r, "%g %s", t->range.value, t->range.yards ? "yd" : "m");
            st_line(words, r, ST_CAP, st_c->caption, 0);
        }
        st_on_tap(b, pull_tap, (void *)(intptr_t)i);
        st_focus_add(b, false);
    }
}

/* the shot order, one shot picked */
static void make_order(lv_obj_t *scr, int arg) {
    (void)arg;
    caption(scr, ORDER_Y, "Shot order");
    lv_obj_t *order = st_box(scr, X0, ORDER_Y, ROW_W, 96);
    lv_obj_set_scrollable(order, s_c.n > 5);
    lv_obj_set_clickable(order, s_c.n > 5);             /* scrolled by a touch between its shots too */
    lv_obj_set_scroll_dir(order, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(order, LV_SCROLLBAR_MODE_OFF);
    lv_obj_t *picked = NULL;
    for (int k = 0; k < s_c.n; k++) {
        const st_shot_t *sh = &s_c.shots[k];
        lv_obj_t *chip = st_card(order, k * (TW + ST_GAP), 0, TW, 96, k == s_c.picked ? st_c->current : st_c->card, true);
        lv_obj_t *col = st_stacked(chip, 16);
        if (sh->was[0]) {
            char was[24];
            snprintf(was, sizeof was, "was %s", sh->was);
            st_tag(col, was, ST_CAP);
        } else {
            st_line(col, sh->label, ST_CAP, st_c->caption, TW - 32);
        }
        char what[24];
        snprintf(what, sizeof what, "%s \xc3\x97%d", sh->target, sh->rounds);
        st_line(col, what, ST_BODY, st_c->ink, 0);
        st_on_tap(chip, shot_tap, (void *)(intptr_t)k);
        picked = k == s_c.picked ? chip : picked;
    }
    st_nav_list(order, picked);
}

/* the picked shot: its target and its rounds */
static void make_bar(lv_obj_t *scr, int arg) {
    (void)arg;
    st_stage_t st;
    st_data_stage(s_c.stage, &st);
    if (s_c.n > 0) {
        const st_shot_t *sh = &s_c.shots[s_c.picked];
        caption(scr, BAR_Y, sh->label);
        int x = X0;
        for (int i = 0; i < st.n && x < X0 + 5 * 112; i++) {
            const char *id = st.t[i].t->id;
            if (is_pulled(id)) {
                continue;
            }
            lv_obj_t *c = st_choice(scr, x, BAR_Y, 96, 96, id, strcmp(sh->target, id) == 0, ST_BODY);
            st_on_tap(c, target_tap, (void *)id);
            x += 112;
        }
        int sx = (x > X0 + 4 * 112 ? x : X0 + 4 * 112) + 32;   /* the rounds after the targets */
        lv_obj_t *minus = st_card(scr, sx, BAR_Y, 96, 96, st_c->card, true);
        st_centred(minus, "\xe2\x88\x92", 40, st_c->ink, NULL, st_c->ink, ST_CAP);
        st_on_tap(minus, rounds_tap, (void *)(intptr_t)-1);
        char n[8];
        snprintf(n, sizeof n, "%d", sh->rounds);
        st_centred(st_box(scr, sx + 96, BAR_Y, 88, 96), n, 40, st_c->ink, NULL, st_c->ink, ST_CAP);
        lv_obj_t *plus = st_card(scr, sx + 184, BAR_Y, 96, 96, st_c->card, true);
        st_centred(plus, "+", 40, st_c->ink, NULL, st_c->ink, ST_CAP);
        st_on_tap(plus, rounds_tap, (void *)(intptr_t)1);
    }
}

/* why */
static void make_why(lv_obj_t *scr, int arg) {
    (void)arg;
    caption(scr, WHY_Y, "Why");
    int rw = (ROW_W - 3 * ST_GAP) / 4;
    for (int i = 0; i < ST_REASONS; i++) {
        lv_obj_t *c = st_choice(scr, X0 + i * (rw + ST_GAP), WHY_Y, rw, 96, st_reasons[i], i == s_c.reason,
                                ST_CAP);
        st_on_tap(c, reason_tap, (void *)(intptr_t)i);
    }
}

static void build(lv_obj_t *scr, int stage) {
    if (!st_data_has_stage(stage)) {
        st_frame(scr, "", ST_FRAME_BACK);
        return;
    }
    if (s_c.stage != stage) {
        start(stage);
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    char title[48];
    snprintf(title, sizeof title, "Changing stage %s", st.s->id);
    st_frame(scr, title, ST_FRAME_BACK);
    s_part.actions = st_nav_part(scr, make_actions, 0);
    s_part.targets = st_nav_part(scr, make_targets, 0);
    s_part.order = st_nav_part(scr, make_order, 0);
    s_part.bar = st_nav_part(scr, make_bar, 0);
    s_part.why = st_nav_part(scr, make_why, 0);
}

static bool key(uint32_t k, int stage) {
    if (!st_data_has_stage(stage)) {
        return false;
    }
    if ((k == LV_KEY_LEFT || k == LV_KEY_RIGHT) && s_c.n > 0) {
        s_c.picked = (s_c.picked + (k == LV_KEY_LEFT ? s_c.n - 1 : 1)) % s_c.n;
    } else if (k == '+' || k == '=' || k == '-') {
        rounds_tap((void *)(intptr_t)(k == '-' ? -1 : 1));
        return true;
    } else if (k >= '1' && k <= '9') {
        st_stage_t st;
        st_data_stage(s_c.stage, &st);
        int want = (int)(k - '1');
        for (int i = 0, kept = 0; i < st.n; i++) {
            if (!is_pulled(st.t[i].t->id) && kept++ == want) {
                target_tap((void *)st.t[i].t->id);
                return true;
            }
        }
        return true;
    } else if (k == LV_KEY_ESC) {
        s_c.stage = -1;
        return false;
    } else {
        return false;
    }
    again(s_part.order, s_part.bar, s_part.actions, -1);
    return true;
}

const st_page_t st_page_change = {.name = "change", .build = build, .key = key};
