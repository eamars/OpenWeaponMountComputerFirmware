/* The timer's sim (tools/sim/timer): its clock, which the window's ticks or a script's steps move */
#pragma once

#include <stdbool.h>
#include <stdint.h>

void sim_timer_set_ms(uint64_t ms);

void sim_timer_battery(int pct);
void sim_timer_usb(bool usb);
void sim_timer_charging(bool on);
void sim_timer_fell_back(bool on);
void sim_timer_wifi(int state, bool known, bool gave_up);
void sim_timer_clock(uint32_t add_s);
void sim_timer_update(int state, int percent);

/* A sound at the microphone, dBFS: told to the run when it is over the line */
void sim_timer_sound(float peak_db);
uint64_t sim_timer_ms(void);
