# ADR-024 progress

## Set up (2026-12-06)

- **The unit:** the turret unit (`owmc-8626470`) on a PC's USB port, the cable ADR-022 ran on, updated over the air (`ota_host.py --force --importance 1`). Its saved Power settings, which this ADR leaves as they are: USB input limit 1000 mA, charge current 1000 mA (`pmic regs`: `input_ma=1000 cc_ma=1000`); idle timeout Never.
- **The branch** starts from ADR-022's (`adr022_dependency_update`, PR #25, not yet merged), which this ADR needs: the update itself and the PMIC interrupt fix.
- Scripts and logs in `logs/rc/adr024/` (not tracked).

## Step 1: every reset explains itself over Wi-Fi

- **`lastreset`**, a remote control command: the reset reason `crash_report` logs at boot, with, after a crash, the task watchdog's late tasks and the stored dump's task and address, and the uptime. `crash_report` keeps what it logged at boot; the command reads it.
- **The Wi-Fi log ring** from 16 KB to 256 KB, in PSRAM. On the flickering supply each change of USB power logs two lines, at 8 to 16 changes a minute (below), so 16 KB held about 5 minutes. The freezes lasted 10 to 23 minutes: their log was gone before anyone could read it. 256 KB holds over an hour of it.
- `rc_run.py` matches `lastreset`'s reply.
- Build: no warning from our code.
- On the unit, over Wi-Fi: after the update's restart `lastreset reason=SW uptime_s=35`; after `hang`, `lastreset reason=TASK_WDT wdt="lvgl (CPU 0/1)" dump_task=IDLE0 pc=0x403814f7 uptime_s=39` (the dump names the task the watchdog interrupted; the late task is `lvgl`).

What step 1 does not cover: a reason that has no reset (a unit stuck asleep, or awake with its radio gone). For those, the log ring above.

## Step 2: the sag on purpose

`pmic ilim <mA>`, a remote control command: the USB input limit in RAM only (as the Power page before Save; a restart puts the saved one back). `logs/rc/adr024/flicker.sh` sets it, then reads `pmic` once a second for a minute and counts how often USB power came and went. The battery was full (100%, charger idle), so the unit drew only what it ran on.

| Input limit | Changes in a minute | USB power in |
|---|---:|---:|
| 1000 mA | 8 | 45% |
| 500 mA | 15 | 33% |
| 1000 mA | 16 | 54% |
| 100 mA | 0 | 100% |

So the owner's explanation holds: the unit asks this port for more than it gives. Even 500 mA, what a USB 2.0 port is specified for, is too much for this one; at 100 mA the battery makes up the rest and USB stays in. ADR-016 measured the same port on 2026-11-11 ([its progress](../ADR-016-weak_usb_charging/progress.md), "USB good switching on a PC port"): "VBUS good" switched every 1 to 2 s at 500 and 2000 mA while the PMIC's ADC read VBUS at 4.55 to 4.65 V, and another supply held 500 mA steadily. So the port cuts out rather than sagging slowly, and the PMIC's input voltage regulation (VINDPM, 3.88 V) cannot ride through it. The flicker can now be switched on and off from the remote control.

**The repro with the flicker on** (`logs/rc/adr024/repro.sh`, which now also reads `lastreset` each cycle; input limit 1000 mA, plain build): 12 of 12 back, no restart. But the unit hardly slept: 1.6 s on battery over the 12 idles. While idle (screen and radio off) it draws little, the port holds, and USB stays in. Last night's failing runs had the same (0 to 2.4 s of battery idle in the profile's idles), so light sleep is probably not part of the freeze; the idle path itself is (the radio stopped, then started and reconnected on the wake). This morning's clean runs in ADR-022 were on the profiling build as well as the plain one, so that is not the difference either.

**The sequence that failed, again:** `scenario profile` on the profiling build, as in two of last night's three failures, twice with the flicker on (12:40 and 12:44): both PASS, the unit back from every idle, `lastreset reason=SW` (no restart). The unit slept 1.1 s in all.

**The log across an idle** (plain build, 256 KB ring): `idle 90` over Wi-Fi, then a new connection read the whole idle: entering idle at 25.7 s, the radio stopped, idle left at 115.7 s, the radio started; no line dropped.

