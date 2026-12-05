# ADR-022 progress

## Set up (2026-12-05 and 06)

- **The unit:** the turret unit (`owmc-8626470`), on USB as COM11 for flashing, profiled over Wi-Fi. COM13 (`owmc-3861330`) was not connected. The unit sees no USB power on this cable (`pmic`: `vbus=0`, at times flapping in and out), so it light-sleeps when idle and its USB console drops; once dropped, only a replug brought it back. The owner set its idle timeout to Never for this ADR on the unit; it is the owner's setting to put back.
- **The profile:** `rc_run.py scenario profile --host owmc-8626470.local`, new in this ADR, about 5 minutes. It prints one `PROFILE` line:
  - `mem`: free internal RAM, its lowest since boot and the largest DMA block, at rest with Wi-Fi on;
  - five layer pairs on the level tile, 12 s of `display_prof` windows each (after 3 s to settle): Level, Block and Chevrons with Match; Level with Dope; Level with Off. Frames a second, render and flush times, the CPU's own drawing time, game rotation reports a second;
  - `cpu`: `top 3000` on Level with Match, per task;
  - `mem_stream` and `mem_after_stream`: Stream chosen in HUD mode (Bluetooth up), then left;
  - `wake`: six timed idles of 10 s, the medians of the `wake_prof` lines;
  - `sleep`: the share of those idles spent in light sleep.
- **The profiling build:** `DISPLAY_PROFILING_ENABLED 1` and `WAKE_PROFILING_ENABLED 1` in `app_cfg.h`, `CONFIG_FREERTOS_USE_TRACE_FACILITY` and `CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS` in the local `sdkconfig`; never committed. Build sizes are taken from the plain build.
- **ESP-IDF v6.1.1** cloned to `C:\workspace\esp\frameworks\esp-idf-v6.1.1` and registered in `esp_idf.json` beside v6.1. Its tools differ from v6.1's only in OpenOCD and the ROM ELF files; the compiler is the same. Its install upgraded esptool (5.6.0 to 5.7.0) and esp-idf-monitor (1.10.0 to 1.11.0) in the shared `idf6.1_py3.11_env`, which v6.1 also uses.

## Step 0: the profile before (main at `3551e0e`, ESP-IDF v6.1)

Plain build: image 2,543,760 B; static internal RAM (DIRAM) 160,686 B; no warning from our code.

The profile, twice on the same build (2026-12-06, 00:02 and 00:08), the unit on its desk:

| | Run 1 | Run 2 |
|---|---:|---:|
| Free internal RAM, B | 159,375 | 158,743 |
| Largest DMA block, B | 81,920 | 81,920 |
| Free internal with Stream (Bluetooth), B | 125,159 | 124,703 |
| Largest DMA block with Stream, B | 53,248 | 51,200 |
| Free internal after Stream, B | 159,211 | 158,743 |
| Level + Match: frames/s | 20.3 | 16.7 |
| Level + Match: render, us | 13,676 | 14,831 |
| Level + Match: CPU drawing, us | 2,396 | 2,412 |
| Block + Match: frames/s | 16.7 | 16.6 |
| Block + Match: render, us | 50,397 | 50,679 |
| Block + Match: CPU drawing, us | 21,290 | 21,400 |
| Chevrons + Match: frames/s | 19.8 | 19.9 |
| Chevrons + Match: render, us | 49,212 | 49,124 |
| Chevrons + Match: CPU drawing, us | 19,779 | 19,863 |
| Level + Dope: frames/s | 18.7 | 16.2 |
| Level + Dope: render, us | 19,512 | 19,152 |
| Level + Off: frames/s | 22.2 | 18.7 |
| Game rotation reports/s | 50.1 | 50.1 |
| CPU: LVGL task, % | 7.5 | 7.5 |
| CPU: drawing tasks, % | 3.6 | 3.8 |
| CPU: idle core 0, % | 94.0 | 94.1 |
| CPU: idle core 1, % | 89.8 | 89.8 |
| Wake: leave light sleep, ms | 1.5 | 1.6 |
| Wake: panel on, ms | 64.2 | 64.4 |
| Wake: first frame, ms | 127 | 126 |
| Wakes measured | 6.0 | 5.0 |
| Idle spent asleep, % | 82.2 | 82.5 |

