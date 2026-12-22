# ADR-036 progress

## 2026-12-21: the times proven on the StopWatch (step 4)

The owner asked for the timer to work, and to be proven to, before it works with the rifle's unit.

**Put right**
- **It starts on the timer's face.** It started on the bring-up check, left only by the remote control's `face`;
  the check is now behind `check`.
- **A line below the pill.** LVGL drew a frame of 468 rows on a panel of 466: the last strip of each frame ran past
  the panel's end and showed as a line under the timer's name, not in a snap. The frame is 466 rows; its size and the
  round's place are in one header (`tm_screen.h`) that the panel, the touch, the remote control and the PC's sim read.
- **Shot times were about 38 ms long.** A shot is counted from the microphone's sample, but the beep was counted from
  when its first block was written, and it plays only after the blocks queued before it, a wait that is not fixed.
  The beep's moment is now where the microphone hears it, on the same clock as the shots: the first sample within
  12 dB of the peak in the 100 ms after its write. Not heard, the last heard beep's lateness stands in, and the log
  says `heard=0`.
- **The amplifier was still starting.** With the AW8737A switched on 20 ms before a beep, the beep's first 17 ms were
  quiet: shots read 17 ms short against the timer's own clicks. On 80 ms before, they read 1 ms short (the beep's
  2.5 ms fade-in).
- **The timer's own beeps were shots.** The run ignored sounds only in the 380 ms after the start beep, so PRS's
  warnings and Time counted as shots. While the timer beeps, and 50 ms after, a sound now counts only when it is
  6 dB louder than that beep at the microphone (−9.5 dBFS here), so a shot at Time, inside its 1.2 s beep, still
  counts. That a rifle near the timer is that loud is for the range test.

**Built**
- `run`: the run's state and each shot's time from the beep; `timer <ipsc|prs>` in Ready, until the menu is built.
- `drill [clicks [every_ms]]`: Start, and after the beep the timer plays clicks of its tone at exact multiples of the
  split from the beep's first sample, in the same stream, starting at full level as a shot does. Each must come back
  as a shot at its click's time.
- `scenario timer_drill`: three IPSC strings of five clicks a second apart, then a PRS stage of 90 s with twenty
  clicks 2.9 s apart, through both warnings and Time; it fails on a shot more than 2 ms off its click, or a shot
  more or fewer than the clicks.

**Measured** (the StopWatch on its stand, charging)
- `timer_drill` PASS: 35 shots, each 1 ms short of its click; the PRS stage 20 shots for 20 clicks, its warnings and
  Time heard (`heard=1`) and not counted. The beep reaches the microphone 21 ms after its write.
- In an earlier run a sound in the room (a knock: −8.3 dBFS, 2.4 ms to its peak, 6 ms long, against the clicks'
  −9.5, 7.9 ms, 9 ms) was counted as a shot, as it should be: the timer does not yet tell a shot from other sounds.
- `timer_bringup` PASS with the new beep line.

## 2026-12-22: the run kept across a restart (step 4)

**Built** (board 36.8, What the timer keeps)
- The run is saved at the beep, at each shot, each call and its end, and on a change of timer; only as far as its
  shots (some 100 bytes for a string), with the settings' own storage (`save_config`, `load_config_grown`), on a task
  of its own, so a write to the flash never holds up the run's task. The state is not kept: a restart comes back in
  Ready with the run as far as it was heard, its string's number counting on.
- The face says so: "String 2, kept", and for a run the restart cut short "3 shots, then a restart" (PRS: "Kept",
  "hits of 3, then a restart"). The next Start clears it.
- `scenario timer_keep`, over Wi-Fi so the session outlives the restarts.

**Measured**
- `timer_keep` PASS: an ended string came back as it was; one cut short three clicks in came back with its three
  shots; the next string was not said kept, its shots 1 ms from their clicks while each was saved.

**Not yet as the boards draw it**
- PRS after Time: the boards have the microphone listen 5 s more, Start ending it; the run ends 1.3 s after Time
  (built the next day).
- A new day's first Start dropping the day before: the timer does not keep the date yet.

## 2026-12-22: the menu, Review and Settings (step 4)

**Built** (boards 36.0, 36.2, 36.3, 36.5)
- The timer's name at the foot opens its menu: IPSC's Start (Random 1 to 4 s, Fixed 3 s, On the button), Timer and
  Settings; PRS's Stage time (the number editor: minus and plus of 5 s, a hold repeats, Done keeps it, Back leaves
  it), Start (Random 1 to 3 s, On the button), Warnings (30 s and 10 s, 10 s, none), Timer and Settings. Timer is
  IPSC or PRS; a tap picks and that timer's Ready comes up.
- Lists of whole rows, three on the screen, as wide as the round allows at each row's place; a finger scrolls them
  and they snap to rows, the last screen the last three; the arc at 3 o'clock says where the list is.
