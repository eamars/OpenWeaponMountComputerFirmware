# ADR-040: a rifle's velocity from the Garmin Xero

Status: **Open**, built and proven on the owner's Tab5 with his Xero, one check left (below). Approved by the owner 2026-12-29,
with its board 35.34; built 2026-12-30 beside [ADR-035](../ADR-035-planning_station/README.md), as he asked
([progress](progress.md)).

**Left:** the Xero switched off while it is being read, on again, and Try again. The same cut, made from the station's side, passed.

## What we want

The owner's Xero C1 Pro measures how fast a rifle shoots. The station reads that session over Bluetooth and uses its
average as the rifle's velocity: no phone, nothing typed. The page also says how far that average may be off.

## Owner's direction

- 2026-12-29: "Next task is the integration of Garmin Xero. You should be able to fnd the garmin_connect_library in the
  workspace, and a real garmin xero c1 on the BLE. I want you to do your research, make your proposal and draft the ADR on
  agreement."
- 2026-12-29, on the proposal (read when asked, not in the background; the pairing test now, the build after ADR-035):
  "Approved. Draft the ADR."
- 2026-12-29, on this ADR and its board: "Approved, and start pairing test."
- 2026-12-30, when ShotView no longer connected after the test: "Don't worry about phone pairing. you shall continue. I
  don't use the phone app at all."
- 2026-12-30, asked whether the build waits for ADR-035 to close: "Build now."

## What we know

**The Xero**