The noise between two runs: memory within about 600 B; render and drawing times within about 8% on Level and 1% on the full-screen backgrounds; CPU and wake times within 0.2. Frames a second on Level (with Match, Dope or Off) moved by up to 20%: the level redraws when the sensor's reading changes, so its frame count follows the sensor's jitter, not the drawing; on Block and Chevrons, which redraw every frame, it held within 1%. One of six wakes in run 2 left no `wake_prof` line (its idle lost the connection before the line came over); the medians are of the rest.

**The update offer, today** (`ota_host.py --force --importance 1` with the test note: a line break, a tab, a quote, a backslash, `résumé`, `5°` and the emoji U+1F3AF; the manifest carries them escaped, as `é` and the pair `🎯`): the line breaks, the tab (as a space), the quote and the backslash show as written, `°` shows, each `é` shows as a box (the font has no glyph for it), and the emoji shows as `?`. Two snaps kept for step 5 (top and scrolled). The same offer then installed the next build over the air: the local update path works on the old firmware.

## Step 1: ESP-IDF v6.1.1

- The USB Serial/JTAG component's source is the same in v6.1.1 as in v6.1 (only its `test_apps` changed), so the bug is still there upstream and our copy stays; its README says so.
- `sdkconfig` against v6.1's: only options new in v6.1.1, at their defaults. Most are NimBLE's: pairing hardening (`BT_NIMBLE_SMP_HARDENED_REPAIRING`, a bond removed when pairing fails as central), `BT_NIMBLE_DEFER_CONN_EVENTS_UNTIL_CONNECT`, two Device Information fields, the BLE OSAL and profiles off; also `MBEDTLS_CONSTANT_TIME_PRIME_GEN` off and `UHCI_RECV_FUNC_IN_IRAM` off. The pairing changes touch the Kestrel link, which pairs in HUD mode: the Kestrel check with the owner covers it.
- `dependencies.lock`: only the ESP-IDF version it records (6.1.0 to 6.1.1).
- Plain build: no warning from our code. Image 2,567,712 B (+23,952 B, +0.9%); static internal RAM 161,878 B (+1,192 B; IRAM code +1,212 B).
- CI's image is `espressif/idf:v6.1.1`.
- On the unit (installed over the air from the local host, as above): it restarted on the new image, and `state_change --min-largest-dma 70000` over Wi-Fi passes (lowest largest DMA block 77,824 B).

## Step 2: XPowersLib to `17132a5`

- Five upstream commits: `getIrqStatus()`'s byte order (we never use its value: wrong, see "2026-12-06 morning" below), the AXP202 address and EXTEN bit, an end-of-life path for the new I2C driver, SY6970. No change in our code.
- Build: no warning from our code (XPowersLib included), `dependencies.lock` unchanged.
- On the unit, over the air: `state_change --min-largest-dma 70000` passes (77,824 B); `pmic` reads as before. The interrupt path (`isVbusInsert` / `isVbusRemove`) needs a cable plugged and pulled: on the owner's list for the end. The `USB power in/out` lines this unit logs all along are its own VBUS reading near the threshold, with no PMIC interrupt, before this step as after.

## Step 3: `esp_lvgl_port` 2.7.2 to 2.9.2

- The manifest's `~2.7.1` became `^2.9.2`; `dependencies.lock` moves to 2.9.2.
- What we use (the task, lock and unlock, stop and resume, task wake, touch, `lvgl_port_rotate_area`) changed only in names (`lv_indev_set_disp` to `lv_indev_set_display`) and a `const`. The rest is for RGB and MIPI-DSI panels, PPA and a USB input stack. Its build now compiles its PPA source on every chip, the S3 included, where it is empty. The SIMD drawing code changed only in whitespace, and we do not use it (`CONFIG_LV_DRAW_SW_ASM_NONE`).
- Build: no warning from our code. The image stays 2,573,920 B (flash segments are padded to 64 KB pages, so small changes do not show in it).
- On the unit, over the air: `state_change --min-largest-dma 70000` passes (77,824 B).

