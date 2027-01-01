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
- **Beside the rifle's unit,** both pointed by hand at four objects and back at the first, neither calibrated again:

  | Object | Turned, the unit | Turned, the station | Apart | The station's compass less the unit's |
  |---|---|---|---|---|
  | 1 | 0 | 0 | 0 | +32° |
  | 2 | 71.5° | 70.6° | -0.9° | +11° |
  | 3 | 174.3° | 175.4° | +1.1° | -1° |
  | 4 | 260.6° | 262.4° | +1.8° | -33° |
  | 1, after a full circle | 367.3° | 370.1° | +2.8° | -23° |

  - **The gyroscopes agree,** the hand's pointing in it. Standing still for 4 minutes the station's went 0.5°, the unit's none.
  - **No one offset joins the compasses.** Against its own gyroscope the station's went up to 57° wrong, the unit's up to 45°,
    and the unit's moved by some 25° while it stood still.
  - **The station's error is its own, and can be taken out.** It swings with the way it is turned. One other offset, 9 µT across
    the screen from the one its calibration stored, fits all five stops to 1.2 µT; worked out from four of them, it gives the
    fifth within 7°. Upright and at that place only: whether it holds elsewhere is not known.
  - **The unit's swings too,** by some 70° from one way to another, and its sensor said High all the while. Its field was not read
    there, so whether the same takes it out is not known.
- **The owner's aim:** the two within 20° of each other by their compasses, and no lining up at each stage.
- **Once more round, side by side, the unit's field read too:**
  - **The station's correction holds:** worked out from either recording, it puts the other's every stop within 9°, and the two
    differ by 2 µT. Its own field alone gives its turns within 5° of its gyroscope's.
  - **The unit's does not come out:** neither a shift nor a stretch fits, up to 36° left. Its vertical part went from 33 to 44 µT as
    it turned, upright all the while. The station stood beside it, turned by hand as well, so its magnets may be in this.
  - **With the station carried off** the unit still read 36 µT up where the Earth has 53: its own calibration is off too. And the
    station's bearing went 21° when it was carried off, its gyroscope 1.5°: a metre between them, or the place.
  - **Not explained:** in one turn the unit's gyroscope went 63° and the station's 102°; back at the start, by both fields, the
    unit's was 32° short. Once in ten turns.
- **Taken as it is** (the owner, 2027-01-01): no more runs. At a match a Kestrel, a rangefinder and other metal stand around it
  anyway. The targets and the wind aimed on one device share its north, so its error costs them nothing
  ([README](README.md#how-good-the-compass-can-be-worked-out-on-a-pc)).
- **The last turn built** (`st_compass.c`): the station's own code on the two recordings. The bearings it showed then went 57° and
  49° off from one way to another; with the turn of either recording, the other's stops are within 12°. To be done once by hand
  on the station.
- **Open:** the unit's gyroscope in that one turn, should it be seen again: the holds use its turns.

## Closed

By the owner, 2026-12-29, with the module not expected soon. What only a module can show, and what to do about each answer,
is in [commissioning.md](commissioning.md); what it measures is written here.

On closing, one more of our own faults: the pretend module's field went down into the ground, Auckland's comes up out of it.
No bearing depends on it, but a real module compared with it would have looked upside down.

For the owner, without a module: `compass pretend 0` over USB, then the routine by hand (Settings, Motion sensor, Calibrate),
and Aim with the station held upright.
