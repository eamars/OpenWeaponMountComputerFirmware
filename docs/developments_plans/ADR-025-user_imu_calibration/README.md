# ADR-025: the motion sensor calibrated by the user, as a headset or a rangefinder's compass is

Status: **Built**, closed by the owner's direction on 2026-12-08 without its hand tests ([progress](progress.md), "Closed"). Built and run on the turret unit: the routine's screens, its start, still step and cancel; the life cycle (the sensor learns only in the routine, the routine always ends with the sensor restarted); the stage in one frame; one tap a target. Not tested: no hand has run the routine to a pass, so its thresholds are placeholders. Step 1's hand tests, the thresholds they set and whether a failure must write back the old calibration (test 8) are ADR-026's last step; the watches on the gyroscope's zero and the field's strength are a candidate for a later ADR. Approved by the owner 2026-12-07, with the accelerometer left to the factory unless step 1 shows the level's zero does not move.

## What we want

The BNO085 calibrated by the user, on the bare unit, the way a VR headset or a rangefinding binocular's compass is calibrated, so that:
- the compass gives a bearing good enough for the direction of fire (ADR-023 step 7b: within 20 degrees) on the bare unit;
- the gyroscope starts each day from a good zero rather than the stale one in the sensor's flash;
- what was learnt survives the unit being switched off;
- the level's zero, set at the factory, does not move.

## Owner's direction (2026-12-07)

- The frame calibration (ADR-011, "Sensor calibration") is done at the factory, by the owner.
- The motion sensor's own calibration, as the BNO085's maker recommends, is done by the user.
- On the bare unit, not on the rifle; like a VR headset or a laser rangefinding binocular. The owner's understanding: their procedures are much the same as the BNO085's.
- The compass is judged against the real world (bearings worked out from a map), never against the Kestrel.
- **No calibration on the rifle** (later the same day): turning a rifle about each axis is too inconvenient a step, and would help little against turning the bare unit by hand.
- **Interference the firmware causes is avoided, not compensated:** the firmware knows when it happens (the beeper), so no bearing is read and no calibration runs while it does. No correction of the field in the firmware.
- **The stage in one frame** (2026-12-07): every target and the wind are kept as bearings from one 0, north in mind though not measured, so any target can serve as the reference. The turns between targets come from the gyroscope, as long as it is better than the magnetometer for them.
- **No test on the rifle** (2026-12-08): ADR-023 and this ADR get the ballistic resolver sorted on the bare unit. An idea for later, not a plan: two units, one resolving the ballistics from the environment's sensors (the Kestrel among them), one on the rifle for the match, perhaps with the gyroscope and the field telling the targets apart.

## What we know

**What the unit does today** (the code; ADR-011):
- The level reads cant and pitch from gravity in the sensor's own frame, against the "up" direction the factory routine measured. Nothing is written into the BNO085.
- At every boot the dynamic calibration is set to the gyroscope only (`sensor_frame_init`). The accelerometer's is off because, on a placement marker, it moved the level's zero by 0.05 to 0.1 degrees per handling; with it off the zero held within 0.02 (ADR-011). The magnetometer's is off.
- Nothing saves the sensor's calibration data. The `compass` command (ADR-023 step 7a) turns the magnetometer's calibration on while it runs.

