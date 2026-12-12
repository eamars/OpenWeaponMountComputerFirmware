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
