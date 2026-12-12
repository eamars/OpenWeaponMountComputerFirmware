# ADR-027 progress

## Step 3: the firmware brought to the boards (2026-12-10)

Built as the step lists it: the tiles moved (the level in column 4, Weather, Rifles and the target card in columns 1 to 3), the Weather and Rifles tiles and a rifle's page, the target card with its first row, two-column holds, Add target, Send with where the dope card stands, and Clear all; the aim screen with its dial; Range at 1 m a press; Card size 1; no sideways swipe while a page, the aim screen, an editor or a question is open; `state` says `home=` and `resolver=`, and the test tools read them.

Put right while walking the screens on a unit, each against its board:

- The wind on a target's page was drawn at 40 px; with a gust it runs past half the screen. The page uses 32 px in both rotations, and board 27.2 now draws it so.
- The landscape aim screen had no height for the title, the dial, the values and a hint: the title sits over the dial, left of the values, as the board draws it, and a hint, when there is one, takes the dial's place.
- At 0° the needle covered the dial's orange mark: it is shorter.
- The wind page's Kestrel cell broke "Authenticating" mid-word and kept the read's last message after the values came: it reads "Reading the Kestrel..." in orange while it reads, then "Read from Kestrel" again; a failed read says why until the next tap.
- The unit's font has no "±": the wind aim's hints read "-0:30 / +0:30".
- A rifle's speed line wrapped and a long rifle name broke on its page: the line is one line at 18 px, the title the largest size at which it fits on one line (28, 24 or 20 px); "Weather" broke in the landscape column: 24 px there, as Settings' column.
- A pull's message read "Read 1 targets".

## Step 4: the test session (2026-12-10, without the owner)

Unit `owmc-8626470` over Wi-Fi, firmware v1.4.1-195 with the resolver; the Kestrel emulator (5700 Elite, firmware 2.29) in HUD Connect for the session, put back after.

**Walked on the unit:** Weather, Read now from the Kestrel; Rifles, Read from Kestrel 5700 (15 s, the rifle read in use), a rifle's page, Delete this rifle with its question; the target card from empty: the wind read from the Kestrel (10 and 15 mph from 2:00 became 4.5 / 6.7 m/s from 2:00), Add target, Range (a 1.5 s hold added 11 m: still the first second's 1 m steps), Aim and Set for A and B, Send ("Sent just now"; the level showed A 310 m 1.1 U R0.4 / 0.6, next B; the dope card held it), Clear all's question (cancelled). Aiming was walked with the unit at rest: it was not on the turret (a 4.8° turret step moved the unit under 1°), so no direction other than 0° was measured.

**The holds against the Kestrel's** (`rifle`: the Kestrel's live solution for its own shot, and the unit's for the same shot; elevation / wind / gust, mil):

| Gun | Range | Kestrel | Unit |
|---|---|---|---|
| 6.5cm-140-24, custom curve | 1530 m | -22.74 / -3.11 / -5.00 | -22.74 / -3.11 / -5.00 |
| 6.5cm-140-24, custom curve | 127 m | 0.04 / -0.17 / -0.25 | 0.04 / -0.17 / -0.25 |
| TAC22-16, G1 0.132 | 1530 m | -406.60 / -18.34 / -30.76 | -406.43 / -18.33 / -30.76 |
| TAC22-16, G1 0.132 | 127 m | -3.62 / -1.20 / -1.84 | -3.42 / -1.20 / -1.84 |
| TAC22-16, G1 0.132 | 85 m | -1.37 / -0.84 / -1.28 | -1.18 / -0.84 / -1.28 |
| TAC22-16, G1 0.132, no wind | 127 m | -3.70 / 0.08 / -1.83 | -3.50 / 0.08 / -1.83 |

The custom curve agrees exactly. The G1 gun's elevation is 0.17 to 0.20 mil apart at every range, its wind and gust agree: not the drag (the wind drift, which follows the time of flight, agrees to 0.01 mil at 1530 m) and not the crosswind's jump (the gap stays with no wind). A gap of one angle at every range is what a different zero gives. It fails "agree to 0.1 mil" for that gun; the cause is in the computing part, outside this ADR, and this check is run again once it is found.

**Run again with the resolver put right** (2026-12-10, `v1.4.1-198-gbf986b3+resolver` built with the computing part as fixed that day): the same way, on the emulated Kestrel, its target A's range moved for each row and put back after.

| Gun | Range | Kestrel | Unit |
|---|---|---|---|
| TAC22-16, G1 0.132 | 1530 m | -406.60 / -18.34 / -30.76 | -406.60 / -18.34 / -30.76 |
| TAC22-16, G1 0.132 | 115 m | -2.94 / -1.10 / -1.68 | -2.94 / -1.10 / -1.68 |
| TAC22-16, G1 0.132 | 82 m | -1.23 / -0.82 / -1.24 | -1.23 / -0.82 / -1.24 |
| 6.5cm-140-24, custom curve | 82 m | 0.08 / -0.11 / -0.17 | 0.08 / -0.11 / -0.17 |
| 6.5cm-140-24, custom curve | 1530 m | -22.74 / -3.11 / -5.00 | -22.74 / -3.11 / -5.00 |

