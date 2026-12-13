# ADR-032: a boot screen first, and a start-up in a sensible order

Status: **Open**. Approved by the owner on 2026-12-14, the decisions left to the agent: "You can make decision on my behalf, then present me your final decisions tomorrow. Make sure you do whatever you need to do to implement the plan to your best." What was built and measured: [progress.md](progress.md).

## What we want

From the moment the screen comes on, the unit shows that it is starting and what it is starting, instead of a white screen; and it is ready sooner. The boot screen is drawn on board 32.1 (below) in the three skins, and takes no memory once the unit has started.

## Owner's direction (2026-12-14)

- "During the boot the screen is white. In that process can we add something, animation or even simple text to show the system is booting? Is the white screen and boot delay a part of the process that we have to wait?"
- "Is the current boot sequence making sense? In the past the screen boots last due to the LVGL and other coding issue. Now with the shim layer, should we be able to shuffle the boot sequence better, for example, showing the boot screen that shows the actual boot status, or some kind of boot animation before everything is ready?"
- "I want you to design the mockup first. And girls' version too." On the boards: no unit name ("I don't think I need the OpenWeaponMountedComputer label"); asked whether both a ring and a progress bar are needed, the ring alone, as recommended; "Girls version looks much better"; on the boards as drawn, "Yup looks perfect to me."
- "Also make sure the bootscreen UI is freed after the unit is boot, so it does not take up the memory space."

## What we know

Measured on owmc-3861330 over its USB console, 2026-12-14 (a build with the resolver; times from the restart):

| From the restart | What runs | Screen |
|---|---|---|
| 0 to 1.0 s | The bootloader loads the firmware | off |
| 1.0 to 1.3 s | Settings, the PMIC, the BNO085, the compass's record | off |
| 1.3 to 2.6 s | `wifi_init()`: 1.3 s inside the Wi-Fi driver's start, before anything after it | off |
| 2.9 s | The panel on, nothing drawn yet: its empty memory shows white | white |
| 3.1 to 9.7 s | `create_main_tileview()`, then the rotation applied | white |
| 9.7 to 11.8 s | The first frames, then the rest of `app_main` | the level appears |

