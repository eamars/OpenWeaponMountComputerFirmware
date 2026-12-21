# ADR-036: a shot timer on the M5Stack StopWatch

Status: **Draft**, not approved. Its screens are drawn as proposals on boards 36.0 to 36.10; 36.8 and 36.9 draw every state, what each button does in it, and what the timer keeps. Step 4 is under way at the owner's asking (2026-12-21): what is built is in [progress.md](progress.md).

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
- 2026-12-21, on step 4: "Can you start to work on the LVGL emulator, and the preliminary firmware? For the actual
  performance you can estimate based on Xiaoman HID project. The hardware will be available today, so I want you to
  make sure the hardware is available, you can get your hands on immediately."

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

### The StopWatch, from M5Stack's own code (checked 2026-12-21)

M5Stack's board support for the StopWatch (M5GFX's board spec and its power-on, M5Unified's power manager, expander,
speaker and microphone classes) gives what the product page does not. Not yet checked on a device.
- **The panel** is driven as 468 x 468 from its 6th column: the CO5300 takes a window only from an even column and
  row. The round, 466 across, is its middle. Its tear signal is on GPIO 38.
- **The touch** is one of two chips, found at start: a CST816S at 0x15, reporting on a 233 x 233 grid, or a CST9217 at
  0x5A. The product page names a CST820B.
- **The internal bus** (GPIO 47 and 48) holds the power manager (M5PM1, 0x6E), the expander (M5IOE1, 0x4F), the
  touch, the codec (ES8311, 0x18), the clock (0x32), the motion sensor (0x68) and an NFC chip (0x50).
- **The expander** switches the panel's supply (PYG8), the panel's and the touch's resets (PYG5, PYG4), the codec's
  supply (PYG3), the amplifier (PYG10) and the motor (PYG9, its PWM channel 1). Its PYG1 routes the rear pins between
  the UART and the USB: the firmware never drives it.
- **The buttons:** yellow on GPIO 2, blue on GPIO 1, each low while pressed. **The codec's I2S:** MCLK 18, BCLK 17,
  WS 15, to the speaker 21, from the microphone 16. The ES8311 arms its capture only by a write to its SYSTEM
  register while the I2S clock runs.
- **The battery** is read from the power manager in millivolts; its G2 is low while charging. Power-off is its command
  0xA1. Download mode: the power button held about 2 s, until the green LED lights.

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
   | 36.10 | Her timer, alive: the screens in the girls' skins, moving (drawn in the editions only) |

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
     of a live link and the case are the same in every skin. **Her timer** (36.10; the owner, 2026-12-21: her
     screens are arranged around her, not Standard's with a face added; and alive, the owner the same day: her
     face moved as XiaomanHID moves it, and the time told in new ways). Her face is XiaomanHID's (the owner's desktop
     companion, the same two girls), moved by that project's own engine: she blinks, glances about, and eases from one
     expression to the next. The time is told by shapes as well as figures:
     - **a string as a dial:** 12 o'clock is the beep, one turn 20 s; each shot heard lands as a dot on the rim where
       its time falls, so the result keeps the string's rhythm (the draw, the pairs, the reloads) beside its time;
     - **a stage as her wreath:** over the top of the round, a petal for every 3 s; it closes in toward 12 o'clock
       from both ends as the time runs, red from 10 s left; at Time it blooms back as the score, a hit a petal,
       a miss a bud, and on a clean stage the petals burst;
     - **a sound as a ripple:** a far beep comes in from the rim, faint and grey, and she opens one eye toward it; the
       officer's beep goes out from her, bright;
     - **her words in her bubble,** as on XiaomanHID: the timer's name, Ready, Standby, Beep!.
     - **the timer's name is a tag at the top,** under the battery and above her eyes, on every screen that has a
       menu, and opens it as Standard's name at the foot does; so the dial and the wreath keep the whole rim, and a
       result's caption goes to the foot.

     **On every screen her whole face is the background** (the owner, 2026-12-21), alive; where figures or words are
     read over her (a run, a result, a page of settings) it is dimmed to half. Tried without first: white figures on
     her pale skin could not be read; at half they read and she stays alive behind them. In Standby she shuts her eyes
     and the dark closes in from the rim at one pace whatever the wait, so it never tells the wait's length; on the
     beep her eyes and mouth open with it. Each face means one thing: eyes shut, listening for the beep; eyes and mouth
     open, the beep; smile, ready or a stage done; focus, a stage; happy, hello or a result; laughing, a clean stage
     only (every shot a hit, none late); dizzy, a restart that kept the string; thinking, something to sort out; shy,
     asking the unit to link; sleepy, going off. She never judges an IPSC time and never frowns at a miss. Every number
     that is read stays where Standard has it and at its size, and nothing of hers is under a button's word. What the
     timer does is never late for her: the shots are timed on the codec's sample clock, the number is drawn before her
     frame, and a frame of hers that would be late is skipped. Her pictures are under the same terms as her other
     pictures (`main/skins/README.md`). The editions draw every board in each skin
     (`docs/user_manual/editions/girl_boards.py claude|deepseek --timer`) and 36.10 in them only, its screens moving
     (`boards/her_motion.py`, which needs a XiaomanHID checkout: her frames come from its own tools).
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

   A StopWatch is at hand since 2026-12-21 ([progress.md](progress.md)). It is measured on its battery or while it
   charges: on USB with its battery full it whines, whatever firmware runs.

   Each gives a verdict. If the beep is too quiet, the fallback is a louder beeper on the HY2.0 port, or the vibration
   for the officer. That is drawn only if needed.
