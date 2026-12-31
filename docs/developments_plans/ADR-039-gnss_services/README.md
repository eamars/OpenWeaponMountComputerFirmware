# ADR-039: what the GNSS module's receiver and barometer are good for

Status: **Open**, approved by the owner 2026-12-31 and built the same day; what is left is outdoors and in the closed case
([progress](progress.md)). The module's compass is [ADR-038](../ADR-038-station_compass/README.md), which needs nothing from here.

## What we want

The satellite receiver switched on and off by the shooter, seen in the status, and its position used where it saves typing.
With no module, every page and every hold is exactly as today.

## Owner's direction

- 2026-12-21: "later ADR will include the actual GNSS integration."
- 2026-12-29: the module brings the station to what the rifle's unit does, "so no functional change is expected": set aside.
- 2026-12-31, the module fitted: "1. Turn on and off of GNSS (not the magnetometer) in the menu, and quick power menu.
  2. Add GNSS to the right handside of the status screen. And perhaps show the live status when on? 3. Check the GNSS
  functionality, and consider the deeper integration, for example, adding the location, latitude information etc."
- 2026-12-31, on the design: "Add the barometer. All of the design, plus station pressure from the module when weather is
  by hand."

## What we know

- **Measured on the owner's Tab5, 2026-12-31: the receiver is connected to nothing.** Not a byte in two minutes, and none
  of the four pins its switch can choose is held high, as an idle serial line is. M5Stack ships the module with all of its
  PPS, TX and RX switches off (the owner's, untouched, in a photo). For a Tab5 it takes **TX 1 and RX 1 to ON**, G6 and G7,
  by the [schematic](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/561/SCH_Module_GNSS_V1.0.pdf). PPS stays off.
- **The compass beside it works without them,** and without the bus's 5 V. The receiver is on the same 3.3 V by the drawing.

- **The receiver**, a u-blox NEO-M9N ([datasheet](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/products/module/4Relay%20Module%2013.2_V1.1/NEO-M9N-00B.pdf)):
  half its fixes within **2.0 m** in the open (M5Stack's page says 1.5); a first fix in 24 s from cold with strong
  signals, 2 s when it remembers the sky. It reports its own estimated error, jamming and spoofing.
- **It forgets overnight.** Its memory is held by a 0.22 F capacitor, about **1.6 hours** at the datasheet's 45 µA; M5Stack
  calls it a battery. Every match day starts cold.
- **A bad fix looks like a good one.** Indoors, [the example on a real Tab5](https://github.com/Sudrien/m5tab5_esp_idf_m135_examples)
  gave 1885 m of altitude for minutes, steady, for a place at about 270 m, on five satellites.
- **Power:** 36 mA while tracking, 0.12 W, against the Tab5's 2.5 W or so (14.8 Wh, "about 6 hours", M5Stack): about 5%,
  15 to 20 minutes of a day. The antenna is separate, on 1 m of cable; how well it hears inside the case is not known.
- **The barometer**, a BMP280 ([datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp280-ds001.pdf)):
  within 1 hPa, another 1 hPa a year, up to 2 from soldering. Its thermometer reads the warm case, not the air.
- **What the station has already:** a clock chip that keeps the time while it is off, set by Wi-Fi or by hand; the
  latitude, from the Kestrel or typed; the weather from the Kestrel or by hand; each target's range from the match file.
- **What the holds take:** temperature, station pressure, humidity, latitude. The direction of fire counts as north, on
  both devices. No position and no true north.

What each is worth to a hold, from [`service_numbers.py`](service_numbers.py) (a 6.5 Creedmoor at 800 m, within 0.1 mil
of a [published card](https://taluscamo.com/tools/zero-target-builder/6-5-creedmoor-140gr-eld-match-100-yard-zero/dope-card.pdf);
the .22 LR read off [a chart](https://longrangescience.com/22-lr-ballistics/)):

| Off by | Hold moves, mil |
|---|---|
| Pressure, 1 hPa; 3 hPa (the size of the barometer's own errors) | 0.003; 0.01 |
| Pressure, the sea level's typed for a range 300 m up (35 hPa) | **0.11** |
| Temperature, 10 °C | 0.09 |
| Latitude, 1° | 0.001 |
| Latitude, not given at all (Auckland) | 0.05 across |

Two places marked one after the other, each with its own 2.0 m:

| Apart | Range off by (95%) | That is, mil | Bearing off by (95%) |
|---|---|---|---|
| 100 m | 4.7 m | .22 LR 0.27 | 2.7° |
| 200 m | 4.7 m | .22 LR 0.33 | 1.3° |
| 800 m | 4.7 m | 6.5 Creedmoor 0.07 | 0.3° |

Standing still and averaging helps less than it seems: a receiver's error wanders over minutes, not from second to
second. By how much here: not known, measured in the first hour.

## The services, by worth against cost

| # | Service | For whom | What it is worth | Cost and risk | Then proposed |
|---|---|---|---|---|---|
| 1 | **Station pressure** from the barometer | A shooter with no Kestrel | Ends the one mistake that shows, the sea level's pressure typed: 0.11 mil | Small: one reading on a bus already used. The temperature must still be typed | **Do** |
| 2 | **Latitude**, filled in when neither the Kestrel nor the shooter gave one | The same | 0.05 mil at 800 m, once; a field fewer to type | Small, once there is a fix | **Do** |
| 3 | **The time** with no Wi-Fi | A station whose clock chip lost its power | Right stamps in the match's record. The clock chip already keeps time, so rarely | Next to nothing with 2. The time zone stays a setting | **Do**, with 2 |
| 4 | **North from two marked places**, 100 m or more apart: stand at each, then aim from one at the other | Whoever doubts the compass | **A better north than the compass's**: 2.7° at 100 m and 0.7° at 400 m, against 6.6° (ADR-038), with no iron in it. The best check of the compass there is | Medium: one page, a walk, and the declination (below) | **Later**, first if the compass disappoints |
| 5 | **Range and bearing to a place walked to** | Whoever sets out their own targets | A centrefire's range at 800 m to 0.07 mil. **Not good enough for a .22**, 0.3 mil: a tape or a rangefinder is | Medium: the same page as 4. Never by walking in front of a live firing point | **Later**, with 4 |
| 6 | **A place kept for a match's firing points** | A shooter back at the same range | The stage in front of you opened by itself; old bearings found again | Medium. Stages closer than about 10 m cannot be told apart, and the wrong one opened is worse than none | **Later**, if asked for |
| 7 | **Course while walking**, against the compass | The compass | A gross error noticed: about 2° a reading, plus how straight the station is carried | Medium; needs the declination; 4 does it better | **Do not** |
| 8 | **Position, time or weather to the rifle and the timer** | | The rifle gets its holds worked out; the link keeps the time of day off it on purpose | Three devices' work | **Do not** |
| 9 | **Altitude** | | The holds take the pressure, and altitude is its poorest number | A wrong one looks right | **Do not** |
| 10 | **Faster first fix** (u-blox's assistance) | | 24 s to a few, once a day | An account and a network at the range | **Do not** |
| 11 | **PPS**, the exact second | | Nothing here needs better than 0.1 s | Three switches and a pin | **Do not** |

**The declination** is only for 4, 5 and 7: a course over the ground is from true north, everything the station shows is
from magnetic, and in New Zealand they are 19° to 27° apart
([WMM2025](https://geomag.bgs.ac.uk/data_service/models_compass/wmm_calc.html)). It is worked out from the
position and the date by the World Magnetic Model, whose present numbers end with 2029. **The holds need none of it:**
they depend only on the angles between the wind and the targets.

## What we do

The screens are [board 35.35](../ADR-035-planning_station/boards/proposal_boards.py). In this order:

1. **The switch.** GNSS is a fourth row in the status corner's sheet and a group of its own in Settings, one setting, kept
   over a restart. On, the receiver tracks; off, it is put to sleep (0.36 mA: its supply cannot be cut). The compass is not
   touched by it. On to begin with; asleep too while the station's screen is dark.
2. **The status line,** in the corner's free place; a page that also shows Wi-Fi or an agent there gets a third column. Grey with a slash: off. Orange: searching.
   Green with waves: a position held, and in place of its name how good it is, "±4 m".
3. **Settings, GNSS** shows what was read: position, height, accuracy, satellites, time. Nothing uses the height: it is the
   receiver's poorest number, and the holds take the pressure.
4. **The latitude,** where the Kestrel gives none and none is typed. A value typed and deleted is the module's again. Weather says "Latitude • GNSS"; the holds and the
   agents get it as any other, to 0.1°.
5. **The clock,** set by it when Wi-Fi has not. The time zone stays a setting.
6. **The station pressure,** from the module's barometer, while the weather is by hand and none is typed: "Pressure •
   barometer". It needs neither the receiver nor its switches. No correction is offered: its own errors, some 3 hPa, are
   0.01 mil.

**A position is good** with a 3D fix the receiver holds good, at least six satellites, its own error under 50 m, and no
strong jamming or spoofing reported. The draft said 10 m: under a roof the first real one was good to 20 m, and what uses it,
the latitude to 0.1° and the time, needs far less. The status shows how good it is, so 20 m is not taken for 2. Anything less is "No position yet", never a number. The last good latitude is kept for the next start.

**In the code:** `components/gnss_module/gnss_receiver.c` reads the receiver's own messages (UBX), with no ESP-IDF call, so
a PC runs it; `services/st_gnss_esp.c` has its serial line and its task. G35 is left alone: it is a boot pin.

**With no module:** no row, no line, no group. **With its switches off,** as it is delivered: the row and the page say
"set its switches TX 1 and RX 1 to ON". Pulled while running: the values stay, with their time.

**Privacy.** A position says where the owner lives and shoots.
- The exact position is on its own page and nowhere else: not kept on the card, not in the match files or the log, and not
  in the agents' interface or the remote control's replies (a picture of that page, asked for with `snap`, shows it). The latitude there is rounded to 0.1°, about 11 km.
- A service that keeps places (4 to 6) asks for its own decision on this.

## How the station shows it works

- **On the PC:** the reader fed made-up streams: a good fix, a confident bad one, a jammed one, a stream cut in the
  middle, bytes lost.
- **Indoors:** bytes arrive, and the page says "No position yet", or a right one; never a wrong one.
- **The barometer** beside the Kestrel's pressure: within 3 hPa.
- **Outdoors after a night, Wi-Fi off:** the line green within two minutes, the latitude in Weather, the clock right.
- **Off:** no more messages within a second; on again, back within ten. The compass reads the same either way, which also
  says whether the receiver's radio moves it.
- **In the closed case,** the antenna in its pocket: the same accuracy as out of it, or what it costs, written down.
- With no module, every page as before.
- Searched for the exact position after a day's use: not on the card, in the log or in the agents' interface.

## Not in this ADR

- A map, a track, a speed.
- Holds from true north or a true direction of fire: the unit does not either, and the two must agree.
- The temperature from the module: it reads the case.
- The module's slot for an M5Stamp, and its motion sensor and compass (ADR-038).
