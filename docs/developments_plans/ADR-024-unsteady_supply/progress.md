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

## Step 4: a test plan for the freeze, and the watchdogs checked (2026-12-06)

- **Why:** one freeze in one condition is a thin baseline, and ADR-023's build (the one that froze) adds load and has a known stack overflow. So every condition the freeze could need is tried on both builds, each test under 10 minutes over Wi-Fi, each cycle judged by the unit's uptime (a restart sets it back), `lastreset` and the kept log.
- **Builds:** B1, this branch (the kept log). B2, ADR-023 with this branch's kept log and the stack watchpoint below (a local test branch, not pushed).
- **Tests:** T1 timer idles on battery. T2 idles while USB power comes and goes (the PC port does this by itself). T3 the Kestrel Stream foreground on and off, then an idle. T4 `state_change` and `layer_tour` (`--min-largest-dma 70000`). T5 (B2) the resolver: dope card steps, rifle changes, the aim screen. T6 `hang` with USB attached and its console not read, then read: each must record the late task and leave a dump. T7 a touch wake after a long idle (the owner's finger).
- **The script:** `logs/rc/adr024/repro_sleep.sh` (not tracked). Its first version gave up 15 s too early: after a 240 s idle the unit woke on time and joined Wi-Fi 2 s later, but answered only 100 s after that (by name; the address fallback is now in the script). That run's `lastreset` was the earlier `hang` test's, not a new reset.

**The watchdogs:**
- Task watchdog: 5 s, panics, watches both idle tasks and the LVGL task. The LVGL task's longest normal work is tens of milliseconds (the resolver's card: 35 ms to work out, 22 ms to draw), so the margin is wide. Kept.
- Interrupt watchdog: 300 ms, ESP-IDF's default; never fired falsely here. Kept.
- **A gap:** on a timeout the task watchdog's interrupt prints the late tasks to the console (ROM output to the USB Serial/JTAG) before it calls the handler that records them, and before the panic. A print that waits on a USB host that does not read would leave no record and no dump, and the hardware stage would reset the chip: the freeze's signature (and its unit read `usb=1` after the reset). T6 tests it.
- **A gap:** FreeRTOS checks a stack's end only at a task switch, after the overflow may have corrupted memory. `CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK` panics at the write itself (the last debug watchpoint; a debugger has one fewer). In B2 first.
- Not taken: ESP-IDF's watchdog during sleep (experimental, timer wakes only); the processor's PC at a watchdog reset (recorded by the chip, but read only by the bootloader, which over-the-air updates do not replace).

**Results:**

