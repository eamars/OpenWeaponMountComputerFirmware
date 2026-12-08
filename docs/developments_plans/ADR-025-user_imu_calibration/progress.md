# ADR-025 progress

## Set up (2026-12-07)

- **Approved** by the owner 2026-12-07, the accelerometer left to the factory unless step 1 shows the level's zero does not move. The owner added a risk: the beeper's own field.
- **The branch** `adr025_unit_calibration` starts from `main` after ADR-023 was merged (PR #27).
- **Step 0** (the owner's checks carried from ADR-023) waits for the owner and the turret. The parts of step 1 below need no hands, so they were run first.
- **The unit:** the turret unit (`owmc-8626470`), off the turret, lying flat (the screen's normal vertical), over Wi-Fi, on `v1.4.1-75-g9f4e3cd+resolver`: ADR-023's build plus `beep <on_ms> <off_ms> <count>`, which sounds the beeper as the UI does.

## Step 1: the beeper (2026-12-07)

`compass 70`, the unit still, uncalibrated; the beeper sounded three times: 5 s continuous at 15 s, the UI's pattern (100 ms on, 100 ms off, 20 times) at 30 s, 5 s continuous at 45 s. Each stretch's mean field (sensor axes; 1 s left out after each command), against the first 15 s. Log: `logs/rc/rc_adr023_compass_beeper1_20261207_120158.log` (not tracked).

| Stretch | x | y | z (the screen's normal) |
|---|---:|---:|---:|
| silent, 0 to 15 s | 0 | 0 | 0 |
| beeping, 5 s | +0.20 | +0.01 | −0.96 |
| silent | −0.12 | +0.10 | −0.14 |
| the UI's pattern, 4 s | +0.10 | +0.02 | −0.72 |
| silent | −0.18 | +0.11 | −0.30 |
| beeping, 5 s | +0.04 | −0.07 | −1.20 |
| silent | −0.24 | +0.21 | −0.31 |

µT; one sample's spread is about 0.8 µT, so a stretch's mean is good to about 0.1.

- **The beeper adds about 0.85 µT along the screen's normal while it sounds** (−0.82 and −0.89 against the silent stretches either side), about half that in the UI's on-and-off pattern. It is gone as soon as it stops. Its fixed field, if it has one, is in the 185.6 µT a calibration takes out.
- **What that does to a bearing:** on a level rifle the screen's normal lies along the bore, so the beeper's field is horizontal, against a horizontal Earth field of some 20 to 25 µT here: up to about 2 to 2.5 degrees while it sounds, most when firing east or west. Well inside the 20 degrees the holds need, but more than a degree's worth, the line set in the ADR.
- **So:** the routine beeps only between moves, not while the sensor is fitting; a bearing is not read while the beeper sounds.

## Step 1: the gyroscope after a compass run (2026-12-07)

The unit restarted by its update, then left still: `aim 60` (the game rotation vector's yaw), then the `compass 70` above (the magnetometer's calibration switched on, then off at its end), then `aim 60` again. Logs: `logs/rc/rc_adr025_gyro_before_20261207_120051.log`, `rc_adr025_gyro_after_20261207_120315.log` (not tracked).

| | Yaw drift | Whole span |
|---|---|---|
| before | +0.01 mil a minute | 0.01 mil |
| after | +0.00 mil a minute | 0.01 mil |

- **Switching the magnetometer's calibration on and off left the gyroscope as it was:** still at rest, no drift, against the 8 to 43 mil a minute ADR-019 saw after the gyroscope's own calibration was switched. One run; to repeat once on the rifle's routine.

## Step 1: the tools for the owner's session (2026-12-07)

- **`compass save`** writes the sensor's calibration data to its flash now (every sensor's, the accelerometer's included); **`compass autosave <0|1>`** switches the sensor's periodic saving. On `v1.4.1-77-g28aa6d8+resolver`, on the turret unit. Not run: a save writes whatever the sensor holds, and nothing on the unit is calibrated yet.
- `compass autosave 1` was sent once to check that the command answers (`@ok compass autosave=1`). Whether the sensor keeps that setting across a reset is not known, and its default is not known either; the unit was restarted after it.
- **Found in the code, to check in step 1:** the firmware resets the sensor by its reset pin at every boot (`_bno085_ctx_init`). The datasheet (3.4) says the sensor writes its calibration data from RAM to flash at any reset that is not a power-up. If a pin reset counts, every restart of the unit already saves what the sensor learnt, junk included, and only a power-off by the PMIC loses it. The `compass` runs of ADR-023 (the magnetometer learning, never settled) were each followed by a restart. To read: the magnetometer's status and field just after a restart, against just after a power-off.

## Step 2: the boards, drawn ahead of step 1 (2026-12-07)

- **Five boards** (now in [docs/user_manual](../../user_manual/README.md), boards 10 to 14), asked for by the owner in the format of ADR-023's, to serve later as the user manual. Also on a canvas (the same boards, for comments). Drawn before step 1's measurements, so every number that step 1 sets is marked open on the boards: the pass thresholds, the distances (the TruPulse's for now), when to ask to be redone, and how a failure keeps the old calibration.
- **Choices on the boards, for the owner:** a Compass row in Settings with its own page; the routine in portrait, as the factory routine; the moves named for the unit held upright (steering wheel, tip it over, a door), moving on by themselves with a beep between moves; saved when it passes, no Save button; "Field disturbed" shows no bearing rather than a wrong one.
- **Found while drawing:** keeping the old calibration on a failure depends on whether a pin reset saves the sensor's RAM (board 5), now the first thing step 1 reads.

## Step 2: the routine built ahead of step 1 (2026-12-07)

The owner asked for the whole routine built now, to be tried and measured tonight, rather than measured first by remote control alone. Every threshold is a placeholder until tonight's numbers set it (`CC_*` in `compass_calibration_view.c`).

- **Built:**
  - `services/compass`: the record of the last pass (namespace `compass`, new: no stored layout changes), the sensor's periodic saving switched off at every boot, the magnetometer's calibration on only during the routine, the field reported while the Compass page shows.
  - `ui/views/compass_calibration_view`: the routine on tile (0, 0), in rotation 0, as boards 2 to 4: the still step, the three moves counted by the game rotation vector (the twist about the unit's Z, X, Y; far at 150 degrees, back within 30), up to three rounds, Pass (Save DCD and the record), Field too strong, Did not settle, Cancel. One beep after each move; the field is not read for 300 ms from a beep. Logged under `CompassCalibration`: each move, five lines a second while turning, and each round's judgement.
  - `ui/settings/compass_page`: a Compass row in Settings after Level (LVGL's loop symbol until a compass icon is drawn), its page with Calibrate and the state (the record, the field now, the accuracy now).
- **Not as drawn:** no date (the unit has no clock): "Calibrated, 52 uT". "uT" for µT: the unit's fonts have no µ. No "asks to be redone" by itself and no bearing cell (ADR-023 step 7b); the Calibrate row says "Field off the recorded" when the field now is 15 uT from the record.
- **On the unit** (turret unit, off the turret, over Wi-Fi, `v1.4.1-80+resolver` with these changes): the Compass page read "Not calibrated, Field now 187 uT, Accuracy now: Low" (the 186 uT of ADR-023); Calibrate opened the routine in rotation 0; Start, the still step in 3.1 s, then "Upside down 1 of 3"; Cancel ended it with the gyroscope's calibration alone (`Dynamic calibration: 0x02`), back to Settings in rotation 2. `scenario state_change` PASS (largest DMA 77824). The moves, the pass and the failures need hands: tonight.

## Also on this branch (2026-12-07)

Two pieces of work that are not ADR-025's landed on its branch while it was open. The owner chose to keep them in ADR-025's PR rather than split them out:
- **The user manual's boards** (`docs/user_manual`): every screen drawn by scripts from the code, in the default settings, rendered on demand; the compass routine's boards (10 to 14) are among them.
- **`solve`** on the remote control: the resolver's time for one shot on a unit, for comparing builds of the resolver.
- **The remote control's mDNS crash fixed** and **`lastreset` carrying the backtrace** (2026-12-08, owner: fix it here; keep the backtrace): see the section on the crash below.
- **The level's angle box on black** (2026-12-08, owner: here, not a new ADR): see the section below.
- **The buttons, one look per meaning** (2026-12-08, owner: in this ADR): see the README's section of that name and the section below.

## The buttons, one look per meaning (2026-12-08; not this ADR's subject, done on this branch)

- **The theme** (`ui/core/ui_theme`): every colour the UI draws is a named colour there (`UI_COLOUR_ACTION`, `_CONFIRM`, `_DANGER`, `_NEUTRAL`, `_PRESSED`, and the text and drawing colours), with the sizes (`UI_ACTION_PX` 122, `UI_ROW_PX` 96, `UI_GAP_PX` 20). A button is made with `ui_button_create(parent, look)`: one shared style per look, one for pressed (dark grey, `GREY` darken 4) and one for selected (`LV_STATE_CHECKED`: the action's orange). `ui_button_set_working()` is Pull's state while a pull runs: grey, "Pulling..." in orange, a tap does nothing. They replace `value_editor_create_button()` and `value_editor_create_label()`. Outside the theme, only the level's own colour list names a palette colour.
- **One confirmation** (`ui/core/ui_confirm`): the question, then the red action and Cancel at 122 px; Cancel at the bottom in portrait, on the left in landscape. The aim screen's new question ("Clear the aim of target B?") and the resolver set-up's two use it; the dope card's and the settings' keep their own code with the same grid and question size (24 px).
- **Sizes applied:** Pull 122 (was 101); the value editor's Done 122 (was 152), its value row 84; the update's Install, Cancel and Restart 122 (were 96; Restart in landscape 122 high, was the whole column); the power menu's three buttons 122 with no title in portrait (were four rows of 95); the confirmations' buttons 122 (were a third of the screen each); both calibration routines' buttons 122 (were 96), their text and ring moved up as boards 09 and 11 to 13 draw them; the resolver's wind page Done 122 (was 156). Clear all is a 96 px red row at the top of a row's slot, so the list still stops on row edges (was a 210 px row, red darken 3).
- **Looks put right:** one red (the settings' resets were darken 3); the aim screen's Cancel words white (were orange on grey); the selected option in a settings list, the rifle in use and the resolver's current choice are the action's orange with a white tick (were orange main, or an orange border); the armed timer preset has a tick; the compass routine's failure says "Old calibration kept" as its caption.
- **On the unit** (turret unit over Wi-Fi, `v1.4.1-114+resolver`, updated over the air): `ui_snaps` compare against the build before: of 28 screens only the dope tile changed (Pull), besides live values. Snapped beyond it, in portrait and landscape: the value editor, the dope card's question, Clear all, the power menu, the aim screen and its new question (Cancel goes back with the aim kept). `scenario state_change` PASS, no restart, largest DMA at least 73728.
- **Not seen on the unit:** the pressed colour (a snap cannot catch a finger on the screen), the timer's tick (arming a preset changes the unit's state), the routines' screens past their first (they need the moves).
- **Found, not fixed:** with the dope list at its end, a rotation leaves it scrolled past its rows, blank until a swipe. The list's geometry is as before this change, so it was there before.
- **Two looks the guide did not have, made grey rows** (owner, 2026-12-08): an empty target's wind cell on the dope card was a darker panel and a tap on it did nothing; it is now grey as every cell, and a tap opens the target's elevation, which makes it. The resolver's Weather rows from the Kestrel had their words in a dimmer grey and a tap did nothing; they now read as every row (white label, orange value, "• Kestrel" after it), and a tap opens the Update choice (Kestrel or Hand). The resolver's chosen option also gets its tick. On the unit (`v1.4.1-114+resolver`): the Weather page and the tap snapped before and after; the dope card has no empty target, so its before and after is drawn with the boards' helpers.

## The level's angle box on black (2026-12-08; not this ADR's subject, done on this branch)

- **What was wrong:** the angle box was transparent, so its white digits stood on the level's colour: about 1.6:1 on amber, 2.1:1 on light green, 2.6:1 on light blue, and broken up by the Chevrons' stripes. The user manual's boards drew it on black; the unit did not.
- **Done:** the box is filled with pure black (`lv_color_black()`, fully opaque), behind its white border, so its pixels are off on the AMOLED (owner). The boards draw it the same, 80 px wide with 32 px digits, as the unit.
- **On the unit** (turret unit over Wi-Fi, `v1.4.1-111+resolver`, rotation 3): snaps on the Level, Block, Chevrons and Off backgrounds show the digits on black in each; every pixel inside the box reads 0, 0, 0.

## Step 0: the aim screen on the turret (2026-12-07)

The owner found the aim screen's reading did not change as the unit turned. On the turret unit, on the turret, over Wi-Fi:
- **The swing follows.** After At A, the turret's yaw stepped 5 degrees at a time, its own encoder read at each: 0, 4.8, 9.6 and 14.4 degrees one way read 0, 5 L, 10 L, 14 L; 9.6 degrees the other way read 9 R. Whether the turret's positive yaw is left as seen from behind the screen is the owner's check (right is right).
- **The inclination did not follow: fixed.** The aim screen took the level's pitch, which the level works out only while its own tile shows; off it the value stays where it was. The screen read 52 degrees down with the unit level (the level tile, a moment later: 0.4). It now works the inclination out from the newest game rotation vector, as the level does. On `v1.4.1-93+resolver` with the fix: "level", and "1 degree down" as the turret swayed, on the resolver's tile. Inclinations kept before the fix are whatever the level last showed: aim those targets again.
- **Which way is up and right is right,** with the unit turned 90 degrees on the cradle so the turret's pitch tilts the screen's normal, and the turret's own camera (by the owner's leave) to see which way the line of sight moves. The unit sits as on a rifle (owner): the screen faces the turret's rear, where the shooter would be, and the camera looks along the point of aim.
  - The turret's positive pitch tips the line of sight down (the camera's view rose when it was taken back). At 18.2 and 28.1 degrees the unit read 20 and 29 degrees down, the sensor's Z 19.6 and 29.3 degrees below level: **the size is right, and so is the sign.** The sensor's Z (the axis the code calls the screen's normal) points out of the unit's back, along the bore, not out of the screen: the inclination and a bearing taken from it are the bore's, as the code assumes.
  - The turret's positive yaw turns the line of sight left (the camera's view slid right). A clean swing from A: 9.6 degrees right read 10 R; positive yaw read L. **Right is right,** and stays so whichever way the screen faces, since a turn about the vertical turns every direction the same way.
  - The same swing held across 4.5 minutes and two pitch moves read 6 L for 9.5 degrees: the heading's slow runaway the quick swing from A was chosen for (ADR-023 step 2).
- **The drift over a PRS-like stage, A taken once** (the owner: a second capture for each target is not acceptable). The resolver's mount, the gyroscope's self-calibration on. A at 0, then about 60, 10, 45, 25, 60 degrees right and back, two rounds in 5.5 minutes; the turret stepped 5 degrees at a time (about 3 degrees a second; it drops steps sent while it moves, so its encoder is the reference); each aim held 8 s and read over its last 3 s; between aims the bore dipped 5 degrees and back. The unit's heading from A against the encoder: +6 at the first 60, +11 at 10, then −24, −59, −106, −114 back at A after 163 s, and −127 at the end. The gyroscope rotation vector agrees to a degree. During the still holds the heading slid 0.2 degrees a second before any turn, and at times 1.4 to 2.1 degrees a second, with the gyroscope reading a steady false rate of up to 0.034 rad/s: the gyroscope's zero went wrong while the turret moved and held. Log: `logs/rc/rc_adr025_drift_prs_20261207.log` (not tracked). **Verdict: on this rig, a heading from the gyroscope alone cannot carry one A across a stage.** Not separated yet: how much is the turret's own shaking (ADR-023 step 2 saw 2.5 degrees a minute off the cradle).
- **The same with the self-calibration off from boot** (owner: it should not run in normal use). A build that sets no dynamic calibration at boot (`v1.4.1-98+resolver`), put on the turret unit by OTA; nothing switched at run time. Still on the turret for 60 s: 0.24 degrees a minute (with it on, before any turn: 11). The same sweep, two rounds in 6 minutes:

  | Hold | 60 | 10 | 45 | 25 | 60 | A | A | 60 | 10 | 45 | 25 | 60 | A |
  |---|---|---|---|---|---|---|---|---|---|---|---|---|---|
  | Unit less encoder (degrees) | −0.3 | −0.3 | −0.5 | −0.6 | −0.8 | −0.6 | −0.6 | −1.2 | −1.1 | −1.0 | −1.0 | −1.3 | −0.9 |

  Inside the holds the heading moved 0.03 degrees a second at most, the gyroscope reading no false rate. Logs: `logs/rc/rc_adr025_still_caloff_20261207.log`, `rc_adr025_drift_prs_caloff_20261207.log` (not tracked). **Verdict: with the self-calibration off from boot, one A holds over a stage, within 1.3 degrees.** The boot now sets it off. Left for the routine: it switches the gyroscope's and magnetometer's calibration on, so it must end with the sensor started afresh (a switch back at run time left ADR-019's sensor drifting); and whether the saved zero goes stale with temperature over days.
- **Step 0 is done:** the swing from A follows a known turn to a degree, right is right, and up is up. The one bug found (the inclination) is fixed above.

## One tap a target (2026-12-07)

The owner: the second capture of A for each target goes, now that A's heading holds over a stage.
- **Built** (`resolver_aim.c`): Set on A takes A's heading as well as its inclination. Every other target is aimed and set with one tap, its angle the heading from A's; the wind's clock follows the rifle from A the same way. A's heading counts while A is aimed and the sensor has not restarted since (its reset count): a restart starts the heading afresh, and so does a new unit start. Without it, a target's screen says "Aim A first" with an Aim A button, and Set on A goes back to the target it came from.
- **On the turret unit** (`v1.4.1-99+resolver`): B's aim after the restart offered Aim A; A set; back on B, the readout followed from 0. B at 9.7 degrees by the encoder read and kept 10 R, C at 19.4 read 20 R, each with one tap; their wind on the card 1:40 and 1:20 against 2:00 at A. After `bnoreset`, D's aim offered Aim A again; the log showed the self-calibration set again as off (0x00) after the reset.
- **The build for tonight** (`v1.4.1-101+resolver`: self-calibration off from boot, one tap a target, the remote control's `ota`), on the turret unit: `scenario state_change` over Wi-Fi PASS, largest internal DMA block 77,824.

## The life cycle, built (2026-12-07, the owner away; on the turret unit over Wi-Fi)

Built on `v1.4.1-105+resolver`, put on the turret unit by OTA followed with `ota` alone.
- **The driver keeps the sensor's settings across its resets:** periodic saving off is now kept and sent again after every reset, as the self-calibration setting already was. After `bnoreset` the log showed both: "Dynamic calibration set again after a reset: 0x00", "periodic save set again after a reset: off".
- **The routine always ends with the sensor restarted:** self-calibration set off, the record saved on a pass, then the reset pin pulsed. A pass is refused when the sensor restarted during the routine (its reset count). Cancel at the still step on the turret: "Dynamic calibration: 0x00", "Routine ended, not saved", the reset pulsed, both settings sent again. The pass needs hands (tonight).
- **The still step cannot pass on the turret:** in this mount the turret's pitch motor rocks the whole unit by up to 1 degree while it holds (logged during the step), and the step's placeholder is 1 degree. On a table it should; tonight's numbers set the figure.
- **Switching the self-calibration on at run time did not disturb the sensor here** (still on the turret, 20 s each): 0.002 degrees a second off, 0.007 switched on with `aim cal 1`, 0.005 after a reset. So the routine's start is not ADR-019's case; its end restarts the sensor anyway.
- **Aiming A again moves the others** (owner): A set, B 9.5 R (encoder 9.5), the wind aimed 29 degrees right (1:00), then A aimed again 9.75 degrees left of where it was (encoder). B went to 17.5 R and C (19.7 R, set earlier) to 27.7 R; the aimed wind to 1:30. By the encoder they should have moved 9.75; the unit measured A's move as 8.0, its heading having slid 1.75 degrees over about 2 minutes of slow turret turns.
- **The field on the Compass page read 85 µT** on the turret in this mount (186 µT in ADR-023, the unit lying flat off the turret): the turret's own steel and motors. Tonight's calibration is done off the turret.
- `scenario state_change` over Wi-Fi: PASS, largest internal DMA block 77,824.

## The stage in one frame (2026-12-08; on the turret unit over Wi-Fi)

The owner: every target and the wind kept as bearings from one 0, so any target can be the reference. It replaces "aiming A again moves the others" above and settles A taken off the card.
- **Built:** `ballistics` keeps each target's bearing (the field and numbers as before: the angle from A was a bearing with A at 0) and the wind as one bearing in tenths of a degree (it was half hours at A), under NVS `STAGE2`; the old `STAGE` is erased at start. The reference for showing is the first target aimed on the card (`ballistics_reference`). `resolver_aim.c`: the heading lines up by the first target set since the sensor started (an aimed target keeps its bearing; with none aimed, it starts the frame at 0), and a target not aimed waits for one that is. The stage card shows turns and the wind from the reference, by its name.
- **On the turret unit** (`v1.4.1-106+resolver`, by OTA): the old stage gone at start (an empty card, the wind from 3:00). A set; B 10 degrees right read 10.1 against the encoder's 9.49 from A's 0.4, aimed again with the heading lined up, so only B changed. After a restart: C, not aimed, said "Aim A first" with an Aim A button; B said "Aim B as before" and its Set lined the heading up at 10.1; C's live readout counted from A.
- **A run that went wrong first, and why:** C, 9.32 degrees further by the encoder, read only 4.6 degrees past B, and two turns after it read none (0.01 and 0.03 degrees against 9.71 and 9.58), while the turret's pitch did move the unit and the still heading held (under 0.01 degrees a second, also straight after a restart). The yaw was not reaching the unit: turned by the owner's hand, the turret's encoder and the unit agreed (41.4 against 41.2 degrees), and the motor's steps did too afterwards (19.42 against 19.39 over four 5-degree steps, back within 0.3). Not a fault of the firmware; before any turret run, check that the unit's heading follows a step.
- **Proven again with the yaw reaching the unit:** A kept its 0.4; B set 9.0 degrees from A (encoder 9.14). The unit restarted; B lined the heading up; C set 18.4 degrees from A (encoder 18.63). Then A taken off the card: B became the reference ("ref."), C read 9 R from it, and the wind kept its real direction, from 3:00 at A to 2:42 at B and 2:22 on C's line; the stored bearings unchanged (B 9.4, C 18.8).
- `scenario state_change` over Wi-Fi: PASS, largest internal DMA block 77,824.

## The turret checks on the one-frame build (2026-12-08, the owner present)

Each run began by checking that the unit's heading follows a 5-degree step of the turret (4.97 encoder, 5.15 unit).
- **A sensor reset in the middle of a stage:** B set, C cleared, `bnoreset`. The driver set both settings again (self-calibration 0x00, periodic save off). C said "Aim B first" (A off the card); its button opened B, whose Set lined the heading up and went back to C, reading the live turn from B. C set 18.9 against 18.8 by the encoder. Pass.
- **The wind aimed:** 28.4 degrees right of B by the encoder read 1:00 at B; kept as the bearing 39 (B's 9.4 plus 30), shown on B's line as 1:00 and on C's (18.9) as 0:42. Pass. Seen on the wind page: "From, at B" wraps onto two lines, and the From the Kestrel cell's text is cut at the bottom (for the boards at the ADR's end).
- **A stage's walk:** four rounds of 60 degrees back and forth, about 480 degrees of turning in 7 minutes, the unit's heading against the encoder at every stop: within 0.6 degrees all the way. Pass. A first walk without the log ended 5.2 degrees off for both B and C; every error on the turret this night came in whole 5-degree steps (4.6, 9.7 for two steps, 5.2), as a motor step the encoder counts and the stage does not make (the owner: use coarser moves). The turret is not a reference for a single run; the unit's own heading is checked against a step first.

## A crash found and fixed: the remote control and mDNS (2026-12-08; not this ADR's code, fixed on this branch)

`lastreset` after `scenario state_change` said PANIC in `rc_net`, twice in seven runs; the scenario still passed, as the unit came back by itself. `lastreset` now carries the stored dump's backtrace (`bt=`), so a crash is read over Wi-Fi (owner: kept). Brought on by `idle 5` and a wake over Wi-Fi in a loop: the 13th crashed.
- **The backtrace:** `serve` (`rc_net.c:470`) → `mdns_service_remove` → `mdns_priv_service_lock` → `xQueueSemaphoreTake` asserts. On a wake, the Wi-Fi service frees mDNS and starts it again (`start_mdns_service`) while the remote control's task removes its service: the lock it takes was destroyed by `mdns_free`.
- **The broken invariant:** the Wi-Fi service owns mDNS's life, and the remote control changes mDNS from its own task (ADR-024: work runs on the task that owns it). Only with the Wi-Fi remote control on (off by default). `wifi drop` in a loop (20) did not bring it on: there the remote control stops listening seconds before mDNS restarts.
- **Fixed** (owner: here): the Wi-Fi service's task, which frees and starts mDNS, also adds and removes the one service announced on it; the remote control asks for it (`wifi_announce_service`) and no longer calls mDNS. The service is added again at every mDNS start. On the turret unit: `rc_run.py find` lists it with its version, before and after; 40 idle-and-wake cycles over Wi-Fi without a restart (one in 13 crashed before; 40 clean by chance, about 4 %); `scenario state_change` PASS with no restart after it, largest internal DMA block 77,824.
- **Scenarios now fail on a restart** (owner): two of the crashing runs had passed, the unit coming back by itself. Every scenario but `watchdog` ends with `lastreset` and fails when the uptime is shorter than the run: a clean `state_change` passed (uptime 999 s), a `reboot` inside a session was caught ("restarted during the run, 20 s ago of 27").

## Step 1: the hand tests (planned 2026-12-07; moved by the owner to the next session)

On the build in the handoff below: the self-calibration is off outside the routine, and the routine ends by restarting the sensor. Tests 6 to 8 read what that restart and a power-off leave.

The owner's hands, Claude on the remote control over Wi-Fi (the unit keeps its log when out of reach; read on return). Indoors first (1, 2, 11, 10), outdoors in daylight next (3, 4, 5), then 6 to 9. Each ends in a verdict.

1. **Level zero before** (indoors, the placement marker): `grav` cant, three placements. The reference for test 9.
2. **The moves are recognised** (indoors, the bare unit): the routine through its moves. Pass: each right move advances with one beep, a wrong one (a door for a steering wheel) does not; no beep during a move. The verdict on the field indoors does not count.
3. **The routine outdoors** (away from vehicles and steel, phone elsewhere): to its end. Record: the verdict, rounds, time, the field (expected near the Earth's here, about 55 to 60 uT). Pass: Pass within three rounds, the field within 20 to 80 uT and steady.
4. **Again, straight after:** a second pass, in one round, the field within a few uT of the first.
5. **Landmarks, bare unit** (outdoors, within Wi-Fi): the screen's normal at three landmarks with map bearings, `compass` read at each. Pass: each within 20 degrees after declination.
6. **A restart** (`reboot`): the Compass page's field and accuracy straight after. Pass: the field as at the pass, not 186 uT.
7. **Switched off and on** (the power menu, then the button): the same. Pass: the field as at the pass. This is whether Save DCD survives a power-off.
8. **A failure keeps the old one:** the routine started next to steel (a car) and cancelled after a few moves (Cancel restarts the sensor by its reset pin); the Compass page's field. Pass: the field as at test 3's pass. A field like the car's means the pin reset saved what the sensor learnt, and the routine must keep a copy of the old calibration and write it back after a failure (the life cycle, step 4) before the Fail screens' "old calibration is kept" is true.
9. **Level zero after:** as test 1. Pass: within 0.02 degrees of test 1.
10. **The gyroscope after:** unit still, `aim 60`. Pass: drift under 0.05 mil a minute.
11. **The beeper on the heading:** the unit on an edge, still, `compass 30` with `beep` in it. Record the heading's move while beeping.

The test on the rifle is dropped (owner, 2026-12-08): it goes to the ADR that shows bearings.

## Handoff (2026-12-08, end of the night; superseded by "Closed" below)

**Where it stands.** ADR-025 is Open on `adr025_unit_calibration`, pushed to `afe2089`; no PR yet (CI runs only on PRs and `main`). The turret unit runs the firmware of `fce73f5` (`v1.4.1-108+resolver`, put on by OTA); `afe2089` changed only the host's `rc_run.py`. The unit sits on the turret in the resolver's mount, Idle and Sleep set to Never, the Wi-Fi remote control on.

**Built and proven on the unit since the plan was approved:**
- No self-calibration outside the routine, set again by the driver after any reset of the sensor; periodic saving off the same way.
- The routine always ends with the sensor restarted; a pass is refused if the sensor restarted during it. The pass itself is not yet seen (test 3).
- One tap a target, the stage kept in one frame (the sections above): after a restart or a sensor reset any aimed target lines the heading up; A off the card moves the reference to the next aimed target; the wind is a bearing.
- Also on this branch: the remote control's `ota` status, `lastreset` with the crash's backtrace, the mDNS crash on a wake fixed, scenarios failing on a restart, the user manual's boards, `solve`.

**The owner's decisions on 2026-12-07 and 08** (in the README): the sensor learns only in the routine; two-step capture is not acceptable; the stage in one frame, north in mind; no test on the rifle in this ADR; showing bearings against north is the next ADR (with ADR-023 step 7b); the mDNS fix and the backtrace kept on this branch. An idea, not a plan: two units, one resolving from the environment's sensors, one on the rifle.

**Next, in order:**
1. **The hand tests** above (11 of them). Take the unit off the turret first: the routine's still step cannot pass on it (the pitch motor rocks the unit about 1 degree), and the turret's steel reads 85 µT on the Compass page.
2. **From their numbers:** the routine's thresholds (`CC_*` in `compass_calibration_view.c`, placeholders today); test 8 decides whether the routine must keep a copy of the old calibration and write it back after a failure.
3. **Then build:** the watch on the gyroscope's zero (about 0.02 degrees a second while the stability detector says still) and on the field's strength, shown on the Compass page and in the aim screen's hint.
4. **At the end of the ADR:** the boards and mockups brought up to date (the aim screen and the stage card changed; on the wind page "From, at B" wraps onto two lines and the From the Kestrel cell's text is cut), then the ADR closed (README, progress, the index) before its PR.

**Still open for the owner** (README, "Open for the owner"): the accelerometer in or out of the user's routine; the life cycle's recommendations (the factory runs the user's routine once; the gyroscope watch at about 0.02 degrees a second); where the routine is offered.

**On the rig:**
- Before any turret run, check that the unit's heading follows one 5-degree step: a step the encoder counts and the stage does not make happened several times on 2026-12-07/08, always a whole 5 degrees.
- Updates without a cable: `scripts/ota_host.py --force --importance 1`, then `reboot`, Install when `ota` says offered, stop the host when it says installed, then Restart (AGENTS.md). Keep a copy of each build's ELF to decode a `lastreset` backtrace.
- The stage on the unit holds the test targets (A off, B and C aimed, the wind aimed): clear it before a real stage.

## Closed (2026-12-08, the owner's direction)

The owner closed this ADR without its hand tests: one test session after the next ADR's work, rather than this ADR held open for it. It is built, not proven by hand:
- **Built and run on the turret unit:** the Compass page and the routine's screens, its start, still step and cancel; the sensor learning only in the routine; the routine always ending with the sensor restarted; the stage in one frame; one tap a target.
- **Not tested:** the routine's pass (no hand has turned the unit through its moves), so every `CC_*` threshold in `compass_calibration_view.c` is still a placeholder. Units get a build only from a release the owner publishes; none should carry this routine before the tests pass.

**Where the rest goes:**
- **ADR-026's last step:** step 1's eleven hand tests (above, "Step 1: the hand tests"), the `CC_*` thresholds set from their numbers, and test 8's answer (whether a failure must write the old calibration back). If test 9 finds the level's zero moved, the accelerometer question goes back to the owner.
- **ADR-026:** the boards brought up to date (the aim screen and the stage card changed; on the wind page "From, at B" wraps onto two lines and the From the Kestrel cell's text is cut).
- **A candidate for a later ADR, not approved:** the watch on the gyroscope's zero and on the field's strength, shown on the Compass page and the aim screen's hint.
- **Still open for the owner** (README): the accelerometer in or out of the routine; the life cycle's recommendations; where the routine is offered.
- **Next after ADR-026:** ADR-023's step 7b, the direction of fire, as its own ADR.
