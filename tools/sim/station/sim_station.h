/* The station on a PC: where its card and its world are (st_platform_sim.c). */
#pragma once

#include <stdbool.h>

void sim_station_set(const char *card, const char *world_path);

/* A build without the resolver, as CI's and a station without it: no holds (station_sim --no-resolver) */
extern bool sim_no_resolver;

/* The wind in use rises by `by` m/s, its gust too, as a new reading would bring; read on the same line */
void sim_wind_rise(double by);

/* The station turned right by so many degrees; and its motion sensor started again, as at a restart, pointing that far
 * right of its new zero */
void sim_turn(double by_deg);
void sim_motion_restart(double yaw_deg);

/* The compass's routine at a step (st_cal_step_t), so many percent through it */
void sim_cal(int step, int percent);

/* The Xero at a moment of its work, by its word: "none" (not paired), "paired", "looking", "reading", "done", "midway",
 * "away", "forgotten", "pairing", "number", "answered", "refused", "none_offers", "empty" (st_xero_sim.c) */
void sim_xero(const char *moment);

/* One of the loader's pages on the screen in view (loader_sim.c) */
void sim_loader(const char *which);