- **The display starts late for no reason left.** ADR-005 step 3 made every service start without the UI, and every setting the UI shows is read before it (its "any start-up order"). `app.c` starts Wi-Fi before the display only by a comment that the Wi-Fi service needs no UI.
- **The UI build grew from about 1 s to 6.6 s.** On 2026-11-07 the unit took about 3.2 s from reset to the UI (ADR-009). Each tile's build now (a timing probe, not kept): timer 27 ms, level 36, dope card 733, resolver 1,678, rifles 690, weather 477, OTA 124, factory calibration 36, compass calibration 52, settings 1,310; then the rotation applied after the build, 1,460 ms; then about 2.1 s to the first frame.
- **Why the build is slow:** first thought to be the slow tiles' whole-screen layouts (`lv_obj_update_layout`, the scroll functions, `lv_obj_align_to`), each covering every tile built so far, as `main_tileview.c`'s `boot_yield()` said; and the rotation, set after the build, laying everything out again. A profile of the build on the unit (progress.md) showed the layouts were about a tenth of it: 70 % was LVGL 9.6 walking the display's event list, where each label waits for its text until the next layout pass. The build has no pass, so hundreds of labels waited and every change to a widget walked them all.
- **The UI is built on the main task holding the LVGL lock throughout,** so nothing on the screen can move while it is built.
- **The girls' boot screens need no new pictures.** Their level pictures (`main/skins/<girl>_level_portrait|landscape.bin`, 280 × 228 and 456 × 140, 191,520 B each) cover exactly the boot screen's top half on board 32.1. The firmware's app slot is 4 MB, the image 3.49 MB (about 0.7 MB left).
- **ADR-031's fade** gives the boot screen's fade in and the switch to the level (the panel's own dimming).

## Board

`boards/boot_boards.py` draws board 32.1, *Starting up*, with the manual's kit; `docs/user_manual/editions/girl_boards.py claude|deepseek --boot` draws it in the girls' skins.
- **Standard:** on black, in the middle of the screen, a turning ring (orange on grey), the line (what the unit is doing, then which part: "Starting / Wi-Fi", "Preparing screens / 6 of 10"), and the firmware's version at the bottom.
- **Claude and DeepSeek:** her level picture on her field colour in the top half; the ring, the line and the version on her darkest tone below, in her colours.
- In the screen's rotation, portrait and landscape. When the unit is ready, the screen fades to dark and the level fades in.
- The lines, in order: Starting Motion sensor, Compass, Wi-Fi, Kestrel link; then Preparing screens 1 of 10 to 10 of 10 (the build's own count).

Board 32.2, *A part did not start*, the same way: no ring, the two lines in the alert colour ("Did not start / Motion sensor"), for four seconds, then the unit starts again. It names the motion sensor, Wi-Fi and the Kestrel link.

## What we do

1. **The start-up in a new order** (`app.c`):
   1. as now: the console, the crash report, the firmware check, the event loop, NVS and every setting, the skin, then the PMIC (it sets the charge voltage, and the power key asks it);
   2. the display, the touch and LVGL, the rotation set; the boot screen drawn and faded in (about 1.3 s after the restart instead of 2.9 s, and never white);
   3. the BNO085 and the compass, Wi-Fi, the Kestrel link and the resolver, each naming itself on the boot screen first;
   4. the UI built on a screen not shown, one tile at a time, the LVGL lock let go between tiles so the ring keeps turning; the boot screen counts the screens;
   5. the rest as now (low power, the remote control, power management, the beep, the firmware check's start), then the switch: the panel fades to dark, the UI's screen is loaded, the boot screen is deleted, and the panel fades in.
2. **The boot screen in its own small module** (`ui/core/boot_screen.c`), in the skin's colours (`ui_theme`), her level picture from `skins`. Its line is set from the main task through the LVGL task (ADR-024).
3. **The boot screen freed:** it is its own LVGL screen, deleted with everything on it (the ring and its animation, the line) once the level shows; nothing keeps a pointer to it, and her picture is read from flash, never copied.
4. **The build made fast:** the rotation set before the build; while the UI is built, the labels waiting are given their text once a few are waiting, as LVGL's layout pass would (`main_tileview.c`); the whole-screen layouts in the dope card's and the resolver's builds taken out (each lays itself out when first shown). Measured tile by tile before and after. The fade to the level starts when the tiles are built, over the UI's first layout.
5. **A part that fails to start says so:** where `app_main` stops today on a failed step (`ESP_ERROR_CHECK`), the boot screen's line says which part did not start, then the unit restarts as today. The words are on board 32.2.
6. **Internal memory in the new order:** the display's buffers are reserved before Wi-Fi's. Measured against the same build in today's order.

Nothing stored changes.

## How the unit shows it works

On a unit with the resolver, over its USB console and over Wi-Fi:
- [x] **The boot log, before and after:** the boot screen on at 0.95 s from the restart (0.34 s of the app); the boot screen gone and the level fading in at 8.3 s, against 11.8 s; each tile's build time in progress.md.
- [ ] **By the owner's eye, against boards 32.1 and 32.2:** the boot screen in Standard, Claude and DeepSeek, in portrait and landscape; the line in order; the fade to the level; no white at any point. Snapped on the unit in all six (progress.md); the fades and the ring only show on a unit. The ring stops during each tile's build (at most 0.6 s) and during the UI's first layout (under the fade).
- [x] **Freed:** on the level after the start, PSRAM 3,446,488 B free against 3,446,528 on main (40 B), internal 152,319 against 152,007.
- [x] **Internal memory:** `scenario state_change` and `scenario layer_tour --min-largest-dma 70000` pass; the largest internal DMA block 73,728 B throughout, as on main.
- [x] **The screens unchanged:** `ui_snaps.py compare` of every tile and page in two rotations shows only live values (the field reading, the version, the Power page's readings).
- [x] **A part that fails:** a test build with the BNO085's start made to fail logs "Motion sensor did not start", holds, and restarts, every boot; the line snapped as board 32.2 draws it.
- [x] Both builds clean (with and without the resolver).

## Not in this ADR

- The bootloader's first second (loading and checking the 3.5 MB image).
- Why the Wi-Fi driver's start takes 1.3 s.
- A setting to turn the boot screen off.
