# ADR-038: commissioning the GNSS module

For whoever has M5Stack's GNSS module, the owner's Tab5 and the owner's hands. The code is all there
([what is built](progress.md)); the first module is on the owner's Tab5 since 2026-12-31, not commissioned yet. The ADR was closed that way by the owner, 2026-12-29.

**Until step 4 is passed, do not aim with the module on.** Which way its axes point was wrong once already, and a
wrong one gives wrong directions without a word.

## Before you start

- **The latest station on the Tab5,** built from the tree with the resolver, loaded with `rc_run.py load` (AGENTS.md).
- **Off the cable, over Wi-Fi.** Charging moves the field, and a PC's USB charges. On the station: Settings, This station,
  Remote control on. Then `rc_run.py send <command> --host owmc-station-<n>.local`.
- **Two commands show everything:** `motion` (`acc`, `gyro`, `incl`, `yaw`) and `compass` (`mag` as read, before any
  calibration; `bearing`, with a `?` while it is not known). Both are in the station's frame: x to the screen's right edge,
  y to its top, z out of the glass. It points with its back.
- **Not compared with `compass pretend`:** its field is made up.
- For steps 5 to 8: outdoors, 10 m from vehicles and steel, no phone, keys or rifle within half a metre.

## The steps

Tick each one, and write what was measured in [progress](progress.md).

### 1. It is found

- [ ] The module's switch SW4 at **0x69**. It may come at 0x68, the address of the Tab5's own sensor.
- [ ] Its switches **TX 1** and **RX 1** to ON, for the satellite receiver (ADR-039). They come OFF; the compass does not
      need them. PPS stays off.
- [ ] The station switched off on its own screen (not `off`, which starts it again within 65 s), the cable out, the
      module on, the station on.

`compass` says `fitted=1 problem=none`, and Settings, Motion sensor says the GNSS module. If not:

| `compass` says | Likely | Do |
|---|---|---|
| `fitted=0 problem=none` | Nothing answers at 0x69 or 0x76: not seated, or it does need the 5 V | Seat it again. Then the 5 V, below |
| `set its switch to 0x69` | SW4 at 0x68 | Station off, move it |
| `its compass does not answer` | The BMM150 behind the BMI270 | `start_bmm150()` in `gnss_module.c`: the pull-up, the address, its time to start |
| `it does not start` | The BMI270 answers, its set-up fails | `start_bmi270()`; the log has how long it took |

**The 5 V:** off today. It is pin 2 of the first expander (0x43): `bsp_io_expander_init()`, then as `st_board_esp.c` does
for the second one's pins: direction out, output mode push-pull, level 1, before `motion_start()`. Switching it on harmed
nothing with no module fitted ([README](README.md#measured-on-the-tab5-with-no-module-fitted)).

### 2. The rest still works

- [ ] Touch, keyboard, sound, battery, clock (`touch`, `keyboard`, `beep`, `power`, `time`), and no new error in the log. They
      share the module's bus.

### 3. Its motion sensor's axes

Hold each pose still for 2 s, then `motion`:

| Pose | `acc` in g, within 0.1 |
|---|---|
| Flat, the screen up | 0, 0, **+1** |
| Upright, as it is used | 0, **+1**, 0 |
| On its left edge, the right edge up | **+1**, 0, 0 |

- [ ] The three poses.
- [ ] Upright, turned a quarter to the right: `yaw` rises by 90, within 3.

Wrong: `BMI270_AXES` in `gnss_module.c`. The gyroscope uses the same table, so the yaw proves the table is a turn and not a
mirror image.

### 4. Its compass's axes

Each pose and its opposite, still for 2 s. The Earth's field points up out of the ground in New Zealand, 48 µT in Auckland,
so one number of `mag` changes by twice that, whatever the station's own iron adds and wherever north is:

| From | To | `mag`, first less second |
|---|---|---|
| Flat, the screen up | The screen down | z: **+95 µT** |
| Upright | Upside down | y: **+95 µT** |
| The right edge up | The left edge up | x: **+95 µT** |

- [ ] All three, within 15 µT. (North of the equator the field points down: about as much, and minus.)

Wrong: `BMM150_AXES`, put right once from a few poses ([progress](progress.md#the-first-module-2027-01-01)). -95 is a sign; another of the three numbers
changing instead is another axis.

**After a change to either table,** the pretend module's opposite of it too (`pretend_module.c`: `measure()` for the
compass, `read()` for the motion sensor), then `tools/compass/compass_check.py`.

### 5. What moves the field

Upright on a table, never touched, `mag` read ten times and averaged, before and after each:

- [ ] Charging on and off (from a charger, read over Wi-Fi); the backlight at its highest and lowest; the battery nearly full
      and nearly empty.
- [ ] Wi-Fi on and off: read over USB, so charging both times.

| It moves by | Bearings, RMS ([README](README.md#how-good-the-compass-can-be-worked-out-on-a-pc)) | Then |
|---|---|---|
| Up to 5 µT | 7° | Nothing |
| 10 µT | 14° | Tell the owner; find what makes it before anything else |

Charging is expected to: the page says "Unplug the charger". Calibrating again for another battery is not wanted (the owner).

### 6. The routine, by hand

- [ ] Settings, Motion sensor, Calibrate, with the whole kit on (battery, keyboard, case), three times. Each passes.
- [ ] `compass` after each: `accuracy` 2 or 3, `calibrated_ut` 53 to 59 (Auckland 53, Christchurch 57).
- [ ] The same landmark after each: within 5° of each other.

"Did not settle" with the same angle every time: the two chips' axes disagree; steps 3 and 4 again. The log has each verdict
with its numbers (`compass judged`), and `compass` the last one's (`spread_ut`, `dip_deg`). If the axes are right and good turns
fail, its limits are at the top of `st_compass.c`. They come from the simulation, so the hand's runs decide.

### 7. Landmarks

- [ ] Four, round the horizon, a kilometre or more away. On each: upright, back to it, 2 s still, `bearing` against the map.
- [ ] The same after a restart.
- [ ] One of them leaned 20° up and 20° down: the same bearing within 10°.

**A map's bearings are true, the station's magnetic:** take the declination off the map's first, 19 to 25° east in New
Zealand ([the place's own](https://geomag.bgs.ac.uk/data_service/models_compass/wmm_calc.html)). Forgotten, it alone is more
than the 20° allowed.

Passed: every landmark within **20°**, the unit's requirement. How much closer is recorded.

### 8. As the rifle's unit

- [ ] One stage aimed with the unit and with the station: the same words at the same moments, the angles between the targets
      within 2°.
- [ ] Two targets aimed, a restart, the third: "Aim T1 first", "Aim T1 as before, tap Set", then all three as before.

### 9. Without it again

- [ ] Station off, the module off, station on: "the station" is the source, no page names a module, the stages' directions
      are kept. The module back: still calibrated.

Never pulled while the station is on: it is on the station's own 3.3 V. That case is proven on the PC, and on the Tab5 with a
made-up module.

## When it is done

- The measurements in [progress](progress.md); "commissioned" and the date in this ADR's [README](README.md) and in the
  [index](../README.md).
- The numbers the simulation assumed (noise 0.3 µT, the two chips 0.5° apart, the accelerometer 20 mg off) replaced in
  `compass_sim.py` where the module's are worse, and its table with them.
- Board 35.33 shown to the owner: it is marked "Built, to be tried".
- A change of what the station does, beyond a table, a limit or the 5 V, is a new ADR's.
