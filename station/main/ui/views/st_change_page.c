/*
 * 35.7 Changing a stage at the match: the targets, each with Pull; the shot order, one shot picked; its target and
 * rounds, and Add a shot; and why, picked from four. Done keeps the change beside the match file; As printed puts
 * the stage back; Cancel leaves it as it was.
 */
#include <stdio.h>
#include <string.h>

#include "st_data.h"
#include "st_kit.h"
#include "st_platform.h"
#include "st_views.h"

#define TW ((ST_CW - 4 * ST_GAP) / 5)
#define BAR_Y 408

/* The change being made: a copy of the stage's order, worked on until Done */
static struct {
    int stage;
    st_shot_t shots[ST_SHOTS_MAX];
    int n;
    char pulled[ST_TARGETS_MAX][12];
    int n_pulled;
    int picked;
    int reason;
} s_c = {.stage = -1};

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
    st_stage_t st;
    st_data_stage(s_c.stage, &st);
    const char *id = st.t[(intptr_t)arg].t->id;
    if (is_pulled(id)) {
        put_back(id);
    } else {
        pull(id);
    }
    st_nav_refresh();
}

static void shot_tap(void *arg) {
    s_c.picked = (int)(intptr_t)arg;
    st_nav_refresh();
}

static void target_tap(void *arg) {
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
    st_nav_refresh();
}

static void rounds_tap(void *arg) {
    st_shot_t *sh = &s_c.shots[s_c.picked];
    int d = (int)(intptr_t)arg;
    sh->rounds = sh->rounds + d < 1 ? 1 : sh->rounds + d > 99 ? 99 : sh->rounds + d;
    st_nav_refresh();
}

static void add_tap(void *arg) {
    (void)arg;
    if (s_c.n >= ST_SHOTS_MAX) {
        return;
    }
    int at = s_c.picked + 1;
    memmove(&s_c.shots[at + 1], &s_c.shots[at], sizeof s_c.shots[0] * (size_t)(s_c.n - at));
    s_c.shots[at] = s_c.shots[s_c.picked];
    s_c.shots[at].was[0] = 0;
    snprintf(s_c.shots[at].label, sizeof s_c.shots[at].label, "Added");
    s_c.n++;
    s_c.picked = at;
    st_nav_refresh();
}

