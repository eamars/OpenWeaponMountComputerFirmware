/*
 * The match in use and what the station keeps beside it (ADR-035, agent.md "One stage: four parts"): the match file
 * as printed, the shooter's additions (ranges found, directions aimed or typed) and the record (what was sent, when,
 * in what wind). From them each stage's targets as the station uses them, and where the stage stands.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "match_model.h"
#include "st_holds.h"
#include "st_platform.h"

#define ST_TARGETS_MAX 32

typedef enum {
    ST_STATE_TARGETS,   /* the matchbook names no target: Targets? */
    ST_STATE_FIND,      /* a target has no range: Ranges? */
    ST_STATE_DROPS,     /* ranges in, holds worked out, targets still to aim: Drops ready */
    ST_STATE_READY,     /* aimed too: Ready */
    ST_STATE_ON,        /* the one stage the rifle holds */
    ST_STATE_AGAIN,     /* on the rifle, and the wind moved its holds since: Send again */
    ST_STATE_SENT,      /* sent before, shot and done */
    ST_STATE_PLAN,      /* no holds to work out (no rifle, no weather, or no resolver): the stage as printed */
    ST_STATE_CANT,      /* the file makes it impossible to plan (no number, a shot at a target it lacks): Can't plan */
    ST_STATE_CHECK,     /* a range nobody can shoot: Check range */
    ST_STATE_BEYOND,    /* every target past the rifle's reach: Beyond reach */
} st_state_t;

typedef struct {
    const match_target_t *t;
    match_range_t range;        /* in use: found at the stage, else as printed */
    bool found;                 /* the range was added by the shooter, not printed */
    bool has_bearing;
    double bearing_deg;         /* from north where the stage's `north` says so, else among its directions alone */
    bool aimed;                 /* aimed with the station; else typed */
    double inclination_deg;     /* above the shooter, below negative, as it was aimed; 0 until then */
    bool pulled;                /* taken out at the match (35.7): kept in the table, struck through, not on the rifle */
    bool bad_range;             /* a range nobody can shoot (not 1 to 3000 m): kept as written, no holds */
} st_target_t;

typedef struct {
    const match_stage_t *s;
    int n;                      /* its targets, no-shoots left out */
    st_target_t t[ST_TARGETS_MAX];
    bool north;                 /* its directions are magnetic bearings; with none yet, the next one will be */
    char north_how[12];         /* how that north was given ("typed", "compass"); "" when not */
    st_wind_t wind;             /* the wind it is worked out for, from_deg among its directions (st_aim.h) */
    st_state_t state;
    bool sent;                  /* sent to the rifle at least once (its record says so) */
    char sent_at[8];            /* when it was last sent, "08:42"; "" when never, or sent while the clock was not set */
    double sent_wind_ms, sent_gust_ms, sent_from_deg;
    char cant[112];             /* why it can't be planned, "" when it can */
    bool changed;               /* changed at the match (35.7) */
    bool change_unsent;         /* changed since it was sent: it goes again */
    char changed_at[8];         /* when, "10:40"; "" when made while the clock was not set */
    char change_note[128];      /* the change in words, under the matchbook's */
} st_stage_t;

/* One shot of a stage's order: where from, at what, how many rounds; `was` the target it replaced at a change */
typedef struct {
    char label[24];
    char target[12];
    int rounds;
    char was[12];
} st_shot_t;

#define ST_SHOTS_MAX 32

/* The dope card (35.13; st_own.h): holds for many ranges, worked out for a wind of its own. A match of one stage beside
 * the matches, under this name, loaded in the place of the one in use while its page is open */
#define ST_OWN_DOPE "own/dope"
bool st_data_dope(void);

/* Whether what is loaded is the station's own and not a match: the dope card, or a list of targets made by hand (35.30;
 * st_lists.h). It has one stage, which is never done, and no course of fire */
bool st_data_own(void);

/* The wind the match in use is worked out for: the wind in use, but on the dope card its own, across from the right */
st_wind_t st_data_wind(void);

/* Loads the match in the card's matches/<name>/; false, with why, when it can't be read */
bool st_data_load(const char *name, char *problem, int len);

/* The same, opened on the screen: in use from now on, also after a restart */
bool st_data_use(const char *name, char *problem, int len);

/* The match in use, or NULL */
const match_t *st_data_match(void);

/* Whether the match in use has a stage i: a stage's pages draw only their frame when not (one opened by name) */
bool st_data_has_stage(int i);

/* Each stage of it, as the station uses it */
void st_data_stage(int i, st_stage_t *out);

