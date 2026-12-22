/* The timer's sim (tools/sim/timer): its clock, which the window's ticks or a script's steps move */
#pragma once

#include <stdint.h>

void sim_timer_set_ms(uint64_t ms);

void sim_timer_battery(int pct);

/* A sound at the microphone, dBFS: told to the run when it is over the line */
void sim_timer_sound(float peak_db);
uint64_t sim_timer_ms(void);