## Step 4: `esp_lcd_sh8601` 2.0.1 to 3.0.0

- The driver gains `set_brightness` (the panel's WRDISBV command, 10 bits) and nothing else changes in its code; our own brightness command (0x51 in `board/bsp.c`) stays. 3.0.0 asks for ESP-IDF 5.5.4 or later, not 6.0.0: v6.1.1 qualifies. `cmake_utilities` stays 0.5.3 (the driver still asks for `0.*`).
- Build: no warning from our code; the image 48 B larger (2,573,968 B).
- On the unit, over the air: `state_change --min-largest-dma 70000` passes (77,824 B); the level tile draws as before (snap). The panel's brightness on the glass: the owner's check.

## Step 5: `json_parser` 1.0.3 to 2.0.0 (`jsmn` 1.1.0 to 1.2.0)

- The calls we use are the same in 2.0; it adds new ones. What changes is that strings come back decoded, so `json_unescape` in `ota_mode.c` would have decoded the release note twice.
- `json_unescape` did more than decode: a tab became a space; `\r`, `\b` and `\f` were dropped; a character beyond U+FFFF became one `?`; typographic quotes, dashes and the ellipsis became ASCII stand-ins (`put_code_point`). It is replaced by `note_fit_font`, which applies the same rules to the decoded text. One difference, only for input our tools never write: a typographic character sent unescaped in the manifest now gets its stand-in too (before, only escaped ones did; `json.dumps` in `ota_host.py` escapes every non-ASCII character).
- Build: no warning from our code. The image 1,824 B larger (2,575,792 B).
- On the unit, over the air:
  - The test note from step 0 shows pixel for pixel as before, top and scrolled; only the firmware version line differs.
  - The GitHub check over HTTPS (with the local host off): the v1.4.1 release's manifest read whole (its note has `\u2022` bullets), not offered as older than the running build.
  - `state_change --min-largest-dma 70000` passes (77,824 B).

## Step 6: the GitHub Actions to their latest majors

- `actions/checkout` v4 to v7, `actions/upload-artifact` v4 to v7, `actions/download-artifact` v4 to v8. From their release notes: v5 and v6 move to Node.js 24 (a runner of 2.327.1 or later; GitHub's own runners are); v7 and v8 move to ESM modules. `upload-artifact` v7 adds direct uploads (we keep the zip). `download-artifact` v5 changed the path only for downloads by ID (we download by name), and v8 fails the job on a digest mismatch instead of warning.
- The build job runs on every pull request, so this PR's CI proves checkout and upload. The release job (checkout and download) runs only on a version tag: it is first proven by the next release.

## Step 7: the host venv

`pip install --upgrade -r requirements.txt`: zeroconf 0.152.0 to 0.154.0, pip 26.2.2 to 26.3; pyserial 3.5 and pillow 13.0.0 were already the latest. Nothing in the repo changes. `rc_run.py find` (zeroconf) found the unit afterwards and `ota_host.py` (zeroconf) served every update after it.

## The profile after, against before (2026-12-06, 00:50 to 01:25)

Before 1 and 2 are step 0's runs on `main`. After 1 and 2 ran on the final firmware. Then an A/B in one sitting: the old firmware (`main`, ESP-IDF v6.1) put back over the air and profiled (Before 3), then the new one again (After 3). The raw `PROFILE` lines, the snaps and the scripts are in `logs/rc/adr022/` (not tracked).

| | Before 1 | Before 2 | Before 3 | After 1 | After 2 | After 3 |
|---|---:|---:|---:|---:|---:|---:|
| Free internal RAM, B | 159,375 | 158,743 | 159,583 | 156,479 | 156,331 | 156,943 |
| Largest DMA block, B | 81,920 | 81,920 | 81,920 | 77,824 | 77,824 | 77,824 |
| Free internal with Stream (Bluetooth), B | 125,159 | 124,703 | 125,371 | 122,187 | 122,039 | 122,619 |
| Largest DMA block with Stream, B | 53,248 | 51,200 | 53,248 | 49,152 | 49,152 | 49,152 |
| Free internal after Stream, B | 159,211 | 158,743 | 159,427 | 156,323 | 156,331 | 156,791 |
| Level + Match: frames/s | 20.3 | 16.7 | 4.0 | 3.0 | 3.0 | 3.5 |
| Level + Match: render, us | 13,676 | 14,831 | 14,200 | 13,032 | 13,879 | 12,679 |
| Level + Match: CPU drawing, us | 2,396 | 2,412 | 2,316 | 2,382 | 2,447 | 2,310 |
| Block + Match: frames/s | 16.7 | 16.6 | 16.6 | 16.6 | 16.6 | 16.6 |
| Block + Match: render, us | 50,397 | 50,679 | 50,574 | 50,630 | 51,222 | 50,651 |
| Block + Match: CPU drawing, us | 21,290 | 21,400 | 21,318 | 21,665 | 21,696 | 21,502 |
| Chevrons + Match: frames/s | 19.8 | 19.9 | 19.8 | 19.9 | 19.9 | 19.8 |
| Chevrons + Match: render, us | 49,212 | 49,124 | 49,190 | 49,156 | 49,152 | 49,132 |
| Chevrons + Match: CPU drawing, us | 19,779 | 19,863 | 19,856 | 19,962 | 20,086 | 19,891 |
| Level + Dope: frames/s | 18.7 | 16.2 | 3.0 | 5.0 | 3.0 | 3.0 |
| Level + Dope: render, us | 19,512 | 19,152 | 20,013 | 18,595 | 21,472 | 20,136 |
| Level + Off: frames/s | 22.2 | 18.7 | 2.5 | 3.5 | 3.0 | 3.5 |
| Game rotation reports/s | 50.1 | 50.1 | 50.1 | 50.1 | 50.1 | 50.1 |
| CPU: LVGL task, % | 7.5 | 7.5 | 2.5 | 2.0 | 2.1 | 2.1 |
| CPU: drawing tasks, % | 3.6 | 3.8 | 0.8 | 0.4 | 0.6 | 0.4 |
| CPU: idle core 0, % | 94.0 | 94.1 | 97.1 | 97.0 | 97.6 | 97.7 |
| CPU: idle core 1, % | 89.8 | 89.8 | 95.4 | 95.5 | 95.8 | 95.8 |
| Idle on battery during the profile, s | 41.1 | 20.0 | 41.4 | 0.3 | 2.4 | 0.0 |
| Wake: leave light sleep, ms | 1.5 | 1.6 | 1.5 | 1.5 | 1.5 | - |
| Wake: panel on, ms | 64.2 | 64.4 | 64.4 | 64.1 | 64.2 | - |
| Wake: first frame, ms | 127 | 126 | 135 | 126 | 126 | - |
| Wakes measured | 6.0 | 5.0 | 6.0 | 5.0 | 6.0 | 0.0 |
| Idle spent asleep, % | 82.2 | 82.5 | 76.8 | 66.7 | 70.8 | - |

What it shows:

- **Drawing, CPU per frame, sensor rate, wake path: no change.** Render and drawing times on every background, game rotation reports, and the wake's light-sleep exit, panel and first frame are within the noise of step 0.
- **Frames a second on Level: not the firmware.** Level + Match fell from 17 to 20 in step 0 to 3 to 4 later, and the LVGL task's CPU with it. The old firmware, put back in the same sitting, drew 4 a second too (Before 3). The level redraws when its reading moves by a pixel, so the rate follows where the resting angle sits, and that had drifted.
- **Internal RAM: 2.6 to 2.9 KB less free, and the largest DMA block 4 KB smaller (81,920 to 77,824 B; 53,248 to 49,152 B with Bluetooth up).** Real, in every run on the new firmware. Static internal RAM grew 1,192 B with ESP-IDF v6.1.1; the rest is at run time and not yet split by step. The largest block moves in 4 KB pages, so 2.6 to 2.9 KB less was enough to drop a page. Still well above the 70,000 B mark `state_change` checks.
- **Sleep: not measured on the new firmware.** The unit counts only idle on battery, and on this cable its USB power reads in and out every few seconds. The after runs happened to get 0 to 2.4 s of battery idle out of 60 s (the before runs 20 to 41 s), so their shares rest on almost nothing. The owner chose to keep the cable in.

## The unit did not come back from an idle after Stream (found 2026-12-06, 01:15)

**What happens.** On the new firmware, `idle 10` sent over Wi-Fi a few seconds after Stream was chosen and left (Bluetooth up, then down) did not come back:

| Run | Firmware | Stream, then idle | Came back |
|---|---|---|---|
| Before 1, 2, 3 (profile) | old | once each | 3 of 3 |
| After 1, 2 (profile) | new | once each | 2 of 2 |
| After 3 (profile, 01:15) | new | once | no: unreachable for about 10 minutes, then answered again with no restart (its uptime ran from the 01:13 install) |
| After 4 (profile, 01:33) | new | once | no: it had restarted when reached at 01:42 (uptime 6 s) |
| `repro.sh` (01:57) | new | first cycle | no; not back by 02:20 (23 min), so it needs a touch |
| Six `idle 10` with no Stream before (01:30) | new | none | 6 of 6, in 17 to 23 s |

So 3 failures in the last 3 tries on the new firmware, none in 3 on the old: a likely regression of this update, not yet proven (3 tries on the old firmware is few).

**What is not known.** Whether the unit hangs, crashes or only loses its radio. Its USB console drops in light sleep on this cable and comes back only on a replug, and its log over Wi-Fi had dropped those minutes. One case came back by itself after about 10 minutes without a restart (After 3); one restarted about 9 minutes after (After 4). If it was a crash, its core dump is in flash until the next crash.

**Suspects.** ESP-IDF v6.1.1's NimBLE changes (pairing hardening, `BT_NIMBLE_DEFER_CONN_EVENTS_UNTIL_CONNECT`, see step 1) touch what Stream does: advertise as the HUD, then stop Bluetooth before the idle (`kestrel_stream_suspend` waits for it, with a time-out). The components (steps 2 to 5) touch the idle path less, but `esp_lvgl_port` stop and resume and the panel driver are in it.

**Next, in this order** (the unit needs the owner first: it is asleep and unreachable):
1. Wake the unit with a touch and replug its USB cable (the console only comes back that way). Before anything else, copy the core dump partition: `python -m esptool --chip esp32s3 -p COM11 read-flash 0x12000 0x20000 core.bin`, then `esp-coredump info_corefile` with `build/OpenWeaponMountComputerFirmware.elf` of the new firmware (rebuild `f6c7aa0` with profiling on if `build/` holds another).
2. The control: the old firmware (`main`) installed over the air, then `logs/rc/adr022/repro.sh 10 old` (Stream on 8 s, off 8 s, `idle 10`, ten cycles; it stops at the first cycle that does not come back). Ten of ten back makes the regression certain.
3. Split ESP-IDF from the components: the step 1 build (`9821ecc`: ESP-IDF v6.1.1, the old components), then `repro.sh 10 step1`. `build/` holds that build now, with profiling on.
4. Fix at the root once found (a NimBLE option back to v6.1's behaviour in `sdkconfig.defaults.esp32s3`, or the stream's stop), then the profile again, and sleep on a cable that does not flicker or on battery alone.

A failed cycle leaves the unit unreachable until a touch, or until it restarts by itself (after about 10 minutes once, with a restart after about 9 minutes once); run `repro.sh` only while someone can touch the unit.

## 2026-12-06 morning: the failure looked at again

**The core dump is not from last night.** `read-flash 0x12000 0x20000` after the owner's replug: a dump of "a stack overflow in task ota_poller", from an image whose ELF hash (`7801b6da…`) is none of last night's (the running one is `69cf9cef…`). It is the crash ADR-015 recorded and fixed on this unit. The restart at 01:42 left no dump, so it was no panic: a brownout, an RTC watchdog or a power cycle. Its boot's own log (over Wi-Fi) stopped at 14.5 s, just after the GitHub check's first TLS handshake, though the connection stayed open 30 s. Whether that was a second reset is not known.

**A bug from step 2, found and fixed.** Step 2 above says our code "never uses" `getIrqStatus()`'s value. Wrong: the PMIC task clears the interrupts with it (`pmic_axp2101.cpp`), writing its top byte to INTSTS1 and its bottom byte to INTSTS3. XPowersLib 17132a5 swapped those bytes, so the clear went to the wrong registers: an interrupt in INTSTS1 or INTSTS3 was never cleared, and the PMIC would hold its line low. Enabled on this unit (INTEN1-3 = 0xC0, 0xCC, 0x00) are the two battery-low warnings (INTSTS1) and USB in and out and the power button (INTSTS2, in the middle byte, unaffected). So at a battery-low warning the line would have stayed low, and that line is one of the four light-sleep wake lines. Fixed at the root: the three registers are read and cleared one by one, no longer through the library's packed value. On the unit, `isVbusInsert` and `isVbusRemove` are handled and INTSTS2 clears. INTSTS3 bit 3 (charge started, not enabled) is set again by every plug-in, so it cannot show the clear; the battery-low path was not triggered (battery 99 to 100%).

**The repro, again** (`logs/rc/adr022/repro_*.txt`): the old firmware 9 of 9, step 1 8 of 8, step 3 8 of 8, the final firmware 8 of 8 on steady USB power. Then the sleep counters showed the cable had given steady power since the replug (4.5 V, no battery idle at all): none of those cycles light-slept, so none of them tested the failure. With the cable out (on battery, 82% of each idle asleep) the final firmware came back 6 of 6. With the cable in and flickering again, as last night (the owner: the unit's charge current is more than the PC's port gives, so its voltage sags), the final firmware came back 6 of 6, and with the interrupt fix 12 of 12.

So: 3 failures in about 5 tries last night, none in 38 this morning, 18 of them under the same flicker. No Kestrel was connected in any of last night's runs (each Stream only waited, and Bluetooth stopped within a second of leaving it), so Bluetooth is not the trigger. What made last night different is not found. The owner's requirement stands: whatever the supply does, the unit must not freeze.

## Closed (2026-12-06, midday)

The owner closed this ADR with the freeze unexplained; it moves to [ADR-024](../ADR-024-unsteady_supply/README.md), which keeps the dependency update and the functional fix apart. Last checks, on the final firmware with the interrupt fix (`834415f`, plain build, profiling off), over Wi-Fi:

- `scenario state_change` passes.
- **Internal DMA memory at rest:** 81,920 B after a reboot, the same as before the update. The profile's 77,824 B was taken on the profiling build; this is the plain one. It stayed at 81,920 B through 6 Stream cycles and 3 Stream-and-idle cycles. One boot read 57,344 B at rest with the same free total, after an update over the air and 12 repro cycles under the sagging supply. Not seen again, and not explained.
- **`scenario layer_tour --min-largest-dma 70000` fails, and did before this update.** Stream brings Bluetooth up, and the largest block then falls to 51,200 B. It comes back to 81,920 B as soon as Stream is left, and free internal RAM comes back. The old firmware read 51,200 to 53,248 B with Stream up (the profile). ADR-020's own mark, "the lowest above 60 KB while Bluetooth is up", was never met: ADR-020 did not run this tour with Stream in it.
- **The crash path:** `hang` tripped the task watchdog and the unit restarted. The core dump partition, read over USB, holds a new dump naming `lvgl` as the task that did not feed the watchdog.
- **The log over Wi-Fi starts late.** It begins when the remote control comes up, about 5.9 s into boot. So the boot's first lines never reach it, `CrashReport`'s reset reason and stored dump among them; they go to the USB console only. That is why last night's restart left no reason to read. This is the first thing ADR-024 needs.

Not done, and not claimed:
- `ui_snaps.py` capture and compare: there is no capture from before the update. The level tile and the update offer were compared by snap, the note pixel for pixel.
- The USB console across a `state_change` over USB: the cable sags, so the unit light-sleeps and its console drops.
- The owner's checks by hand: SoftAP set-up from the phone; a Kestrel pull and Stream with a real Kestrel (NimBLE's pairing changed in v6.1.1); the panel's brightness on the glass.
