# ADR-036: a shot timer on the M5Stack StopWatch

Status: **Draft**, not approved. Its screens are drawn as proposals on boards 36.0 to 36.5.

## What we want

A shot timer for the match: the range officer's timer at an IPSC stage, and the stage timer at a PRS stage. It runs on
the M5Stack StopWatch (SKU C152), a small round device, and it can be the planning station's timer (ADR-035, board 35.15).
Timing is its core. It is built so another discipline (Steel Challenge, IDPA, practice drills) is a few rows on the same
face, not a new device. Its beep and its listening are made the most of on this hardware: the codec, the speaker and
the microphone.

This ADR settles the screens first, on boards, then measures the hardware before anything is built. The beep's
loudness and whether the microphone can tell this bay's shots from the next bay's are the two things most likely to fail.

## Owner's direction

- 2026-12-18: "design the UI for the https://docs.m5stack.com/en/products/sku/C152 on a different canvas. The core
  function is the timer, but I want you to accommodate different shooting displine, optimized the onboard audio codec,
  and the speaker for beep. Initial function to support includes the IPSC shot timer, PRS shot timer."
- 2026-12-18, asked for a proposal to fit the timer into the system (the unit, the station): "Companion first", the
  shooter's own StopWatch that starts the unit on the officer's beep, before the squad's timer and the station.

## What we know

### The device (M5Stack's product page, checked 2026-12-18)

- ESP32-S3R8, 16 MB flash, 8 MB PSRAM. The page lists 2.4 GHz Wi-Fi only. The ESP32-S3 has Bluetooth LE, but the
  page does not say whether the board brings it out; checked on the device before the station link is planned.
- A 1.75 inch round AMOLED, 466 x 466 (CO5300, QSPI), with touch (CST820B). By its size and resolution that is 0.095 mm
  a pixel (266 ppi).
- From the front: a yellow button at 10:30 and a blue one at 1:30, both on the upper rim. A red power button is at about
  8 o'clock. The power button belongs to the power manager (M5PM1): as shipped, one press powers on or restarts the
  device, and two presses switch it off.
- Audio:
  - an ES8311 codec;
  - one MEMS microphone, part not named;
  - an AW8737A amplifier driving a 1 W, 8 ohm 1318 cavity speaker.
  - The amplifier and the codec's power are switched through an expander (M5IOE1).
- Other parts: a vibration motor, a BMI270 IMU, an RX8130CE RTC and a 450 mAh battery.
- Ports: an HY2.0-4P port (5 V, G10, G11) and a 14-pin expansion bus behind.
- The case: a magnet in the back and a lanyard hole. 52 x 52 x 15.5 mm, 39 g.

### The rules

**IPSC** (Combined Rules, January 2024):
- 8.3: the commands run "Load And Make Ready", "Are You Ready?", "Standby", then the start signal "within 1 to 4
  seconds" (8.3.3).
- 9.2.1: in Comstock the time stops on the last shot.
- 9.10: only the officer's timer gives the official time. A faulty timer means a reshoot.
- 9.7.1: the hit factor is the points over the time.
- USPSA has the same 1 to 4 s.

**PRS** (2026 rules):
- 3.3.6: the commands are "Stand by", then "Engage", the beep coming within 1 to 3 s, then "Time".
- 3.1.13: the officer uses a shot timer at every Pro and Regional stage.
- 3.3.11: a shot up to 0.3 s past the stage time counts.
- 3.7.1: the last shot's time within the time plus 0.3 s is the tie-break.
- The rules set no standard stage time; 90 s is their example.

### Other timers

- AMG Commander:
  - a fixed plus a random delay, up to 3 pars;
  - sensitivity 1 to 10, an echo gap from 0.10 s;
  - a beep of "105 dB, 1.5 kHz";
  - Bluetooth to PractiScore.
- CED7000:
  - a random 2 to 5 s start;
  - sensitivity in 8 levels, an echo filter of 0.02 to 0.09 s (default 0.08);
  - a beep of about 110 dB.
- CED8000:
  - a field mode that counts down a stage time;
  - "Virginia Count" marks shots after the time.
