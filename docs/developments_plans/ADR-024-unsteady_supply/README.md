# ADR-024: the unit never freezes on an unsteady supply

Status: **Built**, closed by the owner on 2026-12-07 ([progress](progress.md), steps 3 to 5). The freeze came back on ADR-023's build on 2026-12-06 and the owner folded its diagnosis into this ADR. Its cause, caught by the stack watchpoint with a backtrace: the level's sensor task ran out of stack after a rotation, when placing the minus sign laid out the whole screen in that task, with ADR-023's dope card working out its targets there. Fixed at the cause with the rest of its class (work runs on the task that owns it), with the log kept across a restart, the stack watchpoint, a wider core dump stack and a boot race in the Wi-Fi remote control; every test of step 4's plan passes on the unit, the touch wake from light sleep included. Not proven: that this overflow was the 22:42 freeze itself. Earlier: approved by the owner on 2026-12-06, before ADR-023 ("Yes, ADR-024 first"); closed by the owner the same day with steps 1 and 2 built and the freeze not reproduced ([progress](progress.md)). Every reset now says why over Wi-Fi, the log over Wi-Fi keeps over an hour, and the flicker can be switched on and off. Step 3 had no cause to fix: none in 53 tries after the three failures, the failing sequence included. If a unit does not come back again, AGENTS.md says to read `lastreset` and the log first and open an ADR from them. Comes from ADR-022, which found the freeze and closed without its cause ([ADR-022 progress](../ADR-022-dependency_update/progress.md), "The unit did not come back from an idle after Stream" and after).

## What we want

Whatever the USB supply does (sagging, dropping in and out many times a minute, or gone), the unit keeps running, or restarts by itself and comes back. It never sits frozen until someone touches it. After any reset it says why, in a way that can be read without a USB cable.

## Owner's direction (2026-12-06)

- The requirement: the firmware must handle an unsteady supply and must not let the unit freeze.
- The owner's explanation of the flicker: the unit draws more current than the PC's port gives, so the port's voltage sags.

## What we know (2026-12-06)

- **The freeze, as seen** (the turret unit `owmc-8626470`, on a PC port, ADR-022's final firmware). `idle 10` over Wi-Fi a few seconds after Stream was left did not come back three times between 01:15 and 02:00:
  - once the unit was unreachable for about 10 minutes, then answered with no restart;
  - once it had restarted about 9 minutes later;
  - once it was still unreachable after 23 minutes and needed a touch.

  Later that morning, 38 tries did not fail: 18 of them on the same flickering supply, 6 on battery with light sleep. The old firmware got 3 tries on the flicker that night, and all came back. So nothing yet ties the freeze to one firmware.
- **Nothing recorded why.** The restart left no core dump, so it was not a panic: a brownout, an RTC watchdog or a power cycle. Its reason was not readable over Wi-Fi:
  - `crash_report_log_last_reset()` logs the reset reason (and a stored dump after a crash) about 2 ms into boot;
  - the remote control's log over Wi-Fi (`rc_net`'s ring) starts at about 5.9 s, so those lines go to the USB console only;
  - the USB console drops once the unit light-sleeps on this cable, and comes back only on a replug.
- **The supply.** On this cable the PMIC reads USB power present, then gone, every few seconds (`pmic`: `usb=1` with `vbus=0`; `pmic regs`: `vbus_good=0`). By default the unit takes up to 1000 mA from USB (`vbus_current_limit`, `pmic_settings.c`) and charges at 500 mA. A PC's USB 2.0 port is specified for 500 mA. ADR-016 already lowered the system voltage floor to 4.1 V (VSYS DPM) so the cell charges from a PC port.
- **Each flicker moves the power state.** On USB power the firmware holds a power lock (no light sleep); without it the unit light-sleeps when idle. So a flickering supply toggles that lock and the "USB power in/out" handling every few seconds.
- **The brownout detector** is on at its highest level (`CONFIG_ESP_BROWNOUT_DET_LVL_SEL_7`).
- **The freeze again, read with steps 1 and 2** (2026-12-06, the same unit on the same PC port, on USB at the bench, ADR-023's step 3a build; [progress](progress.md), "The freeze again"):
  - USB power came and went every few seconds; at 22:05:45 `idle` was sent while it read out, so light sleep was on. The unit stopped the radio, entered light sleep, and never answered again over USB, though asked every 2 minutes for 36 minutes.
  - A touch at about 22:42 lit the screen, frozen. About 10 s later it restarted by itself: `lastreset reason=TASK_WDT`, no late tasks recorded, no new core dump.
  - So the task watchdog's interrupt never ran (it records the late tasks and the panic writes a dump): the processor could not take interrupts, and the watchdog's second, hardware stage reset the chip. A hang below the tasks, not a task waiting on a lock.
  - Unlike this ADR's step 2 tries, this idle really entered light sleep. The log ring is cleared at a restart, so the freeze's own log was lost.

## What we do

1. **Make every reset explain itself over Wi-Fi.** The boot's first lines (the reset reason, the stored dump's summary) reach the log over Wi-Fi, and `state` (or `pmic`) gives the last reset's reason. Then any freeze or restart in the field or on the bench leaves its evidence, whoever is watching.
2. **Make the sag on purpose.** Reproduce it rather than wait for it: the PC port with the input limit above what the port gives, or a bench supply with a current limit. Log the PMIC's view over the run (USB present, input voltage, the input limit in force, the system voltage), with the reset reasons from step 1.
3. **Fix at the cause.** What the cause is decides the fix; nothing here is chosen yet. Candidates to test, not to stack:
   - an input current limit above what the port gives;
   - the power state flapping with the supply (the power lock, light sleep entered and left on every flicker);
   - a wake line left low or a wake source lost, so the unit sleeps with nothing to wake it;
   - a brownout.

   If one cause is not enough, a last line of defence, so the unit restarts by itself rather than staying frozen, is a separate choice put to the owner.

## How the unit shows it works

- A reset of any kind (`reboot`, `hang`, a cable pull on battery) is read over Wi-Fi afterwards with its reason.
- On the supply that sags (step 2), the ADR-022 repro (`logs/rc/adr022/repro.sh`: Stream, then `idle 10`) and plain idles run for under 10 minutes each: the unit comes back from every one, or restarts by itself and says why. The counters (`sleep`: `idle_battery_s`, `slept_s`) show the runs really light-slept.
- `scenario state_change` passes.

## Not in this ADR

- **Next ADR (the owner's choice, 2026-12-07):** the UI bridge takes the LVGL lock in the system event task and runs the screen's observers there (audit F4): Wi-Fi events then wait behind a frame. The fix moves that work to the LVGL task, a change to how the bridge works.
- ADR-023 takes these fixes when it resumes (its branch is behind this one).
- The audit's F6 to F10 (`logs/rc/adr024/audit_heavy_work.md`, not tracked): debug-only or fine as measured; not taken.

- `layer_tour --min-largest-dma 70000` with Stream in the round: Bluetooth brings the largest DMA block to about 51 KB, below ADR-020's own 60 KB mark, on the firmware before ADR-022 as after. A memory question for its own ADR.
