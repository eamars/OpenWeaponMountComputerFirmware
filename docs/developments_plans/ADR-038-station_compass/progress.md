# ADR-038: what is built and how it was proven

2026-12-29, with no module: on the PC, and on the owner's Tab5. Not in a release yet.

## Built

| What | Where | Proven |
|---|---|---|
| **The unit's rules for directions:** lined up by an aimed target, "Aim T1 first", "Aim T1 as before, tap Set", north read once from the compass | `services/st_aim.c` | 17 walks on the PC's station; on the Tab5: two targets aimed, restarted, the third asks for T1 |
| **The wind given by hand stays** until the shooter aims, types or picks Read; then the Kestrel changes it again | `services/st_wind.c` | PC: 899 later readings; on the Tab5 a new reading left it alone |
| **The module's driver:** Bosch's BMI270 and BMM150 code, unchanged, behind a small interface of ours | `components/gnss_module` | PC: against a pretend module, register by register |
| **The heading:** offset and shape from the three turns, averaged over a second, its accuracy in the unit's words | `services/st_compass.c` | PC: the same as `compass_sim.py` to 0.005 µT; 288 ways held within 0.0001°; walked by a turning station, within 0.6° |
| **Which sensor is in use,** and what happens when it stops | `services/st_motion.c`, `st_board_esp.c` | PC: every row of the ADR's table; on the Tab5, see below |
| **The calibration's screens,** Settings, Motion sensor and Aim's words | board 35.33, `views/st_compass_page.c` | PC: every state, three skins; on the Tab5 |
| **`compass pretend <deg>`:** as if the module were fitted, by the Tab5's own turning. Nothing of it is kept | `tools/st_remote.c` | On the Tab5 |

`tools/compass/compass_check.py` runs all of the PC's part, 44 checks, in a minute.

**With no module nothing else changed:** the source is "the station", no page names a module, the start's log has no new
line of error, and the firmware is 45 KB bigger (320 KB still free).

## Faults found and fixed

In the station, module or not:
1. **A new aim after a restart** was kept beside the old ones, counted from another zero.
2. **North typed after a target was aimed** gave only the later ones their bearing. Now all of the stage turns with it.
3. **A Kestrel's wind** was held against the station's own zero when no north was given, so its side of the line was wrong
   once a target was aimed. Now it is always its side of its own line, put on T1's, as the unit takes it.

In this ADR's own code, before a module could meet them:
- Bosch's magnetometer code does nothing when one pointer it never uses is left empty: the compass would not have started.
- Its reading of the magnetometer goes round for ever if the module goes away in the middle of the start: the station's
  board task would have hung. Pulled out at each of the start's 407 transfers, it now ends every time.
- "Pass" said accuracy Low on the Tab5, the page being drawn before the new accuracy was told. Seen only there.

## On the Tab5, with a made-up module

A throw-away build with a module that turned by itself, was calibrated on the real screens, and then stopped answering:

| What | Measured |
|---|---|
| The fit of 255 readings, the third turn's end | 37 ms, once |
| The board task's stack | 1860 of 4096 bytes left |
| From the module's last answer to the Tab5's own sensor | 10 reads missed, then 0.37 s to start it |
| The ring's picture, drawn again as it fills | 51 ms, so 10 times a second |

Then the station as it was, its stage and its settings put back.

## The first module, 2027-01-01

The owner's two calibrations both ended in "Did not settle". Two reasons, and the screen told neither:

| What | How it is known |
|---|---|
| **The compass chip's y and z were read the wrong way**, so no calibration could pass | Flat and upright, 6 readings of two days: one offset fits them to 38 µT as it was, to 4 µT with the two reversed. M5Stack's own library reverses the same two for this pair of chips on the CoreS3. On the PC the old table gives 39° between the chips, 15° being the limit |
| **The field changed by 3.1 µT as it turned**, over the 2.5 allowed; the axes make no difference to it | `spread_ut` of the second one, still in the station |

- **Fixed:** `BMM150_AXES`, and the pretend module's.
- **The screen says why:** five causes had one title and "a little slower". Turning is not what parts the chips: 0.45 g
  outward all the way round makes 4° of it (`compass_check.py`).
- **Both zeros from one set-down** (the owner): the Tab5's own sensor is started once the station has lain still 0.9 s, and its
  zero kept with a pass. On the Tab5: it started in the set-down, which still ended by itself, and leaving kept nothing.
- **Seen:** with the module's zero never taken, the yaw went 5.6° in 11 minutes on a table, the compass still at 2°.
- **Then it passed,** by the owner's hand: 56.4 µT (within 1 of the Earth's there), spread 1.85 µT, so accuracy Medium,
  and the two chips 5.6° apart all the way round, where the old axes give 39. Both zeros kept: the module's 0.05 -0.10
  -0.04, the Tab5's own 0.17 -0.19 0.06 degrees a second.
- **Left:** the landmarks, and the rest of steps 3 to 8 of [commissioning.md](commissioning.md). Until then, do not
  aim with the module on.

## Closed

By the owner, 2026-12-29, with the module not expected soon. What only a module can show, and what to do about each answer,
is in [commissioning.md](commissioning.md); what it measures is written here.

On closing, one more of our own faults: the pretend module's field went down into the ground, Auckland's comes up out of it.
No bearing depends on it, but a real module compared with it would have looked upside down.

For the owner, without a module: `compass pretend 0` over USB, then the routine by hand (Settings, Motion sensor, Calibrate),
and Aim with the station held upright.
