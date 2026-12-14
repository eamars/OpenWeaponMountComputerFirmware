# ADR-033: the unit says why it powered off

Status: **Built** (2026-12-14). Approved by the owner on 2026-12-14 ("Approve ADR-033"). What was built and measured: [progress.md](progress.md).

## What we want

When a unit powers itself off, it says why the next time it starts, and `lastreset` shows it, over USB and over Wi-Fi. When the power went with no reason recorded, that says something too: the firmware did not switch it off.

## Owner's direction (2026-12-14)

- The unit went dark overnight with no reason anyone could see. The owner suspected the PMIC, parked the diagnosis, and asked for the crash reason to be read once the unit was back.
- Asked whether to open an ADR so the next time explains itself: "Yes please".

## What we know

From owmc-3861330 on 2026-12-14, after it was back on v1.5.0's draft, and checked in the code and the AXP2101 datasheet (`components/XPowersLib/datasheet`):
- **Its power went at 09:09:01.** Windows logged its USB device removed then. It had been on the PC's port since a flash at 00:56, and the PC did not sleep. The battery read 100% at midnight.
- **The ESP32 says POWERON.** Its power was cut; it did not crash. The log kept for Wi-Fi is in PSRAM, which a power cut erases, so nothing from before survived.
- **The PMIC's power-off source (0x21) read 0x02, "software".** Every boot log since November reads the same (263 of 263), so at first it looked stuck. The tests below show it is not: it holds the latest power-off's source. After the menu's power-off it read 0x02, and after a 10 s press 0x01 (the button). So at 09:09 the firmware powered the unit off. With Sleep at Never and nobody at the menu, that leaves the low battery. The power-on source (0x20) is set at each start (0x04 here: USB power arriving).
- **The firmware powers the unit off from one function** (`pmic_power_off()` in `services/pmic_axp2101.cpp`), reached three ways:
  - Power off in the power button's menu (`ui/settings/power_page.c`);
  - the Sleep timeout, after the unit has been idle that long (`services/low_power_mode.c`);
  - a low battery: not on USB, at most 5% and under 3.6 V, two readings in a row (`services/pmic_axp2101.cpp`). "On USB" is false while the input is in VINDPM, the PMIC holding a sagging supply up.
- **None of the three leaves a trace that survives.** Each one logs a line, and the power cut erases it.
- **Other ways off do not go through the firmware:** holding the button 10 s (the PMIC's own long press, set to restart the unit: 0x22 bit 0), the PMIC's protections (die temperature, DCDC under or over voltage, VSYS under voltage), or a cut in the hardware.
- **NVS writes already run from tasks whose stack is in PSRAM:** the settings are saved from the LVGL task. Mapping the flash from such a stack aborts (ADR-030), which NVS does not do.

## What we do

1. **Before it powers off, the PMIC service saves why:**
   - the way (`menu`, `sleep` for the Sleep timeout, or `low_battery`);
   - the battery's percentage and voltage, and whether USB was in;
   - the uptime.

   It saves this in its own NVS namespace, then switches off. `pmic_request_power_off()` takes the way as an argument, and the low-battery path passes its own. The record is a new struct in a new namespace, so no saved setting changes.
2. **At start-up it reads the record once and erases it.** It is shown only when the reset reason is POWERON. After any other reset it is dropped: a power-off that did not happen leaves the unit running, so the record would be stale.
3. **`lastreset` and the boot's log say it**, for example `off=low_battery soc=4 vbat=3580 usb=0 ran_s=29520`. After a POWERON with no record they say `off=none`: the power went without the firmware switching it off. Then the PMIC's own reason follows, from 0x21, for example `off=none pmic=button` or `pmic=vsys_low`. `pmic=software` there would mean a power-off by the firmware whose record failed. After other resets they say nothing about it. (The PMIC's reason was added while building, once the register was found to hold the latest power-off.)

Nothing is shown on the screen, and no task is added.

## How the unit shows it works

On owmc-3861330, with the owner's hands for the button and the cable (readings in [progress.md](progress.md)):
- [x] **Power off from the menu,** then on: `lastreset` gives `reason=POWERON off=menu` with the battery's readings.
- [x] **The Sleep timeout:**
  - Sleep set to 1 minute (Idle stayed at Never; `idle 300` from the remote control), then on: `off=sleep`.
  - The unit's own settings put back after.
- [x] **The low battery,** with a temporary build whose level is above the battery's, unplugged: `off=low_battery`, with `usb=0`. The build was not kept; the unit was put back on this ADR's build.
- [x] **A power-off the firmware did not make:** the button held 10 s (the PMIC restarts the unit), then on: `off=none pmic=button`.
- [x] **Any other restart** (an update's restart, `reboot`) shows no `off=`. A second POWERON with no new record shows `off=none`, not the old record.
- [x] `scenario state_change --min-largest-dma 70000` passes.
