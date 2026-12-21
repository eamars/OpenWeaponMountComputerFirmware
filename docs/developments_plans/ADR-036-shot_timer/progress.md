# ADR-036 progress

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
