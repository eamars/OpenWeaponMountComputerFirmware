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
