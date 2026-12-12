# ADR-028 progress

## Steps 1 to 3: the README, the editions' home, the rule (2026-12-13)

- The README: a Skins part in "What it does" (the three skins, what a skin changes, where it is chosen), and the licence: the firmware GPLv3, the girls' pictures not, with their credits and terms, both girls fan-made and the project not affiliated with Anthropic or DeepSeek.
- `docs/user_manual/explore/` moved to `docs/user_manual/editions/`; every path that named it follows (the two skin tools, `ui_theme.c`, `main/skins/README.md`, the manual's README, the scripts' usage lines). No path names `explore/`. Both skin tools, run from the new folder, rebuilt `main/skins/` byte for byte (git shows no change).
- The manual's README: "for fun" and "not a design" gone; a part on the editions (what they draw, how to run them, the rule).
- AGENTS.md: a Skins rule (a board change redraws both editions and checks her words; a skin's colours, trims or pictures are looked at on a unit), and the `skin` command.

## Step 4: the test session (2026-12-13)

**The `skin` command:** `skin` answers the skin and the level's colours; `skin <n>` wears a skin as the row does and restarts; `skin colours` puts the level's colours back. `rc_run.py` matches its reply.

**The unit:** the turret unit was not on the network; the session ran on the hand unit, owmc-3861330, over Wi-Fi, on battery, a build with the resolver. Found in DeepSeek, level colours 24,25,26,27.

**Captures:** `ui_snaps.py capture` in Standard, Claude and DeepSeek: 36 screens each (every tile, the resolver's three included, and every settings page, in two rotations), no failures, about 50 s each. Each screen looked at side by side in the three skins.

**Found:**
- DeepSeek, portrait: on a grey row whose words take three lines, her lace (white, along the button's bottom) runs across the last line, which cannot be read: Developer's "Wi-Fi remote control", Unit's "Power" (its value on two lines) and "Version and update", Version and update's "Check for update". The edition's board 6.1 draws the same. Landscape's rows are wider and keep to two lines: no collision. Standard and Claude draw nothing there; in Standard the same rows fill the button from edge to edge.
- Everything else passes in all three skins: words readable on her colours, nothing cut, the trims in place, her picture whole on the levelled screen in portrait. The levelled screen in landscape was not seen: the unit lay flat, so the level was tilted in landscape.

**Left as found:** the unit back in DeepSeek, which gives the level's colours it had (24,25,26,27).

## Step 5: the rows' words clear of the trims (2026-12-13)

The owner chose "Words fit, every skin". A row's label takes the largest of 24, 20 and 18 px at which it and its value fit the row's height less 14 px at top and bottom (`UI_TRIM_INSET_PX`).

- **The boards first:** `screens.py`'s settings row measures its words with LVGL's own Montserrat and line heights, in the row's widths as `settings_ui.c` lays it out, and draws the label at the size the unit will use. Every board and both editions drawn again and published (the Editions page renamed, its note rewritten).
- **The unit:** `settings_ui.c` fits a row's label when its width (once laid out), its height (set by the page's layout) or its value changes.
- **Found on the way:** the first build fitted against the row's laid-out height, which lags a rotation behind its width: in portrait a row could be fitted for landscape's 122 px and keep 24 px. It now reads the height the row is set to. Seen in a log of each fit while rotating on the Developer page: portrait fits at 96 px, landscape at 122.
- **Measured on the unit** (the log, then taken out): "Wi-Fi remote control" 117 px wide, three lines at 20 px (66 of 68); "Power" 22 + 46 px at 20 (68 of 68); "Version and update" two lines at 20 do not fit with its value (69), one line at 18; "Check for update" and "Factory calibration" one line at 20. The board's measure gives the same sizes.

**The captures again, all three skins:** no failures. Against the first captures only Developer, Unit and Version and update changed in portrait (and the live values of Compass, Power and the version); landscape is unchanged. In DeepSeek every row's last line sits clear of her lace; in Standard and Claude those rows no longer touch their edges.

Both builds clean. The unit left in DeepSeek, its level's colours 24,25,26,27, as found.
