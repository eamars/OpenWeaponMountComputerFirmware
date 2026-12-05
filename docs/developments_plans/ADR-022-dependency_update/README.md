# ADR-022: every dependency to its latest stable release, with the difference profiled

Status: **Built** 2026-12-06. Approved by the owner after ADR-020 was merged ("Let's get started"); closed by the owner on 2026-12-06. All seven steps built, each proven on the turret unit, and the profile taken before and after ([progress](progress.md)): drawing, CPU and wake unchanged, about 3 KB less free internal RAM. Step 2 broke the PMIC's interrupt clear; found and fixed in this ADR. Between 01:15 and 02:00 on 2026-12-06 the unit three times did not come back from an idle after Stream, on a USB supply that sagged; none in 38 tries later that morning, and the cause is not found. It moves to [ADR-024](../ADR-024-unsteady_supply/README.md): the unit must not freeze, whatever the supply does.

A dependency update with no functional change, as ADR-003 was: the firmware behaves the same before and after. Anything that would change behaviour is a separate ADR.

## What we want

No dependency left behind its latest stable release, so the project does not pile up upgrades that get harder the longer they wait. ADR-003 left `esp_lvgl_port` 2.9 and `json_parser` 2.0 out because v6.1 did not need them; this ADR takes them and everything that has moved since.

The difference each update makes is measured on a unit, in speed, memory and behaviour, before and after.

## Owner's direction (2026-12-05)

- Update all dependencies even where nothing is gained: no staying on older versions, no technical debt.
- Profile the performance and behaviour difference.

## What we know (checked 2026-12-05)

| Dependency | Now | Latest stable | What changes for us |
|---|---|---|---|
| ESP-IDF (local install, CI image `espressif/idf:v6.1`) | 6.1.0 | 6.1.1 (2026-11-16) | Bug-fix release. It ports security fixes into the Wi-Fi supplicant. `esp_https_ota` now refuses plain HTTP unless allowed: `CONFIG_ESP_HTTPS_OTA_ALLOW_HTTP=y` is already in `sdkconfig.defaults.esp32s3`, so the local update host should keep working. The patched copy of the USB Serial/JTAG component (`components/esp_driver_usb_serial_jtag`) is a copy of v6.1's: compare it with v6.1.1's and re-apply the same change (its README says how). |
| `espressif/esp_lvgl_port` | 2.7.2 | 2.9.2 | The manifest's `~2.7.1` holds it back. The changes are for RGB and MIPI-DSI panels, PPA rotation and a USB input stack, plus LVGL 9 names in place of the deprecated v8 ones. We use the task, the lock, touch and stop and resume. |
| `espressif/esp_lcd_sh8601` (the panel) | 2.0.1~1 | 3.0.0 | Major version: it adds a brightness call and requires ESP-IDF ≥ 5.5.4 (not 6.0.0). We set brightness ourselves with command 0x51 (`board/bsp.c`); that stays as it is. |
| `espressif/json_parser` (and `jsmn`) | 1.0.3 (1.1.0) | 2.0.0 (1.2.0) | Major version. Strings come back decoded (escapes such as `\n` become the characters), and invalid JSON is rejected. `services/ota_mode.c` decodes the release note itself (`json_unescape`); with 2.0 that would decode twice. Our `json_generator` is already 2.1.0, the version that escapes on output, which 2.0 pairs with. Also used by the disabled Open Trickler tile, which must still build. |
| XPowersLib (submodule, the PMIC) | `830eb6b` (v0.3.3 + 9) | `17132a5` (no newer tag) | Five commits. One fixes the byte order of `getIrqStatus()`'s return: `pmic_axp2101.cpp` stores it and never uses it; the `is…Irq()` checks read the registers themselves. (Wrong: it cleared the interrupts with that value. Found and fixed during the work; see progress, "2026-12-06 morning".) The rest is for other chips (AXP202, SY6970) and an end-of-life path we do not call. |
| GitHub Actions in `firmware.yml` | checkout, upload-artifact, download-artifact @v4 | v7, v7, v8 | Majors; what they break is checked in their release notes before the change and proven by CI on the PR. |
| Python venv (`requirements.txt`, unpinned) | zeroconf 0.152.0, pip 26.2.2 | 0.154.0, 26.3 | A venv refresh; nothing in the repo changes. |

