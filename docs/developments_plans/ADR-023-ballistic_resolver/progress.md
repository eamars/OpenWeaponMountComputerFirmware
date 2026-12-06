# ADR-023 progress

## Set up (2026-12-06)

- **The unit:** the turret unit (`owmc-8626470`), updated over the air with the worktree's `scripts/ota_host.py --force --importance 1`.
- **The branch** starts from `main` after ADR-022 and ADR-024 were merged.

## Step 1a: a build with and without the resolver

- **`components/resolver`:** the interface (`resolver.h`: a rifle as the Kestrel sends it, the weather and one shot in; the holds out, signed as the Kestrel sends them, so the dope card takes them as it takes a Pull) and the stand-in (`resolver_none.c`), compiled only when `OWMC_RESOLVER_DIR` is not set.
- **The switch:** the project's `CMakeLists.txt` reads `OWMC_RESOLVER_DIR`. Set, it must name a component folder called `resolver_impl` (otherwise the configure step stops with that message); the folder is added as a component, main requires it, and the version gains `+resolver`. The configure step prints `Building WITH the resolver` or `Building without the resolver`. A changed variable needs `idf.py reconfigure` (AGENTS.md).
- **A line at boot:** `App: Resolver: present` or `not in this build`. It is logged before the Wi-Fi log starts, so it is read on the USB console.
- **Builds:** without the variable, `components/resolver` builds `resolver_none.c` and no warning comes from our code (11 from ESP-IDF's FreeRTOS, as on main); `dependencies.lock` unchanged. With it, the configure step printed `Building WITH the resolver, version v1.4.1-36-g0586cd9-dirty+resolver` and `resolver_impl` was built and linked. In that build `components/resolver` compiles nothing, so the link itself shows the computing part is in.
- **The version is cut to 31 characters.** An app image holds 31 characters of version; `v1.4.1-36-g0586cd9-dirty+resolver` is 33, so the image holds `v1.4.1-36-g0586cd9-dirty+resolv`. A build from a clean tree fits whole (`v1.4.1-36-g0586cd9+resolver`, 27).
- **Found on the unit: the local update host declared a version the image does not hold.** `ota_host.py` put the build's full version in the manifest; the unit reads the manifest's version into 32 bytes, refused it (`Failed to extract version`) and fell back to GitHub. The host now declares the version the image itself holds (its app description), which is what the unit compares after the download. Units in the field keep their 32-byte field, so the fix is on the host's side.
- **On the unit:** offered as an important update, installed, restarted. `rc_run.py find` shows `owmc-8626470.local 192.168.2.110 v1.4.1-36-g0586cd9-dirty+resolv`; `lastreset reason=SW uptime_s=42`.

Not yet: a build without the resolver on a unit. It differs from main only by the stand-in, which nothing calls but the boot line; it is checked on a unit once the stage card exists (step 1c), where the two builds differ.

## Step 1b: the Kestrel's rifle, and the holds compared (2026-12-06)

- **The read:** `kestrel_request_rifle()` runs as a pull does (the same connection, authentication, refusals and status). It reads the selected slot (`0x0094`), that slot's gun (`0x0087`, three parts joined into the 438-byte record by `kl_join_gun_record`), the selected slot again, and one live solution (`0x00a0`). Its phase is `rifle`. The live solution's decoder now also gives latitude, temperature, station pressure, humidity and inclination (ICD §7.8 from offset 55), so one record holds the Kestrel's whole shot.
- **`services/ballistics`:** takes the read (a listener the Kestrel service calls), gives the record to the resolver, keeps it in NVS (namespace `RIFLE`: a flag and the record as received), and solves the Kestrel's own shot to compare. Started at boot only in a build with the resolver.
- **Remote control:** `kestrel rifle` starts the read; `rifle` shows the rifle in use and the comparison (AGENTS.md).
- **The Kestrel:** the emulated 5700 Elite, firmware 2.29, serial 2986235 (`kestrel_fw_emulator`), linked to the turret unit over real Bluetooth through its radio bridge; it runs at about a third of real time. HUD Connect, `HUD-8626470` picked from a search.

| Shot (target A, gun `6.5cm-140-24`, custom drag, 862.6 m/s, zero 97 m) | Kestrel (elevation / wind / gust, mil) | Unit | Solve on the unit |
|---|---|---|---:|
| 253 m, level, no wind, 12.9 °C, 1013.2 hPa, 50 %, latitude 40, fire 58° | −0.77 / 0.04 / 0.04 | −0.77 / 0.04 / 0.04 | 1 ms |
| 1530 m, +5°, wind 4.5 gusting 6.7 m/s from 2:00 (60°), the same air | −23.70 / −3.29 / −5.27 | −23.70 / −3.29 / −5.27 | 9 ms |

- **The selected gun stays:** slot 2 before the read and slot 2 after it, in both reads. Reading only the selected slot changes nothing on the Kestrel (the open question in "What we know").
- **The read takes** about 35 to 38 s on the emulator: 21 to 24 s until the meter connects (picking the HUD), then about 11 s for the rifle and the live solution at the emulator's pace.
- **The Kestrel task's stack:** 3144 of 6144 bytes never used after the decode and the solve run on it.
- **A rifle survives a restart:** after `reboot`, `rifle` shows `6.5cm-140-24` (with no comparison, which is not kept).
- **Found on the emulator, not on the unit:** once the meter had paired, its own reconnection to `HUD-8626470` never subscribed (twice: connected 52 ms after the unit advertised, then nothing for 10 s; the unit gave up with "Kestrel connected but did not subscribe"). Picking the HUD again from a search worked. A real Kestrel reconnects to the unit for Pull and Stream (ADR-007, ADR-020), so this is the emulator's bridge; it is left to the emulator's project. Fixed there the same day: the emulator's own made-up HUD answered every search, so the meter connected to the paired unit before it advertised; now the emulator passes only what its radio hears. After the fix, three reads a minute apart reconnected and subscribed with no new pick, each finishing in 14.5 s with the holds equal to the meter's.

## Step 1c: the resolver tile and its set-up tile (2026-12-06)

- **The resolver tile** (1,1), left of the level (`ui/views/resolver_view.c`, board 1's screen for one target): the holds on top, read only, as the dope card writes them (`dope_target_from_kestrel` and its formats), with the shot's angle from the motion sensor; Range, Wind and From below, each opening the value editor (Range 10 m a press, 50 m a repeat after a second, Off below 25 m, up to 1500 m; Wind 0.5 m/s, 0 to 20; From in steps of 0:30). The holds are worked out again when an input changes, a rifle arrives, or the angle moves by 0.5°. Without a rifle the top says "No rifle yet" and where to get one.
- **The set-up tile** (1,2), below it (`ui/views/resolver_setup_view.c`): Rifle (its name and numbers as received), Read the Kestrel's rifle (the row shows how the read goes), then the weather by hand: Temperature (±1 °C), Station pressure (±1 hPa), Humidity (±5 %), Latitude (±0.1°, N or S). Full-width rows locked to the grid. The weather sits in this list for now; its own page, with the Kestrel as a source and the choice of how pressure is given, is step 3.
- **Stored:** the weather (namespace `WEATHER`) and the target (`TARGET`), each when it changes. Defaults: 15 °C, 1013 hPa, 50 %, latitude 0; 300 m, no wind, from 3:00.
- **The level** gains its left swipe to the resolver in a build with it, kept by every foreground. The resolver tile goes only right (the level) and down (its set-up); column 0 stays the unit's own screens.
- **The shot's angle** is the level's pitch, read from the game rotation vector on any tile (the fusion runs whenever the unit is on). Which way is up against the bore is not checked (the turret tilts the unit's cant, not its pitch), so the tile shows the angle's size only, with no "up" or "down", until the owner checks it by tilting a unit.

On the turret unit, over the air, both rotations ([the snaps](step1c_snaps.png): the tile, the Range editor and set-up in landscape; the tile and set-up in portrait):

- 300 m: 1.1 U, wind L0.0 (the spin drift, as the dope card writes a hold that rounds to 0.0). Range set to 350 m by touch (the editor, five presses of +10 m, Done): 1.5 U, and `NS: TARGET` written once.
- Read the Kestrel's rifle, tapped: the row reads "Waiting for the Kestrel (HUD-8626470)", as the dope tile's Pull does.
- **The build without the resolver** on the same unit: no tile at (1,1) (`tile 1 1`: `@err no_tile`), `rifle`: "no resolver in this build"; no warning from our code.
- **Internal RAM:** on the level tile, a minute after boot, 158,583 bytes free without the resolver. With it, first 157,435 (1.1 KB less): the resolver's stored rifle and the service's state were in internal RAM. Both moved to PSRAM: 158,587 to 158,603, the low-water mark (122,480) and the largest DMA block (81,920) the same as without.
- `scenario state_change` over Wi-Fi: PASS.
- The two tiles in a build with the resolver were not yet run through `scenario layer_tour` or `ui_snaps.py`; they come with the stage card (step 3), which replaces the resolver tile's single target.

## Step 2: the heading's drift over a stage, on the turret (2026-12-06)

The turret unit on the turret's cradle, over Wi-Fi, the gyroscope's self-calibration on (as the unit runs). A stage at the pace of entering one: aim at A, then at targets 5, 15 and 30 degrees from it (`manual_step yaw` 5 degrees at a time), then at A again; each aim held 8 s and read over its last 3 s; between aims the turret rolls the unit 5 degrees and back as the handling. Two rounds, each in one `aim 120` trace, the second straight after the first. The unit's reading is the game rotation vector's heading of the screen's normal, from round 1's A; the encoder is the turret's own. Log: `logs/rc/rc_adr023_step2_20261206_192047.log` (not tracked).

| Round | Aim | Seconds from the start | Encoder (degrees from A) | Unit (degrees from A) | Unit less encoder |
|---|---|---|---|---|---|
| 1 | A | 8 | 0.00 | 0.00 | 0.00 |
| 1 | 5 | 22 | 4.88 | 5.09 | 0.21 |
| 1 | 15 | 37 | 14.55 | 15.29 | 0.74 |
| 1 | 30 | 53 | 29.09 | 31.09 | 2.00 |
| 1 | A | 74 | 0.70 | 8.25 | 7.54 |
| 2 | A | 128 | 0.70 | 25.66 | 24.95 |
| 2 | 5 | 142 | 5.58 | 37.36 | 31.78 |
| 2 | 15 | 157 | 15.42 | 53.15 | 37.73 |
| 2 | 30 | 173 | 29.84 | 72.66 | 42.82 |
| 2 | A | 194 | 0.92 | 49.52 | 48.60 |

- **Out to the targets the heading followed** the turret to within 2 degrees (round 1, the first 53 s).
- **From the turn back to A it ran away:** 7.5 degrees off at A, then about 20 degrees a minute, steadily, for the rest of the run (25 degrees off at the start of round 2, 49 at its end). This is the runaway ADR-019 measured on the same rig with the calibration on (a turn and back on a steady mount), not a slow wander.
- **Still, off the cradle** (the same unit standing on its side before it was put back, an earlier run): the heading slid about 2.5 degrees a minute with nothing moving it.
- The turret shakes the unit (its pitch motor; the rotation rate read 0.03 to 0.04 rad/s through every hold, against 0.005 off the cradle), so it is the worst case. A rifle panned between targets on a bipod is the case the datasheet warns of, so the runaway is not only the rig's.

**What it means for the ADR:** the step's own test, a drift near the 15-degree clock step, is met within about a minute of the stage's widest turn. Aiming as planned (each target's direction kept from A over the whole stage) does not hold, and step 4's design is reopened; the owner decides how before step 4 starts.

## Step 2, again: each target a quick swing from A (2026-12-06)

The owner chose a quick swing from A for each target. The same unit and rig, straight after the run above. Each target: aim at A (read over 1 s), swing to the target 5 degrees a step, settle 2 s, read over 1 s; the swing is the heading turned between the two reads. Between targets the turret rolls the unit 5 degrees and back and returns to A. Eight targets in two `aim 120` traces. The last column is how far the heading at A had run away from the encoder since the first A. Log: `logs/rc/rc_adr023_swing_20261206_193114.log` (not tracked).

| Target | Swing time | Encoder | Unit's swing | Unit less encoder | Heading at A, run away by |
|---|---|---|---|---|---|
| 5 | 3.6 s | 4.84 | 4.75 | −0.09 | 0.00 |
| 15 | 9.4 s | 14.55 | 14.45 | −0.10 | −0.22 |
| 30 | 14.0 s | 28.03 | 28.38 | 0.35 | 0.22 |
| 15 | 9.4 s | 14.63 | 15.93 | 1.30 | 3.33 |
| 30 | 14.0 s | 28.34 | 29.83 | 1.48 | 9.91 |
| 5 | 3.6 s | 4.83 | 5.30 | 0.47 | 13.76 |
| 15 | 9.4 s | 14.46 | 15.22 | 0.76 | 15.23 |
| 30 | 16.7 s | 27.90 | 28.12 | 0.21 | 16.93 |

- **Every swing within 1.5 degrees of the turret's,** a tenth of the 15-degree clock step, while the heading ran away by 17 degrees over the same four minutes. The turret swings slowly (up to 17 s for 30 degrees); a rifle swings in a second or two, so the runaway's share would be smaller still.
- **So aiming as a swing from A holds,** and step 4 is built that way.

## Step 3a: the stage card (2026-12-06)

- **The stage, stored** (`services/ballistics`, namespace `STAGE`, 128 bytes): the stage's one wind (speed, gust, its clock at A) and 15 targets, each its range (0: not on the card), its angle from A (not aimed until step 4) and its inclination. It replaces step 1c's single target (namespace `TARGET`, left unused on the owner's unit). `ballistics_change_count()` counts changes to the stage, the weather and the rifle; the card works its holds out again when it moves. Each target's wind is the stage's clock at A less its angle from A; a target not aimed takes A's line, and its inclination is 0 until it is aimed.
- **The stage card** (`ui/views/resolver_view.c`, tile (1,1)): the stage wind's row, one row per target with a range (letter, range, angle from A; elevation; wind and gust holds as the dope card writes them; the current target outlined in white), Add target. Two rows to a screen in landscape, three in portrait, locked to the grid. The stage uses the dope card's size and names.
- **A target's page:** Back with the letter, the holds, Range (10 m a press, 50 m a repeat, Off below 25 m, which takes the target off the card), Aimed (what it is: "ref." for A, "not aimed"; a button in step 4), Next (the following target; none after the card's last). A target with no range opens with its range editor, starting from the target before it.
- **The stage wind's page:** Wind, Gust (None at 0) and From at A (steps of 0:30), Done.
- **Remote control:** `stage` gives the stage's wind and, for each target on the card, its range, angle, wind direction and holds, with the time to work the card out.

On the turret unit, by touch, in both rotations:

- Add target opened target 1 with its range editor at 300 m; 320 m and Done gave 1.3 U on the page. Next went to target 2 at 320 m; targets 3 to 12 were entered with Next alone. The card is full at 12 (the unit's card size): Add target is gone and the last page has no Next.
- The stage wind set to 4.0 gusting 6.0 from 3:00 by touch: target 1 (320 m) R0.5/0.7, target 12 (920 m) R1.7/2.6.
- Target 12 set to Off by holding minus: it left the card, and Add target 12 came back.
- The stage survived a restart (`stage` after the update).
- **The whole card of 12 targets (320 to 920 m) is worked out in 23 ms** and drawn in 10 to 15 ms.
- Storage: browsing the card wrote nothing; the one write seen came from Add target, whose range editor was closed by leaving the tile (the editor keeps an edit then, as Done does).
- **Internal RAM** a minute after boot on the level: 158,575 bytes free with the resolver, against 158,727 without it (the same build) and 158,587 for step 1c. The card's row tables and the stage copies are in PSRAM; before they were moved it read 157,271.
- **The largest internal DMA block** reads 77,824 with the resolver against 81,920 without it (and 81,920 in step 1c), in every boot measured. The cause was not found: it is not the two locks the service takes from the heap (the same with them static). It passes the 70,000 the scenarios check.
- **A rotation takes longer with the card:** the screen lock is held about 1.06 to 1.36 s after `rot`, against 0.65 to 0.8 s with no card (the same build with the card not created). Bisected: re-styling the card's rows costs about 0.1 s; hiding the card during the rotation changes nothing; a whole layout of the rows alone is 7 ms. The rest is LVGL laying out the card's objects (about 200, in PSRAM) when the screen turns. Rotation changes only from Settings, so this is a pause of about a second at that moment. The remote control waited 1 s for the lock and answered "busy" during it (`scenario state_change` failed on `save system` after `rot`); it now waits 2 s. Also changed: the rows' height is worked out from the screen in the rotation handler, as the embedded-ui-design skill asks, not inside the list's size-change event (it made no measurable difference).
- Not yet run on this build: `scenario state_change` with the 2 s wait, `layer_tour`, `ui_snaps`. A run of `state_change` over USB put the unit (on its battery, though on a cable) into an idle it could not be woken from over USB.

## Step 3b: the weather, the Kestrel's read and set-up (2026-12-06)

Built; not yet run on a unit (the unit on the cable was asleep and could not be woken over USB).

- **The weather as the Kestrel's Environment page** (`services/ballistics`): its source (Hand or Kestrel), how pressure is given (station pressure, or altitude with sea-level pressure; Hand only), temperature and pressure in tenths, humidity, latitude. The station pressure used is worked out from the altitude and sea level with the standard atmosphere; the density altitude is worked out for information.
- **Stored format:** `WEATHER` changes layout (see the ADR, step 3), so step 1's stored weather is replaced by the defaults once.
- **The Kestrel's weather:** the Kestrel service hands every live solution it reads to the ballistics service: one read after a pull's targets (a pull does not fail without it), a rifle read's, Stream's, and a new live read on its own (`kestrel_request_live`, phase `live`). With the source on Kestrel the values are taken from each and the time kept; only one-off reads are stored, so Stream writes nothing.
- **From the Kestrel** (the stage wind's page): one live read; its two wind speeds become Wind and Gust (Gust None when equal), its direction the clock at A rounded to 0:30. The cell shows how the read goes.
- **Set-up:** Rifle, Read the Kestrel's rifle, Weather (its summary: "18 °C • 1009 hPa • Hand" or "• Kestrel, 2 min"), This rifle (only with a rifle), Clear the stage (red, only with targets, asking first on a full screen).
- **The Weather page:** Back, Update (Kestrel or Hand, a full-screen choice), Read now (Kestrel only, with the last read's age), Temperature, Pressure given as (Hand only, a full-screen choice), Station pressure or Altitude and Sea-level pressure, Humidity, Latitude, Density altitude last (with the station pressure worked out beside it when given as altitude). The Kestrel's values are greyed with their age and a tap does nothing.
- **Remote control:** `weather`, `weather kestrel`, `weather wind`.

## Step 4: aiming, a swing from A (2026-12-06)

Built; not yet run on a unit.

- **The aim screen** (`ui/views/resolver_aim.c`), full screen over the stage card. A target's Aimed cell opens it: "Aim at A", tap At A, swing to the target (the angle from A follows, with the inclination), tap Set. Cancel keeps nothing; Clear (red, shown before the swing on an aimed target) makes it not aimed again. Target A is the reference: Set keeps its inclination alone.
- **The wind's direction at A:** the From cell opens the same screen; its clock follows the swing from A into the wind (rounded to 0:30) until -0:30 or +0:30 is touched, after which it is set by hand, and Set stores it. The value editor for From is gone.
- **The angle** is the heading of the screen's normal turned between the two taps (`sensor_frame_heading_deg`, the game rotation vector), > 0 right. Right is taken from the fusion's frame (Z up, right-handed), not yet seen on a unit. With the unit held within 20 degrees of flat there is no heading: the screen asks to hold the rifle level.
- **The inclination** is the level's pitch at Set, as step 1c's; which way is up is still the owner's check.
- **Stored:** `ballistics_set_target_aim` (angle and inclination, tenths of a degree, in the stage).
- To prove on the turret (yaw steps, as step 2's swing): each swing from A within well under 15 degrees of the turret's, and right is right (the turret's yaw direction seen against the unit's screen).

## Step 5: Send to the dope card (2026-12-06)

Built; not yet run on a unit.

- **Send to the dope card** (the last row of the stage card, orange as the dope tile's Pull; shown while some target has holds): works the stage out again, writes every target's elevation, wind, gust (none when the stage has no gust) and range into the dope card, marked as from the resolver (`DOPE_TARGET_FROM_RESOLVER`, cleared by a hand edit as the Kestrel's mark is), and clears the card's other targets. The card is saved once and the level shows it at once (`dope_card_replace`).
- **The line under Send:** "Not sent yet", "Sent just now" / "Sent 3 min ago", or "Changed since sent". The unit has no clock, so the time is an age, not "Sent 14:02"; after a restart a card still as sent reads "Sent", its age unknown.
- **Changed since sent** follows any change to a target, its aim, the stage wind, the weather (a Kestrel's reading included) or the rifle, and Clear the stage. It is stored with the stage (its spare field, so the stage's stored layout is unchanged): a restart keeps it.
- **Remote control:** `stage` gives `sent=no|yes|changed`.

## Step 6a: the rifles kept on the unit (2026-12-06)

Built; not yet run on a unit. The part of step 6 that needs no phone.

- **Kept rifles** (`services/ballistics`): up to 6, each as received with its name, one NVS namespace each (`RIFLE0` to `RIFLE5`, about 470 bytes, so a change writes one), and which is in use (`RIFLES`). A received rifle becomes the one in use; one with a kept rifle's name replaces it; with all 6 taken it replaces the one received longest ago. Step 1's one rifle (`RIFLE`) is read once at the start into the first place, then left unused.
- **Set-up:** Rifle opens the list of kept rifles (the one in use outlined, "In use"); a tap makes one the rifle in use. **Delete this rifle** (red, shown while a rifle is in use) asks first on the same full screen as Clear the stage; after it no rifle is in use and the Rifle row says "None in use: pick one".
- **The resolver is called one caller at a time:** the comparison with the Kestrel's shot and a rifle's decode now take the same lock as the stage's solve (before, a rifle read on the Kestrel's task could decode while the card solved).
- **Remote control:** `rifle list` (`*` marks the one in use), `rifle use <i>`, `rifle delete <i>`.

## Step 6b: a rifle from the Kestrel app, what is known (2026-12-06)

Not built: what the app needs from a Kestrel before it sends a rifle is known only in part, and only the owner's phone can show the rest.

- **What the app sends** when it writes a gun to a Kestrel it already knows: the authentication, a settings read, then SetGun (`0x0088`, adding at slot 0) with the record in three parts and the end of data (ICD §6.4, seen 2026-12-03 through a stand-in).
- **What it reads first from a Kestrel it has not seen:** its settings, its serial, every stored gun's name and record, and its status, and it goes on only with answers it accepts. A stand-in answered them with a real Kestrel's own bytes. A unit would have to answer with its own; which answers the app accepts is not known.
- **So 6b is worked out with the phone in the loop:** the unit (or the bench stand-in first) shows itself as a Kestrel with made-up answers, the owner connects the app, and each refusal shows what the app wants. Then the unit's side is built from what was seen.

## Waiting for ADR-024 (2026-12-06 22:50)

- **The freeze came back** on the step 3a build, after `scenario state_change` sent `idle` on the flickering PC port. The owner reopened ADR-024 for it; this ADR waits. Steps 3b to 6a are built and committed, none yet run on a unit.
- **Found on the way, this ADR's to fix:** the step 3a build crash-looped five times at 21:55, each time about 8 s after boot: a stack overflow in the level's sensor task (`unified_sensor_poller_task`, 3072 bytes; the core dump shows 3056 used, 0 free). It then ran normally. Where the stack went is not known: the build was not committed as flashed, so the flash addresses of its backtrace cannot be trusted. That task draws the level under the screen lock, so LVGL work runs on its 3 KB stack. To find before this ADR closes: reproduce, measure the task's stack, and fix at the cause. (The BNO085 driver's own task has the same name, `sensor_poller`; the two can only be told apart by stack size.)

## Resumed after ADR-024 (2026-12-07)

- **The level task's overflow, found and fixed in ADR-024:** with the stack watchpoint on, `rot 1` on this ADR's build stopped the level's sensor task with a backtrace. Placing the tilt's minus sign (`lv_obj_update_layout`, `lv_obj_align_to`) laid out the whole screen in that task, so after a rotation the stage card's rotation handler worked out 12 targets and logged a line on its 3 KB stack. The 21:55 crash loop fits. ADR-024 fixed it at the cause with the rest of its class (the sign placed by LVGL in its own task; the remote control's screen commands, the shots and the BNO085's reset handling on the tasks that own them), and ran this ADR's build with the fixes: every rotation, a restart in rotation 3, and a touch wake from light sleep, with no fault.
- **This branch:** `main` merged in (ADR-024 Built), one conflict in the ADR index.


## On the unit, with the Kestrel (2026-12-07)

The turret unit over Wi-Fi, on battery, updated over the air: `v1.4.1-60-g0de6cdf+resolver` (ADR-024's fixes), then this ADR's fixes below, last `v1.4.1-65-g246c520+resolver`. The Kestrel is the emulated 5700 Elite, firmware 2.29, linked to the unit over real Bluetooth through its radio bridge, HUD Connect with `HUD-8626470`.

**Scenarios** on `0de6cdf`: `state_change` PASS (largest internal DMA block 81,920). `layer_tour` FAIL only on its DMA mark (49,152 against 70,000), the Bluetooth stack's, as on main.

**Steps 3a, 3b, 5 and 6a by touch and remote control:**

- The stage card and set-up in both rotations; the Weather page and its Update choice.
- **Send** (step 5): `sent=yes`, "Sent just now" under Send, and the level's Dope foreground shows the stage's first target (1.2 U, R0.5/0.7). A target's range changed by touch gives "Changed since sent" and `sent=changed`; put back and sent again, `sent=yes`.
- **Rifles** (step 6a): step 1's rifle migrated to the first place (`rifle list`: `0*=6.5cm-140-24`); `rifle use 0` works, `rifle use 5` answers `ESP_ERR_INVALID_ARG`.
- **The weather from the Kestrel** (step 3b): Update set to Kestrel by touch, `weather wind` read the Kestrel once in 6.4 s: 25 °C, 1013.3 hPa, 37 %, latitude 40 into the weather, and its wind (10 mph gusting 15, from 2:00) into the stage wind as 4.5 gusting 6.7 m/s from 2:00. The set-up row reads "Kestrel, now".

**The Kestrel over Bluetooth:** after the emulator restarted, the meter had to be put back in HUD Connect (Bluetooth, Conct Device, HUD Connect; it kept `HUD-8626470`). Then 29 rifle reads, a weather read and a pull of 10 targets, each connecting by itself with no pick: every rifle read 14.0 to 15.9 s, the pull 24.2 s.

**The holds against the Kestrel's** (the ADR's "how the unit shows it works"). Each range set on the meter by its keys, then `kestrel rifle` read the meter's live solution and the unit solved the same shot (`rifle`: `k=` the meter's, `u=` the unit's). The stage card is the unit's own: the same 12 ranges entered as targets, with the weather and wind read from the Kestrel above. Elevation / wind / gust, mil, as the Kestrel signs them.

| Range | Meter: 5° up, fire 58° | Meter: level, fire 58° | Meter: level, fire 0° | Stage card (not aimed: level; no compass: fire 0°) |
|---:|---|---|---|---|
| 440 | −2.19 / −0.59 / −0.93 | −2.20 / −0.59 / −0.93 | −2.23 / −0.59 / −0.93 | −2.23 / −0.59 / −0.93 |
| 520 | −2.96 / −0.72 / −1.13 | −2.97 / −0.71 / −1.12 | | −3.00 / −0.72 / −1.12 |
| 600 | −3.80 / −0.85 / −1.34 | −3.81 / −0.85 / −1.34 | | −3.85 / −0.85 / −1.34 |
| 680 | −4.71 / −0.99 / −1.56 | −4.73 / −0.99 / −1.56 | | −4.77 / −1.00 / −1.56 |
| 760 | −5.71 / −1.14 / −1.81 | −5.73 / −1.14 / −1.80 | | −5.78 / −1.15 / −1.80 |
| 840 | −6.80 / −1.30 / −2.06 | −6.83 / −1.30 / −2.06 | | −6.89 / −1.31 / −2.06 |
| 920 | −8.00 / −1.48 / −2.34 | −8.03 / −1.48 / −2.34 | −8.11 / −1.48 / −2.34 | −8.11 / −1.49 / −2.34 |
| 1000 | −9.33 / −1.67 / −2.65 | −9.36 / −1.67 / −2.65 | | −9.45 / −1.68 / −2.65 |
| 1080 | −10.81 / −1.87 / −2.98 | −10.84 / −1.87 / −2.98 | | −10.94 / −1.89 / −2.98 |
| 1160 | −12.45 / −2.10 / −3.33 | −12.49 / −2.10 / −3.34 | | −12.60 / −2.11 / −3.33 |
| 1240 | −14.29 / −2.33 / −3.72 | −14.34 / −2.33 / −3.72 | | −14.47 / −2.35 / −3.72 |
| 1320 | −16.35 / −2.56 / −4.09 | −16.41 / −2.56 / −4.09 | −16.55 / −2.56 / −4.09 | −16.55 / −2.59 / −4.09 |

- **The unit's solve equals the meter's in all 27 reads**, to the hundredth: `u=` was `k=` every time, in all three columns.
- **With the same inputs the stage card equals the meter:** level and fired north, the meter gives the card's elevation and gust exactly at 440, 920 and 1320 m. The wind differs by up to 0.03 mil, from the stage wind's step of 0.5 m/s (the meter's 10 mph is 4.47 m/s; the card keeps 4.5).
- **What the missing compass costs** (the third column against the second): firing at 58° rather than north lowers the elevation hold by 0.03 mil at 440 m, 0.08 at 920, 0.10 at 1080 and 0.14 at 1320 m, at latitude 40. Past about 1000 m it is more than the ADR's 0.1 mil. It is largest firing east or west and nothing firing north or south.
- **A target not aimed is level:** the meter's 5° uphill moves the elevation by 0.01 to 0.06 mil over these ranges; aiming (step 4) gives the card the inclination.
- **Speed:** the card of 12 targets (440 to 1320 m) is worked out in 33 to 35 ms after a change; with the card size at 15 (to 1440 m), 47 ms.

**Found and fixed on the unit:**

- **Re-picking the rifle in use** (`rifle use 0`) turned a sent card to "Changed since sent", and so would every re-read of the same gun from the Kestrel. A change is now another rifle in use or a new record for it. On the unit after the fix: sent, `rifle use 0`, a rifle read of the same gun: `sent=yes` throughout.
- **A swipe that started on Clear cleared the stage.** The confirm screen's red button kept its press when the finger slid off it, so a drag released anywhere counted as a tap (found when the remote control's swipe, which starts at the screen's centre, cleared the test stage). It no longer keeps the press: after the fix the same swipe left the 15 targets and the confirm screen as they were.
- **Portrait: from 10 mil up the elevation overlapped the wind** on the stage card ("20.1" over "R2.9/4.6"; the row has 232 px and the three took 243). The gust now sits under the wind; the worst case (an elevation like 25.3 and a wind like L10.2) takes 230 px.
- **Portrait: long captions ran past their row** ("Read the Kestrel's rif…" on set-up, "…rom the Kes…" on the stage wind's page). Captions now wrap to the row's width.
- **"Kestrel, not read" after a restart** although the weather came from a Kestrel read: the unit has no clock, so the read's age is lost at a restart. With the age unknown, set-up now says "Kestrel" alone and the Weather page's Read now "not read since the unit started", true either way. (Keeping whether a read happened across a restart would change the stored weather's layout; not done.)
- **Portrait: the Weather page's title ran off the screen:** Back took half the header and left the title about 120 px; "Weather" needs 142. Back is now square with the title beside it, as on the settings pages; the Rifles page shares the layout.

**On the last build** (`246c520`): ADR-024's T5 (the stage card, taps and every kept rifle in use in each rotation, an `idle 15` in each, then a restart in rotation 3) with no other restart; `scenario state_change` PASS, largest internal DMA block 77,824. The snaps of the card, set-up and the Weather page in both rotations show the fixes.

**Left for the owner:** step 4 on the turret (each swing from A against the turret's, and right is right); step 6b with the phone; which way is up for the inclination; switching off the Wi-Fi remote control when done. The stage left on the unit is this test's (15 targets, 440 to 1440 m; the card size is back at 12, so the card shows the first 12). The earlier test stage (320 to 920 m) was cleared by the swipe found above.

## Step 7a: the compass command, and the unit at rest (2026-12-07)

The turret unit off the turret, lying flat (screen normal vertical), over Wi-Fi, on `v1.4.1-68-gb591ec5+resolver`.

- **`compass <s>`** (remote control): the rotation vector and the calibrated magnetic field every 20 ms, the magnetometer's calibration on, logged 25 times a second; `compass` alone answers the newest values. The driver keeps the newest rotation vector (with the hub's heading accuracy estimate and status) and field, as it does the game rotation vector. At the end the reports stop and the calibration is the gyroscope's alone again.
- **Reports arrive:** 1500 rotation vectors and fields in 60 s, as asked.
- **Not calibrated, and it says so:** with the unit unmoved since the restart, both statuses stay 0 (unreliable) and the accuracy estimate 180 degrees. A reading the sensor does not trust is marked as such.
- **The field reads 185.6 µT** (sd 0.7 µT a sample), about three times the Earth's: a fixed field near the sensor (the unit's own parts or what it lies on; not known which) dominates until the calibration takes it out. The calibration needs the unit turned, so it is for the turret test. Two runs, 60 and 75 s, agree to 0.1 µT.
- **The fusion's frame:** the field in the world comes out along +Y with nothing along X, so the rotation vector's world is X east, Y north, Z up. `sensor_frame_heading_deg` counts from X counterclockwise, so the bearing is 90 degrees less that angle, read clockwise. To check against a known bearing.
- **The unit's own activity hardly moves it:** against the first 15 s, the screen black (background Off) moved the field by 0.36 µT, back to the level's background 0.30, Bluetooth on (a Kestrel read) 0.38, a screen snap over Wi-Fi 0.42. Against a horizontal field of some 20 µT, 0.4 µT is about one degree. Not checked: charging current (the USB supply was out during the run).

Logs: `logs/rc/rc_adr023_compass_rest1_20261207_105409.log`, `rc_adr023_compass_interference1_20261207_105616.log` (not tracked).

**For the turret test with the owner:**
1. `compass 300`; the turret turns the unit full circles in yaw, slowly, with some pitch and roll, until both statuses reach 2 or 3 and the field comes down to the Earth's at the site.
2. Yaw steps around the circle, held a few seconds each: each change in the compass bearing against the turret's encoder. An error that repeats once a turn is iron left uncalibrated (or the turret's own); twice a turn, the field's shape bent by iron.
3. Whether the turret's motors holding or released move the bearing, if the turret allows it.
4. A known bearing for the turret's zero, from the owner, would give an absolute check; otherwise the absolute check stays the landmarks on the rifle.

Open: whether the compass can be tested on the turret at all. Calibration takes out only iron that turns with the sensor; on the cradle, the turret's base and its yaw motor's fixed parts stay still while the unit turns, so what they add would stay in the bearing and change with the turret's angle.

**The turret turned beside the unit** (owner's check, 2026-12-07): the unit lying where it was, off the turret, logging the field (`compass 255`); the turret's yaw stepped 5 degrees at a time from 0 to +174.5 degrees, held 40 s, and back to 0 (`manual_step`, about 2 s a step), then held. Log: `logs/rc/rc_adr023_compass_flip1_20261207_111030.log`.
- **The field did not follow the turret:** over the run it moved steadily one way, 0.9 µT in 250 s, the same on the way out and on the way back (each 10 s mean: 0.2 µT at 10 s, 0.5 at 60, 0.7 at 120 with the turret at +175, 0.9 at 240 with it back at 0). The turret's turning parts change the field where the unit lies by well under that.
- **So the 185 µT is not from the turret's turning parts.** It could still be from what does not turn (the base, the yaw motor's fixed part) or from the unit itself: turning the turret cannot tell those apart.
- **The slow drift** (0.9 µT in 4 minutes, uncalibrated, unit still) is about 2.5 degrees against a horizontal field of some 20 µT; the calibration is meant to follow such a drift. Its cause (the sensor warming, most likely) is not known.

## Closed (2026-12-07)

Closed by the owner's direction, with the owner's checks still to run; they are carried to ADR-025's first step, so they run before its own work:
- step 4 on a unit: each swing from A against a known turn, and right is right;
- which way is up for the shot's angle.

Moved out: step 6b (a rifle from the Kestrel app, which needs the owner's phone in the loop) to a later ADR; step 7b (the direction of fire on the stage card) to follow ADR-025, because the compass cannot be proven before the magnetometer is calibrated on the rifle, which is ADR-025's subject. The compass's own measurements (the field coming down to the Earth's, bearings against landmarks) go with it.

The last build on the turret unit: `v1.4.1-68-gb591ec5+resolver`.