**What the BNO085's maker says** (datasheet 1000-3927 v1.17, section 3; SH-2 Reference Manual 1000-3625 v1.9, section 6.4):
- **Dynamic calibration** corrects the gyroscope's zero-rate offset, the accelerometer's zero-g offset, and the magnetometer's hard and soft iron. Which sensors calibrate does not persist across the sensor's resets.
- **The recommended steps** (figure 3-2): accelerometer, 4 to 6 orientations held about a second each; gyroscope, set down still for 2 to 3 seconds; magnetometer, turned about 180 degrees and back about each axis (roll, pitch and yaw), about 2 seconds each. "Without calibration the heading reported by BNO08X will be highly suspect."
- **The gyroscope's calibration can be fooled** by slow turns about the vertical; it is always corrected when the device is very still, as on a table. ADR-023 step 2 saw the heading run away by 17 to 20 degrees after slow turns on the turret.
- **The magnetometer's calibration makes jumps** while it adjusts to a changing field (section 3.1.6).
- **Each report carries an accuracy status,** 0 (unreliable) to 3 (high); the rotation vector also carries a heading accuracy estimate.
- **Saving:** the sensor keeps its calibration data (DCD) in RAM, updated every 5 seconds, and writes it to its flash only at a reset that is not a power-up, or on the Save DCD command. Periodic saving can be switched on or off; its default is not read yet. The unit is switched off by its PMIC, a power-up: what the sensor learnt since the last save is lost.
- **Clear DCD and Reset** wipes all of it, the accelerometer's included.

**How others do it** (read 2026-12-07):
- **A rangefinding binocular, the TruPulse 360i** (Laser Technology, "Compass User Calibration Procedure", rev 03, 2025):
  - Twelve positions, starting facing magnetic north (within 10 degrees), each held steady about a second while a button is pressed.
  - Done outdoors, never inside a building or near vehicles; the sheet lists distances to keep: 6 inches from keys, a phone or batteries, 18 inches from a handgun or a radio, 30 feet from vehicles and steel buildings.
  - It ends in Pass (saved) or a failure with its reason: the field too strong (move away), no convergence, or the positions wrong. A failure restores the previous calibration.
  - It "merely compensates for the magnetic changes of the unit itself."
  - It asks to be redone (a flashing icon) after large temperature changes, exposure to magnets, a changed battery voltage, the battery door opened, or a firmware update. The tilt sensor has a calibration of its own.
