# ADR-031 progress

## Built (2026-12-14)

- `board/bsp.c`: the panel's dimming on in the start-up sequence (`53h = 0x28`); the panel switched on at brightness 0, then `display_init()` sets the brightness setting, so the boot screen fades in. The brightness is written in one place, which remembers the setting; `set_display_dark()` sets 0 or puts the setting back.
- `services/low_power_mode.c`: an idle request first sets the brightness to 0 and waits `LOW_POWER_MODE_FADE_OUT_MS` (1500 ms, `app_cfg.h`) with the screen live, looking every 20 ms for activity or a wake request; either puts the brightness back and calls the idle off (logged `Idle called off: in use while the screen faded`). A press during the fade only brings the screen back (`low_power_mode_swallow_wake_press`). On wake: sleep-out, brightness 0, panel on, the setting.
- `tools/remote_control.c`: the timer of `idle <s>` also wakes during the fade, so an idle shorter than the fade is called off rather than leaving the unit asleep out of reach.

## Measured on owmc-3861330 (over Wi-Fi, on USB power)

Before (a probe build, 2026-12-14): see the ADR's "What we know".

After:
- Activity during the fade (a `tile` command 0.5 s into it) called the idle off; `state` then `idle=0`.
- `idle 1`: called off by its own timer; the unit stayed reachable.
- Four idles of 6 s: each entered idle 1.5 s after the request, woke by the timer; the first frame at 89.0, 89.5, 89.1 and 123.2 ms from the wake (before: 123.5, 123.0, 140.3 ms); the panel on at 64 ms as before.
- `scenario state_change`: PASS (no restart; largest internal DMA block 73728 bytes).
- Build clean, with and without the wake profiling switch (not committed).
- The build committed (no profiling switch) installed over the air and kept; one idle and wake on it as above.

The owner's look (`look_adr031`, 2026-12-14): fade out with no cut at the switch-off, fade in from dark, a touch during the fade, Settings, Brightness and the boot fade-in: "All looking good". The wait stays at 1.5 s.

Seen by the owner meanwhile, not part of this ADR: the screen is white while the unit boots, now shown as it fades in.
