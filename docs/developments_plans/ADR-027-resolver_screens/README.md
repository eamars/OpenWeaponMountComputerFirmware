# ADR-027: the resolver's screens, designed on boards first

Status: **Open**. Boards 27.1 to 27.5 approved by the owner on 2026-12-10 ("Update the ADR with my approval"); steps 1 and 2 done, step 3 under way. Step 5, a rifle from the Kestrel app, brought into this ADR by the owner on 2026-12-12.

## What we want

The ballistic resolver (ADR-023) is easy to follow on the unit: a shooter who picks it up can set up a rifle and the weather, enter a stage and send it to the dope card without guessing what a screen is for or where the next step is. The screens are designed on boards with the owner first, approved, and only then built.

## Owner's direction (2026-12-09)

- "The next would be re-opening the Ballistic resolver. The current UI is a bit confusing."
- Mockup first: the boards are designed before any code changes.
- The resolver's computing part stays as ADR-023 set it: not distributed, not in this repository, and not built by CI, so no published binary carries it.
- Where the resolver is going (2026-12-09): later it runs on a dedicated device, a hub that takes in the Kestrel, a wind meter or a phone app and streams to other units as a Kestrel does. A Kestrel set up as a weather station that streams its weather is one more source. Until that device exists the resolver lives on this unit, so it can be tested. Its settings, set-up and screens are therefore designed apart from the rest of the unit's, in the same style.
- The tiles (2026-12-09, boards 27.1 to 27.5): weather, rifles and the target card in a row left of the level, moved between by sideways swipes only; a rifle's import rows at the end of the list.
- The target card (2026-12-10): "stage card" becomes **target card**. A casual shooter uses one target, as on a Kestrel's front screen; a competition shooter sets how many. The count is the dope card's Card size, which gains a choice of 1, shared by both. The resolver reads the unit's settings and adds none of its own to them.
- No special cases (2026-12-10): one target is the same card with one row, the same words and the same target page (Range and Aimed; Aimed keeps its inclination, and A's direction is 0, the reference); Add target and Next hide as on any full card or last target; Send stays. The screens and the code have one path.
- The aim screen (2026-12-10) shows the direction from A and the inclination, both live and with equal weight, beside a dial of the direction. The owner likes the dial; ADR-026 (step 3a) had dropped clock dials from the boards. It is the only dial: the wind's direction reads as text everywhere ("from 3:00 at A").
- Words on screen carry no internals (2026-12-10): no "ref."; the aim screen says "Direction", not "Direction from A". A's direction reads 0°.
- On the Rifles tile, one colour per kind of thing (2026-12-10): a rifle is a grey row; the rifle in use is outlined in white with a tick, as the target card's current target; the ways to add one are orange actions, as Pull on the dope tile, each saying on itself where it reads from ("Read from Kestrel 5700", "Receive from Kestrel app"). The rifle in use thereby differs from a picked option in Settings lists (orange with a tick).
- Range (2026-12-10): 1 m a press, 10 m a step while held, as a Kestrel's keys do (feet once imperial units exist).
- After using the build (2026-12-10):
  - **Directions from north:** "despite the coordinate is relative to target A, the target A itself should be shown as the absolute coordinate, so does the rest of the target. Internally you can use gyro or whatever the mechanism, but to the user, it should show as the absolute angle." Every target, A included, shows its compass bearing, live on the aim screen; this replaces "A's direction reads 0°" above.
  - The aim screen's dial must not move with the length of the words beside it.
  - Range: "when the step becomes 10 m a step I want you to update UI too", so the button says the step it takes.
  - **Fetch gun data:** the two ways to add a rifle side by side in the list is not good; the list ends in one action, "Fetch gun data", which opens a page of the ways, redesigned to be easier to use. Mockup first. Board 27.4 redrawn so, approved by the owner on 2026-12-10 ("Yes, build it").
- A rifle from the Kestrel app is built here (2026-12-12): "given we plotted the path in the mockup, then it should be in the ADR that we are working on." Board 27.4 draws Receive from Kestrel app, so this ADR builds it (step 5) rather than leaving it to a later one. The direction of fire (7b) stays out: the approved boards do not draw it.
- First finding from using it without the manual (2026-12-09): "where do I get, and inspect my gun data". The owner's idea: rifles, the stage's targets and the weather each get their own tile, the rifles kept as a list in the way the dope card keeps targets, with importing at one end of the list.

## What we know (checked in the code, 2026-12-09)

- **The screens today** (ADR-023 steps 1 to 5; ADR-025 and ADR-026 changed the aim screen and the card):
  - the stage card, the tile left of the level (`ui/views/resolver_view.c`): the stage wind on top, a row per target, Add target, Send to the dope card and where the dope card stands; a target's page (holds, Range, Aimed, Next); the wind page (Wind, Gust, From, From the Kestrel, Done);
  - the set-up tile below it (`ui/views/resolver_setup_view.c`): the rifle in use and the list of rifles kept, Read the Kestrel's rifle, the Weather page (Kestrel or Hand, pressure given as station or altitude and sea level, density altitude), Delete this rifle and Clear the stage;
  - the aim screen (`ui/views/resolver_aim.c`): a swing from a target already set, or into the wind, with Set.
- **The boards drawn for them** are ADR-023's mockups (`ADR-023-ballistic_resolver/mockups`, boards 1 to 6), drawn before ADR-025 changed the aim screen; ADR-026's step 3 put the unit's defects right but did not redraw them.
- **The user manual's boards** (`docs/user_manual/tools`) leave the resolver out: published builds have none.
- **What a stage needs from the shooter,** in order: a rifle (read from the Kestrel), the weather (from the Kestrel or typed), the stage's wind, each target's range and its angle from A, then Send. ADR-023 left two parts unbuilt: a rifle from the Kestrel app (6b) and the direction of fire from the compass (7b), which ADR-025's calibration now makes possible.
- **What a rifle from the Kestrel carries** (read from the Kestrel emulator's 11 guns, 2026-12-10): a name of at most 12 characters (`6.5cm-140-24`, `TAC22-16`), muzzle velocity, zero range, sight height, twist and its hand, the bullet's weight, diameter and length, the drag model (G1 or G7 with a ballistic coefficient, or a custom curve with the bullet's maker and model, as `Hornady ELD Match`; 10 of the 11 guns had a custom curve, whose coefficient field means nothing), zero height and offset, elevation and windage scale factors, and the units the Kestrel shows. Board 27.1 draws the rifle's page from these.
- **The custom drag curve works end to end** (2026-12-10, turret unit `v1.4.1-176`, the emulator in HUD Connect): two custom-curve guns read from the Kestrel, each giving the Kestrel's own holds to 0.01 mil at 1530 m with wind: `6.5cm-140-24` (Hornady ELD Match) −22.74 / −3.11 / −5.00 mil, `223-55-FMJ` (Sierra FMJ, subsonic at that range) −51.33 / −6.56 / −10.60 mil, each read in about 15 s. The Custom Drag Factor is not in the gun record, so the unit always solves with 1; a rifle trued with it on the Kestrel would differ, and the rifle read's comparison is what shows it.
- **Card size is stored as the count itself** (10, 12 or 15, checked against that list on load), so a choice of 1 adds a value to the list and changes no stored layout.
- **A rifle read in Phone mode** from the emulator timed out twice on the gun record (`slot 2 not read: ESP_ERR_TIMEOUT`, after the unit's 10 s wait), where the emulator's radio bridge sends 0.3 to 1 s per 20-byte packet; in HUD mode it read in 14 to 16 s (ADR-023). A real Kestrel sends the record in about 3 s. A rifle read in Phone mode from a real Kestrel has not been seen.
- **What the Kestrel app does when it sends a gun** (recorded in the Kestrel library's notes, 2026-12-03, not yet seen against this unit): the owner sent one gun from the phone app to the emulated meter (2.28) through the radio bridge. After the authentication the app sent 0x84 [00], 0x86 [ff ff], then SetGun 0x88 [ff ff 01 00 00 00], three packets of the gun record (219, 219 and 28 bytes, each led by its index and ACKed), and End of data 0x12. The meter then held that one gun, its bullet's maker and model inside the record (no separate transfer). What the app needs to see before it lists a meter and offers to send it a gun (its advertising, the identity it reads) is not recorded.
- **A kept rifle has three spare bytes** (`rifle_slot_t.reserved`, written as zero): one of them can say where the rifle came from, 0 for the Kestrel 5700, so kept rifles keep their meaning and the stored layout does not change.
- **What confuses** is not yet written down: step 1 records it from the owner's walk through the screens.

## What we do

1. **The screens as they are, walked by the owner:** every resolver screen snapped on a unit with the resolver, in both rotations, set beside ADR-023's boards. The owner walks a stage from an empty unit to Send, and says where it confuses; each point is recorded in the owner's words, with the screen it is on.
2. **The boards, redrawn with the owner:** with the manual's tools (`docs/user_manual/tools`, the same parts, sizes and colours as the other boards) and published to the boards' canvas, in default settings. They answer step 1's points, and they draw the screens 7b will need (the direction of fire on the aim screen and target A's page, the declination on the Weather page) so the new layout has room for them, built later. The boards are kept in this ADR's folder, not in the manual, as published builds have no resolver. Iterated with the owner until approved.
3. **The firmware brought to the approved boards:** each screen built as drawn, measured against its board in both rotations; anything the boards cannot do on the unit is raised, not substituted. What changes:
   - **The tiles:** the level's column moves two to the right (timer, level and dope card in column 4, Settings in 5), so Weather, Rifles and the target card take columns 1 to 3 of the level's row, moved between by sideways swipes only. Column 0 keeps the unit's own screens (the update, the factory's and the compass's calibration). The set-up tile below the resolver goes. One layout for every build: a build without the resolver has the same columns, empty left of the level. The test tools (`rc_run.py`, `ui_snaps.py`) follow the new columns.
   - **Weather:** the Weather page becomes the tile, its title on top and no Back; its rows as they are.
   - **Rifles:** the rifles kept, the one in use outlined in white with a tick, each with its velocity and zero; then **Fetch gun data**, an orange action as the dope tile's Pull, which opens its page (board 27.4, redrawn after the owner's first use): each way to add a rifle an orange action, its name over what it needs as the unit is set up (the Kestrel 5700 "In HUD Connect", "With the phone app closed" in Phone mode, "Off in Settings, Kestrel"); while it reads, grey, "Reading..." over the step under way in orange; a read that ended well shows "Read and in use", the rifle's name, speed and zero, and Done, back to the list with the rifle outlined. A rifle's page: In use, or Use this rifle; its velocity, zero, sight height, twist and drag; its bullet's weight and diameter; where it came from; Delete this rifle. Each kept rifle's numbers are worked out once at start and on each read, kept in RAM; nothing stored changes. **Receive from Kestrel app** is drawn but not shown until 6b builds it (a button that cannot act is not shown).
   - **The target card:** what the holds are worked out with (the rifle in use, the weather and its source), the Wind, a row per target, Add target, where the dope card stands, Send, then Clear all (which asks first). Every holds block, on a row or a target's page, in two columns, each its caption over its value. Target A's direction reads 0°.
   - **The aim screen:** the dial of the direction, Direction and Inclination, live.
   - **Range:** 1 m a press, 10 m a step while held; while it steps 10 m the held button reads "+10 m" or "-10 m" (every value editor's held button says the step it takes).
   - **Directions from north** (the owner, after using the build): the stage keeps one more number, the frame's 0 as a magnetic bearing (`north_x10`), taken from the compass (the sensor's rotation vector, with the magnetometer) when the first target is set on a stage with none aimed; that Set starts the frame at 0, as before. The turns between targets still come from the gyroscope (ADR-025). Every direction shown is the frame turned by that north: a target's row, its page and the aim screen, where it is live (from the compass's own bearing before the heading is lined up). The dial has north at its top. A wind given before any target is aimed stays on the first target's line, as before. **Stored:** the stage struct grows by `north_x10`, in a new NVS namespace `STAGE3`; `STAGE2` is erased at the first start, as its frame had no north and its directions would read as if its 0 were north, so units start with an empty stage (only builds with the resolver have one). The bearing is magnetic: no declination, and the holds do not use it (the resolver's direction of fire, for Coriolis, is left as it was).
   - **Card size 1** in Settings › Stage, shared with the dope card. Card size is stored as the count, so nothing stored changes. It reaches every build, not only the resolver's: the hub says "1 target"; Pull reads the one target without asking how many; "Next target on a shot" is hidden and no longer keeps the shot detection running; a pull replaces only the card's shown targets, so targets kept hidden past a smaller size stay.
   - **Swipes:** while a page, the aim screen, an editor or a question is open on a resolver tile, the tile takes no sideways swipe, so an aim or an edit is not left by a slip of the finger.
   - **The test tools** read where the level is from the unit (`state` says `home=`), and fall back to the old columns for a unit on older firmware.

   **The independent review before building (2026-12-10)** found the boards broke the grid in three lists, used font sizes the unit does not have, drew grey a Clear that asks first, left the wind's aim buttons smaller than a target, drew the latitude unlike the code, and gave no interface for the numbers of rifles not in use. The boards were put right without changing what the owner approved: every list keeps one row height (the card's end is Add target, Send with where the dope card stands inside it, and Clear all, each a card row; the read is a row of the rifles list, as Settings' highlighted row); every text is at a size the unit has (Montserrat 18 to 48); Clear is red; "Use this rifle" is an action and "In use" a line of information; the wind's aim is −0:30 and +0:30, then Cancel and Set, each a full button; the wind page's Done is grey, as it only goes back; the rifle's name on the card is white, information under no title, as the dope tile has none; latitude comes from the Kestrel when the weather does.

   **What the boards do not draw,** the screens a user meets only now and then (built as the code has them today):

   | Where | When | What shows |
   |---|---|---|
   | Aim screen, a target | the sensor restarted since the stage's directions were set | Direction reads "Aim A first" (A: the reference's name, at 24 px to fit beside the dial), a line under it: "Directions count from A"; Set reads "Aim A" and opens A's aim, then comes back |
   | Aim screen, a target | no heading (the unit held too steep) | Direction "--", a line under it: "Hold the rifle level" |
   | Aim screen, a target | the compass has no recorded pass (Settings, Compass) | the bearing as the sensor gives it, a line under it: "Compass not calibrated" |
   | Aim screen, a target | the heading started afresh and this target was aimed before | Direction the compass's bearing, live; "Aim B as before, tap Set" |
   | Aim screen, a target | the target not yet aimed | no Clear |
   | Aim screen, the wind | set with -0:30 or +0:30 | a line: "at A, set by hand" |
   | Aim screen, the wind | no target aimed yet | a line: "Aim a target first, or -0:30 / +0:30" |
   | Target card, a target | out of the resolver's reach | its wind caption reads "Out of reach", its holds "-" |
   | Target card, first row | no rifle in use | "No rifle yet", "Swipe right for Rifles" (board 27.1) |
   | Fetch gun data, the Kestrel 5700 | the Kestrel busy with another job | the button grey, "The Kestrel is busy" under its name |
   | Fetch gun data, the Kestrel 5700 | the read failed | the button as before, why in place of what it needs (up to three lines) until the next tap |
   | Fetch gun data | Back during a read | the list; the read goes on, and "Read and in use" shows when it ends, also after leaving the tile and coming back |

   **The reference:** directions are kept from the first target aimed on the card, normally A. Every screen names that target ("from 3:00 at A", "Aim A first"), and it reads 0°; the boards show A, as a stage is entered from A.