| Test | Build | Result |
|---|---|---|
| T1 4 x `idle 60` on battery | B1 | Pass: each back in 68–70 s, no restart; 5 idles, 311 s slept |
| T3 6 x (Stream on 8 s, off 8 s, `idle 20`) on battery | B1 | Pass: each back in 28–29 s, no restart (the Kestrel was off: the link waited with BLE up) |
| T4 `state_change`, `layer_tour` (`--min-largest-dma 70000`) | B1 | Pass for the freeze: `state_change` PASS; `layer_tour` FAIL on its memory mark only (51,200 B with Stream's Bluetooth up, back to 81,920 B after), as recorded before ADR-022 |
| T1 4 x `idle 60` on battery | B2 | Pass: each back in 67–71 s, no restart (the stack watchpoint and light sleep together) |
| T3 6 x (Stream on 8 s, off 8 s, `idle 20`) on battery | B2 | Pass: each back in 28–30 s, no restart |
| T5 the resolver in each rotation | B2b (B2 with each task's stack low point in `stats`; local) | **Fail: a panic** 1 s after `rot 1`, on the level tile. The stack watchpoint stopped the level's sensor task as an interrupt frame reached its stack's last 32 bytes. Its backtrace is below |
| T4 `state_change`, `layer_tour` | B2b | `state_change` PASS; `layer_tour` the memory mark only (49,152 B with Bluetooth up) |
| T5 the resolver in each rotation, then a restart in rotation 3 | B2c (B2b with the fix below) | **Pass:** all four rotations, no panic; the restart in rotation 3 (the 21:55 crash loop's condition) boots clean. It found the boot race below |

## Step 5: the cause, caught (2026-12-07)

**The overflow, with its backtrace** (the dump read over USB, decoded against B2b's ELF): the level's sensor task (`unified_sensor_poller_task`, 3,072 B) set the tilt label and placed the minus sign with `lv_obj_update_layout()` and `lv_obj_align_to()`. In LVGL either one lays out the whole screen, in the calling task. After a rotation the whole screen is waiting, so that task ran every tile's size-changed handler: ADR-023's dope card worked out 12 targets and logged a line, and the line's USB write overflowed the stack. The 21:55 crash loop (the same task's overflow, on the same build, during rotation tests) fits; so may the freeze, on that build: an overflow the canary check misses corrupts the memory beside the stack. Not proven for the freeze itself.

**The invariant broken:** work belongs to the task that owns it. A task that notices something (a reading, a command, a shot, an event) must not do another module's heavy work on its own stack. An audit of the code for the same class (`logs/rc/adr024/audit_heavy_work.md`, not tracked; read only, estimates not measured) found it in more places. The owner chose to fix F1, F2 and F5 here, measure F3, and leave F4 to its own ADR:

| | Where | Fix |
|---|---|---|
| The level | The sign placed from the sensor task | The sign is the digits' child, just outside their left edge (their drawn area widened by one sign, since LVGL clips an overflowing child to it): LVGL places it in its own task. The sensor task sets text only |
| F1 | The remote control's `tile`, `rot`, `settings`, `ota`, `layer` and `outline` ran their screen work (layouts, the tiles' enable callbacks, views rebuilt) in its own task (4 KB over USB, 5 KB over Wi-Fi) | They run in the LVGL task (`lv_async_call`, as `snap` already did); the command's task waits and replies. While LVGL is stopped (idle) the job is withdrawn and the command answers `@err busy` |
| F2 | On a shot the level's sensor task started the timer, stepped the target, updated labels and logged; a target step was dropped if the LVGL lock was busy for 1 ms | The sensor task counts shots (atomic); an LVGL timer acts on each one. No shot is lost to a busy lock |
| F5 | At a sensor reset the BNO085 driver re-sent every report from inside its receive callback | The callback sets `reports_pending`; the driver's task re-sends, as it does the calibration. Pending work is also done when its wait times out, since a callback that ran in another task's SH-2 operation leaves it and a reset sensor sends nothing more |
| F3 | `app_main` (3,584 B) builds the whole UI | Measured: a line at the end of `app_main` |
| Found by T5 | After a restart the Wi-Fi remote control sometimes never listened (port refused, not found by `find`); the unit was otherwise well. `rc_net` learnt of the address only from events, and one that came before its handlers were registered was missed, while the Wi-Fi service had not yet set its own connected bit (it sets it after starting mDNS). Proven: switching Wi-Fi off and on over USB brought it back | `rc_net` serves while the Wi-Fi service reports the connection, waiting on that state; the events still end serving at once |
| Kept | `CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK` in `sdkconfig.defaults.esp32s3` | Proven alongside light sleep (T1, T3 on B2) |

**Stacks** (bytes never used, `stats` on B2c after T5): the two `sensor_poller` tasks (the level's 3,072 B and the BNO085 driver's 4,096 B share the name) 968 and 1,824; `STABILITY` 912 of 3,072; `rc_serial` 1,148 of 4,096 after a few USB commands, before F1; `IDLE0/1` 652–772 of 1,536. `app_main` on B1: 1,036 of 3,584 at the end of the start-up.

**The fixes on the unit** (B1m: this branch with the fixes, and the trace facility switched on in the local `sdkconfig` only, for `stats`; `logs/rc/adr024/t8_fixes.sh`, not tracked):

| Test | Result |
|---|---|
| In each rotation, over Wi-Fi and over USB: `rot`, `tile` to the dope tile and back, `layer fg 1`, `2`, `0`, `settings open Wi-Fi`, `settings home` | Pass: no restart. Stacks after it, bytes never used: `rc_serial` 1,432 of 4,096 (1,148 before F1 after a few commands only), `rc_net` 1,988 of 5,120, the LVGL task 8,668 of 16,384 (it now does that work) |
| `bnoreset` (F5) | Pass: the reports came back (`grav`'s count rose by 415 in about 7 s) |
| Three restarts | Pass: the Wi-Fi remote control answered after each |
| `app_main` (F3) | 1,036 of 3,584 bytes never used at the end of the start-up, without the resolver |
| The level's sign | Shown whole in every rotation (snaps); `-101` fills the 80 px box in landscape, as the placement before did |

**With the resolver** (B2d: ADR-023 with these fixes and the trace facility; a local test branch):

| Test | Result |
|---|---|
| T5 the resolver in each rotation, then a restart in rotation 3 | Pass: no panic; the Wi-Fi remote control answered after the restart. Stacks before the restart, bytes never used: the two `sensor_poller` 1,112 and 1,744, `STABILITY` 952, `LPMON` 1,724 of 4,096, `rc_net` 2,652, `rc_serial` 3,168, the LVGL task 9,192; ESP-IDF's `ipc0/1` 392–544 of 1,280 and `IDLE0/1` 764–772 of 1,536 |
| F3 `app_main` | 924 of 3,584 bytes never used at the end of the start-up. The start-up takes the same path every boot and its stack is freed after it, so the measured margin stands; the UI stays built there |

**T6, the watchdog's record with USB attached:** `hang` over Wi-Fi with COM11 attached and not read, then with it read: both times the task watchdog printed the late tasks, `lastreset` read `wdt="lvgl (CPU 0/1)"` and a dump was written. The stalled print does not happen on this host, so the freeze's reset without a record stays unexplained by it; the overflow, now stopped by the watchpoint with a dump, is the likelier cause.

**The core dump writer's margin:** writing that dump it used 1,440 of its own 1,792-byte stack (436 left). The dump is the evidence, so `CONFIG_ESP_COREDUMP_STACK_SIZE` is 2,304 (948 left, measured the same way; 512 B of internal RAM). `state_change --min-largest-dma 70000` on the final build: PASS, largest DMA block 81,920 B.

**T7, a touch wake after a long idle** (the freeze's path; B2d, ADR-023 with these fixes; the level tile, portrait; `idle` with no timer, so only the owner's touch ends it):

| Run | Result |
|---|---|
| USB in the PC port | Woke lit and live, no restart. But the port's power came and went: the unit light-slept only 60 s of its 342 s idle, and the motion detector woke it while it was not asleep. Not the freeze's path |
| USB unplugged (on battery) | **Pass:** 308 s idle, light sleep throughout (249 s asleep), woken by the owner's touch: lit and live (the owner; a snap after it shows the level), no restart |

## Closed again (2026-12-07)

The owner closed this ADR after T7. What it leaves:
- The log over Wi-Fi kept across a restart, with the restart marked in it.
- `CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK` and `CONFIG_ESP_COREDUMP_STACK_SIZE` 2,304 in `sdkconfig.defaults.esp32s3`.
- Work on the task that owns it: the level's sign, the remote control's screen commands (which now answer `@err busy` while the unit is idle and LVGL stopped), the shots, the BNO085's reconfiguration after a reset; `rc_net` following the Wi-Fi service's state; `app_main`'s stack line at boot.
- AGENTS.md: the rule for new code, and the freeze's state.
- Not proven: that the overflow was the freeze of 22:42. If a unit freezes again, the watchpoint stops an overflow with a dump, and the kept log shows the lines before it.
- Next: audit F4 in its own ADR. ADR-023 resumes with these fixes.

