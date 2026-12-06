# ADR-023: a ballistic resolver, a whole stage worked out on the unit

Status: **Built**, closed by the owner's direction 2026-12-07 with the owner's checks below still to run. Moved out: step 6b (receiving a rifle from the Kestrel app, which needs the owner's phone in the loop) to a later ADR, and step 7b (the direction of fire on the stage card) to follow the unit calibration ADR (ADR-025), because the compass cannot be proven before the magnetometer is calibrated on the rifle. Step 7a, the `compass` command, is built and was measured at rest.

**The owner's checks carried to ADR-025** (its first step, so they are run before its own work): step 4 on a unit (each swing from A against a known turn, and right is right); which way is up for the shot's angle. A check that fails is a bug, fixed as such.

Approved by the owner 2026-12-06; step 7, the direction of fire from the unit's own compass, added by the owner 2026-12-07. Step 1 built: the build with and without the resolver, the Kestrel's rifle read with the holds matching the Kestrel's on the emulated Kestrel, the resolver tile for one target and its set-up tile with the weather by hand. Step 2 measured: the heading followed the turret out to 30 degrees, then ran away at about 20 degrees a minute after the turn back, so aiming (step 4) was reopened; the owner chose a quick swing from A for each target, and on the turret every swing came within 1.5 degrees of the turret's while the heading ran away by 17. Steps 3a, 3b, 5 and 6a run on a unit with the emulated Kestrel (2026-12-07): the unit's solve equals the Kestrel's, and the stage card equals it given the same inputs; firing at 58° rather than north costs up to 0.14 mil at 1320 m, more than this ADR's 0.1 past about 1000 m. Step 7a: the `compass` command; at rest the uncalibrated field read 185.6 µT and both statuses 0, and the turret turning beside the unit did not move it. Progress in [progress.md](progress.md).

## What we want

The holds for a whole stage worked out on the unit itself, from a rifle profile, the weather, and each target's range and direction, so the unit needs no Kestrel to have a dope card. The answer goes where the dope card goes today: onto the level, through the Dope foreground.

## Owner's direction (2026-12-06)

- A tile left of the level, with its own set-up tile below it (as the dope tile sits below the level). Self-contained.
- The rifle profile comes from the user, for now through the Kestrel app: the unit shows itself to the phone as a Kestrel and receives the gun.
- Range and wind speed are entered by hand. The direction to the target and the wind's direction come from the motion sensor. The weather is entered, or read from the Kestrel.
- A whole stage is stored, 10 to 15 targets, organised as the Kestrel's Target Card.
- The wind is given once, at the first target; each target's own wind direction is worked out, never entered.
- The resolver is a source that is sent to the dope card, as a Kestrel pull is.
- The resolver's computing part is the owner's own and is not published. A build includes it only where it is present; GitHub Actions builds without it.
- The weather is global: one set for the whole unit, used by every rifle and stage, and it can be overridden as the Kestrel's Environment page allows. It must be usable with no Kestrel, as phone apps are.
- **Each target's direction is a quick swing from A** (2026-12-06, after step 2 measured the heading running away): the shooter aims at A, then swings to the target, and the angle is taken within a few seconds. One more aim at A for each target is the price of not trusting the heading over a stage.
- **The direction of fire comes from the unit's own compass** (2026-12-07). The BNO085 has a magnetometer; "the unit has no compass" was wrong. The Kestrel is not the yardstick: if its direction of fire is wrong, its solution is wrong in the real world too. In the owner's use the Kestrel captures a direction to about 30 degrees, and its heading is slow to follow; a more accurate and quicker measurement from the unit's own sensor is one reason for this resolver. The unit's direction is checked against the real world, not against the Kestrel.

The mockups, at the screen's real size (one screen pixel is one image pixel), in [mockups/](mockups/); each image has its page beside it (`.html`):

1. [The resolver tile](mockups/1_resolver_tile.png): where it sits, one target in both rotations, its states.
2. [The set-up tile and receiving a rifle](mockups/2_setup_and_receive.png).
3. [Entering range, wind and the wind's direction](mockups/3_inputs.png).
4. [The stage card](mockups/4_stage_card.png): it replaces board 1's single-target tile, and board 1's screen becomes one target's page.
5. [The weather page](mockups/5_weather.png): Kestrel and Hand, the two ways to give pressure.
6. [Send, the Kestrel's wind, clearing and set-up](mockups/6_send_clear_setup.png): the end of the stage card, the stage wind from the Kestrel, Clear the stage, and the set-up tile's list (it replaces board 2's).

The same boards are on the owner's canvas: <https://claude.ai/artifact/EzgzfrTKbyPmkjenLNCcH8>.

## What we know

**The Kestrel's Target Card** (seen on the Kestrel emulator, 2026-12-06):
- 10 targets, A to J or 1 to 10, each with an Active switch.
- Each target has its own range, direction of fire, inclination, target speed, wind direction and two wind speeds (WS1 and WS2). Changing target A's wind changed only A's holds.
- The rifle and the weather are shared by all targets.
- The card is a table of targets, four to a screen: the elevation always shown, and a third column picked with Left and Right (Wind1, Wind2, Lead, Range and others).

**What the Kestrel gives over Bluetooth** (the Kestrel's interface document, `kestrel_5700_connect_library` `docs/ICD.md`, revision 1.23; all verified on the owner's Kestrel unless said):
- **The weather:** temperature, station pressure, humidity, latitude and density altitude, in one read (`0x0090`). It works on the HUD link the unit already runs for Stream and Pull (ICD H-10).
- **The current target's wind:** WS1, WS2 and the wind's direction (relative to that target's direction of fire), with its range, direction of fire and inclination, in the live solution Stream already reads (`0x00a1`).
- **The selected gun:** its whole record (`0x0087`), also on the HUD link. Reading a gun selects it on the Kestrel, so only the selected slot (`0x0094`) is read, which should change nothing (to be checked).
- **Not on the HUD link:** the Kestrel's live wind meter reading, which arrives only on the phone-mode sensor stream (not verified in revision 1.23).
- **Receiving a gun as a Kestrel would:** the app sends a gun with SetGun (`0x0088`). The record's layout and checksum are known, and adding a gun at slot 0 was verified on an emulated Kestrel. What the app needs to see from a "Kestrel" before it offers to send is not known.
- The Kestrel holds one link at a time: the HUD link or a rangefinder (ADR-020).

**The Kestrel's Environment page** (seen on the emulator, 2026-12-06):
- Rows: Update, Latitude, Temperature, Station pressure, Humidity and Density altitude. One set for the whole Kestrel, shared by every gun and target.
- **Update: Live** feeds the solver from the Kestrel's own sensors. Edits are refused. Its manual: Live updates the solver every second; Lock captures the current inputs and makes them editable.
- **Update: Lock** keeps the values and lets each one be changed. Raising the temperature by 1 °C raised the density altitude from 400 to 437 m.
- **Density altitude is shown, never entered.** It is worked out from the others, in Live and in Lock.

**How phone ballistic apps get the weather with no meter** (their manuals and users' reports, 2026-12-06):
- **Four sources, the same in every app:**
  - typed by hand, always possible;
  - the phone's own barometer and GPS (Strelok Pro: altitude, pressure and latitude; AB Quantum: "get value from phone");
  - an internet weather report for the phone's location (Strelok Pro: a forecast; AB Mobile and Shooter: the nearest weather station, often an airport and sometimes far away);
  - a Bluetooth meter (Kestrel, WeatherFlow).
- **How a value is overridden:**
  - AB Quantum gives each value its own source: by hand, internet, a device or the phone.
  - Strelok Pro keeps a typed value: a weather fetch no longer replaces it.
  - The Kestrel switches the whole set between Live and Lock.
- **Pressure is the classic mistake.** The weather report and airports give sea-level ("barometric") pressure; the solver needs station pressure, the air where you stand. AB Mobile asks with one switch, "Pressure is absolute": station pressure alone, or altitude with sea-level pressure. Its guide calls the mix-up a common error that applies the wrong air density.
- **Density altitude as an input:** AB Mobile and Ballistic AE take it in place of altitude, pressure and humidity. The Kestrel only shows it.
- Humidity matters little: AB Mobile's guide says enter 50 % when it is unknown.
- **What the unit has:** no barometer, no GPS, no thermometer for the air, and no link to the phone's apps. Without a Kestrel, the numbers come from the shooter, read off the phone (a barometer app gives station pressure; a weather report gives sea-level pressure).

**The motion sensor's heading** (ADR-019, measured):
- The level runs the game rotation vector, which leaves the magnetometer out: its headings are relative, and they drift.
- On a quiet desk the heading holds. Once the unit is handled it wanders 10 to 40 mil a minute (0.6 to 2.3 degrees). A slow turn on a steady mount once fooled the gyro's self-calibration and the heading ran away by more than 2000 mil.
- So an angle between two targets aimed a few seconds apart is good to a degree or so, and one aimed minutes apart is not known until measured.
- **How much that matters:** the wind's direction is given in clock steps of 0:30, 15 degrees. A heading off by 3 degrees moves a target's crosswind by at most about 5% of the full wind (sin 3°), well inside the error of judging the wind's speed. A few degrees of drift over a stage changes nothing a shooter would see; a runaway like the one above would.

**The motion sensor's compass** (checked in the code and the record, 2026-12-07; not yet measured on a unit):
- **The BNO085 has a magnetometer** in its package. The rotation vector report fuses it with the gyroscope and the accelerometer into a heading from magnetic north; the driver already has `bno085_enable_rotation_vector_report()`, used today only by the disabled point-of-aim tile.
- **Its calibration is off today:** `sensor_frame_init()` runs only the gyroscope's dynamic calibration. The magnetometer's (`SH2_CAL_MAG`) is a separate switch; the accelerometer's stays off, so the level's zero is untouched (ADR-011).
- **Its accuracy on paper:** 2.0 degrees still, 3.5 moving (a vendor's listing for the BNO086, its sibling; the BNO085's own datasheet not read). The sensor reports its own accuracy with each reading, 0 to 3.
- **ADR-019 turned it down only for the aiming mark,** where 2 degrees is 35 mil. A direction of fire needs far less.
- **On a rifle** the barrel, the scope and the rail move with the sensor, so calibration can take them out; it has to be done on the rifle. A steel barricade or a vehicle nearby cannot be calibrated out. Neither is measured.
- **Magnetic north is not true north.** The declination in New Zealand is about 19 to 25 degrees east.

**How much the direction of fire matters** (measured on the Kestrel's solve, progress, 2026-12-07): it enters only through Coriolis, which moves the elevation hold. At latitude 40, firing at 58° rather than north moved the hold by up to 0.14 mil at 1320 m, about 0.165 mil firing east or west. A direction off by e degrees moves the hold by at most about 0.165 × e in radians: 0.015 mil for 5 degrees, 0.06 for 20, 0.1 for about 35. So a direction good to 20 degrees keeps it well inside this ADR's 0.1 mil.

**The dope card today** (ADR-007, ADR-018): 10, 12 or 15 targets (Settings, Dope), named A, B, C or 1, 2, 3, each with elevation, wind, gust and range; filled by hand or by a Pull; the Dope foreground shows it on the level.

## What we propose

Each point names the board that draws it.

**The tiles** (board 1):
- The stage card is the tile left of the level. Its set-up tile is below it.
- The level gains a left swipe, which every foreground keeps.

**The stage card** (board 4, and board 6 for its end):
- **The top row is the stage's one wind:** speed, gust, and its clock direction at target A.
  - Tapping it opens Wind, Gust, From, From the Kestrel and Done.
  - **From the Kestrel** reads the Kestrel's current target once. Its two wind speeds become Wind and Gust, and its wind direction becomes the clock at A. All three can still be changed by hand.
- **Then one row per target:** the whole row is one tap target, showing:
  - its letter, range and angle from A;
  - its elevation;
  - its wind and gust holds, written as the dope card writes them.
  - The current target, the one the level steps through, has a white outline.
- **Size and names:** the stage uses the dope card's own (Settings, Dope), so Send maps target to target.
- **A target's page** (board 4) is board 1's layout for one target: Back (with the letter), the holds, Range, Aimed and Next.
  - Next goes to the next target, so a stage is entered A, B, C… without going back.
  - Range uses the number editor: 10 m a press, 50 m a repeat after a second of holding, 25 to 1500 m.
  - Below 25 m the range reads Off, which takes the target off the card.
- **At the end of the list:**
  - **Add target:** opens the next letter's page.
  - **Send to the dope card,** orange, the card's one primary action, as the dope tile's Pull. It writes every target's elevation, wind, gust and range into the dope card, marked as from the resolver, as a Pull marks targets from the Kestrel. It clears the card's other targets.
  - The line under Send says where the dope card stands: "not sent yet", "Sent 3 min ago", or "Changed since sent" (the unit has no clock, so the time is an age). It turns to "Changed since sent" after any change to a target, the stage wind, the weather or the rifle, so an old dope card is never taken for the current one.
- **Clear the stage** (in set-up) asks on a full screen, the destructive button in red, as clearing the dope card does. It clears the targets, their aims and the stage wind. The dope card keeps what was last sent.

**Directions, worked out from target A** (boards 3 and 4):
- **Aiming a target is a swing from A** (the aim screen): aim at A and tap, swing to the target and tap Set. The angle kept is how far the unit turned between the two taps, so the heading only has to hold for the swing, a few seconds. With it the target keeps its inclination. Clear and Cancel as before. A is 0.
- **Each target's wind clock** is the stage's clock at A minus its angle from A. A target never aimed takes A's line.
- **The wind's direction at A** is either aimed (the same swing: from A into the wind) or set by hand in steps of 0:30. Board 3's screen: the value follows the rifle until ±0:30 is touched.
- **Angles are stored as plain numbers,** so a stored stage outlasts an idle or a restart.
- **Wind speed** uses the number editor: 0.5 m/s a press, 0 to 20 m/s. A gust of 0 means no second hold.

**The direction of fire, from the unit's compass** (step 7; its screens drawn as a board before it is built):
- **A's direction is read when A is aimed:** the compass heading over the steady second before the tap on A, corrected by the declination. Every other target's direction is A's plus its angle from A, which the swing measures to within 1.5 degrees.
- **The compass runs only while the aim screen is open,** with the magnetometer's calibration on, so the unit's power and the level are as before. The aim screen shows the direction and the sensor's own accuracy, so a reading it does not trust is seen.
- **Each target checks itself:** when a target is aimed, its own compass heading is compared with A's direction plus its angle. A gap of more than about 10 degrees (set from step 7's measurements) marks the target, as when something magnetic is near.
- **By hand:** target A's page has the direction, from the compass or typed, and a typed one stays until it is aimed again.
- **Declination** is a row on the Weather page (±1°, E or W), typed once for a place.
- **Stored formats:** the stage keeps A's direction and where it came from, and the weather keeps the declination; both are appended to their structs and read with `load_config_grown`, so a unit keeps its stage and weather.
- Until A is aimed or a direction typed, the stage fires north, as now.

**The set-up tile** (board 6's list, which replaces board 2's), top to bottom:
- **Rifle:** the rifle in use; opens the list of those received.
- **Receive from the Kestrel app.**
- **Read the Kestrel's rifle.**
- **Weather:** its summary and mode, e.g. "18 °C · 1009 hPa · Hand" or "· Kestrel, 2 min"; opens the Weather page.
- **This rifle:** its numbers as received, for information.
- **Delete this rifle** and **Clear the stage:** red, last, each asking first, each shown only while it has something to act on.
- **Units:** mil, metres, m/s, °C and hPa, as the rest of the unit.

**Rifles** (board 2):
- **Kept on the unit:** received rifles survive a restart. A received rifle becomes the one in use; one with the same name replaces the old one.
- **Its numbers are shown as received,** so a wrong one is seen.
- **Receive from the Kestrel app:** the unit shows itself to the phone as a Kestrel only while its receive screen is open. The screen reads, in turn:
  - the name to pick in the app;
  - "Waiting for the phone", then "Connected", then "Receiving <rifle>";
  - Done, with the rifle's numbers.
  - If the phone leaves early it says "Nothing received", and Stop becomes Try again.
- **Read the Kestrel's rifle:** reads the gun selected on the Kestrel over the HUD link, and ends on the same Done screen.

**The weather: one set for the whole unit, as the Kestrel's Environment page** (board 5):
- **Every rifle and every stage uses it;** changing either keeps it.
- **Update: Kestrel or Hand,** the Kestrel's Live and Lock.
  - **Kestrel:** the values come from the Kestrel whenever the unit reads it: a Pull, Stream, or Read now (shown in this mode only, with the age of the last read). They are greyed with their age, and a tap does nothing, as the Kestrel refuses edits in Live.
  - **Hand:** switching to it keeps the values shown and makes each editable, as Lock does. A typed value stays until it is typed again; a Pull or Stream no longer changes it.
  - **Back to Kestrel:** the Kestrel's values arrive at the next read. Until then the old ones stay, greyed with their age.
- **Rows:** Temperature (±1 °C), Pressure, Humidity (±5 %, 50 % when unknown) and Latitude (±0.1°, S or N).
  - **Pressure given as** (Hand only) is a full-screen choice. Each option says where its numbers come from:
    - **Station pressure** (a Kestrel, a phone's barometer): one row, ±1 hPa.
    - **Altitude, sea level** (a weather report): two rows, Altitude (±10 m) and Sea-level pressure (±1 hPa). The unit works out station pressure.
    - Only the rows of the choice made are shown.
  - **Density altitude** is shown last, worked out and never entered, as on the Kestrel. With Altitude, sea level, the station pressure worked out is shown beside it, so a wrong entry shows.

**Builds with and without the resolver:**
- **A build without it** has no stage card, no left swipe on the level, and nothing in set-up or the dope card about it. Every other part of the unit is the same.
- **In this repository:**
  - The resolver's interface, a component of its own. In: the rifle's record as the Kestrel sends it, the weather and one target. Out: the holds, and the rifle's numbers for the set-up tile. It holds no ballistics.
  - A stand-in for that interface, which answers that there is no resolver and does nothing else.
  - The stage card, its set-up tile and the Weather page. They use only the interface, so they are always compiled and CI checks them for warnings; they are not shown when the stand-in answers.
  - Nothing of the computing part: no path to it, no file of it, nothing of how it works, in any tracked file, commit or PR.
- **Outside it:** the computing part is a component on the owner's workstation that implements the interface. Decoding the rifle's record stays with it; this repository only passes the record through.
- **How a build chooses:** the project's `CMakeLists.txt` reads one environment variable, `OWMC_RESOLVER_DIR`, set only on the owner's workstation.
  - Set: that folder's component replaces the stand-in, and the version gains `+resolver`.
  - Not set (CI, anyone else's clone): the stand-in.
  - Set to a folder that is not there: the build fails, so a build never drops the resolver by mistake.
  - The build prints which it made.
- **The firmware version** says which build a unit runs: About, `rc_run.py find` and the unit's mDNS record. An update compares only the version's three numbers (`parse_git_describe_version`), so `+resolver` does not change which build is newer.
- **GitHub releases** are built only by CI, so never with the resolver. A unit with the resolver gets its builds from `scripts/ota_host.py` on the owner's network.
- **An update offer** that would remove the resolver says so before Install.
- **A build with the resolver** carries the computing part as machine code: it goes only onto the owner's own units, never into a release or onto a host the owner does not control.

## The steps, each proven on a unit before the next

1. **The whole path once, with the smallest of everything:**
   - the build with and without the resolver: the interface, the stand-in and `OWMC_RESOLVER_DIR`;
   - one rifle read from the Kestrel's selected gun over the HUD link;
   - the weather by hand (Hand, station pressure);
   - one target's page.
   - Its holds are compared with the Kestrel's for the same inputs.
2. **The heading's drift over a stage,** a short check on the turret: yaw steps of 5, 15 and 30 degrees at the pace of entering a stage, with handling between aims, then back to A. It measures how far the heading drifts, so the angles are kept as aimed with nothing to correct them. Only a drift near the 15-degree clock step (a runaway) would reopen how aiming works.
3. **The stage card and the weather:** the stage wind, the target pages, set-up, the Weather page with Kestrel and Hand, stored on the unit.
   - **Stored formats:** the stage (namespace `STAGE`) replaces step 1's single target (`TARGET`, left unused). The weather (`WEATHER`) changes layout to hold its source, how pressure is given, and the altitude and sea-level pressure, so a unit carrying step 1's weather starts once from the defaults (Hand, 15 °C, 1013.2 hPa, 50 %). Only the owner's units ever had step 1.
4. **Aiming:** targets and the wind's direction, each a swing from A.
5. **Send to the dope card.**
6. **A rifle from the Kestrel app,** the unit showing itself as a Kestrel. It needs the app's side of receiving to be found first.
   - 6a, the rifles kept on the unit (the list, Delete this rifle), needs no phone.
   - 6b, receiving from the app, is worked out with the owner's phone in the loop: the app reads a Kestrel's settings, serial and stored guns before it sends one, and which answers it accepts only the app can show.
7. **The direction of fire from the unit's compass:**
   - 7a, measured before building: a remote control command that logs the compass heading and its accuracy (as `aim` does). With the unit on the owner's rifle, after the calibration, aim at a few distant landmarks whose bearings are worked out from map coordinates (good to well under a degree; a phone's compass is as coarse as what is tested). Not on the turret: its motors may sway the magnetometer.
   - 7b, the aim screen, target A's direction, the self-check and the declination, on the stage card and into the holds.

## How the unit shows it works

- **The holds agree with the Kestrel:** the same rifle, weather, range, angle and wind give the same elevation and wind holds, to 0.1 mil, on every target of a 12-target stage. Checked against the owner's Kestrel and the emulator.
- **The direction of fire:** on the owner's rifle, the unit's direction to each landmark is within 20 degrees of its map bearing (the holds' need: 0.06 mil at 1320 m). How much closer it comes is measured and recorded, not a gate.
- **Speed:** the time to work out a 15-target stage after a change, measured on the unit.
- **Aiming:** on the turret, over a whole stage, each swing from A differs from the turret's step by well under the 15-degree clock step, a runaway of the heading included.
- **Send:** the Dope foreground shows the stage after Send; Pull still works; "Changed since sent" appears after a change.
- **Builds:** a build without the resolver passes CI and shows no stage card; `scenario layer_tour` and `scenario state_change` pass on both builds; free internal RAM as before when the stage card is not shown.
- Snaps of every screen in both rotations, and the owner's check by hand.

## Not in this ADR

- The weather from the internet or the phone's sensors: the unit has no link to the phone's apps, and a report for a place needs that place. The shooter types what the phone shows.
- Density altitude as an input, and the weather at the zero (AB Mobile's zero atmosphere).

- Moving targets (lead) and the Kestrel's further outputs (time of flight, remaining velocity and the like).
- A wind for each target. The stage has one wind; a target that needs its own is a later decision.
- The wind given as a compass bearing, with each target's clock worked out from its own direction. Possible once the compass is proven; a later decision.
- Moved out at the close (2026-12-07): step 6b, receiving a rifle from the Kestrel app; step 7b, the direction of fire on the stage card, after ADR-025 calibrates the magnetometer.
- Changing anything on the Kestrel.
