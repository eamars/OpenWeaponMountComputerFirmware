/*
 * The timer's remote control over its USB-C console and over Wi-Fi (ADR-036), in the unit's protocol, so
 * tools/remote_control/rc_run.py drives it as it does the unit and the station: one command a line, one "@ok ..." or
 * "@err ..." reply; a snap's copy of the screen comes first as "@snap <w> <h> rgb565rle" and base64 "@sd" lines.
 *
 * Commands: help, state, snap, tap <x> <y> [ms], swipe <up|down>, lastreset, reboot; the board: power, off, i2c, reg <pm|ioe> <hex>,
 * bright <0-255>, vib <ms> [duty], touch <s>; the sound (ADR-036 step 3): beep [hz ms [vol [sine]]],
 * sweep <from_hz> <to_hz> <ms> [vol], listen <s> [line_db] (0 s stops), vol <0-100>, gain <db>, audio (lost_ms: samples
 * lost since the start; fetch_max_ms: the longest wait for them since the last `audio`, of 15 allowed); the timer:
 * face (its face in place of the check), check, button <blue|yellow> [hold], shot (a shot heard now), run (the run's
 * state and each shot's time from the beep), drill [clicks [every_ms]] (Start, then the timer's own clicks as shots,
 * at every multiple of every_ms from the beep: their times prove the timer's), timer <ipsc|prs> (in Ready); the
 * network:
 * wifi [on|off|rc <0|1>|forget], the radio, the remote control over it (kept; off at first) and setting it up anew.
 */
#pragma once

/* Starts reading commands from the console; the console's driver is installed first (app_main) */
void tm_remote_start(void);

/* The same commands over Wi-Fi, when switched on: after the network has started (tm_network_start) */
void tm_remote_start_wifi(void);
