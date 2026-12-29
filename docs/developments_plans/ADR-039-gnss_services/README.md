# ADR-039: what the GNSS module's receiver and barometer are good for

Status: **Draft**, set aside by the owner's direction (2026-12-29): the module brings the station to what the rifle's unit
does, "so no functional change is expected", and everything here would be new. None of it is planned; it is kept as the
answer to what the receiver would be worth. The module's compass is [ADR-038](../ADR-038-station_compass/README.md),
which needs nothing from here.

## What we want

To know, before building anything, which services the position, the time and the air pressure are worth on the planning
station, and which are not. With no module, every page and every hold is exactly as today.

## Owner's direction

- 2026-12-21: "later ADR will include the actual GNSS integration."
- 2026-12-29: a proposal for using GNSS for better services, before the module is here.
- 2026-12-29, on this proposal: the GNSS change is to "bring up the level of support for Station to the same as the rifle
  mounted OWMC unit, so no functional change is expected."

## What we know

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

| # | Service | For whom | What it is worth | Cost and risk | Proposed |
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

## What we would do

If the owner takes it up again, 1 to 3 only, in this order:

1. **The pressure.** It shows where the pressure is now, on the Weather page, marked "station", used only while the
   weather is by hand and until a pressure is typed; one typed wins. The Kestrel's own always wins. Held first against
   the Kestrel for a day, in and out of the case: within 3 hPa it stands, with no correction to set.
2. **The receiver, for one fix.** On at the station's start, then put to sleep (0.36 mA: its supply cannot be switched)
   once it has a good fix or after five minutes, woken when a page asks. It gives the latitude, rounded to 0.1°, and the
   time, when nothing better has.
3. **A fix is good** with a 3D fix, its own error estimate under 10 m and no jamming or spoofing reported. Anything less
   is "No position yet", never a number.

**In the code:** the receiver talks on its own two pins (G7 in, G6 out, 38400 baud), clear of all the station uses; one
message of its own binary form (UBX NAV-PVT) carries position, error, time and speed together, so there is no NMEA to
join up; jamming and spoofing come in others. The reader of it is one file with no ESP-IDF call, run on a PC too. The
switches that choose the pins cannot be read by the station: the wrong setting is the same as no receiver. G35 is left
alone: it is a boot pin.

**With no module, or none that answers:** the pressure, latitude and time are given as today and nothing mentions a
module. Pulled while running: the last values stay as values, with their time, like any reading that grows old.

**Privacy.** A position says where the owner lives and shoots.
- The exact position is not kept on the card, not in the match files or the log, and not in the agent's interface or
  the remote control's replies. The latitude there is rounded to 0.1°, about 11 km.
- A service that keeps places (4 to 6) asks for its own decision on this.

## Built without the module

- **Now:** the reader, on a PC, fed recorded and made-up streams: a cold start, a good fix, the confident bad one above,
  a jammed one, a stream cut in the middle, silence. The rules of who wins (the Kestrel, typed, the module). The Weather
  page's pictures. On the Tab5, `gnss pretend <lat> <accuracy m>|off` and `baro pretend <hPa>|off`.
- **Only with it:** that data arrives on G7 with the switches as delivered; the time to a first fix from the bag, with
  the antenna in the case and out; how far a fix wanders in 10 minutes; the barometer beside the Kestrel, warm and cold;
  whether the receiver's radio side moves the compass (with ADR-038's [commissioning](../ADR-038-station_compass/commissioning.md), step 5).

## How the station shows it works

- With no module, every page as before.
- With no Kestrel and Wi-Fi off, the station switched on outdoors after a night: latitude and time there within two
  minutes, the pressure at once.
- The pressure within 3 hPa of the Kestrel's over a day in the case.
- Indoors: "No position yet", or a right one; never a wrong one.
- Searched for the exact position after a day's use: not on the card, in the log or in the agent's interface.

## Not in this ADR

- A map, a track, a speed.
- Holds from true north or a true direction of fire: the unit does not either, and the two must agree.
- The temperature from the module: it reads the case.
- The module's slot for an M5Stamp, and its motion sensor and compass (ADR-038).
