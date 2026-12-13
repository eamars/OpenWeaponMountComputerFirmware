# ADR-030: the review's findings, put right

Status: **Built** (2026-12-13). Asked for by the owner on 2026-12-13, with the fixes. What was built and measured: [progress.md](progress.md).

## What we want

The firmware as ADR-025 to ADR-029 left it does what those records say, and holds no fault a review of it can find: a wrong hold, a unit that never switches itself off, a wait without end, two tasks crossing.

## Owner's direction (2026-12-13)

- "You are the reviewer agent. Your job is to review the implementation against the project in terms of 1. Its functional implementation accuracy against the recent ADRs. 2. Its code quality and implementation. 3. Power efficiency 4. Other bugs that are not addressed. 5. Potential race conditions." And: "for any discovered issues you shall collect, and fix all of them at the end of the review."
- On a restart or a power-off asked for while a new firmware is still on trial (finding 2 below), of three choices: "Keep if network answered".

## What we know (the review, checked in the code, 2026-12-13)

Three readers: one on ADR-028 and ADR-029, one on ADR-027 and the parts of ADR-023 under it, one on ADR-025 and ADR-026 with power and the tasks' shared state across the services. Each finding below was then read again in the code by the first, and the fixes by the reader who raised them. ADR-028's code (the `skin` command, the rows' words) was found sound.

**A new firmware on trial (ADR-029)**

1. **The version that failed was read too late.** `firmware_check_start` ran at the end of `app_main`, after Wi-Fi had started. The update check asks whether a manifest's version is the one that failed here; in one logged start it ran 0.8 s after the answer became known (`FirmwareCheck` at 9.13 s, the check done at 9.95 s). A quicker join asks first, and the failed version is offered again.
2. **Any restart while on trial fell back.** The bootloader marks a firmware still pending as aborted at the next start, whatever restarted the unit (`bootloader_utility.c`). So Power off or Restart from the power menu, a change of skin (it restarts) or the remote control's `reboot`, in the firmware's first minute, put the unit back on the old firmware, with "The update to vX did not start" on the Version page and vX not offered again.
3. **The check's own second ask counted as the user's.** `firmware_check` asked again through `ota_mode_check_now`, which is the Check for update row's tap: an ordinary update found by it would have opened its offer by itself.
4. **Kept, a moment before it was.** `keep()` cleared its flag before the slot table was written; an install starting in that moment found the firmware still pending, and ESP-IDF refuses to write an update then.

**The resolver's screens (ADR-027)**

5. **The wind could be aimed in a stage that had ended.** The aim screen kept its heading lined up after Clear all, or after the reference lost its aim or range. With no target aimed the wind's screen then showed a live bearing against the old stage's 0 and Set stored it; the next target aimed started a new stage from its own 0, so the stored wind stood against the wrong line and every windage hold was wrong by the angle between the two. ADR-027 says that with no target aimed the wind's screen shows "--" and "Aim a target first, or By hand".
6. **A gun the unit could not use was said to be received.** The rifle listener returned nothing: "Received and in use" showed, a Keep counted it, and the app's Override was spent on it, so the guns after it were added instead of replacing.
7. **The rifle the resolver holds and the rifle the unit names could differ.** A rifle taken from the Kestrel (its task) and Use this rifle on the unit (LVGL, the remote control) each loaded the resolver under one lock and named the rifle in use under another; crossed, the screen named one rifle and the holds came from the other. Unlikely: both within a moment.
8. **A second read took the first read's wind.** Weather's Read now, refused because a read was running, still cleared that read's request for the stage's wind: it ended "done" with the wind not taken.
9. **By hand, opened and left, moved an aimed wind** to the half hour the editor showed (243° became 240°), and the card turned Changed since sent.
10. **A phone left connected kept the unit awake without end.** Receiving from the Kestrel LiNK app counted as use every second while connected, and the app stays connected and keeps asking.

**The compass, the sensor and power (ADR-025, ADR-026)**

11. **Left on the compass's screen, the unit never idled nor switched itself off.** The tile held idle off from entry to exit, and none of its screens ends by itself: Pass with Done not tapped, the first screen, a failure. On Strong field the sensor also went on learning and reporting the field every 20 ms. The routine needs no hold: its moves count as use, and its still step is 3 s against a shortest idle of a minute. The update's result screen held idle off the same way.
12. **On Strong field the sensor learnt on after the judgement,** so Save kept what it learnt while the user read the screen, with the field recorded from the judgement.
13. **A write the sensor refused was tried without end,** with the sensor's lock held: the I2C write answered every error as "busy, try again" (`bno085_i2c.c`), and SH-2 loops on that. On the LVGL task, the timer task or the sensor's own. The soft reset's failure branch could never run (`attempts == 0` after a loop that ends at -1).
14. **Who wants a report and what the sensor is told could cross:** the watches' timers (timer task) against the screens (LVGL task) in `compass.c`, as check-then-set on flags, could leave the rotation vector off under an open aim screen, or the field reported with nobody watching; and `bno085_configure_report` copied a report's settings outside the sensor's lock, under which the poller reads them after a reset.
15. **The update check woke once a second** while it waited for Wi-Fi, and its row went on saying "Waiting for Wi-Fi..." after Wi-Fi was switched off.

**Looked at and left**

- **The compass's "On the charger" screen follows the PMIC's reading,** which on a weak PC port drops for seconds at a time (ADR-026 step 8), so the screen changes with it. Each reading is true when taken; holding it would make every user wait after unplugging.
- **The skins' pictures in git:** stored as binary on this checkout (`git ls-files --eol` says `-text`), whole with `core.autocrlf=true`.
- **The factory calibration's tile** holds idle off as the compass's did. Its captures are the unit lying still, hands off, which is what idle looks for; it is a bench routine. Left as it is.
- **The UI bridge's LVGL work in the system event task** stays ADR-024's candidate for its own ADR.

## What we do

1. `firmware_check_init()` reads the slot's state and the failed version first thing in `app_main`; `firmware_check_start()` at its end only says so and starts the check.
2. A restart or a power-off asked for on the unit or by the remote control (`firmware_check_restart_asked`: the power menu's two buttons, the skin row, `reboot`, `skin <n>`) keeps a firmware on trial when an update source has answered or Wi-Fi is not in use: the user working the unit stands for its minute. With no answer yet it stays pending and falls back, so a firmware that cannot be updated again is still never kept.
3. `ota_mode_check_again()`: a check no source answered, asked again, without the user's mark.
4. The slot table is written by the check's own task, under a lock held until it is written; whoever else wants the firmware kept (an install, a restart asked for) asks that task and waits. Found on the unit: ESP-IDF maps the flash to read the slot table, which needs the caller's stack in internal RAM, and the LVGL task's and the remote control's are in PSRAM (progress).
5. The heading counts only while the stage has an aimed target among those shown (`heading_counts(stage)`).
6. The rifle listener returns whether the gun was taken; Received, the Keep's count and the Override follow it. A gun that arrives whole and cannot be used shows "Cannot use <name>".
7. One lock (`rifle_mutex`) across taking, using, deleting and listing a rifle; after a record that does not decode, the rifle in use is loaded again.
8. The wind request is set once its read is accepted.
9. The From editor writes only a changed value.
10. A connected phone counts as use for 5 minutes after the link began or the last gun came (the wait with no phone at all); after that the unit idles as its setting says, which ends the receive.
11. The compass's tile holds nothing off. An idle ends a running routine as Cancel does (`compass_idle`, from the low power service, as Wi-Fi and Stream are suspended there), and the screen goes back to its first on the wake. The update's hold ends with the install.
12. The learning stops at the Strong field judgement; Try again starts it again.
13. A write refused for 1 s (twice the sensor's start-up) is given up: the reset line restarts the sensor, whose reset notice ends any wait for a reply and has the poller send the reports again. A soft reset the sensor does not take does the same. The reset waits for the sensor's ready signal before it returns, as the boot does, so nothing is sent into its start-up.
14. One lock in `compass.c` over each change of who wants a report together with what the sensor is told, and a watch's timer that fired before the watch was renewed does nothing; the report's settings are copied under the sensor's lock.
15. The update check waits an hour at a time; its row says "Wi-Fi is off" when it is.

Nothing stored changes.

## How the unit shows it works

On the hand unit over Wi-Fi, each try under 10 minutes:
- [x] Installed over the air and restarted by `reboot` while on trial, once `ota` said a source answered: back on the new firmware, kept, no `fellback=`. The first try panicked and fell back, which found finding 4's real cause.
- [x] A good firmware left alone: kept at 62 s, as ADR-029 measured.
- [x] A test build that refuses the sensor's writes for 15 s (not committed): the writes given up, the sensor restarted by its line, its reports back by themselves, the unit never restarted.
- [x] The compass's routine left running, the unit idled: ended, nothing saved, the first screen on the wake.
- [x] `scenario state_change` passes.
- [x] Both builds (with and without the resolver) print no warning from `main/` or `components/`.

Not run on a unit, and why, in progress: finding 5 (it clears the stage a unit holds: for the owner at the unit), finding 1 as a race, and findings 6 to 10 (a Kestrel, the app).

## Not in this ADR

- The UI bridge's work on the system event task; the factory calibration's hold on idle.
- The sensor calls made on the timer task and the LVGL task, on ADR-025's record.
