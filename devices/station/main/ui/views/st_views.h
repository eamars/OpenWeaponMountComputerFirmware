/* The station's pages, one file each, as the boards draw them (ADR-035). */
#pragma once

#include "st_data.h"
#include "st_nav.h"

extern const st_page_t st_page_home;       /* 35.0 the first page: the places */
extern const st_page_t st_page_match;      /* 35.1 the match */
extern const st_page_t st_page_stage;      /* 35.2 a stage: its dope and the step to the rifle (arg: the stage) */
extern const st_page_t st_page_ranges;     /* 35.3 a stage's ranges, and each target's direction (arg: the stage) */
extern const st_page_t st_page_aim;        /* 35.3 aiming at the open target */
void st_ranges_wind(int stage);              /* 35.3 the same, the wind's row open */
extern const st_page_t st_page_north;      /* 35.3 north, given to the station */
extern const st_page_t st_page_plan;       /* 35.10 how to shoot a stage (arg: the stage) */
extern const st_page_t st_page_change;     /* 35.7 changing a stage at the match (arg: the stage) */
void st_decide(lv_obj_t *scr, int stage);     /* 35.22 a change and a corrected match file: in the stage page's place */
extern const st_page_t st_page_weather;    /* 35.4 */
extern const st_page_t st_page_rifles;     /* 35.5 the rifles, and the open one's page */
extern const st_page_t st_page_add_rifle;  /* 35.5 adding a rifle: from a Kestrel 5700, or Kestrel LiNK */
extern const st_page_t st_page_kestrel_read; /* 35.5 a Kestrel 5700's guns, read to keep */
extern const st_page_t st_page_kestrel_link; /* 35.5 waiting for Kestrel LiNK as a Kestrel */
extern const st_page_t st_page_targets;    /* 35.30 the matches and the lists by hand on the card */
extern const st_page_t st_page_matchbook;  /* 35.32 what the matchbook prints wrong (arg: the stage it opens at) */
void st_matchbook_of(const char *folder);   /* the same, of the match picked on Targets */
void st_matchbook_words(int left, int all, char *out, size_t len);  /* "4 to check", "all checked" */
/* On a stage's page: its mistakes not settled yet, a button that ends at foot; the height it takes, 0 with none */
int st_matchbook_button(lv_obj_t *scr, int stage, int foot);
extern const st_page_t st_page_new;        /* 35.30 a match from an agent, or a list by hand */
void st_new_make(lv_obj_t *scr);
extern const st_page_t st_page_list;       /* 35.30 a list of targets made by hand */
extern const st_page_t st_page_resolver;   /* 35.29 one target's holds, now or in a wind that is asked about */
extern const st_page_t st_page_angle;      /* 35.29 the angle to it, by the station's own tilt */

/* The way the station points, a number that changes with each degree it moves: for the pages it is aimed on */
uint32_t st_attitude_now(void);

/* The page of what is in use: a match's stages, or a list's targets; NULL with nothing in use */
const st_page_t *st_sets_page(void);

/* The resolver asked about a target: its range and its angle, the wind against its line */
void st_resolver_ask(double range_m, double inclination_deg, int stage, int target);

/* A target's holds, a button that asks the resolver about it */
lv_obj_t *st_holds_button(lv_obj_t *parent, int x, int y, int w, const char *name, const char *holds);
extern const st_page_t st_page_dope;       /* 35.13 the dope card: the rifle's holds for many ranges */
extern const st_page_t st_page_settings;   /* 35.12, the station's own settings */
extern const st_page_t st_page_rifle;      /* 35.27 the rifle linked: what it says of itself */
extern const st_page_t st_page_rifle_link; /* 35.27 linking one: those that are ready */
extern const st_page_t st_page_kestrel;    /* 35.26 the station's Kestrel: another, or none */
extern const st_page_t st_page_xero;       /* 35.34 the Xero paired with the station */
extern const st_page_t st_page_xero_pair;  /* 35.34 pairing one, by the number on both */
extern const st_page_t st_page_xero_read;  /* 35.34 its sessions, for the velocity of the rifle in use */
extern const st_page_t st_page_compass;    /* 35.33 the GNSS module's compass calibrated */
const char *st_accuracy_name(int accuracy);  /* as the unit's: High, Medium, Low */
extern const st_page_t st_page_clock;      /* 35.26 the date and time, set by hand */
#define ST_OFF_AFTER_H 2                    /* switched off after so many hours untouched, until Settings says another */
extern const st_page_t st_page_network;    /* 35.25 one network: its password and settings, whichever way it is come to */
extern const st_page_t st_page_phone;      /* 35.25 Wi-Fi set up with a phone */

/* Settings' Wi-Fi (35.25): the switch, the networks heard, the ways to add one; what it is made again for; and the group
 * opened anew, its list sorted afresh */
void st_wifi_group(lv_obj_t *scr);
uint32_t st_wifi_now(void);
void st_wifi_opened(void);

/* Settings' Links (35.27): the rifle, the Kestrel and the chronograph; what it is made again for; and its line in the list */
void st_links_group(lv_obj_t *scr);
uint32_t st_links_now(void);
void st_links_line(char *out, size_t len);

/* How the GNSS module's receiver stands, in Settings' list and the corner's sheet (35.35) */
void st_gnss_line(char *out, size_t len);

/* A shot of a stage's order (35.7): where it is taken from, or what it was; its target and rounds */
lv_obj_t *st_shot_chip(lv_obj_t *parent, int x, int w, const st_shot_t *shot, bool picked, bool tap);

/* 35.14 A stage shot on the move, in the stage page's place, and the keys it takes; its plans, its walk, the shooter's own */
void st_run_view(lv_obj_t *scr, int stage);
bool st_run_view_key(uint32_t k);
extern const st_page_t st_page_run_plans;
extern const st_page_t st_page_run_walk;
extern const st_page_t st_page_run_own;

extern const st_page_t st_page_squad;       /* 35.15 the squad on a stage: each one's time and hits (arg: the stage) */
extern const st_page_t st_page_squad_run;   /* 35.15 a run by the station's own clock */
extern const st_page_t st_page_squad_score; /* 35.15 a run scored by zones */
extern const st_page_t st_page_calls;       /* 35.16 where the shots went (arg: the stage) */
extern const st_page_t st_page_truing;      /* 35.16 what the match's calls say of the velocity */
extern const st_page_t st_page_true;        /* 35.16 the velocity from one range, guided */

/* What the status corner opens (st_corner.c) */
void st_corner_open(void);

/* A note on a stage, two lines of it, in the middle of a box h high */
void st_notes_words(lv_obj_t *box, int x, int w, const char *words);

/* A target's width in mm, its largest part's where it has parts; 0 when none is given */
double st_plate_mm(const match_target_t *t);

/* Whether there are holds to show: a number that changes when a rifle or the weather comes or goes, for st_nav_watch */
uint32_t st_holds_ready(void);

/* A stage's step to the rifle, the last of a page's n actions: Send, what it waits for, or what became of it (35.2);
 * and her band's mood with it (35.20) */
void st_send_action(lv_obj_t *scr, int stage, int n);
unsigned st_stage_mood(int stage);

/* "Stage 4 • Port holes": the stage's word, its id and its name */
void st_stage_title(int stage, char *out, int len);

/* "Wind 2.0 / 3.5 m/s from 3:00 at T1", against T1's line */
void st_wind_words(int stage, char *out, int len);

/* Where the wind is from against a line, as the unit says it: 0:30 steps, 12:00 down the range */
void st_clock_words(double rel_deg, char *out, int len);