/* The stage Enter opens: the first not yet sent, one that can't be planned only when no other is left */
int st_data_next(void);

/* A target's range, found at the stage (typed), kept beside the match file; false when it can't be saved */
bool st_data_set_range(int stage, const char *target, double value, bool yards);

/* A target of a stage of the station's own taken away, with what was typed for it */
void st_data_forget_target(int stage, const char *target);

/* The stage's targets changed: one on the rifle goes again, one waiting for the rifle's Pull waits as it is now */
bool st_data_touched(int stage);

/* Whether a change was not taken by the card since this was last asked: a full card, none, or a record it can't read */
bool st_data_unsaved(void);

/* A target's direction, among the stage's: aimed with the station (with its inclination), or typed. Which it is, is
 * st_aim.h's */
bool st_data_set_bearing(int stage, const char *target, double bearing_deg, bool aimed, double inclination_deg);

/* The stage's directions turned as one, from another north: `how` it was given, or NULL for none. Nothing between them
 * changes, nor does any hold */
bool st_data_turn(int stage, double by_deg, const char *how);

/* What a match file holds and lacks (35.30), said before it is opened: each check a heading, whether it is all there
 * (when not, the heading is a tag), and a line of detail */
typedef struct {
    char words[64];
    bool ok;
    char detail[128];
} st_check_t;

#define ST_CHECKS_MAX 16

typedef struct {
    bool refused;               /* not a match file the station can use: `refusal` says why, and nothing changed */
    char refusal[200];
    int problems;               /* things to check in the file itself (35.9); the checks are those, else the content */
    char name[96];              /* the match's own name */
    char folder[64];            /* its folder under the card's matches/ */
    char date[11];
    bool by_hand;               /* a list of targets made by hand */
    int stages, rounds, targets, with_range;
    st_check_t checks[ST_CHECKS_MAX];
    int n_checks;
    int mistakes, unsettled;    /* what the matchbook prints wrong (st_mistakes.h), and what of it is to check */
} st_summary_t;

/* Why a file can't be used, in plain words, from match_read's problem; ends "Nothing on the station changed." */
void st_data_refusal_words(const char *problem, char *out, size_t len);

/* The matches and the lists on the card, the newest first; past `max`, the oldest left out */
int st_data_matches(st_summary_t *out, int max);

/* A target's line for its wind hold: its own direction once it has one; else the reference's (the first that has one), as
 * on the unit; before any has, the line the wind was read against. *known false when there is none (a wind typed as a
 * bearing, nothing aimed). */
double st_data_line(const st_stage_t *st, int i, bool *known);

/* Send a stage to the rifle: offered until the rifle's Pull reads it (35.11 "Waiting for Pull"), kept beside the
 * match (plan.json "offered") so a link that drops or a restart loses nothing; the rifle link offers it again when the
 * rifle connects (ADR-035 step 6). False when the rifle can't be reached. */
bool st_data_send(int stage);

/* The stage waiting for the rifle's Pull, or -1 */
int st_data_waiting(void);

/* The rifle's Pull read the stage offered: recorded as sent now, with the wind in use, and the one on the rifle */
void st_data_pulled(void);

/* The rifle's card does not hold the stage pulled last any more (changed on the unit), or holds it again */
void st_data_on_rifle(bool on);

/* The stage that just landed on the rifle, once: for the tick drawn in (35.11); -1 after */
int st_data_landed(void);

/* Called after the station's data changed outside a page (a Pull, the wind, an agent's write): the UI makes its page
 * again; `replaced` when the match in use is another, or another edition, or none: the UI starts again from it */
void st_data_on_change(void (*cb)(bool replaced));

/* What a page keeps with a stage beside its match file, in plan.json under the stage: the object of that name, made when
 * there is none (`make`; else NULL), to read or write; then kept on the card by st_data_keep. For the stage's run (st_run.h)
 * and its squad (st_squad.h) */
struct cJSON *st_data_beside(int stage, const char *key, bool make);
struct cJSON *st_data_record(void);           /* the match's own: plan.json whole; NULL with no match */
bool st_data_keep(void);

/* Tell the UI the data changed outside a page (st_data_on_change) */
void st_data_tell(bool replaced);

/* For the agent's interface (st_api): another match loaded in place of the one in use, which is kept aside whole and
 * put back by st_data_give_back(), so the screens never see it. False, with why, when it can't be read; nothing
 * changes then. Not nested. In the task the screens use (the LVGL lock held). */
bool st_data_borrow(const char *name, char *problem, int len);
void st_data_give_back(void);

