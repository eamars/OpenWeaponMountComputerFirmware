# ADR-025: the motion sensor calibrated by the user, on the rifle

Status: **Draft**, for the owner's approval (2026-12-07).

## What we want

The BNO085 calibrated as its maker recommends, by the user, on the rifle the unit is mounted on, so that:
- the compass gives a bearing good enough for the direction of fire (ADR-023 step 7b: within 20 degrees);
- the gyroscope's heading does not run away after a slow turn on a steady rest (ADR-023 step 2);
- what was learnt survives the unit being switched off;
- the level's zero, set at the factory, does not move.

## Owner's direction (2026-12-07)

- The frame calibration (ADR-011, "Sensor calibration") is done at the factory, by the owner.
- The motion sensor's own calibration, as the BNO085's maker recommends, is done by the user.
- The compass is judged against the real world (bearings worked out from a map), never against the Kestrel.

## What we know

**What the unit does today** (the code; ADR-011):
- The level reads cant and pitch from gravity in the sensor's own frame, against the "up" direction the factory routine measured. Nothing is written into the BNO085.
- At every boot the dynamic calibration is set to the gyroscope only (`sensor_frame_init`). The accelerometer's is off because, on a placement marker, it moved the level's zero by 0.05 to 0.1 degrees per handling; with it off the zero held within 0.02 (ADR-011). The magnetometer's is off.
- Nothing saves the sensor's calibration data. The `compass` command (ADR-023 step 7a) turns the magnetometer's calibration on while it runs.

**What the BNO085's maker says** (datasheet 1000-3927 v1.17, section 3; SH-2 Reference Manual 1000-3625 v1.9, section 6.4):
- **Dynamic calibration** corrects the gyroscope's zero-rate offset, the accelerometer's zero-g offset, and the magnetometer's hard and soft iron. Which sensors calibrate does not persist across the sensor's resets.
- **The recommended steps** (figure 3-2): accelerometer, 4 to 6 orientations held about a second each; gyroscope, set down still for 2 to 3 seconds; magnetometer, turned about 180 degrees and back about each axis (roll, pitch and yaw), about 2 seconds each. "Without calibration the heading reported by BNO08X will be highly suspect."
- **The gyroscope's calibration can be fooled** by slow turns about the vertical; on a mount with too little tremor the maker advises turning it off. It is always corrected when the device is very still, as on a table. This is what ADR-023 step 2 saw on the turret: the heading ran away by 17 to 20 degrees after slow turns.
- **The magnetometer's calibration makes jumps** while it adjusts to a changing field (section 3.1.6).
- **Each report carries an accuracy status,** 0 (unreliable) to 3 (high); the rotation vector also carries a heading accuracy estimate.
- **Saving:** the sensor keeps its calibration data (DCD) in RAM, updated every 5 seconds, and writes it to its flash only at a reset that is not a power-up, or on the Save DCD command. Periodic saving can be switched on or off (Configure Periodic DCD Save); its default is not read yet. The unit is switched off by its PMIC, a power-up: what the sensor learnt since the last save is lost.
- **Clear DCD and Reset** wipes all of it, the accelerometer's included.

**Measured** (ADR-023, the turret unit, 2026-12-07):
- Uncalibrated, at rest: the field reads 185.6 µT, about three times the Earth's, from something fixed near the sensor; both statuses 0, the accuracy estimate 180 degrees. The sensor says it cannot be trusted.
- The unit's screen, Bluetooth and Wi-Fi move the field by 0.4 µT at most, about a degree.
- The turret turning beside the unit did not move it; a slow drift of 0.9 µT in 4 minutes did.
- Not measured: whether the calibration takes the 185 µT out, how fast, on a rifle, and whether it survives a power-off.

**How good it must be:** the direction of fire enters the holds only through Coriolis; 20 degrees of error is 0.06 mil at 1320 m (ADR-023). The level's zero must not move by more than the 0.02 degrees it holds today.

## What we propose

### Who calibrates what