Every hold equal to the Kestrel's as it shows them (to 0.01 mil), both guns, short and long: **passes** "agree to 0.1 mil". As in ADR-023, each row is one shot of the Kestrel's own; a stage's targets are worked out by the same solve, one shot each. The emulated Kestrel was put back as found (Ballistics, Bluetooth PC/Mobile, 6.5cm-140-24, A at 1530 m).

**Builds and scenarios:**

- Without the resolver: a clean build with no warnings and none of the resolver in the image; on the unit, no resolver tiles, `tile 3 1` answers `no_tile`, a right swipe stays on the level; Card size 1: the hub reads "1 target", "Next target on a shot" is hidden, the level shows A with no next, Pull read one target without asking (9.3 s). `scenario state_change`: PASS.
- With the resolver: a clean build with no warnings. `scenario state_change`: FAIL, `save system: @err busy` right after a rotation. A rotation now takes 2.0 s to settle (from the new rotation to the tile view's next frame), against 0.7 s without the resolver and 1.2 to 1.4 s before this ADR; the remote control waits 2 s for the screen. LVGL lays out every object of every tile on a rotation, hidden or not: the target card's rotation handler takes 186 ms, Rifles' 25 ms, Weather's 29 ms, and the rest is LVGL's layout of their objects.

**The second independent review (2026-12-10)**, of the built code, found five things, none a crash. Four are put right and checked on the unit (the meter out of HUD Connect, so a pull searched for 60 s):

- Rifles' Read followed every later job of the Kestrel's after its first use, and showed their failures as its own. It now follows only its own read: during the pull it read "The Kestrel is busy", and after the pull failed it showed no reason; its own failed read showed "Kestrel not found: on, i..." under smaller words (the reason is cut to one line in the row).
- A rifle's page, and its Delete question, stayed on its place in the list when a read put another rifle there: Delete could have deleted the rifle just received. The page now keeps the rifle's name, closes when another rifle takes its place, and Delete deletes only the rifle the question named. A deletion now also redraws the list (it did not when the rifle was not in use).
- A kept rifle whose numbers could not be worked out could not be opened, so not deleted: its page now opens with "-" for each number and no Use this rifle.
- The wind page's Kestrel cell, tapped while another job ran, took that job's outcome as its own: it says "Kestrel is busy" until that job ends, then "Read from Kestrel" again (seen during the pull).

The fifth is a decision: with Card size 1, the targets kept past the card still take part on the target card. A hidden target that is aimed can be the reference ("from 3:00 at B", "Aim B first" on a card that shows only A), Clear all counts and clears them, and Send overwrites them on the dope card, while a pull keeps them.

**Open:**

- `ui_snaps.py` across the screens in both rotations, and the owner's walk from an empty unit to Send (step 4's first check).
- A vertical swipe at the top of the target card, where the list cannot scroll, opened the row under the finger (seen once, with the remote control's swipe).
- A target cleared before the last one on the card cannot be added again (2026-12-12, below).

## The owner's first use (2026-12-10)

Five points from the owner's look at the built screens and the boards:

1. **The aim screen's dial moved with the words beside it.** The dial and the values sat in a centred row as wide as its words, so "5° R" and "15° R" put the dial in different places; the hint line, coming and going, moved everything above it. Now the row starts at the left and the values take the rest of it; the hint keeps its line while empty (in landscape it still takes the dial's place). On the unit, both rotations: the dial stays put.
2. **Directions from north** (README, step 3). Checked on the unit first: the sensor's rotation vector is east, north, up (the calibrated field, turned into its frame, lies along +Y), so a bearing is 90° less the heading the code already works out. Built and seen on the turret unit (`v1.4.1-197+resolver`): the old stage dropped at start; A, not aimed, read the compass live (97°, `compass` h=-6.5); Set on A started the frame with `north=96.5`, A's row and page read "97°", the wind stayed "from 3:00 at A"; A's aim screen then read 97° from the gyroscope, in both rotations, and after a restart the row still read "311 m • 97°". Not seen: a live change of direction, as the unit was not on the turret (a 4.9° turret step did not move its heading; the turret was put back). The compass on that unit reads 130 uT with status 0 where it sits, so its bearings are not true there; it records a pass at 49.6 uT.
3. **Receive from Kestrel app** is not built: it is ADR-023's step 6b, a later ADR, and a button that cannot act is not shown (step 3).
4. **Fetch gun data:** board 27.4 redrawn: the list ends in one orange action, Fetch gun data; its page has the two ways, each an orange action with what it needs under its name (the Kestrel 5700 "In HUD Connect", or "with the phone app closed" in Phone mode; the Kestrel app "Sent from the phone"), the step under way in orange on the one reading while the other waits greyed, the reason on the button when it fails, and one end screen for both ("Read and in use" or "Received and in use", the rifle, Done). Published to the canvas; approved by the owner ("Yes, build it") and built the same day: the list's last row is Fetch gun data, its page holds the Kestrel 5700 alone until 6b adds the app (no button that cannot act), the page's title takes two lines of 24 px as Settings' pages do, and a read ends on "Read and in use". Walked on the turret unit with the Kestrel emulator (put into HUD Connect for the walk and back to PC/Mobile after, its home as found): portrait, the page read "In HUD Connect"; a tap turned the button grey, "Reading..." over "Reading the rifle"; after 14.8 s "Read and in use", 6.5cm-140-24, 863 m/s, zero 97 m; Done went back to the list with it outlined. Landscape, with the emulator out of HUD Connect: "Waiting for the Kestrel (H..." while it searched, then after 60 s the button orange again with "Kestrel not found: on, in HUD Connect, this unit paired?" whole on three lines, in both rotations (cut at two lines in the first build); a second read in landscape (14.5 s) ended on "Read and in use".
5. **Range's held step:** while held past a second the button reads "+10 m" and steps 10 m; it reads "+1 m" again when let go. Seen on the unit (a 3 s hold: 311 m to 483 m, the button "+10 m"; after, "+1 m"). The remote control's `tap` now holds up to 3 s and, past 1.5 s, answers at once, so a snap can show a held button. The held button of the latitude (0.1° a press, 1° a step held) would have read "+0.10°": the editors whose step is in tenths (the latitude, the dope card's holds, the level's gains) now write any step as "+1.0".

