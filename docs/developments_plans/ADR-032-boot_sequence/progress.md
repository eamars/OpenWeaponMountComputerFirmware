# ADR-032 progress

All on owmc-3861330 (a build with the resolver, the DeepSeek skin, portrait), 2026-12-14, over its USB console and over Wi-Fi.

## Built

1. **The rotation set before the UI is built** (`lvgl_display.c`): `app_main` ended at 8.6 s of the app's time, against 10.9 s. Committed on its own.
2. **The boot screen** (`ui/core/boot_screen.c`): its own LVGL screen, built in the screen's rotation and the skin's colours; in a girl's skin her level's picture (`skin_levelled_screen()`, the level's own copy). The panel turns on dark and lights once the boot screen's first frame is drawn, so its empty memory (white) never shows. The line is set from the main task under the LVGL lock.
3. **The new start-up order** (`app.c`): the display and the boot screen after the PMIC, then the motion sensor, the compass, Wi-Fi and the Kestrel link, each naming itself; the UI built behind the boot screen (`lvgl_display_create_ui()`), the lock let go between tiles, the tiles counted; then the switch (`boot_screen_finish()`): the panel dark, the UI's screen loaded, the boot screen deleted, the panel lit once the UI is drawn. The power menu and the update's prompt are built on the UI's screen, no longer on the screen showing.
4. **The build made fast:** see *Why the build was slow* below. The fade to the level starts as the last tile is built (`boot_screen_fade_out()`), so it runs over the UI's first layout (0.7 s) instead of after it.
5. **A part that fails:** `start_or_restart()` in `app.c` for the motion sensor, Wi-Fi and the Kestrel link: the line in the alert colour, the ring hidden, four seconds, then `ESP_ERROR_CHECK` restarts the unit as before. Board 32.2 drawn for it, in the three skins.
6. **`DISPLAY_FADE_MS`** (1,500 ms, `app_cfg.h`): the panel's fade, for the boot's switch and for going idle (ADR-031's wait, now named once).

## Why the build was slow

A profile of the build: a temporary hook on CPU 1's FreeRTOS tick recorded the main task's program counter and caller 1,000 times a second, named with addr2line (not kept).
- 70 % of the build was `lv_event_send` walking the display's event list. The list held up to 200 entries, all `update_layout_completed_cb` from `lv_label.c`.
- LVGL 9.6 defers a label's text until the next layout pass, and keeps each waiting label on the display's event list until then. Every `lv_obj_mark_layout_as_dirty` (each widget made or restyled) sends `LV_EVENT_REFR_REQUEST` to the display, which walks the whole list. Built in one go, with no layout pass, each change cost more than the last.
- Whole-screen layouts during the build were about a tenth of it: 251 ms in the dope card, 439 ms in the resolver's tile, under 60 ms elsewhere.
- LVGL's style cache (`LV_OBJ_STYLE_CACHE`, off since 2025) was tried in the local `sdkconfig` only: 5 to 10 % faster, not the cause, put back.

The fix (`main_tileview.c`): while the UI is built, a display callback on `LV_EVENT_REFR_REQUEST` sends `LV_EVENT_UPDATE_LAYOUT_COMPLETED` once more than 8 labels wait, so they are given their text as the layout pass would give it. The label refreshes again when its size changes, so the result is the same as before (the screens compare equal). Removed when the build ends; after it, the LVGL task's pass every frame keeps the list short. The dope card and the resolver no longer lay out the screen in their build: the dope card's rows take their height from its size-changed handler, and the resolver refreshes when shown.

## Measured

The boot, from the console's timestamps (the app's time; the bootloader adds 0.6 s):

| | main | ADR-032 |
|---|---|---|
| The panel on | 1.9 s, white | 0.34 s, the boot screen |
| Wi-Fi's start | 1.35 s | 1.95 s (the screen drawing meanwhile shares the flash and PSRAM bus) |
| The tiles built | 5.1 s | 2.1 s |
| The UI's first layout | 1.5 s (the rotation) + 2.1 s to the first frame | 0.7 s, under the fade |
| The level showing | about 11.2 s | 7.7 s (twice: 7.66 and 7.73) |

Each tile, main against ADR-032 (ms): timer 27 / 23, level 36 / 77, dope card 733 / 267, resolver 1,678 / 519, rifles 690 / 552, weather 477 / 347, update 124 / 150, factory calibration 36 / 74, compass calibration 52 / 100, settings 1,310 / about 580. The small tiles now include letting the lock go between tiles.

- **Memory on the level after the start:** internal 152,319 B free (main 152,007), the largest internal DMA block 73,728 (73,728), PSRAM 3,446,488 (3,446,528). The boot screen leaves nothing behind.
- **`scenario state_change --min-largest-dma 70000`:** PASS, twice (once on the final build). **`scenario layer_tour --min-largest-dma 70000`:** PASS. The largest DMA block stayed 73,728 B.
- **`ui_snaps.py compare`**, every tile and page in rotations 3 and 0, before and after: only live values differ (the compass's field, the version, the Power page's readings).
- **The boot screen snapped** with a test build that held it for a minute (not committed): Standard, Claude and DeepSeek, portrait and landscape, as board 32.1 draws them; the failure line in DeepSeek, both rotations, as board 32.2. A development build's long version is cut with "…" in portrait; a release's fits.
- **A failing part:** a test build with the motion sensor's start made to fail: "Motion sensor did not start", then the restart, on every boot.
- **Builds:** clean with and without the resolver; the only warnings are ESP-IDF's `atomic.h` in LVGL's `lv_freertos.c`, not ours.
- The unit was put back as found: the DeepSeek skin, the level's colours 8, 25, 26, 27.

## Left

- **The owner's look on a unit:** the fade in, the ring, the lines, the fade to the level, in a skin or two. When it passes, the ADR closes and its PR opens.

## Ideas, not in this ADR

- Wi-Fi's start (1.95 s) and the UI's build (2.1 s) do not depend on each other; started on its own task, Wi-Fi could overlap the build and save about 2 s. It needs a look at what the UI reads from Wi-Fi while it is built.
- The labels' list is LVGL's own design in 9.6; worth reporting upstream.
