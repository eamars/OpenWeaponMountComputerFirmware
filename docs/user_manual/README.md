# User manual boards

Drafts for the user manual, and the guide to the unit's design: one board per part of the unit, at the screen's real size, with notes beside each screen. Every screen is drawn, not snapped, in the default settings, so a board can change as new ideas come; where the unit and a board differ, the board says what is wanted. Each board is a PNG with the HTML page it is drawn from (open the HTML in a browser to read or copy its text). The ballistic resolver's boards stay with their decision, in [ADR-023](../developments_plans/ADR-023-ballistic_resolver/README.md).

## Using the unit

Boards 01 to 09 are drawn from firmware v1.4.1. A Kestrel's own name and the set-up QR code are drawn as placeholders.

| Board | What it covers |
|---|---|
| [01 The unit at a glance](01_at_a_glance.png) ([page](01_at_a_glance.html)) | The tiles and how to move between them, the power key and its menus, the battery |
| [02 The level](02_level.png) ([page](02_level.html)) | The four backgrounds, the landscape view, before the first reading, level, setting the zero, the Level settings page |
| [03 What the level shows over its colour](03_level_foregrounds.png) ([page](03_level_foregrounds.html)) | The foregrounds (Match, Dope, Stream, Off) and the gestures on the level |
| [04 The Kestrel's live solution: Stream](04_kestrel_stream.png) ([page](04_kestrel_stream.html)) | Live, stale and waiting, setting up the Kestrel, what each status means |
| [05 The dope card](05_dope_card.png) ([page](05_dope_card.html)) | The card and its end, pulling from the Kestrel (how many, under way), clearing a target, the Dope page |
| [06 The stage timer](06_timer.png) ([page](06_timer.html)) | The timer armed, running, paused, in its last 10 s and at the end, its beeps, changing a preset, the Timer page |
| [07 Settings](07_settings.png) ([page](07_settings.html)) | The settings hub, choice lists, how a page works, a reset's question |
| [08 The other settings pages](08_settings_pages.png) ([page](08_settings_pages.html)) | The remaining pages, Advanced, an update over the air: found, offered, installing, failed, installed |
| [09 Set up once](09_set_up_once.png) ([page](09_set_up_once.html)) | Wi-Fi set-up and its QR code, the Kestrel in HUD and Phone mode, About, the factory's sensor calibration |

## Compass calibration

Boards 10 to 14 were drawn for [ADR-025](../developments_plans/ADR-025-user_imu_calibration/README.md) before the routine was built, and brought into line with the built code since: the routine's screens (boards 11 to 13) and the Compass row and page (board 10) are as the unit draws them. The bearing cells on board 10 and "asks to be redone" are still design, for ADR-023 step 7b. Every number that ADR-025's measurements set is marked open on them.

| Board | What it covers |
|---|---|
| [10 Where it lives, and when it asks](10_compass_where_and_when.png) ([page](10_compass_where_and_when.html)) | The Settings row, the Compass page, the bearing's three states |
| [11 Before you start, and holding it still](11_compass_start_and_still.png) ([page](11_compass_start_and_still.html)) | Where to stand, the still step |
| [12 The three moves](12_compass_the_moves.png) ([page](12_compass_the_moves.html)) | The moves, the beeps |
| [13 The end: pass, or why not](13_compass_pass_or_fail.png) ([page](13_compass_pass_or_fail.html)) | Pass, the failures, the whole routine |
| [14 Under the screens](14_compass_under_the_screens.png) ([page](14_compass_under_the_screens.html)) | For the developer, not the manual: what the sensor is told and keeps |

## Drawing a board

The boards are built by the scripts in [tools/](tools/), with Python from the venv at the repo root and headless Chrome (set `OWMC_CHROME` if it is not found):

```
venv/Scripts/python docs/user_manual/tools/build.py              # every board
venv/Scripts/python docs/user_manual/tools/build.py 05_dope_card # one board
```

- `screens.py`: every screen, drawn in HTML at the panel's size from the firmware's code, in the default settings. A new screen is a function here and a name in `SCREENS`.
- `boards.py`: boards 01 to 09, the screens by name with their notes and tables. `compass10.py` to `compass14.py`: boards 10 to 14.
- `layout.py` and `parts.py`: the board's frame, its CSS, and the helpers for rows, columns, notes and tables.
- `--canvas DIR` also writes each board as the design canvas's `.dc.html`, under the file names the canvas uses.
