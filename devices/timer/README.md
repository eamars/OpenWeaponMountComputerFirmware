# The shot timer

The shot timer's firmware (ADR-036, a draft): an M5Stack StopWatch, the device of the kind `timer` on the OWMC link
(ADR-035; its part of that link is ADR-037). Its own ESP-IDF project, with the shape of every device (AGENTS.md).

- `main/board`: the StopWatch's power manager and expander, its panel and touch, its buttons.
- `main/services`: the sound (the codec in both directions, on one sample clock), the run (`tm_run.c`, plain C) and
  what the run reads from the hardware (`tm_platform.h`; on the StopWatch `tm_platform_esp.c`).
- `main/ui`: the timer's face (`tm_ui.c`, plain LVGL) and the check shown while the board is brought up.
- `main/tools`: the remote control's commands (`tm_remote.h` lists them).

Its screens run on a PC from the same sources: `tools/sim/sim.py --device timer`, with the PC's stand-ins in
`tools/sim/timer/`. On a StopWatch, `tools/remote_control/rc_run.py scenario timer_bringup` checks every part.

Build and flash from this folder: `idf.py build`, then `idf.py -p <port> flash`. If no port appears, hold the
StopWatch's red button about 4 s (2 s on one that never ran this firmware), until its green LED flashes: it is then in
download mode.
