# ADR-037: the Companion, the shot timer linked to the rifle unit and the station

Status: **Draft**, not approved, and **waiting: it starts once ADR-035 and ADR-036 are both closed** (the owner,
2026-12-22). ADR-036 was closed on 2026-12-23, its checks at a range left to ADR-035, so it waits for ADR-035. Moved out of [ADR-036](../ADR-036-shot_timer/README.md), which is the shot timer on its own.

## What we want

The shooter's own StopWatch, on the bag or the barricade, hears the officer's beep and starts the rifle unit's stage
timer with it, so the shooter starts nothing by hand; and the timer's runs and the stage's time pass between it and the
planning station. The officer's timer stays the official one.

## Owner's direction

- 2026-12-18, asked for a proposal to fit the timer into the system (the unit, the station): "Companion first", the
  shooter's own StopWatch that starts the unit on the officer's beep, before the squad's timer and the station.
- 2026-12-19, on how the devices talk (ADR-035): one protocol for the unit, the station and the timer. The stage's
  time goes from the station to the timer; "In the absence of the station, the shot timer can communicate with OWMC on
  the rifle for synchronization". "Companion mode is the one I want to support." No Wi-Fi in the field, for power.
  This ADR and its boards brought in line with that link.
- 2026-12-19, on a commercial timer as the station's timer: not supported for now.
- 2026-12-22, from ADR-036 into an ADR of its own: "Move them, and make it depend on ADR-035/36 closure."

## Why it waits

| From | What this ADR stands on | Where it is, 2026-12-22 |
|---|---|---|
| ADR-035, the station | The link itself: its messages (`components/owmc_link`), tried between the station and the unit | Built 2026-12-22 for the stage and the card, with `link_service` and `bt_host` ([link.md](../ADR-035-planning_station/link.md)); the timer's own messages are not |
| | The unit's memory with one link open, measured (its step 6) | Measured: there is room for the link to stay open while the unit is awake; two links at once, not yet |
| | A PC that plays the timer on the link (`link_run.py`), to prove the unit's side | It plays a station; a timer, not written |
| ADR-036, the timer (closed 2026-12-23) | A timer whose beep and listening have passed at a range | Built; the range is ADR-035's now |
| | Its firmware updated over the air, so a fix to the link reaches it | Built, from the local host; no release carries it yet |

Neither of them waits for this one: ADR-035 leaves the timer's part of the link out, and ADR-036 closes without it.

## What we know

- The StopWatch is an ESP32-S3, whose radio has Bluetooth LE; its product page lists Wi-Fi only. The timer's firmware has
  no Bluetooth in it yet, and about 90 KB of internal RAM free with its Wi-Fi up (2026-12-22).
- The timer hears its own beep on its microphone at about -21 dBFS and a quiet room at -55. How an officer's beep reads
  from the shooter's place, and a far bay's, is not measured. It is expected under the line a shot must reach (-12), so
  the beep is to be found by its tone, not by that line.
- The timer keeps only its last run: runs that wait for the station need a store of their own.
- The unit's timer is started by a tap; its recoil start proved unreliable (ADR-006).

## The boards

Drawn in ADR-036 as proposals, and kept under their numbers, by which ADR-035 names them:

| Board | What it shows |
|---|---|
| 36.6 | The Companion: started by the officer's beep, its menu and its link |
| 36.7 | The unit, started by the Companion |
| 36.9 | The states and the buttons of the Companion and of its link; the timer's Station page |

They are drawn by ADR-036's `boards/timer_boards.py`. They were drawn before the timer was built: they are brought to
what it became (blue pressed twice to start, the red button) before they are approved.

## What we do

1. **Measured first,** each with a verdict:
   - the StopWatch's Bluetooth, and its memory with a link open;
   - the officer's beep heard from the shooter's place, and a far bay's told from it;
   - the unit with two Bluetooth links at once, and their memory. It can be tried with no StopWatch, a PC playing the
     timer.
2. **The Companion** (36.6): a third timer on the face, beside IPSC and PRS, started by the officer's beep, whatever timer
   the officer uses.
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
3. **The unit's side** (36.7), a change to the firmware in the field, so on its own and proven on a unit:
   - one mark beside the band's time: orange while it listens, grey and slashed when the StopWatch is out of reach;
   - a StopWatch page under Settings › Stage, shown only while one is linked;
   - it asks before a StopWatch links, though Forget undoes a link: a link lets another device start the timer. It asks
     only while its timer is not armed.
4. **The station** (ADR-035's board 35.15): the timer's runs go to the station over the same link, with no device as the
   hub, and the station's stage gives the timer its time. The timer keeps every run and sends it after, so a dropped link
   loses none. The squad on the station (who shoots next, the link's `shooter`) comes with it if that board is approved.

## How the devices show it works

- The Companion starts the unit on an officer's beep within a tenth of a second of the officer's timer, and a beep
  from the next bay does not start it.
- With no StopWatch in reach the unit starts as it does today, on a tap.
- A run timed out of the station's reach is on the station once the two meet again.

## Not in this ADR

- A commercial timer (AMG, SG, Special Pie: their protocols are documented) joining through an adapter on the station.
- ADR-035's README and link.md still name ADR-036 for the timer's part of the link; put right when they next change.