4. **One test session on a unit with the resolver:** a stage walked from an empty unit to Send by the owner, the holds still agreeing with the Kestrel's (ADR-023's check), `ui_snaps.py` across every resolver screen in both rotations, `scenario state_change`.

5. **A rifle from the Kestrel app** (ADR-023's 6b, board 27.4):
   - Measured before building: what the app needs to see to list the unit and send it a gun, from the library's ESP32 Kestrel stand-in and the recorded session; anything only the owner's phone can show is asked of the owner in one session.
   - Fetch gun data shows **Receive from Kestrel app**, "Sent from the phone" under its name. Tapped, the unit offers itself to the app as a meter until a gun arrives or Back; it answers the authentication, the reads the app makes first, and SetGun. The gun is kept as one read from the Kestrel is, becomes the one in use, and the page ends on "Received and in use", the rifle and Done. While it waits, the Kestrel 5700's button waits greyed, as board 27.4 draws.
   - The rifle's page says where it came from (the Kestrel 5700 or the Kestrel app), kept in a spare byte of the kept rifle; nothing stored changes layout.
   - Tried first from the PC acting as the app (the library's client, its SetGun probe), then once with the owner's phone.
   - **What the app needs, found before building (2026-12-12):**
     - The app's scan (its `BleScanActivity`, version 1.4.3) lists a device that advertises one of four services (the Kestrel's `0329…`, the HUD's `4154…` and two others) with NK's manufacturer data (company `0x00ea`) whose first two bytes are a model code in the app's table (`application_settings.json`). It shows the device's own name, whatever it is. The HUD (code 448) has no profile management, so the app sends guns only to a meter: the unit gives code 10, the 5700AL, as its HUD advertising already does (`0a 00 ff ff ff ff`).
     - On connecting, the app asks the privacy status, authenticates, reads three settings records (`0x0084` kinds 3, 2, 0), the serial (`0x0006`), live solutions (`0x00a0`), stops streaming (`0x0092`), then every gun (`0x0087` from slot 0 until NACK `0x0b`, each followed by `0x00cf`), and polls the serial while it stays connected (`docs/decoded_session_trace.txt` in the library).
     - The app's bundled firmware list is from 2024; on 2026-12-03 it offered 1.60 to a 5700AL reporting 1.57.
   - **The design:**
     - While the waiting page is open the unit advertises as a meter: the `0329…` service and NK's data with code 10, its name in the scan response, from a fixed random address made from its own. A Kestrel paired with the unit as its HUD reconnects to the HUD's address within a second of seeing it (ICD H-1), so the meter's advertising must not use that address.
     - The Kestrel's GATT as the ICD lists it: Device Information (`Kestrel by NK`, model `5700AL`, the unit's number as the serial, `Rev 14`, firmware `1.60` so no update is offered), Battery (the unit's charge), the LiNK service, and the `0329…` service with its version (`0.09`).
     - The meter's side of the session: privacy status `00`; the authentication from the Kestrel's side (its challenge, the app's proof checked, the app's challenge answered), then every frame encrypted; the settings records as the meter sent them on 2026-10-31 (static configuration); the serial and name; live solutions NACK `0x0c` (no solution, as a meter with none answers); `0x0092` ACKed; the kept rifles as its guns, in the list's order (the record as kept, its slot set); `0x0094` the rifle in use; anything else NACK `0x03` (no such command) or `0x0a` (not available), the update's commands included.
     - EraseGuns (`0x0086`), which the app sent before its gun on 2026-12-03, is ACKed and changes nothing: the kept rifles stay. Each SetGun (`0x0088`) is taken whole, its checksum checked (NACK `0x06` if wrong), and kept as a rifle read from a Kestrel is: the same 430 bytes behind the same header, its record checksum worked out again. The last one received is in use.
     - The page follows the session: "Waiting for the phone...", "Connected", "Receiving"; a gun received opens "Received and in use", and Done ends the session; Stop ends it at any time. An app that leaves before sending is waited for again. Five minutes with no phone connected ends it, the button saying so.
     - The unit's name on the page and in the app is the board's, "ELITE - <unit number>".

## How the unit shows it works

- The owner walks a stage from an empty unit to Send without asking where something is.
- A gun sent from the owner's phone with the Kestrel app arrives on the unit, is in use, and its holds agree with the Kestrel's for the same gun to 0.1 mil.
- Every resolver screen matches its approved board, in both rotations, no text cut.
- [x] The holds on a 12-target stage agree with the Kestrel's to 0.1 mil, as in ADR-023. Passed 2026-12-10: equal to 0.01 mil for the G1 and the custom-curve gun, 82 to 1530 m (progress).
- [x] A build without the resolver: no resolver tiles and no left swipe on the level; the dope card at Card size 1 works (one target, Pull without asking, no shot setting). Passed 2026-12-10 (progress, step 4).

## Left out of the approved boards

- The screens 7b will need (the direction of fire, the declination), which step 2 meant to draw: the approved boards do not draw them. They are drawn with 7b.
- The bullet's maker and model on a rifle's page: the resolver's interface does not give them; the page shows the bullet's weight and diameter (the boards draw it so).
- Where a rifle came from: every kept rifle comes from a Kestrel 5700 today, so the page says so; 6b, which adds the app, keeps the source with the rifle.
- Range at 1 m a press: Off is one press below 25 m; holding steps 1 m for a second, then 10 m a step from wherever the value stands (not rounded to tens).

## Not in this ADR

- The computing part, and anything of how it works.
- The direction of fire built (7b): its screens are not drawn in the approved boards; its work is a later ADR.
- ADR-026's other open items (its progress, "Closed").
