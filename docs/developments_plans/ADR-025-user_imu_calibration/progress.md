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

- **Five boards** in [mockups/](mockups/), asked for by the owner in the format of ADR-023's, to serve later as the user manual. Also on a canvas (the same boards, for comments). Drawn before step 1's measurements, so every number that step 1 sets is marked open on the boards: the pass thresholds, the distances (the TruPulse's for now), when to ask to be redone, and how a failure keeps the old calibration.
- **Choices on the boards, for the owner:** a Compass row in Settings with its own page; the routine in portrait, as the factory routine; the moves named for the unit held upright (steering wheel, tip it over, a door), moving on by themselves with a beep between moves; saved when it passes, no Save button; "Field disturbed" shows no bearing rather than a wrong one.
- **Found while drawing:** keeping the old calibration on a failure depends on whether a pin reset saves the sensor's RAM (board 5), now the first thing step 1 reads.
