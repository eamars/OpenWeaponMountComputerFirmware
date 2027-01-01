# ADR-038: the station aims as the rifle's unit does, with the M5Stack GNSS module's compass

Status: **Built**, closed by the owner 2026-12-29 before a module arrived. Built and proven without one
([progress](progress.md)): on the PC against a pretend module, on the Tab5 with none and with a made-up one. The owner took the
first module into use 2027-01-01 ([what it showed](progress.md#the-first-module-2027-01-01)).

## What we want

With the module fitted, the station finds its directions as the rifle's unit does: the same steps, the same rules, the
same words. Nothing the unit does not do. With no module, it works as today.

## Owner's direction

- 2026-12-21: "I need this add on for the IMU, but later ADR will include the actual GNSS integration."
- 2026-12-23: "I will add the m5 stack GNSS module later, so the wind bearing and directional measurement can be
  performed using the IMU and magnetometer later. The design should support both manual, and automatic measurement."
- 2026-12-29: plan it before the module is here; its main use is the magnetometer, for targeting as the rifle's unit
  does; and say what happens when the module is not there.
- 2026-12-29, on the first draft: "The operational logic should align with the OWMC rifle unit. You are not re-inventing
  the wheel for station." The change brings the station "to the same as the rifle mounted OWMC unit, so no functional
  change is expected." And no calibrating again for a changed battery: that is not common for this kit.
- 2026-12-29: "Yes fix. Unfortunately GNSS module is still on the way, so you shall do as much as you could while
  maintaining the no GNSS compatibility."
- 2026-12-29, once that was built: "The GNSS module will not arrive anytime soon, so I'm more than happy for you to close
  the ADR. Once the GNSS arrives will let the next agent to commission the unit."

## The unit's rules, and the station before this ADR

Read in the unit's code (`resolver_aim.c`, `ballistics.c`, `compass.c`, `compass_calibration_view.c`; ADR-025 to ADR-027)
and in the station's (`st_ranges_page.c`, `st_wind.c`, `st_board_esp.c`).

| | The rifle's unit | The station before | With this ADR |
|---|---|---|---|
| **North** | Read from the compass once, at the first target set on a stage with none aimed | Typed on the North page | As the unit. The North page stays for typing it |
| **Turns between targets** | The gyroscope, never the compass | The same | The same |
| **After a restart** | An aimed target lines the directions up again: "Aim T1 as before, tap Set". One not aimed waits: "Aim T1 first" | **Nothing: a new aim is kept beside the old ones, counted from another zero, with no word** | As the unit, with or without a module |
| **A target aimed again** | Only its own direction changes | The same | The same |
| **The wind, aimed into** | Its direction is kept, with the speeds as they were, until the shooter aims again, gives it by hand, or takes the Kestrel's | The Kestrel's next new wind replaces it by itself | As the unit: until the shooter aims, types or picks Read. After Read it follows the Kestrel, as now |
| **Bearings shown** | Magnetic, no declination; not used by the holds | The same | The same |
| **Not calibrated** | The bearing as the sensor gives it, under it "Compass not calibrated" | No compass | As the unit |
| **Held too steep** | "Hold the rifle level" | No heading is checked for | As the unit: "Hold the station upright" |
| **A field that has changed** | Only on the Compass page: "Field off the recorded", at 15 µT | No compass | As the unit |

**The restart row was a fault in the station,** found in this comparison: after a restart, T3 aimed beside T1 and T2 from
before got a wrong direction, and so a wrong wind hold. Putting it right found two more of the same kind, each a direction
counted from one zero and used from another; all three are [fixed](progress.md#faults-found-and-fixed), module or not.

**The calibration** is the unit's routine, screens and words, in Settings, Motion sensor (board 35.33):
- "Unplug the charger" first; then set down for 3 s, then the three full turns (steering wheel, somersault, revolving
  door), each done at 330°, a beep between them, the field not read while it beeps.
- Judged once, and a failure says why and what to do: a mean over 80 µT is **Strong field** (Try again, Cancel or Save),
  under 20 µT **Weak field**; a spread over 2.5 µT, which is accuracy under Medium, is **Not steady**; the compass and the
  motion sensor more than 15° apart, or no calibration in the readings, is **Did not settle**.
- **Then one more turn, the station's own** (the owner, 2027-01-01; the unit has none): stood upright where it is used, still
  for 3 s, and turned all the way round. Its gyroscope says how far the bearings should have gone; what turns with the station
  is taken into the offset, and Pass says how well they held. Over 20° is **Not steady**. Why:
  [the first module](progress.md#the-first-module-2027-01-01).
- The set-down gives the zero of both gyroscopes, the module's and the Tab5's own (the owner, 2027-01-01), kept with the
  pass. So the station is ready when the module is taken off.
- A failure keeps the old calibration. It learns at no other time, and nothing asks for it: no pop-up, nothing at start.

## What we know of the module

Read off M5Stack's schematics of [the module](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/561/SCH_Module_GNSS_V1.0.pdf)
and [the Tab5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf), the station's code, and
[an ESP-IDF example run on a real Tab5 with the module](https://github.com/Sudrien/m5tab5_esp_idf_m135_examples) (MIT).

- **On the station's internal I2C bus**, shared with the touch, the sound, the battery's meter and the clock: a BMI270
  (accelerometer and gyroscope) at 0x69 or 0x68, by switch SW4, and a BMP280 (barometer) at 0x76. The BMM150
  (magnetometer) is on a private bus behind the BMI270 and never answers a scan.
- **The Tab5's own BMI270 is at 0x68.** With SW4 at 0x68 two chips answer as one, and what is read is both mixed.
  M5Stack's own example uses 0x68, so a new module may come set that way. **A module plugged in today with that setting
  would spoil the station's aim without a word.**
- **Power:** by the drawings every part of the module runs from the bus's 3.3 V, always on, and the switched 5 V is not
  needed. The example's author says the module is dead without it. Not settled until a module is here.
- **The magnetometer is reached with Bosch's drivers** (BSD-3-Clause); the example's own code for the private bus failed
  every time, and Espressif's BMI270 driver, which the station uses, has no way to that bus. The two do not link
  together as they are: both define `bmi270_config_file` (the same 8192 bytes); one is renamed at compile.
- **Bus time:** field, acceleration and rotation in one read of 20 bytes, about 0.55 ms, 3% of the bus at 50 a second.
- **The station's own field:** on that Tab5, +36, +36, +18 µT, as much as the Earth's itself. The calibration takes it out.
- **The battery is next to the module,** and its cells are magnetic. On the unit, charging moved the field from 56 to
  137 µT (ADR-026), hence "Unplug the charger". How much the Tab5's battery, charging and backlight move it: not known.

### How good the compass can be, worked out on a PC

The unit's sensor, a BNO085, calibrates itself and gives a heading and its accuracy. The module's two chips give only
readings, so the station works these out: the one part with no code on the unit to share.
[`compass_sim.py`](compass_sim.py) runs it over the Earth's field
([WMM2025 from BGS](https://geomag.bgs.ac.uk/data_service/models_compass/wmm_calc.html)) and the datasheets' errors
([BMM150](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmm150-ds001.pdf),
[BMI270](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf)).

| Heading error, degrees | RMS | 95% within | Worst |
|---|---|---|---|
| Not calibrated | 83 | 158 | 179 |
| The three full turns: offset only | 2.3 | 4.5 | 6.2 |
| The three full turns: offset and shape | 0.2 | 0.4 | 0.9 |
| **In use, Auckland** (magnetometer 1 µT off, accelerometer 20 mg off) | **3.4** | **6.6** | **12.6** |
| **In use, Christchurch** | **4.1** | **8.0** | **14.8** |
| The station's own field moved 5 µT since the calibration | 6.9 | 11 | 12 |
| Moved 10 µT | 14 | 23 | 25 |

- **The unit's requirement is 20°** (ADR-023, ADR-025), how much closer is recorded. The station meets it.
- **Accuracy, in the unit's words,** comes from the calibration's spread: up to 1 µT is High (95% within about 6°),
  up to 2.5 µT Medium (within 20°), more is Low. The unit's 5 µT alone would pass 41°; there the BNO085's own accuracy stops it.
- **An error costs a hold nothing** as long as the targets and the wind are aimed, or the wind is the Kestrel's: they turn
  together. Only a wind typed as a bearing meets it: 0.13 mil for 5° in 4 m/s, a 6.5 Creedmoor at 800 m.

## What we do

1. **The unit's rule after a restart,** and the wind kept until the shooter changes it. No module needed; first.
2. **The module as a motion source,** first in `SOURCES[]`: its BMI270 and BMM150 together, or not at all. A source also
   gives the field, and has its own `gyro_zero` (one is kept for all today). Bosch's two drivers go unchanged into
   `devices/station/components/`.
3. **The heading,** in one file with no ESP-IDF call (`st_compass.c`): the fit (offset and shape), the heading averaged
   over a second, its accuracy.
4. **North from it** at the first Set of a stage with none aimed. The last given wins: one typed stays until another is
   typed, or the station starts again. The North page says how it was given, "compass" or "typed", as it does now.
5. **The routine and what the compass knows,** the unit's at the station's size: board 35.33, built for the owner to try.

One thing the unit does not meet: the station holds a match's stages, the unit one. The directions are lined up with one
stage at a time; another with aimed targets asks for one of them first, as after a restart. A stage that has been lined
up stays so until the station starts again.

### What if the module is not there

| Case | How the station tells | What it does |
|---|---|---|
| Never fitted | No answer at 0x69 or 0x76, asked once at start | As today; nothing about a module anywhere |
| Fitted later, while off | Answers at the next start | As the unit before its first calibration: "Compass not calibrated" |
| Taken off between starts | No answer | As today. The stages' directions stay; an aimed target lines them up. The calibration is kept for its return |
| Pulled while running | 10 reads fail in a row (0.2 to 0.5 s) | The Tab5's own sensor takes over; as the unit when its sensor restarts, "Aim T1 first" |
| Its motion answers, its magnetometer does not | The setup fails, or 2 s go by with no new reading | As with no module; Settings, Motion sensor: "GNSS module: its compass does not answer" |
| SW4 at 0x68 | 0x76 answers and 0x69 does not | No direction is measured, the readings being two chips' mixed: "GNSS module: set its switch to 0x69", there and on Aim |

It is plugged and pulled with the station off: it is on the station's own 3.3 V.

### Building it without the module

What each of these showed is in [progress](progress.md).

- **On the PC:** `st_compass.c` held to `compass_sim.py`'s numbers; and a pretend module under Bosch's real drivers,
  register by register, which can be missing, half there, at 0x68, or stop after n reads: every row above, run.
- **On the Tab5:** the asking at start, with nothing changed; the restart rule by hand; and `compass pretend <deg>|off`, as
  `power pretend`: the field a module would read with north that way, turned with the station's real motion, so Aim and
  the routine are walked by hand.
- **Only with a module:** that it runs without 5 V; which way its axes point; its offsets and noise in the station; what
  charging, the backlight and the radio do to it; the routine by hand with the whole kit. Step by step, with what to expect
  and where to put it right: [commissioning.md](commissioning.md).

## Measured on the Tab5 with no module fitted

2026-12-29, on the owner's Tab5 with its keyboard on: a throw-away build of the station with a command that asks the bus,
each address 20 times, more than once.

| What | P2 as it is | P2 high (5 V on) |
|---|---|---|
| 0x69, 0x76 and 0x77 asked | Never answered; 0.14 ms each, 0.66 at most | The same |
| The others: 0x68, 0x32, 0x40, 0x43, 0x44, 0x55 | Each answered every time | The same |
| Espressif's BMI270 driver started at 0x69 | `ESP_ERR_INVALID_RESPONSE` in 0.8 ms, no memory lost, one error line in the log | The same, 1.3 ms at most |
| Touch's task, keyboard, motion, sound | Answer | The same, over 45 s |
| Expander 0x43: registers 03, 05, 07, 0B, 0D, 0F | EF, 22, DD, FF, 10, 10 | EF, 26, D9, FF, 10, 10; then put back |

- **No module costs the start 0.3 ms:** the two addresses asked. Asked first, and the driver started only at an answer, the
  log stays clean.
- **The 5 V is off today:** P2 is an output, but its driver is off (07) and a resistor pulls it down (0D). Switching it on
  is two bits (05, 07), and harmed nothing here.
- Not tried: a finger on the glass and a key pressed with the 5 V on.

## How the station shows it works

- With no module: every page as before but for the restart rule and the wind's, by the PC's pictures and on the Tab5.
- The same stage aimed with the unit and with the station, step by step: the same words at the same moments, and the
  angles between the targets within 2°.
- Two targets aimed, the station restarted, a third aimed: it asks for the first, then all three agree with the map.
- Every row of the module's table, on the PC's pretend module.
- With the module: every landmark within 20° of its map bearing, as the unit's; how much closer is recorded.

What of these needs a module or a walk with one is in [commissioning.md](commissioning.md); the rest is
[shown](progress.md).

## Not in this ADR

- The receiver and the barometer: the unit has neither ([ADR-039](../ADR-039-gnss_services/README.md), set aside).
- Declination, a warning of a disturbed compass while aiming, calibrating again after a change of battery: the unit has
  none of them.
- Line up with the rifle (`heading` on the link): it stays as ADR-035 leaves it.
