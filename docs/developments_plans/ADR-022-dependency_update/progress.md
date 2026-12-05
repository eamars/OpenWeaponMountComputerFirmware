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

- Five upstream commits: `getIrqStatus()`'s byte order (we never use its value), the AXP202 address and EXTEN bit, an end-of-life path for the new I2C driver, SY6970. No change in our code.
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