/* No match in use: the one loaded is let go (an agent removed it) */
void st_data_unload(void);

/* The checks of the match in use, for the agent's reading */
void st_data_checks(st_summary_t *out);

/* The stages in the order shown: by number, those with none last, two with one number in the file's order */
int st_data_order(int *out, int max);

/* The match in use's folder, "" with none */
const char *st_data_in_use(void);

/* The stage's shot order: as changed at the match, else as printed (its steps, one shot an engagement) */
int st_data_shots(int stage, st_shot_t *out, int max);

/* The order as printed, ignoring a change */
int st_data_printed_shots(int stage, st_shot_t *out, int max);

/* Keeps a change made at the match: the targets pulled, the new order */
bool st_data_set_change(int stage, const char *const *pulled, int n_pulled, const st_shot_t *shots, int n_shots);

/* Back to the stage as printed */
bool st_data_clear_change(int stage);

/* A change made at the match on a stage that a corrected edition since changed too: kept until the shooter keeps or
 * drops it (plan.json's changed.to_decide) */
bool st_data_to_decide(int stage);

/* For that question (35.22): when and why each side changed the stage ("10:40 • T5 pulled", "11:05 • put on by Claude •
 * T3 120 m, was 113 m"); the new file's order, each shot that differs from the order the change was made on with what
 * it was; and the answer, kept: the change, or the new file as it is */
void st_data_decide_words(int stage, char *mine, size_t mine_len, char *new_file, size_t new_len);
int st_data_new_shots(int stage, st_shot_t *out, int max);
bool st_data_decide(int stage, bool keep);

/* A stage's shots as its match file has them, whether or not its match is the one in use */
int st_data_shots_of(const match_stage_t *s, st_shot_t *out, int max);

/* The shooter's own notes on a stage, typed with how to shoot it; "" for none */
#define ST_NOTES_MAX 201
const char *st_data_notes(int stage);
bool st_data_set_notes(int stage, const char *words);

/* How to shoot a stage (35.10): the way chosen, and for each shot of its order whether it is dialled (else held) */
typedef enum { ST_WAY_NONE = -1, ST_WAY_EACH, ST_WAY_ONCE, ST_WAY_HOLD, ST_WAYS } st_way_t;
extern const char *const st_way_names[ST_WAYS];
st_way_t st_data_plan(int stage, bool *dial, int max);
bool st_data_set_plan(int stage, st_way_t way, const bool *dial, int n);

/* A stage's shots as a plan has them (dial, a flag a shot): the turret stays where it was last dialled, and a shot held
 * is its dope less the turret. Shots with the same hold and wind read one row of the rifle's card */
typedef struct {
    st_shot_t shot;
    double range_m;
    bool known;                 /* its dope worked out */
    st_hold_t dope;
    double turret, hold;        /* mil, up; the hold 0 where it is dialled */
    int row;                    /* on the rifle's card, from 0; -1 while it is not known */
} st_step_t;
int st_data_steps(int stage, const bool *dial, st_step_t *out, int max, int *rows);

/* A target's holds now, and its row on the rifle's card; targets with the same holds share a row. With a plan kept the
 * rows are the plan's, as Send gives them, and a target has the one its first shot reads */
typedef struct {
    bool has;                   /* holds worked out (a resolver, a rifle, a wind, a range, not pulled) */
    st_hold_t h;
    char key[24];               /* the holds as shown */
    char letter;                /* 'A' the first; 0: none, a target the plan does not shoot */
} st_row_t;

/* Each target's row; the number of rows the stage takes on the rifle's card. In the screens' task */
int st_data_rows(const st_stage_t *st, st_row_t *rows);

/* A row's name as the rifle has it: "A", or "1" on a rifle that numbers its targets */
void st_data_row_name(char letter, char out[4]);

/* An elevation as the rifle writes it: "U2.2" up, "D0.5" down, "0.0" (mil to a tenth) */
void st_data_elevation_words(double up, char *out, size_t len);

/* A wind hold as the screens and the reading write it: "R0.6", "L1.2" (its side, mil to a tenth) */
void st_data_hold_words(bool right, double mil, char *out, size_t len);

/* The gust's hold after it, as the unit writes it: "0.9", its side only where it is not the wind's, "R0.8" */
void st_data_gust_words(const st_hold_t *h, char *out, size_t len);

/* A range as printed, to check against the paper: "113 m", "412 yd", "≈488 m" when approximate (`plain`:
 * "~488 m", for an agent); "?" when there is none */
void st_data_range_words(match_range_t r, bool plain, char *out, size_t len);
