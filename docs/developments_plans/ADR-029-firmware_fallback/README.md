# ADR-029: a new firmware that fails falls back to the one before

Status: **Built** (2026-12-13). Approved by the owner on 2026-12-13 ("Approve ADR-029"). What was built and measured: [progress.md](progress.md).

## What we want

An update can never leave a unit dead or out of reach. If the firmware just installed over the air does not start, or starts but cannot get back onto the network, the unit goes back by itself to the firmware it ran before, says so, and does not offer the same update again as if nothing had happened.

## Owner's direction (2026-12-13)

- "A follow up request, perhaps after the current research, is to enable the fallback of the firmware if any firmware failed to boot."
- On the ADR as written: "Approve ADR-029".

## What we know (checked in the repo and ESP-IDF v6.1.1, 2026-12-13)

- **The flash already has room for two firmwares.** `partitions.csv` has two app slots of 4 MB, `ota_0` and `ota_1`, and no factory app. An update writes the slot not running and switches to it; the old firmware stays whole in the other slot until the next update.
- **Nothing ever switches back.** `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` is off, and no code marks a firmware good or bad. AGENTS.md: "There is no app rollback, so a build that can't get back onto the network needs a USB cable."
- **ESP-IDF's rollback lives in the bootloader** (`bootloader_utility.c`). With it on, the bootloader marks a newly installed firmware *pending verify* when it first boots it. If the unit restarts while the firmware is still pending, for any reason, the bootloader marks it *aborted* and boots the other slot. The firmware confirms itself with `esp_ota_mark_app_valid_cancel_rollback()`, or gives up with `esp_ota_mark_app_invalid_rollback_and_reboot()`.
- **An update over the air replaces only the app, never the bootloader.** A unit gets a bootloader that can fall back only by one flash over USB. Until then the new firmware runs as now, with no fallback. A firmware built with the option knows which case it is in: with the old bootloader its state reads *new*, never *pending verify*.
- **A flash over USB is not checked:** `idf.py flash` writes the slot table afresh, so that firmware boots with no pending state. Only firmware installed over the air goes through the check, which is the case that matters: a unit with no cable at hand.
- **A hang already becomes a restart.** The task watchdog panics after 5 s (`CONFIG_ESP_TASK_WDT_PANIC`), and the panic restarts the unit. The bootloader's watchdog (9 s) covers the start before `app_main`. So a firmware that crashes or hangs while pending is caught by the same rule.
- **The same update would be offered again.** After a fallback the unit runs the older version; the manifest's version is newer, so `ota_mode` offers it again at the next check, and one tap installs the firmware that just failed. ESP-IDF keeps the failed slot's description (`esp_ota_get_last_invalid_partition()`), version included.

## What we do

1. **Turn the fallback on.** `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` in `sdkconfig.defaults.esp32s3`. The partition table does not change, and nothing stored changes.
2. **The firmware confirms itself when it has shown it works.** A firmware that boots pending verify confirms itself once both:
   - **it has started:** `app_main` has finished, the screen is drawing and the unit has run 60 s without a restart;
   - **it can be updated again:** with Wi-Fi switched on and set up, the unit connects and its update check gets any answer from a source (an update, none, or "no update"). This is the failure AGENTS.md names: a build that cannot get back onto the network.
   
   If Wi-Fi does not connect, or no source answers, within 3 minutes of the start, the firmware gives up (`esp_ota_mark_app_invalid_rollback_and_reboot`) and the unit falls back. With Wi-Fi off or not set up, the first condition alone confirms it. The check runs on its own small task in `services/firmware_check.c`, not the UI's; a check no source answered is asked again every 30 s, and the unit does not idle while it waits (idle stops the radio).
   
   Found while building: ESP-IDF writes no update while the running firmware is pending, so an offer installed in the first minute would fail. Installing an offer keeps the running firmware first: the offer shows an update source answered.
3. **The unit says so.** After a fallback, the Version and update page says once, in plain words, that the update to vX did not start and the unit went back to vY. `lastreset` and `ota` report it (`fellback=` and the failed version) for the tools.
4. **No loop.** The unit does not offer the version that failed again. A newer version is offered as usual; the local host's `--force` still offers anything, for development.
5. **When the bootloader is too old,** the firmware says so: after an update over the air, a firmware that boots *new* rather than *pending verify* has an old bootloader, and `ota` reports `fallback=no`; and the release notes of the first release with this ADR say that one update over USB gives a unit the fallback (the text waits in `docs/releases/README.md`). The unit's screens say nothing about it: a user without a cable can do nothing with it.

## How the unit shows it works

On the hand unit, its bootloader flashed once over USB, every case over Wi-Fi from `scripts/ota_host.py`, each try under 10 minutes:
- [x] **A firmware that crashes at start** (a test build that panics in `app_main`): the unit restarts once, comes back on the firmware before, the Version and update page says so, and the same build is not offered again.
- [x] **A firmware that cannot reach the network** (a test build with Wi-Fi not starting): after 3 minutes the unit falls back by itself, and is reachable over Wi-Fi again.
- [x] **A good firmware:** confirmed within the window (`ota` shows it), and a restart afterwards keeps it.
- [x] **A unit with the old bootloader:** installs and runs a new firmware as today, and `ota` says `fallback=no`. The turret unit was not on the network, so the hand unit was given a bootloader without the fallback over USB for this, then its own back.
- [x] **An update installed while the new firmware is still pending:** the firmware is kept and the update installs.
- [x] Both builds clean.

The test builds' switches are not committed.

## Not in this ADR

- Updating the bootloader over the air: if that write fails, the unit cannot start at all.
- A factory app or a third slot.
- Anti-rollback (refusing older firmware by eFuse); this project does not use its secure boot features.