Already at their latest: LVGL 9.6.0~1, `esp_lcd_touch` 1.2.1, `mdns` 1.15.1, `network_provisioning` 1.4.0, `json_generator` 2.1.0, the BNO085's `sh2` v1.4.0, pyserial 3.5, pillow 13.0.0.

Out of reach, and why:
- **ESP-IDF v6.2** is in beta (v6.2-beta1). This ADR takes stable releases only.
- **`cmake_utilities` 1.x** (we have 0.5.3): it comes in only through the panel driver, which asks for `0.*` in 3.0.0 too.

## What we do

Each step is one commit, built clean (no warning from our code) and booted on COM13 with a short check (boot, the level, `state_change`) before the next. The full profile runs once before and once after; if the after differs beyond the noise, the commits are walked back one at a time to find which step did it.

0. **The profile, before.** On the main branch with ADR-020 merged, twice, so the noise between two runs is known.
1. **ESP-IDF v6.1.1.** Installed beside v6.1 in the shared install, as v6.1 was (`C:\workspace\esp\frameworks`). The CI image tag moves to `v6.1.1`. The USB Serial/JTAG copy re-made from v6.1.1's component with the same change. `sdkconfig` before and after compared: only what v6.1.1 itself adds or renames.
2. **XPowersLib** to `17132a5`.
3. **`esp_lvgl_port`** to `^2.9.2`.
4. **`esp_lcd_sh8601`** to `^3.0.0`.
5. **`json_parser`** to `^2.0.0`. `json_unescape` in `ota_mode.c` did more than decode: a tab became a space, `\r`, `\b` and `\f` were dropped, and a character beyond U+FFFF (an emoji, which has no glyph) became one `?`. The parser now does the decoding; those three rules stay, applied to the decoded text, so the note shows as before.
6. **GitHub Actions** to their latest majors.
7. **Python venv** refreshed.

`dependencies.lock` changes in step 1 (the ESP-IDF version it records) and steps 3 to 5, as it should here; in every other step a build must leave it as it was.

## How the unit shows it works

The same measurements before and after, on the same units, each run under 10 minutes. They report direction; a difference beyond the noise is explained in progress.md and put to the owner, not hidden, and not a pass mark of its own.

**Build** (no unit): image size, static internal RAM (`idf.py size`), warnings from our code (none).

**Speed and memory**, on COM13 over USB with `DISPLAY_PROFILING_ENABLED 1` and run-time stats in the local `sdkconfig` (not committed):
- Frames: the flush count per window on the level tile, in each background (Level, Block, Chevrons) and with Match and Dope foregrounds.
- CPU: `top`, per task, on the level tile.
- Internal RAM: free, lowest and largest DMA block at steady state with Wi-Fi on; with Bluetooth up (Stream chosen); after `layer_tour --min-largest-dma 70000`.
- Boot: time from reset to the level tile's first frame, and to Wi-Fi connected, from the log's timestamps.

**Power and wake**, on the turret unit over Wi-Fi on battery:
- `WAKE_PROFILING_ENABLED 1`: the wake path and the BNO085's first reports (`scenario wake_profile`).
- The share of idle asleep (`sleep` after an `idle 120`).

**Behaviour:**
- `ui_snaps.py capture` before and after, then `compare`: every tile and settings page in two rotations; only live values may differ.
- `scenario state_change` and `scenario layer_tour` pass.
- The update, both ways: from `ota_host.py` over HTTP with a release note that holds a line break, a tab, a quote, a backslash, a non-ASCII character and an emoji (the offer must show the note exactly as it does today), and the GitHub manifest check over HTTPS (not offered, as it is the newer build).
- The USB console: no dropped output across a `scenario state_change` over USB (the reason for the patched copy).
- The crash path: `hang` trips the LVGL watchdog; after the reboot the crash report shows the stored dump.
- The PMIC: USB out and in logs `isVbusRemove` and `isVbusInsert`; `pmic` reads as before.
- With the owner: SoftAP set-up from the phone, a Kestrel pull and Stream with the owner's Kestrel (NimBLE is in ESP-IDF), and a check by hand.

**CI:** the PR's build passes on the new image and actions, with the same warning check.

## Not in this ADR

- Using the panel driver's new brightness call in place of our own: a code change with no gain to the user, and not needed by the update.
- ESP-IDF v6.2, until it is a stable release: the next update ADR.
- Pinning versions in `requirements.txt`.
