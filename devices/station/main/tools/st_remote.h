/*
 * The station's remote control over its USB-C console (ADR-035 step 5), in the unit's protocol, so
 * tools/remote_control/rc_run.py drives both, and over Wi-Fi while Settings lets it (components/rc_net): one command a
 * line, one "@ok ..." or "@err ..." reply; a snap's copy of the screen comes first as "@snap <w> <h> rgb565rle" and
 * numbered base64 "@sd <i>" lines. Commands: help, state,
 * snap, snap line <i> (one data line of the last snap again), tap <x> <y> [ms], swipe <x0> <y0> <x1> <y1> <ms>,
 * perf start then perf (the frames drawn since, their mean and longest time), key <name>, open <page>, rot <1|3>,
 * ls [path], lastreset, reboot, loader (the list of applications, to load another), off (and on again by its clock, within 65 s: a real switching on without a hand),
 * hang (the screen frozen on purpose, as the unit's: the watchdog restarts the station);
 * sleep [ms] (the screen dark as Sleep after makes it, touched ms later, and the backlight every 25 ms, 0 to 1023);
 * the hardware: power [fast 0|1 | usb 0|1 | regs |
 * pretend <percent>|off] (pretend: as if a battery at that charge ran it, and switching off only said so), motion [cal],
 * compass [pretend <deg>|off] (the GNSS module's, and its calibration; pretend: as if the module were fitted, its field
 * turned with the station, which points at that bearing now; nothing of it is kept),
 * gnss [on|off] (the GNSS module's satellite receiver, as its switch; its latitude to a tenth of a degree, no more of its
 * position; and the module's barometer),
 * time [set YYYY-MM-DD HH:MM], beep [hz ms], keyboard, touch [burst <x> <y> <n> <ms>] (its counts; n quick taps queued
 * as a finger's); the Kestrel: kestrel [find | pick <i> | guns | receive | stop]; the chronograph: xero [i] (how it stands, or
 * the i-th session read; its pages do the rest: open xero_read, xero_pair, xero); the weather and the wind in use, their
 * source and the Kestrel's stream: weather [kestrel | hand |
 * pretend <C> <hPa> <m/s> <gust m/s> <from, deg right of the line>] (as if the Kestrel had just told it, until a restart);
 * holds <range> [inclination [wind [gust [from]]]] (one shot's holds, as the unit's solve);
 * the rifle's link: link [look 0|1 | ask HUD-<n> | forget];
 * Wi-Fi, agents let in, and the update: wifi [on | off | unused <s> (as if nothing
 * had used it on the battery that long: 595, and it asks 5 s later)], agents [on | off], ota [check | install].
 */
#pragma once

/* Starts reading commands from the console; the console's driver is installed first (app_main) */
void st_remote_start(void);

/* And from the network, where Settings lets it; once Wi-Fi has started */
void st_remote_start_net(void);
