# User manual boards

Drafts for the user manual, and the guide to the unit's design: one board per part of the unit, at the screen's real size, with notes beside each screen. Every screen is drawn, not snapped, in the default settings, so a board can change as new ideas come; where the unit and a board differ, the board says what is wanted. A board's text describes the design as it is meant to be: never where a build stands, a test's results or questions still open (those belong in the ADR). The ballistic resolver's boards stay with their decision, in [ADR-023](../developments_plans/ADR-023-ballistic_resolver/README.md).

Only the scripts that draw the boards are kept here, not the boards themselves, so a board always matches its scripts. Render them when you need them (below).

## The canvas: where the boards are worked on

The same boards are on a design canvas, [OWMC user manual boards](https://claude.ai/artifact/EKQmoaaSdXvgQHuxZcYnsd) (claude.ai artifact `6bd8d73a-f1af-40a8-8b28-79f1c32e4694`, in the owner's account), with four pages: Design rules (00), Using the unit (01 to 09), Compass calibration (10 to 14), and Editions (for fun): boards 00 to 07 re-skinned for two anime girls by `explore/girl_boards.py` (`--canvas DIR` writes its files), not a design. It is where the owner and an agent work out a screen together: see every board at once, point, comment, try a change.

**The scripts here are the source; the canvas shows them.** A decision made on the canvas lands in the scripts, and the canvas is published again from them. An agent working on the boards:

1. **Reads the canvas first:** its comments, and its files (`project/*.dc.html`) against what `build.py --canvas DIR` writes from the current commit. A difference is a hand edit on the canvas, a draft: carry it into the scripts (or ask the owner about it) before anything else, or the next publish overwrites it.
2. **Changes the scripts,** renders (`build.py`) and looks at the result.
3. **Publishes:** `build.py --canvas DIR` writes every board's `.dc.html`, under the file names the canvas uses, and `sizes.json`, their heights. Publish the changed files to the canvas. Where a board's height changed, set its `h` in the canvas's `project/canvas.json` and keep frames from overlapping. A new board needs its name in `CANVAS_NAMES` (`build.py`), an entry in `canvas.json`'s `boards` and its `order`, and a `page`.
4. **Commits the scripts,** so the repo and the canvas show the same boards.

The canvas is private to the owner's account. Without it, render the boards here.

## Rendering the boards

With Python from the venv at the repo root and headless Chrome (set `OWMC_CHROME` if it is not found):

```
venv/Scripts/python docs/user_manual/tools/build.py              # every board
venv/Scripts/python docs/user_manual/tools/build.py 05_dope_card # one board
```

Each board comes out in `docs/user_manual/build/` (not tracked) as a PNG and the HTML page it is drawn from: open the HTML in a browser to read or copy its text.

- `tools/screens.py`: every screen, drawn in HTML at the panel's size from the firmware's code, in the default settings. A new screen is a function here and a name in `SCREENS`.
- `tools/boards.py`: boards 01 to 09, the screens by name with their notes and tables. `tools/compass10.py` to `tools/compass14.py`: boards 10 to 14.
- `tools/layout.py` and `tools/parts.py`: the board's frame, its CSS, and the helpers for rows, columns, notes and tables.
- `--canvas DIR` also writes each board as the design canvas's `.dc.html`, under the file names the canvas uses.

## Design rules

| Board | What it covers |
|---|---|
| `00_buttons` | The buttons: one look per meaning (main action, confirm a value, asks first, neutral, setting row, back), every state each has, the sizes, and what is never drawn on a button. Every other board follows it. Drawn by `tools/guide00.py`. |

## Using the unit

Boards 01 to 09 are drawn from firmware v1.4.1. A Kestrel's own name and the set-up QR code are drawn as placeholders.

| Board | What it covers |
|---|---|
| `01_at_a_glance` | The tiles and how to move between them, the power key and its menus, the battery |
| `02_level` | The four backgrounds, the landscape view, before the first reading, level, setting the zero, the Level settings page |
| `03_level_foregrounds` | The foregrounds (Match, Dope, Stream, Off) and the gestures on the level |
| `04_kestrel_stream` | Live, stale and waiting, setting up the Kestrel, what each status means |
| `05_dope_card` | The card and its end, pulling from the Kestrel (how many, under way), clearing a target, the Dope page |
| `06_timer` | The timer armed, running, paused, in its last 10 s and at the end, its beeps, changing a preset, the Timer page |
| `07_settings` | Every setting as a tree from Settings' five rows, each with its choices and default; a ⚠ row and its question |
| `08_updating` | Looking for an update (Check for update and what it says), the offer, installing, failed, installed |
| `09_set_up_once` | Wi-Fi set-up and its QR code, the Kestrel in HUD and Phone mode, the factory's sensor calibration |

## Compass calibration

Boards 10 to 14 were drawn for [ADR-025](../developments_plans/ADR-025-user_imu_calibration/README.md). Like every board, boards 10 to 13 describe the design, not where the build stands: the numbers that ADR-025's measurements will set are drawn as examples, and the questions about them are kept in that ADR's "Open for the owner". The bearing cells on board 10 are for ADR-023 step 7b.

| Board | What it covers |
|---|---|
| `10_compass_where_and_when` | The Settings row, the Compass page, the bearing's three states |
| `11_compass_start_and_still` | Where to stand, the still step |
| `12_compass_the_moves` | The moves, the beeps |
| `13_compass_pass_or_fail` | Pass, the failures, the whole routine |
| `14_compass_under_the_screens` | For the developer, not the manual: what the sensor is told and keeps |