| | At the factory (owner) | By the user, on the rifle |
|---|---|---|
| The frame (up, the level's zero) | ADR-011's routine, as today | No |
| Accelerometer | Yes, if step 1 shows it needs it: the faces held still, before the frame routine | No |
| Gyroscope | | Yes: the rifle held still |
| Magnetometer | | Yes: the rifle turned about each axis |

**The user does not calibrate the accelerometer** (my recommendation). The level's zero is the frame calibration taken with the accelerometer's offsets as they were at the factory; a new offset moves the zero by as much (ADR-011 measured 0.05 to 0.1 degrees). And a rifle cannot be held on 4 to 6 faces: upside down, muzzle straight up and down. The cost: an offset that drifts with age is not corrected in the field. The other way, the user calibrating it too, would ask for a new rifle zero after every calibration and makes the zero depend on how well the user did it.

**The magnetometer is calibrated on the rifle,** because the barrel, scope and rail turn with the unit and calibration takes out only what turns with it. A unit moved to another rifle needs it again.

### The routine (the user's)

Offered where it matters, not at start-up: where a bearing is used (the direction of fire, ADR-023 step 7b) the state shows, "Compass not calibrated" with the way to the routine; and in Settings.

1. **"Unload the rifle."** Away from vehicles and steel.
2. **Hold still:** the rifle on its bipod or a rest, 3 seconds (the gyroscope).
3. **Turn:** cant left and right, muzzle up and down, turn around and back, about 2 seconds each (the magnetometer). The screen shows each move done, beeps as ADR-011's routine does, and the field and the sensor's status as they settle.
4. **Pass** when the magnetometer's status is 2 or more and the field's strength holds steady while turned (its spread within a few µT; the figure set from step 1). Then the calibration data is saved in the sensor (Save DCD), and a record kept in our NVS: the date and the field's strength.
5. **Fail** offers Again; the old calibration stays.

### In use

- **The magnetometer's calibration is off outside the routine,** and periodic saving is off. A steel barricade or a vehicle at a match would otherwise be learnt as part of the rifle, with jumps, and saved. What the routine saved is what is used.
- **The gyroscope's calibration stays on,** as today; the routine's still step and the save give it a good start after every power-up. Whether to do more about the runaway is decided from step 1's measurement, not assumed: on the turret turning it off stopped the runaway, but on a still desk switching it at run time left the sensor drifting until a restart (ADR-019).
- **A calibration that no longer fits shows itself:** when the field's strength moves well away from the one recorded (another rifle, or a field nearby), the bearing is marked as not trusted, with the way to the routine.
- **Stored:** the sensor's own flash keeps the calibration data; our NVS keeps the record in a namespace of its own. No existing stored layout changes.
- **Never Clear DCD:** it would wipe the factory's accelerometer calibration too.

### Not in this ADR

- The direction of fire on the stage card (ADR-023 step 7b), its own ADR after this one.
- The mount's own misalignment (the screen's normal against the bore): a few degrees of yaw is well inside the 20 degrees; a few degrees of pitch changes a hold at 5 degrees uphill by about 0.04 mil at 1000 m.
- The sensor's turntable self-calibration (SH-2 6.4.10): made for a device turned on a turntable, not a rifle.

## The steps, each proven on a unit before the next

0. **The owner's checks carried from ADR-023:** step 4 on a unit (each swing from A against a known turn, and right is right); which way is up for the shot's angle. A check that fails is a bug, fixed as such.
1. **Measure, before building any screen** (remote control only: `compass`, plus commands to save the calibration data and read the periodic-save setting):
   - **By hand, off the rifle:** the unit on wood or plastic, a metre from metal, turned as the routine would. Whether the status reaches 2 or 3, how long it takes, whether the field comes down to the Earth's at the site (the model value for the place) and holds steady all the way round.
   - **Switched off and on:** whether the calibration comes back, with and without Save DCD.
   - **The gyroscope left as it was:** switching the gyroscope's calibration at run time once left the sensor drifting until a restart (ADR-019: 8 to 43 mil a minute against 0.02 before). Switching the magnetometer's on and off (as `compass` does) must not do the same: the still heading's drift before and after, on a still desk.
   - **The level's zero:** the same placement before and after a calibration and a save, within 0.02 degrees.
   - **The accelerometer at the factory:** its offsets on the faces, to decide whether the factory routine needs a faces step.
   - **On the owner's rifle:** the same, then bearings to a few landmarks worked out from a map.
2. **The routine** (its screens drawn as a board first, for the owner): the page, the moves, the beeps, the save and the record; the state where a bearing is shown.
3. **If step 1 says so,** the accelerometer's faces step in the factory routine.

## How the unit shows it works

- After the routine on the owner's rifle, every landmark's bearing within 20 degrees of the map's. How much closer is recorded, not a gate.
- The field's strength after calibration near the Earth's at the site and steady all the way round.
- The calibration still there after the unit is switched off and on.
- The level's zero unchanged by the routine, within 0.02 degrees.
- `scenario state_change` passes; snaps of the routine in both rotations.

## Open for the owner

- The split: the user calibrates the gyroscope and the magnetometer, not the accelerometer.
- The magnetometer's calibration off outside the routine (the saved one used as it is), rather than learning all the time.
- Where the routine is offered: where a bearing is shown, and in Settings.
