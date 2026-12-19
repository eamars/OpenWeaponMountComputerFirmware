# ADR-036: a shot timer on the M5Stack StopWatch

Status: **Draft**, not approved. Its screens are drawn as proposals on boards 36.0 to 36.9; 36.8 and 36.9 draw every state, what each button does in it, and what the timer keeps.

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
- 2026-12-19, after a review of the boards against the design rules: "Redraw. Also, I want you to design the
  workflow in terms of the flow chart, on what each button is assigned and how the internal state machine is tracked
  along with the design."
- 2026-12-19, on how the devices talk (ADR-035): one protocol for the unit, the station and the timer. The stage's
  time goes from the station to the timer; "In the absence of the station, the shot timer can communicate with OWMC on
  the rifle for synchronization". "Companion mode is the one I want to support." No Wi-Fi in the field, for power.
  This ADR and its boards brought in line with that link.
- 2026-12-19, on the girls' skins (ADR-028) for the station and the timer: real skins, each device's own setting
  ("Real skins, own setting"); where her picture goes, "I want you to be smart and creative on this. You can use the
  qwen image to generate more girls if needed. Xiaoman HID is also a project of storing those assets."; and the
  editions drawn for every board, "Everything, proposals too".

## What we know

### The device (M5Stack's product page, checked 2026-12-18)

