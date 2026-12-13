# ADR-030 progress

## Built (2026-12-13)

The numbers are the README's findings.

- **1, 4** `services/firmware_check.c`: `firmware_check_init()` (the slot's state, the failed version) first thing in `app_main`; `firmware_check_start()` at its end says so and starts the check. The slot table is written by the check's task alone; `firmware_check_keep_now` and `firmware_check_restart_asked` ask it and wait (see "What the unit found").
- **2** `firmware_check_restart_asked()` before the power menu's Restart and Power off, the skin row's restart, and the remote control's `reboot` and `skin <n>`.
- **3** `ota_mode_check_again()`.
- **5** `ui/views/resolver_aim.c`: `heading_counts(stage)`.
- **6** `kestrel_rifle_listener_t` returns `esp_err_t`; `kestrel_service.c` counts a gun received or kept, says "Received", and spends the app's Override, only when it was taken; "Cannot use <name>" on the receive's line and "The unit cannot use this gun" for a rifle read.
- **7** `services/ballistics.c`: `rifle_mutex`; `reload_rifle_in_use()` after a record that does not decode; the comparison with the Kestrel's holds under the same lock.
- **8** `ballistics_read_kestrel`. **9** `resolver_view.c`, the From editor. **10** `meter_serve`.
- **11** The compass's tile no longer calls `prevent_idle_mode_enter`; `compass_idle()` from `low_power_mode`'s idle entry; the screen's timer goes back to the first screen when the service's routine has ended. `ota_ui_result` ends the update's hold.
- **12** `compass_routine_stop_learning()`.
- **13** `components/bno08x`: the write's bound (`BNO085_I2C_WRITE_GIVE_UP_MS`, tried again every 10 ms and logged once for a run), the reset on giving up and on a soft reset not taken; `bno085_hardware_reset` waits for the sensor's ready signal, at most 500 ms, as the boot does.
- **14** `compass.c`: `report_lock` and each watch's deadline; `bno085_configure_report` under the sensor's lock.
- **15** `ota_mode.c`: `OTA_WIFI_WAIT_MS`, and the row's text.
- The remote control's `aim` withdraws its report when it could not start (found by the sensor test below: the driver sends every report asked for again after a reset, so one whose switch-on failed came on with nothing to switch it off).
- AGENTS.md: work that maps the flash needs a stack in internal RAM; a restart asked for while a firmware is on trial. `docs/releases/README.md`: the next release's known limit.

The fixes were read by the two readers who raised the findings. They found the reset returning before the sensor was ready (now waited for), the compass's lock held across a save (now given back before it) and the comparison outside the rifle's lock (now inside).

## What the unit found

The first test of finding 2 failed, and showed a fault in its fix. `reboot` at 35 s of a test firmware on trial: "kept: a restart was asked for", then a panic in the remote control's task and the unit back on the firmware before, saying the update did not start. The dump (`lastreset`'s `bt=`): `esp_ota_mark_app_valid_cancel_rollback` maps the flash to read the slot table, and ESP-IDF asserts that the caller's stack is in internal RAM (`esp_cache_freeze_caches_disable_interrupts`); the remote control's task and the LVGL task have theirs in PSRAM. ADR-029's own callers were its check task and the update task, both in internal RAM. The write now runs on the check's task only, whoever asks. The unit had done what ADR-029 built: one restart, back on the firmware before, the failed version named.

## Measured on the hand unit (owmc-3861330, on USB power, over Wi-Fi), 2026-12-13

Firmwares served by `scripts/ota_host.py --force --importance 1`. The test builds carried one temporary edit, not committed: the sensor's I2C write refused from 60 to 75 s after the start.

| Case | What the unit did |
|---|---|
| A restart asked for while on trial (test build, `reboot` once `ota` said `state=none pending=1`) | "kept: a restart was asked for, and an update source has answered"; started again on the same firmware as valid (state 2), `fellback=-`. The source answered late in that start (GitHub, about 50 s), so the ask came at 60.2 s, a moment before the check's own tick: the firmware was kept by the ask, from the remote control's task |
| A good firmware left alone (`v1.4.1-232-g0e5bf8b+resolver`) | `pending=1` at 16 s; "kept: it ran a minute and an update source answered" at 61.9 s |
| The sensor refusing every write for 15 s (`aim 2` at 62 s) | `@err aim ESP_FAIL` after 1.0 s; ten times "refused writes for 1000 ms: given up", each followed by "Hardware reset pulsed on pin 8, ready after 100 ms" (99 to 110) and the sensor's reset notice; at 76.3 s, the window over, the dynamic calibration, the periodic save and the four reports set again by themselves; `grav` live after it (n 2886, 3484, 3638); `lastreset uptime_s=90`, no restart. One `grav` waited 5 s for the sensor's lock while the poller sent the reports again |
| The compass's routine left running (Start, the still step passed at 3.1 s, then `idle 20`) | "The unit idles during the routine: ended, nothing saved"; "Routine ended, not saved"; the sensor restarted, ready after 100 ms, its reports set again; the unit stayed idle its 20 s (the restarted sensor's "still" report did not wake it); on the wake the first screen; the record as before (47.8 uT, 14 passes) |
| `scenario state_change --min-largest-dma 70000` | PASS; largest DMA block 73,728; free internal RAM 151,031; no restart |

The unit ends on `v1.4.1-232-g0e5bf8b+resolver`, kept; its skin, level colours, stage and tile as found.

Both builds (with and without the resolver) print no warning from `main/` or `components/`.

## Not seen

- **Finding 5 on a unit:** the wind's aim screen after Clear all. It clears the stage a unit holds, and the hand unit held the owner's. For the owner, or the turret unit: aim a target, Clear all, open the wind's aim screen: From reads "--" with "Aim a target first, or By hand", and Set does nothing.
- **Finding 1 as a race:** the order is in the code (`firmware_check_init` before the event loop and Wi-Fi); no start was made to lose it.
- **Findings 6 to 10** need a Kestrel, the Kestrel LiNK app or two hands at once; read in the code by two readers, not run.
- **A sensor that answers nothing at all** (no ready signal after its reset): the test refused writes only.
- **The power menu's buttons and the skin row** while on trial: they call the same function as `reboot`, from the LVGL task.

## Left, from the review of the fixes

- The app is told a gun was taken before the unit has tried to use it (the gun's end is acknowledged first); a gun the unit cannot use shows "Cannot use <name>" on the unit only. Answering after the try changes the timing the owner's phone was proven with.
- On the compass's tile the stability classifier (10 reports a second) stays on through an idle, until the tile is left or the unit switches off.
