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

**Not seen on a unit at the close** (the owner closed the ADR knowing these; candidates for a later check, not open work):

- The wind's aim with the unit held level: its bearing follows the rifle, and Set keeps it (step 7; the unit on the desk has no heading).
- The overview with no target aimed ("No target aimed yet"): the owner's stage has two aimed.

The owner's walk from an empty unit to Send (step 4's first check) passed on 2026-12-12: from no rifle, through their Kestrel's guns, targets and wind, to Send.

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

## The screens against the boards (2026-12-12)

On a second unit on USB (`v1.4.1-201+resolver`), wearing a skin, so its buttons take the skin's colours where the boards draw the default ones. It had no rifle and the Kestrel emulator was not running, so every hold reads "-" and Send does not show: those screens are left to the owner's walk. A stage of three targets (411, 572 and 733 m, two aimed) and a wind of 4.5 / 6.5 m/s was entered on the screen. `ui_snaps.py capture` took every tile and Settings page in both rotations (no failures), and the resolver's own screens were snapped in both rotations: the card scrolled through, a target's page, the range editor, the aim screen, Clear all's question, the wind page and the wind's aim, Rifles and Fetch gun data, Weather, its editor and its two choices. Each was set beside boards 27.1 to 27.5, rendered from their script.

**As drawn:** the three tiles, the card and its rows in both rotations, the range editor, the aim screen, Clear all's question, the wind's aim, Rifles, Fetch gun data, Weather and its editor.

**Put right, as the boards draw them** (none was recorded as a choice):

- A target's Next read "Next" over a large letter; the boards draw "Next C" on one line ("Next C ›" in landscape): the caption at 20 px beside the letter at 40 (32 in landscape).
- The wind page: in portrait From ran across the screen with Read from Kestrel and Done under it; the board puts From and Read from Kestrel side by side over Done across, three rows of one height. In landscape Read from Kestrel and Done were swapped: Done takes the two thirds on the left.
- Weather's choices (Update, Pressure given as) had no Wi-Fi and battery status, unlike the board and every other resolver page: the choice is now built as one of those pages, so it has their header in both rotations.
- "✓ Station pressure" ran past its row's edge, under the skin's badge: it wraps on two lines as the board draws it, with the board's line heights (25 and 21 px) so its four lines fit the row.

**Put right, found on the way:**

- After Clear all from the end of the card, the card stayed scrolled past its new end: "Add target" alone at the top, empty below. Whenever rows go, the card now comes back to its end; after Clear all it shows the rifle row, the wind and Add target.
- A swipe on a list that fits the screen opened the row it started on (the open item of 2026-12-10, seen again on the empty card: a downward swipe from the wind row opened the wind page). LVGL counts any release as a click when nothing scrolled. A press that travels further than LVGL's drag limit (10 px) is now never a tap, on the touch screen and on the remote control's pointer alike (`lvgl_display_drags_are_not_taps`). Seen on the unit: swipes up and down on the empty card open nothing; a tap opens the wind page; sideways swipes still change tiles; held editor buttons still repeat.
- Add target added after the last target listed, so a target taken off with Range Off before a later one could not come back. Add now opens the first target not on the card: with 1 off and 2 and 3 on, it read "1, 300 m".