static void reason_tap(void *arg) {
    s_c.reason = (int)(intptr_t)arg;
    st_nav_refresh();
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

static void printed_tap(void *arg) {
    (void)arg;
    st_data_clear_change(s_c.stage);
    s_c.stage = -1;
    st_nav_back();
}

static void cancel_tap(void *arg) {
    (void)arg;
    s_c.stage = -1;
    st_nav_back();
}

static lv_obj_t *caption(lv_obj_t *scr, int y, const char *words) {
    return st_text(scr, ST_X0, y, 600, words, ST_CAP, st_c->caption, LV_TEXT_ALIGN_LEFT, 30);
}

static void build(lv_obj_t *scr, int stage) {
    st_rail(scr, ST_PART_MATCH);
    if (s_c.stage != stage) {
        start(stage);
    }
    st_stage_t st;
    st_data_stage(stage, &st);
    const match_t *m = st_data_match();

    char title[48], sub[48];
    snprintf(title, sizeof title, "Changing %s %s", "stage", st.s->id);
    if (st.s->rounds >= 0) {
        snprintf(sub, sizeof sub, "%d rounds as printed", st.s->rounds);
    } else {
        sub[0] = 0;
    }
    (void)m;
    st_page_title(scr, ST_X0, ST_EDGE, ST_CW - 240 - 400 - 4 * ST_GAP, title, sub, 32);
    st_on_tap(st_button(scr, ST_X0 + ST_CW - 240 - 2 * ST_GAP - 400, ST_EDGE, 200, 96, "As printed", NULL),
              printed_tap, NULL);
    st_on_tap(st_button(scr, ST_X0 + ST_CW - 240 - ST_GAP - 200, ST_EDGE, 200, 96, "Cancel", NULL), cancel_tap, NULL);
    lv_obj_t *done = st_card(scr, ST_X0 + ST_CW - 240, ST_EDGE, 240, 96, st_c->main, true);
    st_centred(done, "Done", 30, st_c->on, NULL, st_c->on, ST_CAP);
    st_on_tap(done, done_tap, NULL);
    st_focus_add(done, true);

    /* the targets, each with Pull (Put back once pulled) */
    for (int i = 0; i < st.n && i < 5; i++) {
        const st_target_t *t = &st.t[i];
        bool pulled = is_pulled(t->t->id);
        int x = ST_X0 + i * (TW + ST_GAP);
        lv_obj_t *words = st_stacked(st_box(scr, x, 128, TW - 96, 96), 12);
        lv_obj_t *id = st_line(words, t->t->id, ST_VALUE, pulled ? st_c->caption : st_c->ink, 0);
        if (pulled) {
            lv_obj_set_style_text_decor(id, LV_TEXT_DECOR_STRIKETHROUGH, 0);
            st_line(words, "pulled", ST_CAP, st_c->caption, 0);
        } else if (t->range.set) {
            char r[16];
            snprintf(r, sizeof r, "%g %s", t->range.value, t->range.yards ? "yd" : "m");
            st_line(words, r, ST_CAP, st_c->caption, 0);
        }
        lv_obj_t *b = st_card(scr, x + TW - 96, 128, 96, 96, st_c->card, true);
        st_centred(b, pulled ? "Put back" : "Pull", ST_CAP, st_c->ink, NULL, st_c->ink, ST_CAP);
        st_on_tap(b, pull_tap, (void *)(intptr_t)i);
    }

    /* the shot order, one shot picked */
    caption(scr, 236, "Shot order");
    lv_obj_t *order = st_box(scr, ST_X0, 268, ST_CW, 96);
    lv_obj_set_scrollable(order, s_c.n > 5);
    lv_obj_set_scrollbar_mode(order, LV_SCROLLBAR_MODE_OFF);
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
    }
    if (s_c.picked >= 5) {
        lv_obj_scroll_to_x(order, (s_c.picked - 4) * (TW + ST_GAP), LV_ANIM_OFF);
    }

    /* the picked shot: its target and rounds, and Add a shot */
    if (s_c.n > 0) {
        const st_shot_t *sh = &s_c.shots[s_c.picked];
        caption(scr, BAR_Y - 32, sh->label);
        int x = ST_X0;
        for (int i = 0; i < st.n && x < ST_X0 + 4 * 112; i++) {
            const char *id = st.t[i].t->id;
            if (is_pulled(id)) {
                continue;
            }
            lv_obj_t *c = st_choice(scr, x, BAR_Y, 96, 96, id, strcmp(sh->target, id) == 0, ST_BODY);
            st_on_tap(c, target_tap, (void *)id);
            x += 112;
        }
        int sx = ST_X0 + 4 * 112 + 32;
        lv_obj_t *minus = st_card(scr, sx, BAR_Y, 96, 96, st_c->card, true);
        st_centred(minus, "\xe2\x88\x92", 40, st_c->ink, NULL, st_c->ink, ST_CAP);
        st_on_tap(minus, rounds_tap, (void *)(intptr_t)-1);
        char n[8];
        snprintf(n, sizeof n, "%d", sh->rounds);
        st_centred(st_box(scr, sx + 96, BAR_Y, 88, 96), n, 40, st_c->ink, NULL, st_c->ink, ST_CAP);
        lv_obj_t *plus = st_card(scr, sx + 184, BAR_Y, 96, 96, st_c->card, true);
        st_centred(plus, "+", 40, st_c->ink, NULL, st_c->ink, ST_CAP);
        st_on_tap(plus, rounds_tap, (void *)(intptr_t)1);
        lv_obj_t *add = st_card(scr, ST_X0 + ST_CW - 280, BAR_Y, 280, 96, st_c->card, true);
        st_centred(add, "Add a shot", ST_BODY, st_c->ink, "after this one", st_c->caption, ST_CAP);
        st_on_tap(add, add_tap, NULL);
    }

    /* why */
    caption(scr, 516, "Why");
    int rw = (ST_CW - 3 * ST_GAP) / 4;
    for (int i = 0; i < ST_REASONS; i++) {
        lv_obj_t *c = st_choice(scr, ST_X0 + i * (rw + ST_GAP), 548, rw, 96, st_reasons[i], i == s_c.reason, ST_CAP);
        st_on_tap(c, reason_tap, (void *)(intptr_t)i);
    }
    const char *keys[] = {"\xe2\x86\x90 \xe2\x86\x92", "shots", "1 \xe2\x80\xa6 4", "its target", "+ -", "rounds",
                          "Enter", "done", "Esc", "cancel", NULL};
    st_key_strip(scr, keys);
}

static bool key(uint32_t k, int stage) {
    (void)stage;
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
    } else if (k == LV_KEY_ENTER) {
        done_tap(NULL);
        return true;
    } else if (k == LV_KEY_ESC) {
        s_c.stage = -1;
        return false;
    } else {
        return false;
    }
    st_nav_refresh();
    return true;
}

const st_page_t st_page_change = {.name = "change", .part = ST_PART_MATCH, .build = build, .key = key};
