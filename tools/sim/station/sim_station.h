/* The station on a PC: where its card and its world are (st_platform_sim.c). */
#pragma once

void sim_station_set(const char *card, const char *world_path);

/* The wind in use rises by `by` m/s, its gust too, as a new reading would bring; read on the same line */
void sim_wind_rise(double by);