- **Its Bluetooth is documented**, in the owner's own
  [interface document](https://github.com/eamars/garmin_connect_library) (revision 0.8). Listing, reading and decoding the
  sessions are proven there on this Xero.
- **It works from this desk** (2026-12-29, a PC already paired with it, only reading): found in 5 s, 49 sessions listed
  3 s later. The day before, 47 sessions were read in 29 s, 0.6 s each. The Tab5 reads one in 0.3 s, and all 49 in 16 s
  ([progress](progress.md)).
- **It goes silent for up to 14 s** between its broadcasts, so a short search misses it.
- **No live shots.** A C1 Pro gives finished sessions only. Its software, 3.32, is
  [the newest listed](https://www.gpsrchive.com/Xero/Xero%20C1%20PRO.html).
- **It keeps about 50 sessions** of up to 100 shots. A session is one file under 1 KB on this Xero: each shot's speed to
  0.001 m/s and its time.
- **A session does not say which rifle it was.** All 50 of the owner's say "rifle", and none has a bullet weight.
- **Three things it says are not to be trusted:** the spread it stores (wrong in 7 of 50), the shots' numbers (gaps, one
  twice), and the time in its list: an hour late in daylight saving, until the Xero is switched off and on, when every
  session's moves by an hour. The shots' own speeds and times are right, so a session is known by its first shot's time.
- **Its own screen can show another time than the station:** it puts every session on the clock a phone last gave it. The
  owner's of 14 June, fired at 15:03 in winter time, stands there as 16:06: the summer hour, and the Xero's own stamp, 3
  minutes after the last shot. A session of the day agrees to a few minutes.
- **It is accurate to 0.1%** with rifles, 0.3 m/s at 320, and gives the speed at the muzzle: nothing to enter or correct
  ([manual](https://www8.garmin.com/manuals/webhelp/GUID-76BF3BAE-91A9-4BF6-9196-26F824CA8CAD/EN-US/Xero_C1_OM_EN-US.pdf)).

**Pairing**

- Both screens show a six-digit number, and a person says they are the same.
- **It must only be asked while the Xero offers it** (its Pair phone page). Asked at another time, it restarted.
- **It remembers more than one device, probably only two** ([the pairing test](progress.md), 2026-12-30): after it was paired
  with the Tab5, the PC still connected, and the owner's phone no longer did. He does not use it.

**How good an average is**

- Few shots say little. In the owner's eight sessions of 20 shots or more, the first five shots averaged 0.4 to 4.3 m/s off
  the whole session, and the first shot was up to 15 m/s off.
- What an average is sure to, 19 times in 20, for three spreads (SD):

  | SD | 5 shots | 10 shots | 20 shots |
  |---|---|---|---|
  | 1.5 m/s | 1.9 m/s | 1.1 m/s | 0.7 m/s |
  | 3 m/s | 3.7 m/s | 2.1 m/s | 1.4 m/s |
  | 4 m/s | 5.0 m/s | 2.9 m/s | 1.9 m/s |

- What moves a hold by 0.1 mil (estimated, not the resolver's figures):

  | Rifle | Range | Velocity off by |
  |---|---|---|
  | .22 LR, 320 m/s | 150 m | 4.2 m/s |
  | | 200 m | 2.6 m/s |
  | | 300 m | 1.5 m/s |
  | 6.5 mm, 830 m/s | 600 m | 7.8 m/s |
  | | 800 m | 5.2 m/s |
  | | 1000 m | 3.3 m/s |

**The station**

- **It has the place for it.** Truing already keeps a velocity beside the Kestrel's record and works the holds with it; the
  record stays as the Kestrel gave it (`st_rifles_true`, `st_holds_esp.c`). It does not say yet where that velocity came from.
- **Its pairing has no number.** The rifle's link pairs without one (`bt_host.c`); the Xero needs it.
- **It remembers three paired devices, and forgets the oldest for a fourth** (`CONFIG_BT_NIMBLE_MAX_BONDS`, 3 by default).
  That could be the rifle.
- **It holds three connections at once:** enough for the rifle, the Kestrel and the Xero. The shot timer's would be the
  fourth, for its own ADR.
- **NimBLE can ask to pair by itself,** which the Xero must never be sent unoffered: when a connection is to be secured and it
  holds no key, and when the other device has forgotten the key (`BLE_RESTART_PAIR`, on in our build, with no setting for
  it). The rifle's link counts on the second to notice a rifle that has forgotten the station (`link_service.c`).
- **329 KB are free** in the station's place in the flash.

## The screens

Board **35.34 A rifle's velocity from the Xero**, with the station's other boards
([proposal_boards.py](../ADR-035-planning_station/boards/proposal_boards.py)):

    venv/Scripts/python.exe docs/developments_plans/ADR-035-planning_station/boards/station_boards.py --only 35.34

- **Settings, Links** gets a third row, Chronograph. A tap looks for a Xero that offers to pair, then shows the number. Yes
  pairs it. Once it is paired, the row opens its page, which has Forget.
- **On the rifle in use,** one action more once a Xero is paired: From the Xero.
- **The sessions** come newest first, as the Kestrel's guns do: the time of the first shot, the shots, the average. The open one
  shows its average, what that is sure to, its spread and each shot in order.
- **Use 313 m/s, was 319 m/s** keeps it and goes back to the rifle, which then says "Velocity • Xero, 20 shots, 29 Dec". The
  session in use is ticked.
- **Back to the Kestrel's** is there while another velocity is in use, as on truing's page.

## What we do

1. **The pairing test** (done, 2026-12-30), with a station build made for it and thrown away: it pairs by the number, the bond
   outlives a restart of either, the PC still connects, and all 49 sessions were read right ([progress](progress.md)).
2. **The station's Bluetooth.** It remembers eight paired devices in place of three. A number is asked for only while a Xero is
   being paired. NimBLE no longer pairs again by itself, and the rifle's link notices a rifle that has forgotten the station
   by the error it then gets. The rifle's link, a forgotten one too, and the Kestrel are proven again on the Tab5 after this
   step, before anything is built on it.
3. **The Xero's protocol and its files,** a component of the station's (`devices/station/components/`) with no ESP-IDF in it,
   written from the interface document and built on a PC too, as `match` is. Its check runs on the PC against made-up sessions:
   good ones, a damaged one, one with a shot deleted, one of 1 shot and one of 100.
4. **The service,** one task beside the Kestrel's: look for the Xero, connect, list, read, let go. It searches through
   `bt_host`, which lets one search run at a time.
5. **The pages** of board 35.34, and their stand-in for the PC window.
6. **The proof** on the Tab5 with the real Xero (below).

**The rules it follows**

- **It only reads.** It never deletes or marks a session, starts one, or sets the Xero's clock, which it never asks for.
- **It asks to pair only on the pairing page,** and only while the Xero says it is ready. A Xero that has forgotten the station is
  told on the page, never paired again by itself.
- **It connects only when asked:** from opening From the Xero until the sessions are read or the page is left.
- **Average and spread are worked out from the shots.** The spread as the Xero's own screen has it (divided by the number of
  shots), so the two agree.
- **"Sure to about" is the 19 times in 20 above,** never under the Xero's own 0.1%. For one shot it says "not known". It covers
  chance only: another lot of ammunition or another temperature is not in it.
- **The last velocity kept counts,** from truing or from the Xero. Truing starts from the one in use. A rifle read from the
  Kestrel again starts with the Kestrel's, as today.
- **Beside the velocity, the rifle's file keeps** that it came from the Xero, the number of shots and the session's time. The
  sessions themselves are not kept.
- **The Xero's serial number,** which is in every file, is never kept, shown or logged. No real session goes into this
  repository, and no code from Garmin's app or from the open projects that read Garmin watches (their licence is not ours).

## What can go wrong

| What happens | What the station does |
|---|---|
| The Xero is off, or too far | "The Xero does not answer. Is it on, and near?" after 45 s, and Try again |
| The Xero has forgotten the station | "The Xero does not know this station any more", and Pair it again |
| The numbers differ, or No | Nothing is paired |
| The connection drops as soon as it is made (1 in 20) | The station connects again by itself, three times at most |
| The connection drops on the way | The sessions read so far stay and can be used; "Try again, 12 of 49 read" reads the rest |
| The Kestrel is picked, and off | The two take turns: the Xero is found up to 15 s later |
| One session arrives damaged | It is left out and the others are read |
| A session of a few shots | It can be used; "Sure to about" shows how little it says |
| Another rifle's session | "Use 829 m/s, was 319 m/s": the change shows it |
| No rifle in use | From the Xero is not there; it is the rifle in use that gets a velocity |
| The station does not know the date | The sessions have their dates; only "today" is not said |

## How the station shows it works

- Paired by the number, and still paired after the Tab5 and the Xero have both restarted.
- All sessions on the Xero, read on the Tab5: the same shots, averages and spreads as the PC tool reads.
- The newest session's average is the one on the Xero's own screen.
- The Xero's list is the same before and after.
- While the sessions are read, the Kestrel's readings go on; the rifle's link comes back by itself after, and a stage sent then
  arrives.
- The holds change with the velocity used, and go back with Back to the Kestrel's.
- The Xero switched off while it is being read: the page says so, and Try again works once it is on.
- Opened and left ten times, the station's free internal memory is back where it was.

## Not in this ADR

- **Live shots.** The Xero C2 has them; the owner's C1 Pro does not.
- **The rifle's unit.** Holds worked out on the unit without the station still use the Kestrel's velocity, as with a trued one.
  A stage sent by the station has the station's.
- **Writing the velocity to the Kestrel.**
- **Collecting sessions in the background,** or an archive of them on the card.
- **Leaving out shots.** A bad one is deleted on the Xero, and the session read again.
- **Velocity and temperature.**
- **The agent's interface.** No agent reads the Xero or sets a rifle's velocity.
