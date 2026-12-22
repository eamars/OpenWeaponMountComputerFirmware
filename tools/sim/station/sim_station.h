/* The station on a PC: where its card and its world are (st_platform_sim.c). */
#pragma once

#include <stdbool.h>

void sim_station_set(const char *card, const char *world_path);

/* A build without the resolver, as CI's and a station without it: no holds (station_sim --no-resolver) */
extern bool sim_no_resolver;

/* The wind in use rises by `by` m/s, its gust too, as a new reading would bring; read on the same line */
void sim_wind_rise(double by);

/* One of the loader's pages on the screen in view (loader_sim.c) */
void sim_loader(const char *which);