4. **Where the code goes, and the screens on a PC first** (proposed 2026-12-21; started at the owner's asking the
   same day, [progress.md](progress.md)). As the
   station began (ADR-035): its screens built from its own sources and drawn on a PC before its hardware is at hand.
   - **`devices/timer/`,** an ESP-IDF project for the ESP32-S3 with the shape of every device: `main/app`,
     `main/board` (the panel, the touch, the buttons, the codec), `main/services`, `main/ui`, `main/skins`,
     `main/tools`. Its line in CI's list once it builds.
   - **The timer's state in plain C** (`main/services/tm_run.c`): the states of 36.8 and 36.9 and the run's record,
     moved on by events (a button, a touch, a shot heard and its sample, the beep heard, a tick, the link), as the
     one task that owns them (ADR-024). No ESP-IDF call in it, so the same file runs the timer on a PC.
   - **What the timer reads from its hardware through one header** (`tm_platform.h`, as the station's
     `st_platform.h`): the sample clock, the battery, a beep played, the record's storage. On the device in
     `*_esp.c`, on a PC in `tools/sim/timer/`.
   - **The timer on a PC:** `tools/sim` builds it too (`sim.py --device timer`): a 466 x 466 window cut round, the
     buttons as keys (yellow and blue, held for a hold), and the world's sounds as keys (a shot here, a shot in the
     next bay, the officer's beep, a far beep), so a whole run is played by hand. `--snap` draws a screen after a
     script of those events, in each skin, to `logs/sim/`, and names a dead touch, as the station's does.
   - **Shared once the timer uses it** (ADR-035's table): IBM Plex Sans Condensed and its generator are in
     `components/plex_fonts`, with the timer's sizes (64 and 96 for its words, its figures at 140); the same LVGL as
     the others.
   - **Her face's engine from XiaomanHID,** where it lives and is proven (its `face_layers.c` and the clock in its
     `face_view.c`; both projects are the owner's, under GPLv3): taken as a component, not copied, so one engine
     moves her on both. XiaomanHID's tools bake her pack for the timer: a round layout of its own, and two faces
     the timer adds (listening, and the beep). Her pack is about 5 MB a girl on XiaomanHID for its layouts; one
     round layout is estimated at 2 to 3 MB (not measured), in a 16 MB flash beside two app slots. XiaomanHID
     composes a whole frame of her in 25 to 29 ms (measured there, 280 x 456); the round's whole face is about a
     third more pixels, and she is the whole screen while a string runs too. Measured on the StopWatch before her
     screens are built on it.
   - **Her speed, estimated from XiaomanHID's measurements** (the same ESP32-S3, the same PSRAM; the owner, 2026-12-21:
     estimate from XiaomanHID until the StopWatch is measured). XiaomanHID composes a whole frame of her in 18 to 20 ms
     with her layers in PSRAM (25 to 29 ms from flash), and 4 to 10 ms a frame on average while she blinks and
     glances (only what changed is composed). The round is 1.34 times the pixels, so about 24 to 27 ms a whole frame
     and 5 to 13 ms on average. Sending a whole frame to the panel at 80 MHz on four lines takes about 11 ms. So she
     moves at 30 frames a second while she blinks and glances, and at 20 to 28 while her whole face changes (an
     expression); the run's figures are drawn first and never wait for her.
   - **Her pack's size, estimated:** XiaomanHID's pack is 1.95 MB a girl for a face 280 px across. Her face across
     the round is 466 px, 2.8 times the pixels: about 3 to 5 MB a girl. The flash's `her` partition is 7.75 MB beside
     two app slots of 4 MB (the app is 1.1 MB): one girl's pack fits; both girls' at once need the app slots cut to
     about 2.5 MB each. To be decided when her pack is baked and measured.
   - **On the PC,** the sim draws her from the same pack through the same engine, so her screens are judged there
     first.

   Proven on the PC before the device: each screen beside its board in the three skins, and every row of 36.8's and
   36.9's tables played through by keys.

   Then, when a StopWatch is at hand, its first firmware is **the measuring one for step 3:** the codec, the amplifier
   and the microphone brought up, and remote control commands over its USB console (`components/rc_core`): a beep at
   a tone and a length, the sweep of 1 to 5 kHz, and listening for a time with each sound's peak and rise logged. The
   panel and the touch follow (the unit's QSPI flush if the CO5300 takes it), and the screens from the PC run on the
   device.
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
