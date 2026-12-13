# ADR-031: the screen fades out before it goes dark and fades in when it wakes

Status: **Built** (2026-12-14). Approved by the owner on 2026-12-14 ("Approve ADR-031"). What was built and measured: [progress.md](progress.md).

## What we want

When the unit idles, the screen fades smoothly to dark instead of switching off; when it wakes, the screen fades back in. Common phones do this. It is for comfort, not for saving power.

## Owner's direction (2026-12-13 and 2026-12-14)

- "The smooth transition of the screen before going dark, and when wake up from the sleep, similar to the common smartphones."
- No dimming a few seconds before the screen goes dark: "The feature is for quality of life purpose, and not for power saving."
- Probe the unit and the panel first, then decide.
- "I want somehow quick response to match with the common smartphone's response time." The panel's own fade is "on the slow side, but acceptable"; asked to choose between it and a quicker fade done by the firmware: "Panel's own fade".

## What we know

Measured on owmc-3861330 with a probe build (a temporary remote control command), 2026-12-14, and checked in the code and the panel chip's datasheet ([CO5300](../../../references/CO5300-Datasheet.pdf)):
- **Today the screen switches straight off and on.** `enter_idle_mode()` turns the panel off and to sleep at full brightness; `exit_idle_mode()` turns it on at full brightness before the screen is drawn again (`services/low_power_mode.c`).
- **The panel can fade by itself.** Its chip has a dimming switch (DD, bit 3 of command 53h; datasheet 7.5.40). Our start-up sequence turns it off (`53h = 0x20`, `board/bsp.c`). With it on (`0x28`), the owner saw one brightness change fade smoothly instead of jumping, twice over.
- **The panel's fade cannot be made quicker.** The datasheet documents the switch only as on or off: no speed, step or time. It is on the slow side of a phone's, and acceptable.
- **The panel's fade length is not known.** The look tests held each level 1.5 to 2 s. It cannot be measured on the unit: the panel answers reads on a line this board's driver does not listen to (every read gave 0), and the unit has no light sensor.
- **Fading by the firmware was tried and is not chosen.** Steps sent between frames were visibly uneven: on the level tile the LVGL task is busy 35 to 50 ms drawing a frame about 9 times a half second. Steps every 5 ms with no frame drawn were smooth at any speed, but freeze the picture and, on wake, hold back the drawing by the fade's length.
- **A brightness change costs 63 to 77 µs** on the panel's bus, at most 0.3 ms while the screen draws.
- **On wake the panel turns on 64 ms after the wake and the first new frame follows at 123 to 140 ms** (`wake_prof`, three wakes). Until then the panel shows the picture it held from before the idle, the same screen.

## What we do

1. **The panel's dimming on from start-up:** `53h = 0x28` in the start-up sequence. The start-up sequence sets brightness 0 before the panel turns on and full brightness after, so the boot screen fades in too. A change of Settings, Brightness fades as well.
2. **Going dark:** when the idle timeout runs out, the idle service sets the panel's brightness to 0 and waits for the fade, the screen still live while it fades, then turns the panel off and to sleep as today. The wait starts at 1.5 s; the owner's look on the unit sets it, shorter if the fade is visibly done sooner, longer if the panel's switching off cuts it. A touch, the button or movement during the wait puts the brightness back to the setting, and the unit does not idle. That touch only brings the screen back, as a touch that wakes the unit does today, so it never presses what is under the finger. `idle <s>` from the remote control goes the same way.
3. **Waking:** sleep-out, the panel on at brightness 0, then the brightness setting: the panel fades in while the first frame is drawn, so the wake takes no longer than today.
4. **The brightness written goes through one place** in `board/bsp.c`, which remembers the setting, so the idle service puts it back without reading the UI's settings.

Nothing stored changes, and no task is added. The probe's command is not kept.

## How the unit shows it works

On a unit, on battery over Wi-Fi:
- [x] **By the owner's eye:** the fade to dark, the fade in on wake (from dark, not from the old brightness), a touch during the fade bringing the screen back without pressing a button, the boot fade-in, Settings, Brightness fading, and no visible cut when the panel turns off after the fade.
- [x] `scenario state_change` passes.
- [x] The wake profile's first frame is no later than today (123 to 140 ms): 89 to 123 ms.
- [x] The build is clean.

## Not in this ADR

- A fade before the unit powers itself off at the sleep timeout or from the power menu.
- A setting to turn the fade off.
- A fade done by the firmware at a chosen speed.