**The boards against the firmware after these changes** (2026-12-10; the unit's snaps paired with the boards at the same scale): the bearings, the Fetch page, its states and the end of a read match. Redrawn and published: the held range step ("+10 m", board 27.2); the read's step and its failure in the unit's words, on up to three lines; the Fetch page's two-line title at 24 px, as the unit and Settings' pages draw it (board 27.4); the dial's needle short of the north mark, as step 3 made it on the unit. The Kestrel app's button stays drawn and is not shown until 6b. Not matching: on the aim screen the unit's dial was 76 px where board 27.2 draws 100 (88 in landscape), so the values sat 24 px further left; this dated from step 3 and was not recorded there. And the readout in portrait sits about 12 px higher than the board, as the hint's line is now kept while empty so nothing moves when it shows (still so).

**The aim screen brought to board 27.2** (the owner: "Yes, enlarge it"): the dial 100 px in portrait and 88 in landscape, 8 px in from the margin, the values 16 px right of it (x 132 and 120, as drawn), the needle 0.58 of the radius; the title at 20 px, as boards 27.2 and 27.3 draw it (it was 24, and in landscape's narrower column "Aim at A" was cut). In landscape the dial's column takes the 16 px gap, so the title and a hint in the dial's place have 104 px, the hint kept 8 px clear of the values. With the values' column 140 px wide, "Aim A first" is drawn at 24 px; its line under it read "The directions count from a target already set", two lines in portrait and cut mid-word in landscape, and now reads "Directions count from A". Paired with the board on the turret unit in both rotations: dial, values and title in place; "Aim A first" and "Aim A as before, tap Set" whole in both.

## The rotation's time decided (2026-12-12)

The owner accepts the 2.0 s a rotation takes to settle with the resolver: Rotation is chosen once in Settings, when the unit is mounted, and nothing else turns the screen. What failed was the remote control, which waited 2 s for the screen before answering `@err busy`. It now waits up to 4 s (under the host's 5 s for a reply), for every command, so `ui_snaps.py` after its `rot` gets through as well. On the unit on USB (`v1.4.1-199+resolver`, 12 targets on the card): `save system` after each rotation answered in 1.8 s, and `scenario state_change` **passes**.

## Targets past the Card size decided (2026-12-12)

The owner: the target card works on the targets it shows. The targets past the Card size are kept for when it grows, as a pull keeps them:

- **Clear all** counts and clears the shown targets and the wind ("1 target, its aim and the wind" at Card size 1). The frame ends with them, so a hidden target keeps its range and loses its aim.
- **Send** writes the shown targets onto the dope card; the dope card's targets past the Card size stay.
- **The reference** is the first shown target aimed. Aiming a shown target with none of them aimed starts a new frame, and the hidden targets lose their aims, which were in the frame before. No screen names a hidden target, and none asks to aim one first.
- The remote control's `stage` lists the shown targets, as the card does.

The resolver's interface takes the shown count where it needs it (`ballistics_reference`, `ballistics_clear_stage`, `ballistics_read_kestrel`, and `ballistics_start_frame`, which replaces `ballistics_set_north`): a service does not read the UI's settings. Nothing stored changes.

Seen on the unit on USB (`v1.4.1-200+resolver`, no rifle, targets named 1, 2, 3): at Card size 12, 1 at 300 m not aimed and 2 at 300 m aimed (the frame started on 2, north 78.3°). At Card size 1 the wind read "from 3:00 at 1", not 2; 1's aim screen did not ask for 2 first, and Set started a new frame on 1 (north 77.7°) while 2's aim went; Clear all asked about "1 target" and cleared 1 and the wind. Back at Card size 12, 2 was there at 300 m, not aimed. Not seen: Send, which shows only with holds, and this unit has no rifle. Both builds clean, no warnings.

Seen on the way, as it was before: Add target adds after the last target listed, so a target cleared before it (1 above) cannot be added again while a later one is on the card.