**The temperature editor's buttons** read "-1 °C" and "+1 °C" where board 27.5 draws "-1" and "+1". The owner (2026-12-12): keep 1 °C a press, and a press by hand lands on a whole degree, whatever the Kestrel reported. The unit already does so: the Kestrel's temperature is kept in tenths and shown with them ("15.3 °C", also after Update is switched to Hand, which keeps the Kestrel's values), and the editor takes a value off its step to the step on the first press (`value_editor.c`, since ADR-006): +1 gives 16 °C, -1 gives 15 °C, then whole degrees. Not seen on a unit: only a Kestrel read gives a temperature in tenths, and none was at hand.

`scenario state_change`: PASS. Both builds clean, no warnings. The unit was left as found: an empty stage, 15 °C by hand, portrait, on the level.

## The screens with holds and Send (2026-12-12)

The same unit, linked to the Kestrel emulator (firmware 2.29) in HUD Connect through the radio bridge. Fetch gun data read the meter's gun 6.5cm-140-24 in 39.8 s the first time (the meter was still searching for the unit) and in 15.6 s from the Rifles tile. Its holds for the meter's own shot agreed with the meter's to the hundredth (`k=-22.74/-3.11/-5.00 u=-22.74/-3.11/-5.00`). A second gun, TAC22-16, was read too; the first was put back in use.

**As drawn, in both rotations:** the rifle row (name, temperature and pressure, Hand); the wind read from the Kestrel ("Reading the Kestrel..." in the cell, then 4.5 / 6.7 m/s from 2:00 in 6.6 s); three targets (411, 562, 884 m, the first two aimed) with their holds on the card (2.0 R0.6/0.9, 3.5 R0.9/1.3, 7.7 R1.5/2.4); a target's page with holds; Send ("Not sent yet", then "Sent just now", then "Sent 2 min ago"); after Send the level's Dope foreground and the dope card below it held target 1's holds. Rifles with two rifles, the one in use outlined with a tick; Fetch gun data's "Reading..." over each step, then "Read and in use" with Done; a read of a rifle already kept replaced it and added no second one. With no rifle the holds read "-" and Send is not shown.

**The temperature decision, seen:** with Update on Kestrel the unit read 18.5 °C (the emulator set to 18.4 °C); with Update back on Hand the value stayed; +1 gave 19 °C, then -1 gave 18 °C.

Nothing was off the boards. The unit was put back as found: no rifle, an empty stage, the weather by hand (15 °C, 50 %, latitude 0.0, changed by the Kestrel read), Kestrel in Phone mode, portrait, on the level. The dope card keeps the three sent targets.

## Step 5: a rifle from the Kestrel app, with the PC as the app (2026-12-12)

The unit on COM13 (on battery, over Wi-Fi), updated over the air to the step's build. The PC played the app with the library's client: the app's own session as recorded, then the gun the app sent on 2026-12-03 (EraseGuns all, SetGun, its three parts, end of data), renamed APP-TEST.

**What the app would see:** the unit advertised the LiNK service 0329 with NK's manufacturer data `ea00 0a00ffff` (model 10, a 5700AL) from its own random address, under the name ELITE - 3861330. Device Information read Kestrel by NK, 5700AL, the unit number, Rev 14, 1.60; Battery the unit's charge; the stream version 0.09. The privacy status was 00, the authentication worked from the meter's side and the link was encrypted. Serial 3861330, name ELITE - 3861330, the three settings records, a live solution refused with "no solution" (0x0c), and the guns read slot by slot until "index out of range" (none, then APP-TEST).

**The gun:** every part and the end of data were acknowledged. The unit kept APP-TEST, in use, its bytes the same as sent; its page says From Kestrel app, and still does after a restart. "Received and in use" with Done, then the rifle outlined with a tick on Rifles.

**The page, as board 27.4 draws it, in both rotations:** Fetch gun data with Kestrel 5700 and Kestrel app ("Sent from the phone"); "In the Kestrel app, connect to", the name, "Waiting for the phone..." and Stop. Stop ended the receive and went back to Fetch gun data. A PC that left before sending a gun put the unit back to waiting. Five minutes with no phone ended it, the Kestrel app button saying "No phone connected in 5 minutes".

**Nothing else moved:** a HUD read from the emulator afterwards took 15.4 s and its holds agreed with the meter's (`k=u=-22.70/-3.11/-4.99`).

Both builds clean. The unit was put back as found: no rifle, an empty stage, the weather by hand, Kestrel in Phone mode, portrait, on the level. The emulator was put back too: PC/Mobile, its HUD list as found (only HUD-8626470; HUD-3861330, added on 2026-12-12, removed).

## Step 5 with the owner's phone (2026-12-12)

The owner's phone with the Kestrel LiNK app, the unit on COM13.

**What the phone showed that the 2026-12-03 recording did not:** the app sends a gun as its 430 bytes and their checksum in two parts (432 bytes), not the three-part form with 28 more bytes. The first build took only the long form and refused every gun (NACK `0x06`; the app retried eight times and left). The unit now takes both; the phone's guns pass their checksum. SetGun's arguments were `ff ff 00 00 00 00` (the recording had `ff ff 01 00 00 00`). After each gun the app sends SetWez (`0x00d0`), refused at first and now acknowledged. The owner first connected the phone to the emulated meter by mistake: it advertises as "WEZ - 2986235", and the app sent its guns there.

**Override and Append**, the app's two ways to send, as the owner picks:
- Append: SetGun alone; the gun was added to the kept rifles (223-69-LAP after P1 and P2; 6.5cm-147-24 after 223-55-FMJ).
- Override: EraseGuns `ff ff` first; the kept rifles were replaced by the guns sent (223-55-FMJ in place of P1, P2 and 223-69-LAP).
- Three guns in one Override: one erase, then three guns, each with its SetWez; the unit kept exactly those three (223-73-ELDM, 6.5cm-147-24, 223-55-FMJ), the last in use. Nothing refused.

From the PC, before the phone: both forms; Append of two; Override where the first gun's checksum is wrong (refused) and two good ones follow (only those two kept); Override with only a bad gun, and Override that leaves mid-gun (the kept rifles unchanged, the unit back to waiting); Append on the next connection after such an erase (nothing erased; past six rifles the one kept longest ago went); two guns in one send started from the screen (the end page following to the last, the list kept across a restart).

**The check:** 6.5cm-147-24 sent from the phone, then the same gun read from the emulator over the HUD link (33.3 s). The Kestrel's holds and the unit's: `k=-22.10/-2.88/-4.63 u=-22.10/-2.88/-4.63`. The record from the phone and the one from the Kestrel are the same, byte for byte, so the phone's gun gives the Kestrel's holds at any range.

**The name, decided by the owner:** the way to add a rifle and a rifle's origin say Kestrel LiNK (the app's name) in place of the board's "Kestrel app"; the waiting page reads "In Kestrel LiNK, connect to".