- Review (yellow, on a result): every shot, newest last, with its split (IPSC) or its call (PRS: Hit, Miss, late).
  A row opens the shot: Not a shot takes it out, its row struck and the next split from the shot before; Put back
  undoes it. PRS: the call, Hit or Miss, ticked. Blue still starts the next string.
- PRS: yellow marks the latest shot a hit, or, with none waiting, adds a shot the timer did not hear, marked; a
  press is felt (a 60 ms buzz). At Time the stage ends, and the microphone listens 5 s more: a later shot is kept,
  said late. Start ends it.
- Settings: Sound (Loudness Full or Half; Test the beep) and Version (the timer's name and its firmware).
- The settings are one record in NVS (`tm_cfg`), saved by the task that saves the run, only when one changed.
- Each button's word and its job are set together, so what a button says is what it does.
- `swipe <up|down>` on the remote control; `run` says each shot's flags (+hit, +late, +out) and the stage time.

**Put right**
- The run said it changed every 10 ms; each change built the screen again, and with the pages' redraw on LVGL's
  next pass the LVGL task never rested: the task watchdog restarted the timer 5 s into a PRS stage. The run now says
  so only when something happens (the beep, a shot, a call, the end); the PRS countdown is drawn when its seconds or
  its ring move. No screen shows hundredths while running (IPSC shows the latest shot, board 36.2).
- LVGL's gesture lost a swipe whenever a read saw the finger still (every other read, with the remote's finger);
  the lists scroll instead, which needs 10 px and never takes a drag for a tap.

**Measured**
- Every page walked on the StopWatch over the remote control and snapped beside its board; the PRS stage of 0:25
  with a Hit, its Review, a shot's call and Not a shot; an IPSC string of 8, its Review scrolled, a shot taken out
  (the time and count follow).
- `timer_drill` PASS (its PRS stage now the stage time set) and `timer_keep` PASS on this build.

**Put right after** (the owner, on the StopWatch: the capsule did nothing to a finger)
- The touch read the CST816S as a grid of 233 steps and doubled it; it reports the round's own pixels, 0 to 465. A
  finger below about a third of the screen landed on its last row, so the capsule and the lower rows took no touch.
  The remote control's `tap` goes to LVGL by its own pointer, so every walk above passed without it. Read on the
  StopWatch: the capsule y 400, the left edge x 19, the right x 455; a finger now opens the menu.

**Not built, so not shown** (a row that does nothing is not drawn)
- IPSC's Par; the Companion; Settings' Microphone (36.4: its bar and From the range wait for the range test), so
  "No shots heard" has no yellow yet; Screen (the skins are next), Power (Off after), Station, Check for update.

## 2026-12-21: the timer over Wi-Fi (step 4)

The owner asked for the remote control over Wi-Fi first, so the timer can be driven with no cable (and no whine).

**Built**
- The unit's remote control over Wi-Fi (`rc_net`, ADR-013) is shared now, in `components/rc_net`: the second device
  to use it moved it, as AGENTS.md asks. Its code is the unit's; a device gives it its commands, its task's stack and
  why it restarted (`rc_net_config_t`), as it gives them to the serial reader. The unit uses it unchanged, and builds.
- The timer on the network through the shared Wi-Fi service, under its own names: `OWMC_TIMER_<n>` while it is set
  up, `owmc-timer-<n>` on the network. It is set up from a phone as a unit is: the check screen shows the provisioning
  app's QR code (the unit's text, now one format in `wifi_provision.h` for both) with the network and its code under
  it, and the timer's name and address once it has joined.
- The remote control over Wi-Fi on the timer: off at first and kept once switched (`wifi rc 1`), as the unit's switch.
  `wifi` says where Wi-Fi stands; `wifi on|off` the radio; `wifi forget` sets it up anew. `state` says `wifi=` and
  `rc_wifi=`. Its commands now run one at a time under a lock, since two transports call them.
- Wi-Fi takes about 90 KB of the timer's internal RAM (215 KB free before, 127 KB after); the app is 1.9 MB of 4 MB.

**Proven on the StopWatch:** set up from the owner's phone twice, once by its name and code, once by scanning the
QR code; `rc_run.py find` lists it; `scenario timer_bringup --host owmc-timer-<n>.local` passes with no cable to
the PC (on a charging stand): the beep heard 38 ms after it starts and the sweep, as over USB.

**Proven on a unit** (v1.5.0-188, flashed over USB over v1.5.0-155, no stored setting changed between them): found
by `rc_run.py find` with its new version; over Wi-Fi `lastreset` and a snap whole; after a `reboot` asked over Wi-Fi,
its kept log carries `---- restart (reason=SW)`, the line the unit's restart reason now writes through the config;
`scenario state_change` passes over USB.

**Not explained:** on its charging stand, off the PC, the timer's bus scan found three more addresses (0x2F, 0x30,
0x47) than on the PC's USB.

## 2026-12-21: the first StopWatch (step 4)

