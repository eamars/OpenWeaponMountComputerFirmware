# ADR-036 progress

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