Once the app knows the unit, it reconnects whenever the unit advertises: the waiting page goes to "Connected" by itself while the app is open.

Both builds clean. The unit keeps the owner's three guns. The emulator was put back to PC/Mobile with its HUD list as found; its guns are the owner's earlier Override (TAC22-16 and 6.5cm-147-24, the latter in use); 6.5cm-140-24, used in the earlier tests, is no longer on it.

## Step 6: picking the Kestrel 5700's guns (2026-12-12)

The unit on COM13 over Wi-Fi, the emulated meter (firmware 2.29) in Device mode and HUD Connect. Its guns were changed for the tests from the PC as a phone would (EraseGuns, SetGun), saved first and put back after.

**The normal path, from the screen:** Rifles, Fetch gun data, Kestrel 5700 opens the page; "In HUD Connect, pick", the unit's HUD name and "Waiting for the Kestrel..." until the meter picks it; then "Reading the guns...", the selected gun first and ticked, the others as they arrive; then "Tap the guns to keep", "2 guns • up to six". Two guns read in 28 s; Keep 2 opened "2 kept, in use" with the selected gun in use, its holds the Kestrel's (`k=u=-22.10/-2.88/-4.63`). Eight guns in 70 s; 30 guns in 218 s, the list's limit, "30 guns • up to six". In both rotations the page lays out as the others.

**The Kestrel left on its gun:** after every whole read (`back=1`). Seen on the meter's own screen with a gun whose holds differ from the others: mid-read it showed another gun's (E 1392.1), after Back its own again (E 22.10).