A StopWatch arrived on the owner's desk the same day. Its factory flash was read whole before anything was written
(`logs/stopwatch_factory/`, not tracked): M5Stack's StopWatch-UserDemo on ESP-IDF 5.5.4. The chip is an ESP32-S3
(revision 0.2) with 8 MB of PSRAM and 16 MB of flash, as the firmware assumes.

**What works on it, first time:** the power manager, the expander, the panel (from column 6, as M5Stack's code said),
the touch (a CST816S), the codec both ways, the two buttons and the battery. `rc_run.py scenario timer_bringup` passes,
twice the same:
- the beep, 2.7 kHz played at full volume, is heard by the StopWatch's own microphone 38 ms after its first sample,
  at -9.6 dBFS (the codec's loop: the speaker, the air and the microphone on one clock);
- the sweep from 300 Hz to 8 kHz, as the microphone hears it, is within 2 dB of its loudest (-9.5 dBFS, at 1.9 kHz) from 1.1
  to 3.6 kHz, -16 dBFS at 300 Hz, and -26 to -31 dBFS above 5 kHz: the beep's tone belongs in 1.1 to 3.6 kHz;
- the face, run by the remote control: Start, the random start and the beep, three shots, Stop, and the result drawn
  (snaps in `logs/rc/timer/`).

**Put right on the device:**
- The sweep restarted the timer (the task watchdog): its pitch was worked out with a double-precision `pow` for every
  sample, and the ESP32-S3 has no unit for doubles, so the sound's task fell to a third of real time and never let the
  idle task run. Its pitch is now set once a block (10 ms) and its phase counted in whole numbers; the listening's sum
  of squares is a whole number too. The sound's task must always make a block faster than it plays.
- Snaps lost a line now and then on the USB console, and the timer could not send one line again: it now keeps its
  copy until the next snap and answers `snap line <i>`, as the station does.
- `rc_run.py` did not know the timer's answers (`@ok timer` to `state`, and its own commands), so no session with a
  StopWatch could start: added. `pin <PYG> <0|1>` sets an expander pin by hand, for bring-up.

**A whine on USB, not the firmware's:** the StopWatch whines while it is on USB and its charger is not charging (the
battery full), with our firmware and with M5Stack's; while it charges, and off USB, it is quiet (the owner, by ear).
Found by taking parts out one at a time (the screen, the codec, the board's set-up: the whine stayed with each gone),
then M5Stack's own firmware, then the owner unplugging it and watching it charge. The firmware's `charging=` (the power
manager's G2) agrees: 0 while it whined. The measuring of step 3 is done on the battery, or on USB while it charges.

**Still open from the boot log:** one of the expander's writes in its power-on fails (the parts it sets all work);
`swap_xy is not supported` from the panel's driver; the codec's driver disables an I2S channel not yet enabled
(harmless, from esp_codec_dev).

## 2026-12-21: the first firmware and the timer on a PC (step 4)

The owner asked for step 4 to start: the timer's screens on a PC and the first firmware, ready for a StopWatch that
arrives the same day, with its speed estimated from XiaomanHID.

**Built**
- `devices/timer`, an ESP-IDF project for the StopWatch, in CI's list of devices (built, not released). It builds
  without a warning from our code; the app is 1.1 MB of its 4 MB slot.
  - The board (`main/board`): the internal bus, the power manager and the expander started in M5Stack's order, the
    panel (a CO5300, through the SH8601 driver with the unit's start-up commands), the touch (a CST816S read by the
    firmware; a CST9217, the other chip M5Stack names, is reported and not yet read), the two buttons, the motor, the
    battery and power-off.
  - The sound (`main/services/tm_audio_esp.c`): the ES8311 in both directions on one I2S port at 48 kHz, so a beep
    played and a sound heard are on one sample clock. A beep (square or sine, any tone and length), a sweep, and
    listening with each sound's peak, rise to its peak and clipped length logged: the measuring of step 3.
  - The run (`main/services/tm_run.c`): IPSC and PRS as boards 36.2, 36.3 and 36.8 draw them, in plain C, its times
    counted on the sample clock from the beep's first sample. On the StopWatch the LVGL task owns it; the buttons,
    the sounds and the beep post to a queue it empties every 10 ms.
  - The face (`main/ui/tm_ui.c`), the Standard skin: IPSC's Ready, Standby, Running and its result, No shots heard;
    PRS's stage time, its ring, the look-here tag in the last 10 s, Time with the late shots; the buttons' words on
    the rim. The StopWatch starts on a check screen (what works, live); `face` switches to the timer.
  - The remote control (the unit's protocol, `components/rc_core`): state, snap, tap, lastreset, reboot; power, off,
    i2c, reg, bright, vib, touch; beep, sweep, listen, vol, gain, audio; face, check, button, shot.
- IBM Plex Sans Condensed and its generator moved from the station to `components/plex_fonts`, with the timer's sizes
  (64 and 96 for its words, 140 for its figures). The station's fonts come out the same; the station builds clean.
- `tools/sim`: the timer beside the station (`sim.py --device timer`): a round window with keys for the buttons and
  a shot, and `--snap name=script` to draw a screen after a script of presses, the beep and shots.
- `rc_run.py scenario timer_bringup`: a StopWatch's parts, its beep heard by its own microphone, a sweep, and its
  face run by the remote control (Start, the beep, three shots, Stop), with snaps in `logs/rc/timer/`.

**Checked on the PC:** the sim's IPSC and PRS screens against boards 36.2 and 36.3 (the same places and sizes; the
buttons' words inside their arcs); a PRS stage stopped by Blue held 1 s; a cancelled Standby.

**Not yet checked:** everything on a StopWatch. Each of the board's parts is written from M5Stack's own code, not
from a device; the first run says which answer.

## 2026-12-22: the screen drawn fast enough to move

The owner found the pages not smooth, before her face, which moves all the time, is put on them. `perf <s> [full]`
on the remote control counts LVGL's refreshes and how long each takes (`full`: the whole screen every frame);
`perf parts` draws the whole screen once, then once with each part of the round hidden.

**Measured** (the whole screen drawn, on the StopWatch, each change kept for the next)

| Change | Ready (IPSC) | The menu |
|---|---|---|
| As built | 173 ms (5.7 a second) | 134 ms |
| The round no longer clipped to a circle: the panel is round, and the clip drew every strip through a layer and a mask | 79 ms | 91 ms |
| The instruction cache 32 KB, not 16 (LVGL runs from PSRAM; 10 KB less internal RAM) | 73 ms | 66 ms |
| One drawing thread, not two: the second, on no core of its own, cost more than it gave | 44 ms | 49 ms |
| The CPU at 240 MHz, not 160 | 31.5 ms | 35 ms |

- Of the 31.5 ms, about 11 ms is the frame's 434 KB to the panel (QSPI at 80 MHz, the floor); a word along the edge
  (an arc label, each letter turned) about 7 ms; the 84 px number about 4 ms. A whole screen every frame: 28 a second.
- LVGL's own S3 assembly (esp_lvgl_port's SIMD) is built only for LVGL 9.1; this is 9.6, so it is not used.
- `timer_drill` PASS on this build: the times as before (each shot -1 ms).
- Not measured: what 240 MHz costs the battery.
- The lists follow the round as they scroll (the owner, as LVGL's example "translate children while scrolling"):
  each row as wide as the round allows where it is in that frame, not where it will rest. A swipe's glide and snap:
  22 ms a frame on average, 28 at most (`perf start`, a swipe, `perf take`). Before, a row's width was set once, at
  rest, and a scroll's end left it as it was: the check that refits it compared against a list it had already let go.

## 2026-12-22: her face alive, her touch, the RO's start, a hand on the timer

**Her face** (36.10, the engine copied at the owner's word)
- She is composed behind every screen of the timer (`devices/timer/main/her`, copied from XiaomanHID and cut: no
  speech, wardrobe, layouts or agent), blinks, glances and eases between her pack's 19 expressions. Her pack is read
  at start into PSRAM (2.1 MB). `her` on the remote control: who she is and what composing her costs; `her on [dim]`,
  `her off`, `her face <expression>`.
- Dimmed to half as she is composed (36.10: what is read over her reads). LVGL blending her at half opacity cost a
  whole frame 61 ms and made the menu's scroll stutter; dimmed in her own frame, the screen copies her.
- Measured on the StopWatch: a blink or a glance composed in 4 to 6 ms and drawn in about 6 ms; her whole face (an
  expression) composed in 44 ms at most; the whole screen with her 38.6 ms (30 without her); the menu scrolled over
  her 26 ms a frame on average, 32 at most (22 and 27 without her).
- The sim draws her through the same engine (`her_view.c`, `face_layers.c`) from her baked pack, when `OWMC_HER`
  names her (`OWMC_HER=claude tools/sim/sim.py --device timer --snap ...`); without it, Standard. Its pack reader
  (`tools/sim/timer/face_pack_sim.c`) reads the pack's file as the StopWatch reads its partition. Building her for the
  PC found `face_layers.c` calling `strtof` with no declaration (on the StopWatch LVGL's headers gave it one).

**Her touch** (the owner: scripted, no agent)
- Her touch map (XiaomanHID's `touch_map.py`, copied) is baked into her pack. A tap that nothing on the screen takes,
  while the timer is ready, makes her react by where it lands: her hair, bangs or chin a smile, her forehead a laugh,
  an eye or a brow a wink, a cheek or an ear shy, her lips a tease, her nose, neck or chest surprised. Never during a
  string or a stage. Checked by the remote's taps (the log names the place and the face); the capsule still opens the
  menu.

**The RO's start** (the owner: Blue twice, so the RO calls the start)
- Blue in Ready makes ready (IPSC: "Ready" in the middle; PRS: "Ready" over the stage time; yellow Back); Blue again
  starts, as the Start setting says ("On the button": the beep at once). Ready with nothing run shows 0.00 and "Ready,
  then Start". The remote's `drill` presses twice. `timer_drill` and `timer_keep` PASS on this build.
- Not yet as the boards draw it: boards 36.2, 36.3, 36.8 and 36.9 draw one press.

**A hand on the timer heard as shots** (found: in a PRS stage each press of Hit counted a shot of its own)
- First tried, and taken out the same day: a sound close to a press was not a shot. It cost real shots, since a click
  and a shot under 50 ms apart are one sound, and it hid the cause below.
- **The cause: the microphone's gain.** The codec's driver sets 30 dB of analog gain when it opens, and the converter
  overloaded: the beep at full and at half volume read the same (-9.6 and -9.8 dBFS), and a press of a button read as
  loud as anything could. With the analog gain at 0 a beep's reading follows its volume (`analog <db>` on the remote
  control, `gain <db>` only scales what the converter gave).
- **One line, -12 dBFS** (`TM_SHOT_LINE_DB`), with the analog gain at 0. Measured by hand, the timer on a table: 11 firm
  presses -15.7 to -17.7 dBFS, let-gos -21 to -31, 5 loud claps at 30 cm -10.1 to -11.6. Taps on the screen are silent.
- A drill's own clicks (about -21 dBFS) are under that line, so while a drill plays its line is -27 dBFS.
- Shown in the hand (`scenario timer_hands`): 10 presses of Yellow in a string, none counted; 5 claps (-9.8 to -11.0
  dBFS), all counted; in a stage 5 presses of Hit, 5 hits and nothing more. `timer_drill` (35 shots, each -1 ms) and
  `timer_bringup` PASS. A clap still counts, as on other timers.

**The Microphone page** (board 36.4, drawn again first and agreed by the owner)
- Settings, Microphone: the level now, the line a shot must reach, and for 2 s what became of a sound: "Counts as a
  shot" (the run's own word on it) or "Too quiet". "No shots heard" opens it with Yellow.
- Gun sets the line, not a number: **Unsuppressed** -12 dBFS; **Suppressed**, or a .22 rifle, -20; **Suppressed .22**
  -32. The first is measured by hand; **the other two are estimates, not heard at a range.** Kept with the settings
  (one byte appended); `gun [0-2]` on the remote control.
- On the quieter two a press of a button is over the line. A sound within 25 ms before to 10 ms after a press or a
  let-go counts only when it reaches the first gun's line; for the first gun that is every sound, so there the rule
  does nothing. By hand, a stage on each: 5 presses of Hit, 5 hits, none of the 11 clicks a shot.
- The timer's own noise at -32: its beeps, their echo in the room and the buzz of a Hit, none heard as a sound. A drill
  at -32: 5 clicks of 5, each -1 ms.
- Not built: From the range (board 36.4) and an echo gap.
- To do at a range: a suppressed centrefire rifle, a .22 rifle and a suppressed .22, from where the officer stands,
  each read on this page; then the two estimates are set. No line keeps out an open next bay, whose shots fill this
  microphone too.

**The red button, as the rifle unit's power button** (the owner; board 36.5)

| Press | The rifle unit | The timer |
|---|---|---|
| Once, while off | starts it | starts it |
| Once, while on | wakes a dark screen, else nothing | wakes a dark screen, else nothing |
| Held about 1 s | the Power menu: Reboot, Power off, Cancel | the Power menu: Reboot, Power off; Yellow is Back |
| When it has stopped | held 10 s: the hardware restarts it | two quick presses: the power manager switches it off, then one starts it |

- The menu opens over any screen; a run goes on under it and Back returns to it. A Reboot or a Power off in a run
  keeps it as far as it was heard. `red` on the remote control opens it.
- The power manager's own part is set at every start (0x49 to 0x3F, 0x4A to 0): it keeps these registers through a
  restart, and its defaults would restart the timer on one press.
- One difference stays: held 4 s (the chip's longest; it was 2) it goes into download mode, a dark screen with the green
  light flashing. The chip can lock that out, but then a timer whose firmware does not start is harder to flash.
- By the owner's hand on the StopWatch: a short press does nothing, the hold opens the menu, Power off, and one press
  starts it. Off on USB power too: gone from the bus in half a second, and still off 13 s later. `timer_drill` PASS.
  In a string of 9 drilled shots the menu opened and closed 4 times: each shot -1 ms.
- Found on the way: a `snap` during a run moves the drill's later clicks by 10 ms (the test's own load), so a time is
  never judged from a run a snap was taken in.

**The screen dark while nothing is done** (the owner; as the rifle unit's)
- After 5 minutes in Ready with no touch and no press the panel goes off and her clock stops. Never in a run, nor once
  made ready; the 5 minutes count from a run's end. A touch or any of the three buttons wakes it and does nothing else;
  the next one works as usual. Movement does not wake it: a timer that is worn would never stay dark.
- While dark a black sheet lies over the screen: nothing under it is drawn, and it takes the touch that wakes until that
  finger is lifted. `idle <s>` on the remote control sets another time until the next start; `state` says `dark=`.
- On the StopWatch: dark on time; Blue, a tap on the capsule, and by the owner's hand a finger, Yellow and Red each only
  woke it; not dark in a string of 6 s or made ready, with the time set to 3 s.
- Only the screen rests: the microphone, Wi-Fi and the processor go on. What it saves is not measured, and it is no
  power-off (board 36.5's Off after is not built).

**The green light** is one LED on the power manager's own pin (its LED_EN, on the StopWatch's schematic). The firmware
can switch it (`led <0|1>`; the owner saw it follow, a second on and a second off). It is lit while the pin is high, the
chip's default, so it had been lit all the time the timer was on; it is now off from the start (the owner). What the manager flashes by
itself, once at a restart and every 0.5 s in download mode, it cannot change: no firmware runs then. So a timer that
looks off and flashes green is not off but in download mode: two quick presses of the red button, then one.

## 2026-12-22: after the approval

**The skin chosen on the timer** (Settings, Screen)
- Skin: Standard, Claude, DeepSeek; a girl is offered only when her face is in the flash. Each colour of the screens by
  its role, as the boards' skins have them (`ui/tm_skin.c`); her line is Claude's orange and DeepSeek's mint. A choice
  restarts the timer, as on the unit: her face is read at the start. `skin [0-2]` on the remote control.
- Both faces are in the flash, each in a partition of its own (`claude`, `deepseek`, 3.9 MB each, where the one `her` was).
  The new table needs one flash over USB. In Standard none is read, and 6.1 MB of PSRAM are free (3.0 in DeepSeek).
- Brightness, 10 to 100% by tens, seen as it is set; Back puts it back. It was fixed at 78%; it starts at 80%.
- On the StopWatch: chosen by taps, worn after the restart, and kept.

**Put right on the way**
- **A restart could crash the next start.** The touch and the red button are read over the internal bus many times a
  second; a restart in the middle of one left a chip in mid-answer, and the next start crashed in the bus's interrupt
  (seen once, and it came back by itself). Now the LVGL task is stopped between two reads before any restart, and the bus
  is cleared at the start. 14 restarts in a row, all clean.
- At every start since the first, the expander refused the writes that switch the amplifier and the motor off: it answers
  nothing for some ms after the panel's reset. It is waited for (20 ms).

**Her own screens** (board 36.10; `ui/tm_her.c`)
- In a girl's skin the same states, numbers and buttons as Standard's, arranged around her: the timer's name a tag at the
  top, her words in bubbles, the caption and the battery at the foot. As she is while nothing is read over her (hello,
  Ready, Standby, the beep), at half behind figures and pages.
- She says hello with the timer's name for 3.4 s after a start; Blue goes on at once. Standby: her eyes shut and the
  dark closes in at one pace, whatever the wait. The beep: her eyes and mouth open, a ripple goes out. A string is a dial,
  each shot ringed as it lands, and she looks toward it; a stage her wreath, a petal for every 3 s (30 at most: a
  longer stage's are worth more), red from 10 s; the score the wreath again, with a burst and a laugh for a clean stage.
- Three expressions of the timer's own (`listen`, `beep`, `focus`) are made of parts her pack already had.
- Differs from the board: Ready is two presses, so "Ready, then Start" comes first and "Ready" after the first; the dial
  is 6 px further in (180), where its dots clear the buttons' words.
- Measured on the StopWatch in Claude's skin: 8 drilled shots, each -1 ms. Standby 54 ms a frame of hers on average (78
  at most), 10 a second; a string 21 ms a refresh; 2.9 MB of PSRAM and 92 KB of internal RAM free.
- **Low battery** (board 36.5), in every skin: under 10% its place becomes a tag to look at. It was not built before.
- The screen's light comes up over half a second at a start, as the unit's.

**Power** (Settings, Power)
- Off after 10 min, 30 min (the default) or never, counted from the last touch, press or run's end; only in Ready, only
  on the battery, never while an update installs. The battery read empty for 10 s does the same. It says "Going off" for
  2 s, the light fading, and a press calls it off; from a dark screen it goes at once.
- Before the screen goes dark she grows sleepy and shuts her eyes, then the light fades (2 s in all, in every skin); a
  touch or a press in it only keeps the screen on. Power off in the red button's menu says "Going off" too.
- The battery's percent is evened out over some 10 s: it had jumped by 7 with the load.
- Shown on the PC, each in a run of its own: dark at 5 min and off at 30; not on USB, not in a stage with the battery
  empty, not while installing. Not yet seen on a StopWatch on its battery.

**Updates over Wi-Fi** (Settings, Version)
- The unit's engine (`components/ota_update`) with a manifest of the timer's own, `timer_manifest.json`: the local host
  first, then the latest release; the page checks, installs with its percent, and restarts. Nothing pops up: Settings
  says "v1.6.0 is ready" on its Version row. `ota [check|install]` on the remote control, `ota_host.py --device timer`.
- On the StopWatch: found, installed in 15 s, restarted by its own row, and kept after a minute (ADR-029).
- **No release carries the timer's files yet**, so away from the local host a check finds no answer, and a firmware
  installed over the air is kept only with the host still up. Releasing the timer is the owner's step (its lines in the
  build workflow; the girls' faces are not in the repository, so a release's timer wears Standard).
- Seen on the way: the timer had no address on the network all that evening. The router kept offering it one that
  another device holds, and the timer declines it, as it should. The update was tried on a fixed address, in a build
  that is not kept.

**The tone finder** (Sound, Tone; board 36.4)
- The speaker sweeps 1 to 5 kHz in 5 s; the curve is drawn as the timer's own microphone hears it, less what an earmuff
  takes (28 dB at 1 kHz, 5 more an octave), and its top is the pick, to 100 Hz (`services/tm_tone.c`). Use it keeps it.
- On the StopWatch, on a table: **1.9 kHz**, 4 dB over the 2.7 kHz in use at the microphone and some 6 dB at a covered
  ear by that sum. The owner has not taken it yet; an ear at a range decides.

**Par** (IPSC's menu, for practice): one more beep 0.5 to 60 s after the start's, heard as no shot; Ready says so while one
is set. On the PC the beep came 2.50 s after the start's for a par of 2.5.

**A new day:** the first Start 8 hours or more after the last run is String 1 again. It goes by the clock chip, which
counts from a moment of its own: no time of day is needed. Power off cut the chip's supply, so the power manager is told
to keep it (its register 0x07, bit 5; some microamperes by the parts' data, not measured). Two offs of 8 s: the clock
went on, to the second. What is kept of a run has the clock with it, in a new place, so the string kept before this
update is not shown again.

**Off and on by itself** (`off <s>` on the remote control): the power manager starts the timer again after so many
seconds, so an off is tested with no hand on it.

**The boards** 36.0 to 36.5, 36.8 and 36.10 are drawn as built, in the three skins: Ready, then Start; Par; the Screen,
Power and Version pages; the measured curve.

**A fault found by the par: every beep due at a moment came 0.11 s late.** The amplifier is switched on 80 ms before a
beep, and the blocks and the air take the rest. So PRS's warnings and Time were called 110 to 120 ms late since the first
build (every drill's log has it), and a random start could pass its 4 s. Shots were never touched: they count from the
beep as heard. Each beep is now asked for 112 ms ahead, and `timer_drill` fails when Time is called more than 30 ms off.

**The girls in the repository and in the timer's package** (the owner, 2026-12-22)
- Both faces are in `devices/timer/main/skins`, 4.3 MB, with their terms, which are the unit's pictures' (CC BY-NC-SA 4.0
  and non-commercial fan art, not the firmware's licence). A build from a clone has them; no XiaomanHID is needed.
- The build workflow packages the timer as the station: its firmware, an update package, `timer_manifest.json`, and one
  zip for a first flash (`scripts/flash_package.py`) with both faces and their terms. An update over Wi-Fi carries only the
  firmware: the faces have partitions of their own and stay.

## The colours held to the unit's guide (2026-12-22)

The owner asked that the colours follow the styling guide (the unit's board 00). Held against it, on the boards and in
what was built:

- **Install, Restart and Reboot** were grey; the guide names all three as the main action. Now orange, in her skins her
  line's colour with dark words (9.0 and 13.0 to 1).
- **Red in her skins** was the unit's warning-text red used as a button's ground: white words on it measured 3.0
  (Claude) and 2.3 to 1 (DeepSeek). Now the unit's own red for buttons, 3.7 and 3.6. Her last petals keep the bright one.
- **A target under a finger** went lighter; now darker, as the unit's. Seen on the StopWatch, a row held.
- **On board 36.11:** Update available in orange, on and off as the unit's switch, Remote control with the unit's mark of
  a setting that can do harm. The mark is white, since a yellow mark on the timer is a button's.

White on Standard's orange measures 2.7 to 1: the unit's own button, kept the same.

## The unit's settings the timer lacked, built (2026-12-22)

Board 36.11, approved by the owner: the Wi-Fi page (on or off, the set-up code, Remote control, Forget network), Dark
after, the bolt while it charges, an update as Settings' first row, and the version that did not start.

**On the StopWatch**, each page as the board draws it, in the owner's skin:
- Remote control off and on again, on only after its question; Back from either question changes nothing. Wi-Fi off and on.
- Dark after at 1 min: awake at 56 s, dark at 64 s; kept over a restart; put back to 5 min.
- `timer_drill` did not pass on them, by a fault older than these pages (below); it does since that was fixed.

**On a PC only**, by touch through LVGL: Forget, the set-up code and its page closing once a network is given, the set-up
time over, an update offered, a version that did not start, never dark, dark and off due together (it goes off). The code
as drawn reads right in all three skins (a decoder's reading of the picture).

**What only the StopWatch showed**
- Near full, the charger works in bursts: its pin said charging, not, and charging again, up to 16 s apart. The timer says
  "charging" for a minute after it last did, and stops at once without USB.
- After Wi-Fi is switched on again the shared service says "not connected" until it has joined, though it is trying all the
  time: the page says Connecting. "No network" is for when it has given up, after ten minutes.

**Found on the way:** the scroll mark was bright along its whole length, so it never said where a list was. It set the part
of LVGL's arc that is not drawn; now it moves.

**A fault found by the drill, older than these pages: the timer lost 10 to 35 ms of sound now and then.** Every time of a
run is counted in the microphone's samples, so from such a moment on a string's times were off by it: five shots 9 ms
late where every other string has them 1 ms early. Fixed the same day; see below.

**Two drills also counted a shot too many:** one tick each at -25 dB. A drill lowers the line to -27 dB to hear its own
clicks; seconds with nothing of the timer's in them had such ticks too, at random, and nothing follows its clicks (six
seconds that held the same moment after a click read the room's floor, -57 dB). They are the room's.

## The sound lost now and then (2026-12-22)

The microphone's samples wait in 20 ms of buffers, so the sound's task must fetch them at least every 15; it does every 10.
Two things made it wait longer. A probe in the driver's own overflow call, which noted who had each processor core, found
them:

1. **Its own lines in the log.** The task wrote them to the USB console itself, and a console whose PC is slow to read
   makes its writer wait: 44 ms was seen, both cores idle. Only with a PC reading the log; with the port shut nothing was
   lost in 38 s. Now it hands its lines to a task that writes them (`tm_log`), as the buttons' timer does.
2. **Wi-Fi joining a network.** Its task goes before every other on its core, which was the sound's core too: 2 joins of 8
   lost 15 ms each, with waits of 30 and 40 ms. No PC is needed for this one, and away from its network the timer tries to
   join for its first ten minutes. The sound now has the other core, where it goes before the drawing.

Should samples be lost all the same, the clock goes on over them as silence, so the times after them stay right; the log
says `lost ms=`, `audio` counts them (`lost_ms=`, and `fetch_max_ms=`, the longest wait since it was last asked), and
`timer_drill` fails.

| The same 40 s of load: a drill, pages, Wi-Fi off and on, the console blocked, an update check | Before | After |
|---|---|---|
| Lost with the console blocked for 5 s | 1642 ms | 0 |
| Lost in all the rest, and at start | up to 15 ms a time | 0 |
| The longest wait for a fetch, of 15 ms allowed | 44 ms before the console was blocked, over a second after | 10.0 ms |
| The longest while joining a network, 8 times | 40 ms | 10.2 ms |

`timer_drill` PASS twice on this build (70 shots, each 1 ms from its click; Time 10 ms early), and `timer_bringup` PASS. A
whole frame with her takes 39.3 ms, 38.6 before the sound shared the drawing's core.

## 2026-12-23: sensitivity by hand, and a scroll nothing cuts

The owner parked the range test and asked for what can be adjusted there on the fly, and for a gentler scroll without the
line where rows disappeared.

**Sensitivity**
- The Microphone page has minus and plus under its bar: the line a shot must reach, 1 dB a tap, running while held, from
  -50 to -3 dB. It moves at once, so the next shot shows whether it is right; each gun keeps its own, and the page says the
  gun's first line while another is set.
- Shots at least 0.05, 0.08, 0.12 or 0.25 s apart: a sound sooner after a shot is its echo. 0.05 s as before, the least the
  timer tells apart. On the PC: shots at 1.00 and 1.10 s are two at 0.05 s; at 0.12 s the second is not counted and one
  at 1.50 s is.
- Microphone moved from Settings into each timer's menu: it goes with the gun of the day, and is two taps away. After "No
  shots heard" yellow still opens it.
- That no press of the timer's own buttons counts rests on its measured loudest (-12 dB), no longer on the first gun's line,
  which can now be moved.
- The remote control: `gun <0-2> <line>` (0: the gun's own), `gun apart <0-3>`.

**The scroll**
- The list was as high as its three rows, so a moving row was cut at a line 58 px from the round's edge; and to keep clear
  of the word beside the button a row lost some 120 px of its width in its last 44 px. The list now reaches 44 px past
  either end; a row past the first or the last place fades out over that, and narrows by an eighth at most.
- A swipe over her: 30 ms a frame, 28 before. First it was 35: the list's top now lies under the word beside the button,
  whose turned letters took 5 ms of every frame. Each such word is now drawn once, as a picture. A whole frame with her
  is 35 ms, 39 before.
- `timer_drill` PASS on this build: 35 shots, each 1 ms from its click.

## 2026-12-23: closed

Closed by the owner: "I'm happy to close, and handle the rest in the ADR-035." The last build is on the owner's StopWatch.
What was not seen on it, or not at a range, is ADR-035's now (its progress.md, 33 and 34), so nothing here is open.