So since the three failures of 01:15 to 02:00: none in 53 tries (38 in ADR-022; here 12 repro cycles, 2 profiles and the idle above), over the old and the new firmware, the plain and the profiling build, steady USB, battery and the flicker.

## Closed (2026-12-06)

The owner closed this ADR with steps 1 and 2 built and the freeze not reproduced. What it leaves:
- `lastreset`, the 256 KB log over Wi-Fi and `pmic ilim`, all proven on the turret unit (above).
- In AGENTS.md: a unit that does not come back is read with `lastreset` and the log before anything else, and an ADR is opened from what they show.
- A suspect, from the code and not proven: after a wake, a reconnect that keeps failing is retried until the 10-minute Wi-Fi expiry (`wifi.c`, ADR-005 B8), which matches the one failure that came back by itself after about 10 minutes. The log of the next occurrence shows whether it is this (`Disconnected, reason`).
- Not done: step 3 (a fix with no cause found), and the owner's requirement is not shown met: a freeze can now be explained, not yet ruled out.

The turret unit runs this ADR's plain build, its saved settings unchanged (USB input limit 1000 mA after a restart).

## The freeze again (2026-12-06 22:05)

- **Where:** the turret unit (`owmc-8626470`) off the turret, on the same PC port by USB, running ADR-023's step 3a build (`v1.4.1-43-g43236f2-dirty+resolver`). Idle and Sleep set to Never; the idle came from the remote control.
- **The run:** `scenario state_change` over USB (`logs/rc/rc_state_change_20261206_220523.log`, not tracked). USB power: out at 22:05:36, in at 22:05:42, out at 22:05:44. `idle` at 22:05:45: idle entered, the radio stopped, `pm: ... Light sleep: ENABLED` and the sleep module's first line. Then nothing: the scenario's next commands (`wake`, `idle`, `rot`, `wifi on`) went unanswered, and so did a `state` every 2 minutes from 22:10 to 22:41.
- **The touch** (the owner, about 22:42): the screen came on, frozen. The unit restarted at 22:42:11 by itself. `lastreset reason=TASK_WDT dump_task=sensor_poller pc=0x403867ed uptime_s=34`; `pmic usb=1 vbus=4599`.
- **The reset says the processor was stuck, not a task:** after a late feed the task watchdog's interrupt records the late tasks (`wdt=` in `lastreset`) and panics, and the panic writes a core dump. Neither happened. The stored dump is older: a stack overflow in the level's sensor task during a crash loop at 21:55 on the same build (found by ADR-023, not this freeze). So the interrupt was never taken and the watchdog's hardware stage reset the chip, about 10 s after the hang began.
- **What it adds to step 2:** this idle entered light sleep with USB reading out; the 53 clean tries hardly slept. The log ring is in ordinary memory, cleared at boot, so this freeze's log is gone.

## Step 3: the log kept across a restart (2026-12-06)

- **Why:** the freeze ended in a reset by the watchdog's hardware stage, and the boot cleared the log ring, so its lines were lost.
- **What:** the ring and its indices live in PSRAM the boot does not clear (`EXT_RAM_NOINIT_ATTR`), with a check word; each line is written through the data cache to PSRAM at once (`esp_cache_msync`), since a hardware reset loses what the cache holds. At boot a whole ring is kept and the restart marked in it: `---- restart (<lastreset>); the lines above are from before it ----`. A ring whose check fails (a power-on, a write cut by the reset) starts empty. Lines a client has already read are gone from the ring, as before.
- **Flashing on this port fails:** three tries over USB each died partway through the app (the port dropped the link; the PMIC read `vbus=0` throughout). The unit fell back to its other slot. Updated over the air instead (`ota_host.py --force --importance 1`).
- **On the unit, over Wi-Fi:** after `reboot`, the next connection read the lines up to the radio's stop, then `---- restart (reason=SW) ...`. After `hang`: `---- restart (reason=TASK_WDT wdt="lvgl (CPU 0/1)" dump_task=IDLE0 ...)`, the watchdog's interrupt path working as built, unlike the freeze's reset.