- Pocket Pro II: a random start, 1 to 4 s by default.
- MDT's Crush It: a stage timer seen by the shooter, warning at 2:00, 1:00, 0:30, 0:20 and 0:10.
- No maker gives the distance its dB figure was measured at.
- No round or watch-style shot timer was found, apart from Apple Watch apps. No timer scores the hit factor itself;
  PractiScore does it on the phone.
- What users complain of:
  - the next bay's shots counted;
  - suppressed rifles missed;
  - beeps not heard through electronic earmuffs, which compress above about 82 dB.

### What timers have in common, and connecting to them (survey, 2026-12-18)

Read from the makers' manuals and reviews: AMG Commander, CED7000 and CED8000, Pocket Pro II, PACT, Special Pie,
SG Timer 2 and GO, Kestrel KST1000, and the wrist timers (SHOTSYNC, Garmin apps).
- **What nearly every timer has:**
  - an instant or random start;
  - a par beep;
  - the total, first shot, split and count, with a review of each shot;
  - sensitivity and an echo gap;
  - the beep's volume;
  - an automatic power-off;
  - the time stopped on the last shot.
- **Rare, and valued:**
  - comparing strings (AMG, three side by side);
  - a large memory (Kestrel, 50 strings);
  - a countdown for the walkthrough (Special Pie, CED);
  - a listen ("spy") mode that starts on another timer's beep (CED, SG);
  - a remote display (CED's BigBoard);
  - weather sealing (Kestrel IP67, Special Pie IPX4);
  - vibration (wrist timers only).
- **No timer scores the hit factor itself;** PractiScore does it on the phone.
- **Bluetooth protocols documented by third parties:**
  - AMG: the Nordic UART service, ASCII commands, shots pushed in hundredths
    ([DenisZhadan/AmgLabCommander](https://github.com/DenisZhadan/AmgLabCommander));
  - SG's API v3.2: sessions, the beep's moment, each shot in ms, a shot list read back, and the par and the delay set
    remotely ([jkesseler/sg-timer-led-display](https://github.com/jkesseler/sg-timer-led-display));
  - Special Pie: start, stop and shots; it cannot be started remotely.
- **PractiScore** reads about a dozen timers (the string, every shot, the splits) and says a timer imitating another
  brand's protocol is not supported.
- **Starting other things:** CED has a 5 V pulse with its beep and an RF link to its display; SG and SHOTSYNC send the
  beep to Bluetooth earmuffs. The ESP32-S3 has no Classic Bluetooth, so this timer cannot send audio to earmuffs.
- **No hit sensor on steel** was found feeding a timer.

### Sound, from sources and one calculation

- The ES8311: a 24-bit ADC and DAC at 8 to 96 kHz, 100 dB SNR on the ADC. It has an ALC with a noise gate, and range
  compression on its output.
- MEMS microphones overload at about 110 to 120 dB SPL. A shot peaks at 148 to 174 dB at the shooter's ear and 149 to
  167 dB a metre to the side (Meinke 2017). So every shot near the timer clips its microphone. A level alone may not tell
  this bay's shot from the next bay's: the next bay's shot may clip it too.
- The ear is most sensitive at 2 to 5 kHz. Passive earmuffs cut high tones most: a Peltor Bull's Eye cuts 28 dB at 1 kHz
  and 38 dB at 4 kHz.
- Speakers of this size are rated 96 to 100 dB at 10 cm, which works out to about 87 to 90 dB at 30 cm (a calculation,
  not a measurement). The dedicated timers give 105 to 110 dB. **The beep may be too quiet; it is measured first.**

## What we do

1. **The boards, approved.** These are drawn as proposals:

   | Board | What it shows |
   |---|---|
   | 36.0 | The menu tree |
   | 36.1 | The face |
   | 36.2 | The IPSC timer |
   | 36.3 | The PRS timer |
   | 36.4 | The beep and the listening |
   | 36.5 | Settings, and when things go wrong |

   They are drawn by `boards/timer_boards.py` in the station's frame and with its board check, plus a check of its own:
   no words or targets off the round or under a button's word. They sit on their own canvas.

   - One face for every timer:
     - the battery at the top;
     - the one number that matters in the middle, with one line under it;
     - the timer's name at the foot, which opens its menu;
     - beside each button, on the rim, its job at that moment, in an arc of the button's colour.
   - A run is worked on the two buttons alone. Blue is the step forward (Start, Stop, Done). Yellow is the other way
     (Review, Back, and Hit while a PRS stage runs). Touch is for the review and the menus.
   - IPSC:
     - a random start of 1 to 4 s;
     - each shot heard shown as the latest shot's time, the count and the split;
     - the last shot is the time;
     - in review, any shot can be marked "Not a shot", and put back.
   - PRS:
     - a random start of 1 to 3 s;
     - the time left as a ring and as figures read from the rifle;
     - warnings at 30 s and 10 s;
     - "Time" called with a long beep;
     - yellow marks the spotter's hit;
     - a shot later than the 0.3 s grace is said apart.
   - The look is the unit's and the station's state language on black, in the station's IBM Plex Sans Condensed.
2. **The companion first** (boards 36.6 and 36.7, proposals). The shooter's own StopWatch, a third timer on the
   face ("Listen"), started by the officer's beep, whatever timer the officer uses:
   - **Arming:** the unit is armed as now, by a tap on a preset. Arming also arms the StopWatch, with the unit's stage
     time.
   - **The beep:** the StopWatch listens for the officer's beep, learned once a match (its tone and its loudness
     beside the shooter). A quieter beep from another bay passes by, and is counted on the screen.
   - **The start:** the StopWatch starts its countdown and the unit's together, back-dated by the time it took to
     recognise the beep.
   - **The record:** it keeps the shooter's own shots, the last shot's time and the time to spare.
   - **Nothing is lost:** every start the unit has today stays. A tap starts it when the beep was missed, and the
     StopWatch follows the unit. A hold on the bar arms it again after a false start.
   - **The link:**
     - the StopWatch connects to the unit's Bluetooth service, as the Kestrel and the station do;
     - only while the unit's timer is armed or running;
     - it is paired from the StopWatch, and the unit asks once before it takes the link.
   - **On the unit:**
     - one mark beside the band's time: orange while it listens, grey and slashed when the StopWatch is out of reach;
     - a StopWatch page under Settings › Stage, shown only while one is linked.

   The unit's side is its own ADR after this one. It is measured first: two Bluetooth links at once, and their memory.
   After the companion come the squad's timer and the station as the hub (35.15), which reads this timer and the
   commercial ones whose protocols are documented (AMG, SG, Special Pie).
3. **Measured before building**, on a StopWatch at a range, the owner holding it:
   - the beep's level at 1 m and at the shooter's ear, against a commercial timer if one is at hand;
   - the speaker's curve, as the tone finder will see it;
   - shots from this bay and the next as the microphone hears them, clipped or not, to see whether a level, a rise or a
     clipped length tells them apart.

   This starts when a StopWatch is at hand: there is none yet (2026-12-18), so until then only the boards are
   judged, and nothing is built.

   Each gives a verdict. If the beep is too quiet, the fallback is a louder beeper on the HY2.0 port, or the vibration
   for the officer. That is drawn only if needed.
4. **Where the code goes:** a project of its own in this repository, as the station's is (ADR-035), sharing its
   components. Decided with the owner before code.
5. **Built in order, each proven on the device:**
   - the companion: the beep learned and heard, the start sent to the unit, its own shots;
   - the IPSC timer: the beep and the shots on one codec clock, each string kept across a restart;
   - the PRS timer;
   - Sound and Listening, with the tone finder and the setting from the range;
   - the station's link, once the station's link is built.

## How the device shows it works

- Against a commercial timer on the same strings, the times of the last shots agree within a hundredth.
- A string with a known number of shots is counted right, and the next bay's shots are not counted, or the timer says
  it cannot tell them apart.
- The beep is heard through passive and electronic earmuffs at the shooter's place.
- A restart in the middle of a string keeps the shots heard so far.
- The companion starts the unit on an officer's beep within a tenth of a second of the officer's timer, and a beep
  from the next bay does not start it.