**The failure modes:**
- A Kestrel with no guns: "No guns found", "Nothing to keep", in 6 s.
- Nothing ticked: no Keep. A seventh tick does nothing; the others greyed, "Six ticked: the most"; Keep 6 kept six, the selected gun in use.
- Back during a read: the read stopped after the gun it was on, the selected gun was read again ("Read stopped"), and the meter showed its own gun.
- The link dropped (the meter's Bluetooth turned off after two guns): "The read stopped", "3 guns read • up to six", "Check the Kestrel's gun"; the three guns still tickable.
- A gun the unit cannot work out (a custom drag model whose curve starts with NaN; the meter kept it as sent): greyed, "Cannot be used here", a tap does nothing; it was the selected gun, so nothing was ticked at first. Keep 1 of another gun: "Kept and in use", no holds check, as the Kestrel was not on that gun.
- More guns than the list: not possible from a Kestrel. The emulated meter refused a 31st gun (NACK `0x0b`); with 30 the unit read all and found no 31st.

**Found on the way:**
- The first read failed on the emulator: one part of a gun about every 5 s, and the unit allowed 10 s for a whole gun. The time allowed now runs again from each part.
- The meter changes a drag model it does not know (0xEE) to G1 when it stores the gun. It keeps a custom drag model with an empty curve, which the unit takes as usable; the ICD says the meter has no solution for such a gun. A question for the resolver, not this step.
- The remote control has `kestrel guns`, `kestrel guns stop`, `kestrel guns list` and `kestrel keep <in use> <slots>`, and takes up to 10 words.

Both builds clean. The unit keeps 6.5cm-147-24 (read from the emulator), in Phone mode. The emulator was put back: its two guns byte for byte as before, 6.5cm-147-24 in use, PC/Mobile, HUD Connect's name HUD-8626470 (HUD-3861330 is still in its list).

## Step 6 with the owner's Kestrel (2026-12-12)

The owner, on their own, with their Kestrel 5700 in Phone mode ("Looks good"), starting from a unit with no rifle: they deleted the only one kept first. The unit first connected to the Kestrel last saved for Phone mode, the emulated meter; the owner went back, searched, and picked theirs. It read its 11 guns in 39.5 s (about 2.7 s a gun), the selected one (slot 9) first, and left the Kestrel on it. The owner kept four (223-55-FMJ, 6.5cm-140-24, 6.5cm-147-30, 223-73-ELDM); 223-73-ELDM, the selected gun, in use. Its holds and the Kestrel's: `k=u=-37.06/3.57/7.13`.

## Step 7: the wind as a compass bearing (2026-12-12)

Built to boards 27.2 and 27.3 as approved, on the unit on COM13 with the owner's stage (targets 1 at 318° and 2 at 103°, the wind 1.5 m/s from 9:30 on 1's line).

**Seen on the unit:**
- The card's Wind row: "from 243°" (was "from 9:30 at 1"). The targets' rows keep "Wind • 9:30" and "Wind • 4:30".
- The wind's page: "From 243°".
- The wind's aim screen in the target's layout, both rotations: the dial, From and At 1, Set across, By hand and Cancel. After a restart the heading does not count yet: From "Aim 1 first", "Directions count from 1", Set "Aim 1", as a target's screen.
- By hand: the editor "From, at 1", 9:30; +0:30 and Done made the wind page "From 258°" (the stage 300 in its frame); -0:30 and Done put it back (285). The holds came back to what they were.
- A target's aim screen with the unit lying flat: "85° down" fits its column in portrait (28 px) and landscape; it was cut before.

**Changed on purpose:** Set on the wind's aim screen keeps the bearing as aimed, to the degree, where it kept the nearest half hour; the clocks shown still round to the half hour. By hand keeps the half hour.

**Not seen here:** the wind's bearing following the rifle and Set, which need the unit held level; on the desk it lies flat and has no heading. The owner's check.

Both builds clean. The owner's stage is as it was, but the dope card now reads "changed since sent": the wind was changed and put back.

## Step 8: the overview (2026-12-12)

Built to board 27.2 (downrange up), on the unit on COM13 with the owner's stage.

**Seen on the unit:**
- The card's end: Send, Overview ("From above"), Clear all.
- Overview, both rotations: 1 to the left, 2 farther to the right, the wind coming in from the lower left, north tilted 30° left: up is 30° magnetic, the middle of 1 (318°) and 2 (103°); the wind from 243°. Under the picture "Wind 1.5 m/s from 243°" and "3 not aimed".
- Back returns to the card; the stage did not change.

**Found on the unit:** drawn as the board places it (you at 80% of the height, the farthest target at the top edge), the owner's stage, its targets 144° apart, put 2 off the picture and cut 1 and the wind's arrow. The picture is now scaled to hold you, every target and the wind's arrow. Checked by the same sums on the host: the board's narrow stage keeps you near the bottom; one target with the wind from behind moves you up to make room for the arrow.

Both builds clean.

## The boards brought to what was built; closed (2026-12-12)

- Board 27.2's overview places you, the targets and the wind's arrow as the unit does (scaled to hold them all); its note says so.
- Both editions (Claude-chan, the DeepSeek whale girl) drawn again from the boards: their lines for 27.2 (Overview), 27.3 (the wind from a compass bearing, each target's clock) and 27.4 (up to six guns from the Kestrel 5700, or sent from Kestrel LiNK) say what the unit does now. Their 27.2 had grown past the 4200 px the first render measured and was cut; the render now measures up to 6000 px, as the plain boards'.
- Published to the canvas (the resolver27 and Editions pages).

Closed by the owner the same day.
