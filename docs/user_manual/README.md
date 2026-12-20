# User manual boards

Drafts for the user manual, and the guide to the unit's design: one board per part of the unit, at the screen's real size, with notes beside each screen. Every screen is drawn, not snapped, in the default settings, so a board can change as new ideas come; where the unit and a board differ, the board says what is wanted. A board is written as the manual speaks to a user: never where a build stands, a test's results, questions still open or where something moved (those belong in the ADR). Boards show the normal path; what the unit says when something goes wrong is gathered on board 4.1. The ballistic resolver's boards stay with their decision, in [ADR-023](../developments_plans/ADR-023-ballistic_resolver/README.md).

Only the scripts that draw the boards are kept here, not the boards themselves, so a board always matches its scripts. Render them when you need them (below).

## The canvas: where the boards are worked on

The same boards are on a design canvas, [OWMC user manual boards](https://claude.ai/artifact/EKQmoaaSdXvgQHuxZcYnsd) (claude.ai artifact `6bd8d73a-f1af-40a8-8b28-79f1c32e4694`, in the owner's account), with a page for the design rules (00), one per group of chapters (0 to 2, 3, 4 to 6), Resolver (ADR-027's boards, drawn with these tools by `docs/developments_plans/ADR-027-resolver_screens/boards/resolver_boards.py --canvas DIR`), Station (ADR-035's boards of the planning station, by `docs/developments_plans/ADR-035-planning_station/boards/station_boards.py --canvas DIR`), Resolver as ADR-023 drew it (its six boards, copied unchanged from their HTML in that ADR's `mockups` folder), and Editions: every board in the Claude and DeepSeek skins, the girl in her chapter's mood, by `editions/girl_boards.py` (below). It is where the owner and an agent work out a screen together: see every board at once, point, comment, try a change.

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
venv/Scripts/python docs/user_manual/tools/build.py 3.4_dope_card # one board
```

Each board comes out in `docs/user_manual/build/` (not tracked) as a PNG and the HTML page it is drawn from: open the HTML in a browser to read or copy its text.

- `tools/screens.py`: every screen, drawn in HTML at the panel's size from the firmware's code, in the default settings. A new screen is a function here and a name in `SCREENS`.
- `tools/boards.py`: the boards but the compass's, the screens by name with their notes and tables. `tools/compass10.py` to `tools/compass13.py`: boards 2.1 to 2.4.
- `build.py`'s `CANVAS_NAMES` lists every board in the manual's order, with its file name on the canvas.
- `tools/layout.py` and `tools/parts.py`: the board's frame, its CSS, and the helpers for rows, columns, notes and tables.
- `--canvas DIR` also writes each board as the design canvas's `.dc.html`, under the file names the canvas uses.

## The editions: the boards in each skin

The unit has three skins (Settings › Screen › Skin, ADR-026, ADR-028): Standard, which the boards draw, and the girls' skins, Claude and DeepSeek. `editions/girl_boards.py` draws every board in a girl's skin, with the girl beside it saying what the board is for: her colours, her buttons and the levelled screen with her picture, as the unit wears them.

```
venv/Scripts/python docs/user_manual/editions/girl_boards.py claude              # the manual's boards in her skin
venv/Scripts/python docs/user_manual/editions/girl_boards.py deepseek --resolver # ADR-027's resolver boards
venv/Scripts/python docs/user_manual/editions/girl_boards.py claude --station    # ADR-035's planning station
venv/Scripts/python docs/user_manual/editions/girl_boards.py claude --timer      # ADR-036's shot timer (its branch)
```

The station and the timer wear the skins too (ADR-035, ADR-036): their own scripts draw a screen in her skin (`set_skin`), and `girl_boards.py` puts each board on her page with her words.

A board that changes is drawn again in both girls' skins in the same change, and her words checked against what the screen now does (AGENTS.md); `--canvas DIR` writes their files for the canvas's Editions page.

- `editions/art/`: the girls' pictures, made on the local image service by `editions/make_girls.py`; `art/faces/` her round faces, cut by `make_girls.py --faces` from XiaomanHID's expression sets. They are not under the firmware's licence (the repo's README).
- The firmware's skin pictures and button trims are cut from here by `tools/skins/make_level_pictures.py` and `make_button_trims.py` (`devices/rifle/main/skins/README.md`).

## Design rules

| Board | What it covers |
|---|---|
| `00_buttons` | The buttons: one look per meaning (main action, confirm a value, asks first, neutral, setting row, back), every state each has, the sizes, and what is never drawn on a button. Every other board follows it. Drawn by `tools/guide00.py`. |

## The manual

Drawn from firmware v1.4.1, in the order a new owner meets the unit. A Kestrel's own name and the set-up QR code are drawn as placeholders. The ballistic resolver's boards are still to come, in chapter 3.

| Board | What it covers |
|---|---|
| **0** | **The unit** |
| `0.1_at_a_glance` | The tiles and how to move between them, the power key and its menu, saving the battery |
| **1** | **Setting up** |
| `1.1_setting_up` | Charging, Wi-Fi and its set-up QR code, the Kestrel in HUD and Phone mode |
| **2** | **Calibration** |
| `2.1_compass` | Where the compass lives, its states, when it asks to be calibrated |
| `2.2_compass_start` | Where to stand, holding it still |
| `2.3_compass_moves` | The three moves and their beeps |
| `2.4_compass_end` | Pass, the failures, the whole routine |
| `2.5_on_the_rifle` | Rotation, and setting the level's zero |
| **3** | **The functions** |
| `3.1_level` | The four backgrounds, landscape, before the first reading, level |
| `3.2_foregrounds` | The foregrounds (Match, Dope, Stream, Off) and the gestures on the level |
| `3.3_kestrel_stream` | Stream live and waiting, setting it up, what its line says |
| `3.4_dope_card` | The card, pulling from the Kestrel, changing and clearing a target |
| `3.5_timer` | The timer armed, running, paused, in its last 10 s and at the end, its beeps, changing a preset |
| `3.6_settings` | Every setting as a tree from Settings' five rows, with its choices and default; a ⚠ row and its question |
| **4** | **When something goes wrong** |
| `4.1_when_something_goes_wrong` | What the unit, Stream, a pull, the compass, Wi-Fi and an update say when something is not right, and what to do |
| **5** | **Updating the firmware** |
| `5.1_updating` | Check for update, the offer, installing, installed |
| **6** | **For developers** |
| `6.1_developers` | The Developer page, the sensor's factory calibration |
