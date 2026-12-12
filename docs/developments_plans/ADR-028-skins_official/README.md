# ADR-028: the skins officially supported

Status: **Open**. Approved by the owner on 2026-12-12 ("Approve ADR-028").

## What we want

The two girls' skins, Claude and DeepSeek, are a supported part of the firmware, as Standard is: a user can find out they exist and what they change, the terms of their pictures are plain, their sources live where the firmware is built from, and a change to a screen keeps all three skins true to it.

## Owner's direction (2026-12-12)

- "I want the both girls skin to be officially supported now."
- On the proposal (the README, a real home for the sources, the editions redrawn with every board change, one test session in each skin): "Yes, write it". On the ADR as written: "Approve ADR-028".

## What we know (checked in the repo, 2026-12-12)

- **On the unit they already work as a setting.** ADR-026 step 7 built them: a Skin row in Settings › Screen (Standard, Claude, DeepSeek); choosing one saves it, sets the level's four colours to the skin's and restarts the unit, which starts in it. They are in public releases. The hand unit wore the DeepSeek skin through ADR-027's walks, so the resolver's screens were seen in it; the Claude skin has not been seen on them.
- **The README does not mention them.** "What it does" lists the level, the timer, the dope card, the calibration, power and updates. Its licence section says only "GPLv3".
- **Their pictures are not under the firmware's licence.** `main/skins/README.md` says so: the DeepSeek whale girl is a design by 上善无形 (ZipZipPipe) under CC BY-NC-SA 4.0, and her pictures are shared on the same terms; the Claude girl is fan art, non-commercial use only. The button trims are under the firmware's licence. A release image holds both pictures, so a release is not GPLv3 alone, and the README is where a user looks.
- **Their sources sit in a folder the manual calls not a design.** `docs/user_manual/explore/` holds the art (14 pictures), `girl_boards.py` (the editions' boards and the trims' drawings) and `make_girls.py` (the art made on the local image service). The manual's README calls the editions "for fun… not a design", and the canvas page is "Editions (for fun)". Yet the firmware is built from that folder: `tools/skins/make_level_pictures.py` and `make_button_trims.py` import from it, and `ui_theme.c` points to it.
- **Nothing keeps the editions in step with the boards.** On 2026-12-12 their lines for the target card, the wind and the rifles still described the screens before ADR-027's steps 6 and 7, and their 27.2 board was cut short; they were redrawn only because the owner asked.
- **The test tools work in the skin a unit wears.** `ui_snaps.py capture` snaps every tile (the resolver's too) and every settings page in two rotations. The remote control has no command to change the skin, so a capture in each skin needs a tap on the Skin row and its question for each.
- **Wearing a skin rewrites the level's colours** (`digital_level_wear_skin`): a test that changes a unit's skin changes its saved level colours too.

## What we do

1. **The README.** A "Skins" part in "What it does": Standard, Claude and DeepSeek, what a skin changes (the screens' colours, the buttons' looks, the level's colours and her picture on the levelled screen) and where it is chosen. The licence section: the firmware is GPLv3; the girls' pictures are not, with their credits and terms as `main/skins/README.md` gives them; both girls are fan-made and the project is not affiliated with Anthropic or DeepSeek.
2. **A real home for the sources.** `docs/user_manual/explore/` becomes `docs/user_manual/editions/` (the art, `girl_boards.py`, `make_girls.py`); every path that names it follows (the two skin tools, `ui_theme.c`, `main/skins/README.md`, the manual's README, the scripts' own usage lines). "For fun" and "not a design" go from the manual's README, and the canvas page becomes "Editions". The editions stay boards with the girls' words on them: they are the skins' look, drawn from the same boards.
3. **The editions move with the boards.** AGENTS.md says that a change to a board redraws both editions in the same change (`girl_boards.py claude|deepseek`, and `--resolver` for ADR-027's boards), their words checked against what the screen now does, and a change to a skin's colours or trims is checked in that skin on a unit.
4. **One test session, every screen in each skin.** A remote control command `skin <n>` wears a skin as the row does (saves, restarts), so the tools can change it. On the turret unit, in a build with the resolver: `ui_snaps.py capture` in Standard, Claude and DeepSeek, each looked at screen by screen: text readable on her colours, nothing cut, the trims in place, the level's picture whole in both rotations. What fails is put right in this ADR, on its boards first where a board is wrong. The unit is put back as found: its skin and its level's four colours, read before the session.

Nothing stored changes. The firmware changes only by the `skin` command and whatever step 4 finds.

## How the unit shows it works

- The README tells a reader who has never seen the unit that the skins exist, what they change, and the terms of the pictures.
- No path in the repo names `explore/`; both skin tools run from the new folder and rebuild `main/skins/` unchanged (the same bytes).
- Three captures, one in each skin, every tile and settings page in two rotations, each screen passed by eye or put right.
- The turret unit back in its skin and colours as found.

## Not in this ADR

- A new skin, or changes to the girls' art.
- Sounds or fonts per skin (ADR-026 kept them the same for all).
- Choosing a skin without a restart.