- **Other compasses** (Garmin's watches and handhelds, Leica's LS10, Haglöf's): calibrated at the factory, then by the user turning the device, whole turns or a figure of eight, away from metal, until the device says it is done; Garmin's also calibrate by themselves in use.
- **VR headsets:** the Oculus Rift's developers name the first step of using the magnetometer as taking out the hard and soft iron; their developers' forum describes doing it by turning the headset in every direction. Today's headsets correct yaw with cameras instead.
- **So:** the same three parts everywhere. The gyroscope zeroed while still, the magnetometer by turning the bare device in every direction away from metal, a clear pass or fail with the old calibration kept on failure. The fixed-position way (TruPulse) suits its own fitting; the BNO085 fits while moving, so the unit's routine follows the BNO085's moves.

**Measured** (ADR-023, the turret unit, 2026-12-07):
- Uncalibrated, at rest: the field reads 185.6 µT, about three times the Earth's, from something fixed near the sensor; both statuses 0, the accuracy estimate 180 degrees. If it is in the unit (a magnet in the buzzer, say), a bare-unit calibration is exactly what takes it out.
- The unit's screen, Bluetooth and Wi-Fi move the field by 0.4 µT at most, about a degree.
- The turret turning beside the unit did not move it; a slow drift of 0.9 µT in 4 minutes did.
- Not measured: whether the calibration takes the 185 µT out, how fast, whether it survives a power-off, and how far the rifle's steel then moves the bearing.

**How good it must be:** the direction of fire enters the holds only through Coriolis; 20 degrees of error is 0.06 mil at 1320 m (ADR-023). The level's zero must not move by more than the 0.02 degrees it holds today.

**The open risk: the rifle.** A bare-unit calibration takes out only the unit's own field. On the rifle the unit sits within centimetres of a steel barrel, scope and rail; the TruPulse's own sheet keeps 18 inches from a handgun. How far that moves the bearing is not known, and it may vary with the direction the rifle points. Not measured in this ADR (owner, 2026-12-08): it stays open for the ADR that puts a bearing on the stage card.

**The second risk: the unit's own beeper** (raised by the owner, 2026-12-07). Driven at 4 kHz, 50 % duty, by PWM (`buzzer.h`). Its magnet, if it has one, is fixed in the unit, so a calibration takes it out like any other fixed field. Its coil's current is not: while it sounds it may add a field that comes and goes, which no calibration removes. That matters twice: a beep during the routine (ADR-011's routine beeps on each capture) could spoil the fit, and a beep while a bearing is read (the timer, a shot) could move it. Characterised in step 1, before the routine is given beeps.

## What we propose

### Who calibrates what

| | At the factory (owner) | By the user, on the bare unit |
|---|---|---|
| The frame (up, the level's zero) | ADR-011's routine, as today | No |
| Gyroscope | | Yes: set down still |
| Magnetometer | | Yes: turned about each axis |
| Accelerometer | If step 1 shows it needs it: the faces held still, before the frame routine | Only if step 1 shows the level's zero does not move |

**The accelerometer is the one hard question.** The BNO085's recommendation includes it, and on the bare unit it is easy: six faces held still. But the level's zero is the frame calibration taken with the accelerometer's offsets as they were at the factory; a new offset moves the zero by as much (ADR-011 measured 0.05 to 0.1 degrees for its dynamic calibration). My recommendation: leave it out of the user's routine unless step 1 measures that the faces step leaves the zero within 0.02 degrees. The cost: an offset that drifts with age is not corrected by the user; the factory can do it.

### The routine (the user's)

On the bare unit, off the rifle. Offered where it matters, not at start-up: where a bearing is used (the direction of fire, ADR-023 step 7b) the state shows, "Compass not calibrated" with the way to the routine; and in Settings.

1. **Where:** "Outdoors, away from vehicles and steel. Phone and keys in another pocket."
2. **Set it down, still:** 3 seconds on a table or the ground (the gyroscope).
3. **Turn it:** in the hand, roll it over and back, tip it forward and back, turn around and back, about 2 seconds each (the magnetometer). The screen shows each move done, with a beep as ADR-011's routine has (unless step 1 finds the beeper moves the field), and the field and the sensor's status as they settle.
4. **Pass** when the magnetometer's status is 2 or more and the field's strength holds steady while turned (its spread within a few µT; the figure set from step 1). The calibration data is saved in the sensor (Save DCD), a record kept in our NVS (the field's strength and the count of passes; the unit has no clock), and the sensor is restarted (below).
5. **Fail** says why, in the TruPulse's terms: the field too strong (move away from metal), or it did not settle (again, more slowly). The old calibration comes back (below).

### The life cycle (owner, 2026-12-07: the sensor learns only in the routine)

**What is kept, and where:**

| | Where | Written | Lost |
|---|---|---|---|
| The calibration (gyroscope's zero, magnetometer's hard and soft iron, accelerometer's offset) | The sensor's own flash | Only by the routine's Save DCD; periodic saving is off | Never by the unit: no Clear DCD, ever (it would wipe the accelerometer's too) |
| The record of the last pass (field strength, passes) | NVS, namespace `compass` (new: no stored layout changes) | At a pass | Kept by a settings Reset: it describes what is in the sensor |
| Self-calibration: off for every sensor | Not kept by the sensor across its resets | At every start, and again after every reset of the sensor (the driver; measured 0x00 after `bnoreset`) | — |
| The heading lined up with the stage's frame | RAM, with the sensor's reset count | By the first target set since the sensor started | At any restart of the unit or the sensor: the next target set lines it up again |

**Through the unit's life:**
1. **Made (factory, owner):** the user's routine once, so a unit leaves calibrated; then ADR-011's frame routine. The accelerometer's offset is whatever the sensor holds; it never learns afterwards, so the level's zero stays where the frame routine found it.
2. **Every start** (power-up, restart, update): the sensor loads its saved calibration; the unit sets every self-calibration off and periodic saving off. Measured: with this, the heading held over a PRS-like stage within 1.3 degrees (with the gyroscope learning: 114 degrees off).
3. **In use:** nothing learns and nothing is saved. A steel barricade, a vehicle or the rifle cannot be learnt into the calibration, and a slow pan cannot fool the gyroscope's zero. The unit only watches, without learning:
   - **the gyroscope's zero:** while the sensor's stability detector (already running for low power) says the unit is still, the heading should not move; if it moves faster than about 0.02 degrees a second (6 degrees over a 5-minute stage; measured 0.004 on a fresh zero), the zero has gone stale;
   - **the field:** its strength well away from the one recorded at the pass (built: 15 µT; the figure from tonight).
   Either shows "Calibrate the compass" on the Compass page and in the aim screen's hint. Never a pop-up, never at start-up.
4. **The routine** (the dedicated phase): the gyroscope's and magnetometer's self-calibration on, the accelerometer's still off; the still step, the moves, the judgement. It always ends with **the sensor restarted** by its reset pin, so it comes up from a fresh start with self-calibration off: switching it off at run time left ADR-019's sensor drifting until a restart.
   - **Pass:** Save DCD first, then the record, then the restart.
   - **Fail or Cancel:** nothing saved; the restart brings back the calibration in the sensor's flash. This holds only if a restart by the reset pin does not save what the sensor learnt (the datasheet: it saves at any reset that is not a power-up). Tonight's test 8 says which. If it does save, the routine first reads the saved calibration out of the sensor's record store and keeps a copy, and writes it back after a failure, before the restart. The fail screens say "the old calibration is kept" only once one of the two is proven.
5. **Switched off:** nothing is lost: what is in use is what was saved.
6. **A firmware update** touches neither the sensor's flash nor the record.
7. **A reset of the sensor** (the rare BNO085 reset on the ESP32, or the routine's own restart): the driver keeps what the sensor must be told and tells it again after every reset, not the application: the self-calibration setting (built; measured 0x00 after `bnoreset`) and periodic saving off (not yet: the driver sets it once at start, and whether the sensor keeps it across a reset is not known). A reset during the routine fails the routine (the driver's reset count shows it): what the sensor learnt half-way may have been saved by the reset, so the old calibration is put back as for any failure.
8. **The remote control's test commands** that switch self-calibration at run time (`aim cal`, `compass <s>`) are for tests: the unit is restarted after them. `compass <s>` ends with self-calibration off, not with the gyroscope's on.

### The stage in one frame (one tap a target)

Every target's direction and the wind's are bearings from one 0 (owner, 2026-12-07). Until a compass gives north, the 0 is the first target aimed; a bearing from the compass later turns the whole frame by one number, and nothing measured between targets changes. The turns between targets come from the gyroscope, never from the compass target by target: a steel barricade beside one firing position would bend that target's bearing alone. Stored or shown against north or against A, the holds are the same; the frame only decides what is special, and nothing is.
- **One tap a target:** aim, tap Set. The bearing is the heading's turn from the frame's 0, once the heading is lined up with the frame.
- **Lining up:** the first target set since the sensor started lines the heading up. A target already aimed keeps its bearing and lines the heading up from it; with none aimed, the target set starts the frame at 0. A target not yet aimed waits for one that is: the aim screen names one ("Aim A first") and comes back after it.
- **After a restart of the unit or the sensor** (owner: no two-step capture): the heading starts over; any target already set, not only A, lines it up again with one tap ("Aim B as before"). The targets keep their bearings.
- **Aimed again in the same session:** only that target's bearing changes. The others keep their real directions, and so does the wind (owner: the other targets are never reset).
- **Taken off the card:** that target's aim goes with it, and nothing else. No target is the frame's anchor.
- **The reference, for showing:** the first target aimed on the card. The card shows each target's turn from it ("15° R", "ref.") and the wind's clock on its line ("from 3:00 at A"); a target not aimed is taken on its line. Taking A off makes the next aimed target the reference, with no number stored changing.
- **The wind** is one bearing, kept in tenths of a degree so a clock given on the reference's line comes back as given. Aimed into the wind, or set by hand in steps of 0:30 on the reference's line; from the Kestrel, its current target's wind is taken on the reference's line.
- **Stored:** the targets' angles keep their layout and their numbers (the angle from A was already a bearing with A at 0). The wind's field changed from half hours at A to the bearing in tenths, so the stage moved from NVS namespace `STAGE` to `STAGE2`; the old one is erased at the first start, and units start with an empty stage. Only builds with the resolver have a stage.
- **How the Kestrel does it** (its manual; the 5700X Elite's firmware 2.29 on the emulator, 2026-12-07): no reference target; each target's direction of fire is a compass bearing of its own, captured or typed for that target. A wind captured for all targets is read against A and then kept on each target against its own direction, so a target's wind turns with its direction. The unit's frame keeps the wind's real direction where the Kestrel does not.
- **Showing bearings** against north (the frame's 0 turned by the compass at a Set): the ADR after this one, with ADR-023 step 7b.

### The buttons, one look per meaning (owner, 2026-12-08: in this ADR; not its subject, done on its branch)

The user manual's board 00 (`docs/user_manual/tools/guide00.py`) sets one look per meaning, with its states and sizes; the owner approved it on the canvas. The firmware follows it:
- **One theme module** (`ui/core/ui_theme`): every colour the UI draws a button, row or text in is a named colour defined there once, and every button's look is one shared LVGL style per look and state, as a page's CSS classes. No view names a palette colour of its own.
- **The looks:** main action, orange (`ORANGE` darken 2); confirm a value, blue (`LIGHT_BLUE` darken 2); cannot be undone, red (`RED` darken 2, one red); neutral, grey (`GREY` darken 3). Pressed, any look: dark grey (`GREY` darken 4, was `GREY` main). Selected: the main action's orange. Working (a pull under way): grey, its words in orange. Red words on grey and greyed-out buttons are never drawn (owner: red already means cannot be undone, and red on grey hardly shows on the AMOLED).
- **Sizes by job:** an action 122 px high; a row, and what starts something that cannot be undone, 96 px in portrait. Pull, the value editor's Done, the update's and the power menu's buttons, the calibration routines' buttons and every confirmation take 122; Clear all becomes a 96 px red row. Every confirmation has one layout (`ui/core/ui_confirm` for the new ones).
- **The aim screen's Clear asks first,** as every other clear does.
- **Not changed:** the level's colours (the user's settings), and the three disabled tiles.

### Not in this ADR

- The direction of fire on the stage card (ADR-023 step 7b), its own ADR after this one.
- The mount's own misalignment (the screen's normal against the bore): a few degrees of yaw is well inside the 20 degrees; a few degrees of pitch changes a hold at 5 degrees uphill by about 0.04 mil at 1000 m.
- The sensor's turntable self-calibration (SH-2 6.4.10): made for a device turned on a turntable.
- Correcting the field in the firmware, for the beeper or anything else, or a heading of our own beside the sensor's (owner: the interference is avoided instead).
- Calibration with the unit on the rifle (owner).
- Measuring the bearing on the rifle (owner, 2026-12-08): for the ADR that shows bearings. If the rifle's steel then moves it more than 20 degrees, the choice left is a correction by direction, as a ship's compass has a deviation card, or the direction of fire typed by hand.

## The steps, each proven on a unit before the next

0. **The owner's checks carried from ADR-023:** step 4 on a unit (each swing from A against a known turn, and right is right); which way is up for the shot's angle. A check that fails is a bug, fixed as such. (Or ADR-023 is reopened for them, as the owner prefers.)
1. **Measure, before building any screen** (remote control only: `compass`, plus commands to save the calibration data and read the periodic-save setting):
   - **The bare unit, by hand, outdoors:** turned as the routine would. Whether the status reaches 2 or 3, how long it takes, whether the field comes down to the Earth's at the site (the model value for the place) and holds steady all the way round, and the bearing to a few landmarks worked out from a map.
   - **The beeper:** the field with the beeper silent and sounding, still (measured: about 0.85 µT, see progress), so the routine beeps only between moves and a bearing is not read while it sounds. Still to measure: how far the sensor's own heading moves during a beep, with the unit on an edge so it has one.
   - **Switched off and on:** whether the calibration comes back, with and without Save DCD.
   - **The gyroscope left as it was:** switching the magnetometer's calibration on and off (as `compass` does) must not leave the still heading drifting, as switching the gyroscope's once did (ADR-019: 8 to 43 mil a minute against 0.02 before).
   - **The level's zero:** the same placement before and after the routine and a save, within 0.02 degrees; and the same with an accelerometer faces step, to decide whether the user may do that too.
2. **The routine** (its screens drawn as a board first, for the owner): the page, the moves, the beeps, the save and the record; the state where a bearing is shown; asking to be redone. The boards, at the screen's real size, are boards 10 to 14 of the user manual's boards, drawn by the scripts in [docs/user_manual](../../user_manual/README.md) (rendered on demand, not kept):
   1. `10_compass_where_and_when`: the Settings row, the Compass page, the bearing's three states.
   2. `11_compass_start_and_still`: before you start, and holding it still.
   3. `12_compass_the_moves`: the three moves.
   4. `13_compass_pass_or_fail`: pass, or why not, and the whole routine.
   5. `14_compass_under_the_screens`: what the sensor is told and kept, and what step 1 must settle.
3. **If step 1 says so:** the accelerometer's faces step (the factory's routine, or the user's).

## How the unit shows it works

- After the routine on the bare unit, every landmark's bearing within 20 degrees of the map's. How much closer is recorded, not a gate.
- The field's strength after calibration near the Earth's at the site and steady all the way round.
- The calibration still there after the unit is switched off and on.
- The level's zero unchanged by the routine, within 0.02 degrees.
- `scenario state_change` passes; snaps of the routine in both rotations.
- The buttons: every screen's snap in both rotations (`ui_snaps.py capture`) against the capture before, each difference one the button guide asks for; no palette colour left outside the theme module (one search).

## Open for the owner

- The accelerometer: out of the user's routine unless step 1 shows the level's zero holds (my recommendation), or in it as the BNO085 recommends.
- The life cycle above, to approve before it is built. My recommendations in it: the factory runs the user's routine once before the frame routine; the watch on the gyroscope's zero at about 0.02 degrees a second, shown on the Compass page and the aim screen; the routine always ending with the sensor restarted.
- Where the routine is offered: where a bearing is shown, and in Settings.
- The numbers step 1's measurements set (the boards draw the design with examples for them; 2026-12-08, owner: the boards describe the design, the questions are kept here):
  - how far the field must be from the recorded one to count as off (the unit uses 15 µT), how long "for a moment" is, and how the unit tells a place from a change in itself (a candidate: the field still off after a power-off and on, somewhere else);
  - whether the sensor's own accuracy falls when the field is disturbed, with its calibration switched off in use;
  - how far to keep from vehicles and steel, the rifle and a radio, a phone and keys (the boards draw the TruPulse 360i's rule rounded: 10 m, half a metre, another pocket);
  - how many rounds of moves a good place needs (the boards draw three at most), and whether a fast move fits as well as a slow one;
  - the field's spread allowed for a pass, and whether a strength within 25 to 65 µT is a fair test or the place's own value (a model of the Earth's field for the site) is needed;
  - how much the beeper moves the field (0.85 µT measured on one unit, a bearing moved 2 to 2.5 degrees), which is why the routine beeps only between moves.