- ESP32-S3R8, 16 MB flash, 8 MB PSRAM. The page lists 2.4 GHz Wi-Fi only. The ESP32-S3 has Bluetooth LE, but the
  page does not say whether the board brings it out; checked on the device before anything is built on the link,
  which is Bluetooth (ADR-035).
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
   | 36.4 | The beep and the microphone |
   | 36.5 | Settings, and when things go wrong |
   | 36.6 | The companion: started by the officer's beep |
   | 36.7 | The unit, started by the companion |
   | 36.8 | The states and the buttons: IPSC and PRS, and what the timer keeps |
   | 36.9 | The states and the buttons: the Companion, and its link |

   They are drawn by `boards/timer_boards.py` in the station's frame and with its board check, plus a check of its own:
   no words or targets off the round or under a button's word. They sit on their own canvas.

   - One face for every timer:
     - the battery at the top where a run can start, hidden from Start to the run's end;
     - the one number that matters in the middle, with one line under it; before there is one, a word in its place
       (Ready), never a time nobody shot;
     - the timer's name at the foot, which opens its menu;
     - beside each button, on the rim, its job at that moment, in an arc of the button's colour. No other yellow or
       blue is drawn, so an arc is always a button's.
   - A run is worked on the two buttons alone. Blue moves the run on (Start, Stop, Arm, and Done, Keep, Use it at a
     routine's end). Yellow is the screen's other button (Back, Review, Hit, Disarm, or the way to what would help).
     Where the time ends a run by itself (PRS, the companion), blue stops it only on a hold of 1 s: in PRS it is the
     twin of Hit, pressed on every call. Touch is for the review and the menus.
   - The states (36.8, 36.9): a timer is always in one state (Ready, Standby, Running; Armed for the companion), and
     the state alone says what the face shows and what each button does. One task owns the state and the run's
     record; the audio task, the buttons, the touch, the link and the timers post to it. The record is saved shot by
     shot; the state is not: a restart comes back in Ready with the run as far as it was heard.
   - A setting is kept the moment it is made; a number and a routine's result are kept on blue, and Back leaves
     them, as on the unit.
   - IPSC:
     - a random start of 1 to 4 s;
     - each shot heard shown as the latest shot's time, the count and the split;
     - the last shot is the time;
     - in review, a row opens the shot, which can be marked "Not a shot", and put back; its row stays, struck.
   - PRS:
     - a random start of 1 to 3 s;
     - the time left as a ring and as figures read from the rifle;
     - warnings at 30 s (the beep) and 10 s (the beep, and the figures in a tag; the ring stays white);
     - "Time" called with a long beep;
     - yellow marks the spotter's hit; in review, a row opens the shot, its call Hit or Miss, ticked;
     - a shot later than the 0.3 s grace is said apart.
   - Which timer is in use is a choice of three (IPSC, PRS, Companion) from the Timer row of every timer's menu.
   - The look is the unit's and the station's state language on black, in the station's IBM Plex Sans Condensed. The
     bar of what the microphone hears is one look everywhere: white counts, grey must not, orange is the line between,
     each mark named under it.
   - **Skins** (the owner, 2026-12-19): the unit's three, Standard, Claude and DeepSeek (ADR-028), chosen on the timer
     itself, in Settings › Screen; it does not follow the unit's or the station's. A skin changes the screen's
     colours by their role, as on the unit's dark screens (`TIMER_SKINS` in `boards/timer_boards.py`), with one rule
     of the timer's own: no yellow or blue is drawn but a button's arc, so Claude's gold and DeepSeek's blue stay off
     the screen (her orange line is Claude's orange, DeepSeek's mint). The buttons' arcs, the look-here tag, the green
     of a live link and the case are the same in every skin. Her face shows in one place only, Standby: while the
     timer waits for the beep, nothing on it is read, so her face, eyes closed, holds its breath with the shooter
     above the word. It is her expression set from XiaomanHID (the owner's desktop companion, the same two girls),
     under the same terms as her other pictures (`main/skins/README.md`). The editions draw every board in each skin
     (`docs/user_manual/editions/girl_boards.py claude|deepseek --timer`).
   - Two exceptions to the rules, on purpose:
     - the Microphone page shows its bar above the rows that change it, as the unit's Power page keeps its battery
       on top;
     - the unit asks before a StopWatch links, though Forget undoes a link: a link lets another device start the
       timer. It asks only while its timer is not armed.
2. **The companion first** (boards 36.6 and 36.7, proposals). The shooter's own StopWatch, a third timer on the
   face ("Companion"), started by the officer's beep, whatever timer the officer uses:
   - **Arming:** the unit is armed as now, by a tap on a preset. The unit and the StopWatch share one armed state:
     arming or disarming on either moves both, and the StopWatch takes the unit's stage time. The unit owns it; with
     no unit linked, the StopWatch is its own.
   - **The beep:** the StopWatch listens for the officer's beep, learned once a match (its tone and its loudness
     beside the shooter). A quieter beep from another bay passes by, and is counted on the screen.
   - **The start:** the StopWatch starts its countdown and the unit's together, back-dated by the time it took to
     recognise the beep.
   - **The record:** it keeps the shooter's own shots, the last shot's time and the time to spare.
   - **Nothing is lost:** every start the unit has today stays. A tap starts it when the beep was missed, and the
     StopWatch follows the unit. A hold on the bar arms it again after a false start.
   - **The link** is the OWMC link, one protocol for the unit, the station and the timer, defined in ADR-035's
     [link.md](../ADR-035-planning_station/link.md):
     - the StopWatch reaches for the unit, and the unit only waits to be reached;
     - once linked, the two connect whenever both are awake and in reach, and stay connected: a connection kept
       costs less than finding each other again. A dark unit is out of reach;
     - it is linked from the StopWatch, which shows its own name while it asks; the unit asks once before it takes
       the link, and either end can forget it;
     - the unit owns its stage timer (the link's `countdown`): the StopWatch asks it to arm, to start from the
       beep's moment, to stop and to disarm, and shows what the unit tells;
     - with a unit linked and in reach, the StopWatch's stage time is the unit's; with none, the station's stage
       gives it; with neither, its own setting.
   - **On the unit:**
     - one mark beside the band's time: orange while it listens, grey and slashed when the StopWatch is out of reach;
     - a StopWatch page under Settings › Stage, shown only while one is linked.

   The unit's side is its own ADR after this one. It is measured first: two Bluetooth links at once, and their memory
   (ADR-035's step 6 measures the unit's memory with the link open). It can be proven before a StopWatch is at hand,
   with a PC playing the timer (ADR-035's `link_run.py`).
   After the companion come the squad's timer and the station (35.15): the timer's runs go to the station over the
   same link, with no device as the hub. A commercial timer whose protocol is documented (AMG, SG, Special Pie) would
   join as a timer through an adapter on the station; not supported for now (the owner, 2026-12-19).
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
   components, the link's `components/owmc_link` among them. Decided with the owner before code.
5. **Built in order, each proven on the device:**
   - the companion: the beep learned and heard, the start sent to the unit, its own shots;
   - the IPSC timer: the beep and the shots on one codec clock, each string kept across a restart;
   - the PRS timer;
   - Sound and Microphone, with the tone finder and the setting from the range;
   - the timer's side of the link to the station (its runs, the stage's time), once ADR-035's link is built.

## How the device shows it works

- Against a commercial timer on the same strings, the times of the last shots agree within a hundredth.
- A string with a known number of shots is counted right, and the next bay's shots are not counted, or the timer says
  it cannot tell them apart.
- The beep is heard through passive and electronic earmuffs at the shooter's place.
- A restart in the middle of a string keeps the shots heard so far.
- The companion starts the unit on an officer's beep within a tenth of a second of the officer's timer, and a beep
  from the next bay does not start it.
