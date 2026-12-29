# The OWMC link

How the rifle's unit, the station and the shot timer talk to each other: one protocol for all three, and for any
device made later. It is defined in [ADR-035](README.md); the timer's part is used by ADR-036.

Status: **approved by the owner 2026-12-22; built the same day between the rifle's unit and the station**
(`components/owmc_link`, `link_service`, `bt_host`), for `stage` and `card`. The timer, `countdown` and `heading` are
not. What is marked "measured first" is settled on a device before anything
relies on it.

## What it is for

The owner's use (2026-12-19):
1. The match and its dope are worked out and kept on the station.
2. The station takes the weather and the wind from the sensors around it.
3. The dope and the stage's time go to the unit on the rifle.
4. The stage's time goes to the shot timer.

With no station, the timer and the unit keep each other in step: the Companion (ADR-036, boards 36.6 to 36.9).

Every use the boards draw, as what moves between which two:

| Use | Between | What moves | Pace |
|---|---|---|---|
| A stage to the rifle: its holds and its time (35.2) | station → rifle | up to 15 rows and a time, about 1 KB | once a stage; seconds are fine |
| The station knows the rifle's card: its size, its rows' names, which stage it holds (35.2, 35.12) | rifle → station | a few values | with the stage |
| The stage's time to the timer (36.3) | station → timer | a time, the stage's number and name | once a stage |
| One armed state on the rifle and the timer (36.9) | rifle ↔ timer | armed, running, stopped, the time | at once |
| The beep starts the rifle's timer (36.6) | timer → rifle | "started, at this moment" | lands late and is back-dated, to within 0.1 s of the beep |
| A run kept on the station (35.15, 36.6) | timer → station | the beep, each shot, each call | as it happens, and whole again after a drop |
| North from the rifle (35.3, Line up with the rifle) | rifle → station | the compass heading | a few a second, for some seconds |
| Who shoots next (35.15) | station → timer | a name | once a shooter |

Every one is between two devices a few metres apart. None needs a third device to pass a message on, and none needs
one device to speak to many at once.

## The rules

1. **Each device does its own job alone.** The unit levels, times and shows its card; the timer times; the station
   plans. A link adds to that and is never needed for it.
2. **Any two link directly.** No device is the centre and none passes messages on. With the station away, the timer
   and the rifle carry on together.
3. **One protocol.** The same messages between any two devices. What differs is only what each device has to tell.
4. **Every shared thing has one owner.** The owner tells it; the others ask the owner to change it. What a screen
   shows of another device's thing is what its owner last told.
5. **A link may drop at any moment and nothing is lost.** A thing is always told whole, never as a change to what was
   told before, and it is told again at every connection to whoever wants it.
6. **Bluetooth only.** No Wi-Fi in the field (the owner: power).

## Kinds

A device is of one kind, and says so.

| Kind | The device |
|---|---|
| `rifle` | the unit on a rifle |
| `station` | the planning station |
| `timer` | the shot timer |
| `sensor` | later: a weather or wind sensor of ours |

A kind is a contract: what a device of that kind tells, and what it can be asked (below). Any device that keeps the
contract is of that kind, whoever made it.

**Others' devices** (the owner, 2026-12-19: not supported for now; each belongs to one of the kinds). A device that
does not speak the link joins through an adapter on one of ours: code that speaks the other maker's protocol and
gives the rest of the firmware that kind's things, as if they had come over the link. The station's Kestrel reader is
already this for a `sensor`. A commercial shot timer would be a `timer` the same way. None is built for this ADR.

## The radio: Bluetooth LE

**One service, two pipes.**

| | UUID |
|---|---|
| The service | `6f776d63-0000-4c69-6e6b-f849f583cca2` |
| Lines to the device reached (written, each write answered) | `6f776d63-0001-4c69-6e6b-f849f583cca2` |
| Lines from the device reached (indicated, each one confirmed) | `6f776d63-0002-4c69-6e6b-f849f583cca2` |

Each pipe carries the lines of one direction, cut into packets as they fit. A line ends at its newline, wherever the
packets fall. Both ends ask for the largest packets the other allows.
- **Every packet is acknowledged by Bluetooth** (a write with its response, an indication with its confirmation). A
  line is delivered, or the connection is known to be broken and everything is told again at the next one. Packets
  that need no answer can be dropped unseen when a stack runs out of room; the link says too little, too rarely, to
  need their speed.
- **The pipes themselves ask for no encryption,** since `hello` must pass before two devices are linked. The firmware
  checks, line by line, whether the connection is encrypted (Linked once, below).
- **The device that reached out sets the connection's timing.** The rifle skips no meeting while its timer is armed
  or running, so a start is never held back. The timing itself is measured first (below).

**Who reaches out.** The station reaches for the timer and the rifle, and the timer for the rifle. The rifle only
waits to be reached. Searching for a device costs more than waiting to be found, so the device with the bigger
battery does the searching. A kind added later takes its place in that order.

**How a device is found.** A device that can be reached advertises one field beside the flags: Service Data with a
128-bit UUID, holding the service's UUID and then six bytes: the link's number (one byte), its kind (one byte: 1
`rifle`, 2 `station`, 3 `timer`, 4 `sensor`) and its own 7-digit number (four bytes, the low byte first). That is 27
of the 31 bytes an advertisement holds. There is no separate list of services, no scan response and no name: the kind
and the number are the name. A list of devices in reach
is made from the advertisements alone, the nearest first by signal, and shows each as the boards do: HUD-1234567 (a
rifle's unit, the name on its Kestrel page), Timer-7654321, Station-7654321.

**When a device can be reached** is its own firmware's choice, not the protocol's (the owner, 2026-12-19). The
protocol needs no standing link: whatever is wanted is told at each connection. What each device does, as planned:

| Device | Its link is open |
|---|---|
| The rifle | while it is awake and has a device linked, and while its linking page is open. Closed while it idles or sleeps, as its radios are today: a dark rifle is not expected to answer (the owner). A unit with nothing linked never starts Bluetooth for the link |
| The timer | to the station while it is awake. It reaches for its rifle while it is awake with the Companion chosen |
| The station | it reaches for its rifle and its timer whenever it is on |

Two linked devices that are both awake and in reach stay connected: a connection kept costs less than finding each
other again. A device that reaches out and does not find the other keeps looking and says so on its screen (the
station's rail, the timer's line, the rifle's band) with the same three looks everywhere: not linked, linked and out
of reach, connected.

**Linked once, by a person at both ends.**
1. On the device that reaches out, the other is picked from the list of devices in reach.
2. It connects, the two say `hello`, and it sends `{"ask":"link","id":1,"now":5012400}`.
3. The device reached asks its owner once, with the other's name and what the link lets it do ("Link Timer-7654321?
   It starts your stage timer on the beep."): **Link** or **Not now**. No answer in 30 s is Not now.
   - Link: it answers `{"ok":1}`.
   - Not now: `{"no":1,"why":"refused"}`. The asker says so and asks no more.
   - While its linking page is not open, or somebody else is being asked, it does not ask its owner, and answers
     `{"no":1,"why":"busy"}`. The asker asks again every few seconds while its linking screen stays open.
   - Link deletes a bond it still has with that device before it answers: Bluetooth makes no new bond over one kept.
4. After `ok`, the device that reached out starts Bluetooth's own pairing (LE Secure Connections, with no code to
   type), and each keeps the bond in its flash.
5. On every later connection, the device that reached out starts the encryption with the bond it kept, before
   `hello`. From then on the two connect by themselves, and what they say is encrypted. Only that bond counts: when the
   other has forgotten it, a Bluetooth stack may quietly make a new one, which nobody agreed to. The device that reached
   out gets the error, or sees that the key is another, and says the other forgot it; the device reached ends the
   connection.
6. On a connection that is not encrypted, a device answers `hello` and `ask link` only. Any other request gets `no`
   with `not linked`; anything else is dropped.
7. **Forget** deletes the bond on the device where it is pressed.
   - Pressed while the two are connected: the device first tells the other, `{"ask":"forget","id":7,"now":93400}`,
     over the encrypted link, and the other forgets too. Both then say not linked (36.9).
   - Pressed while they are apart, only that end forgets. If it was the device reached, the other's encryption fails
     for a missing key: it says not linked, and offers to link again. If it was the device that reaches out, it
     comes back as a stranger, if at all: the device reached shows it out of reach until it is forgotten there too.
   - Nothing else deletes a bond: not a failed encryption, and not what a stranger says of itself.
   - A new Link, answered on the device reached, replaces the bond kept for that device.

The pairing does not guard against somebody in the middle at the moment of linking; the press on Link is the guard.
That is accepted: the link carries holds and times, and a link is made once, by its owner, with both devices in hand.

A device keeps one link to each other kind for now: a rifle one station and one timer, a timer one rifle and one
station, a station one rifle and one timer. Linking a second of a kind replaces the first (36.6). The messages do not
limit this; the screens do.

## The messages

A message is one line of JSON: one object, UTF-8, ended by a newline, at most 4096 bytes. JSON because a person or an
agent can read a capture of it, both projects already read JSON, and at these sizes its length costs nothing.

There are six, named by their first key:

| Message | Meaning | Example |
|---|---|---|
| `hello` | Who I am. The first line each way on every connection | `{"hello":{"link":1,"kind":"rifle","number":1234567,"version":"1.7.0","tells":["card","countdown","heading"],"now":88120}}` |
| `want` | The things of yours I want told. Replaces the list I sent before | `{"want":["stage"]}` |
| `tell` | One of my things, whole, as it is now | `{"tell":"card","now":88150,"is":{"rows":12,"names":"letters"}}` |
| `ask` | Please do this to one of your things. `id` names the request | `{"ask":"countdown.start","id":3,"now":5019000,"with":{"at":5018870}}` |
| `ok` | The request with this `id` was done | `{"ok":3}` |
| `no` | The request with this `id` was not done, and why | `{"no":3,"why":"not armed"}` |

- **`hello`** gives the link's number (`link`), the kind, the device's number, its firmware version, the things it
  tells (`tells`) and its clock (`now`).
- **`want`**: the owner tells each thing wanted at once, as it is now, and again each time it changes. A thing that
  costs something to make (the heading keeps the compass reporting) is made only while somebody wants it. A name the
  owner does not know is skipped. A device that wants nothing sends no `want`; nobody waits for one.
- **`tell`**: `is` holds the thing, or `null` when there is nothing to tell (no stage sent yet). When a thing changes
  twice before it could be sent, only the newest is sent.
- **`ask`** is answered once, by `ok` or `no`. `id` is the asker's own number, any one it has no unanswered request
  under on this connection. The asker then sees the result in the owner's next `tell`. A request that was not
  answered when the link dropped is not sent again: the asker follows what the owner tells when the link is back.
- **`why`** is a short word for the log and the screen. Four are acted on:

  | `why` | The asker |
  |---|---|
  | `not linked` | says not linked, and offers to link |
  | `busy` | asks again in a few seconds, while its screen for it stays open (linking only) |
  | `refused` | says so, and asks no more |
  | `unknown` | no such request on this device: stops offering what needs it |

**Times.** Every device has a clock that counts milliseconds from its own start, a whole number that never goes back
while the device runs. `now`, on every `hello`, `tell` and `ask`, is the sender's clock as the message leaves. A
moment inside a message (`at`, `started_at`, `beep_at`) is on the sender's clock too. The receiver works out how long
before `now` the moment was, and takes it as that long before the line's newline arrived. A moment later than `now`
is taken as `now`. Nothing is kept between messages. What is lost is the message's own time on the way, a
few hundredths of a second at most by the Bluetooth link's timing; it is measured first against the 0.1 s the
Companion needs. Should it need to be better, a receiver can use the shortest delay it has seen on the connection,
with no change to the messages.

The time of day is not on the link. The station stamps what it shows ("On the rifle 08:42") with its own clock.

**Read leniently.** A key that is not known is skipped, so a newer device can say more to an older one. A message's
meaning never changes; something new gets a new name. The link's number rises only for a change that an older device
would misread. Two devices with different numbers say `hello` and nothing more, and each says the other needs an
update.

## The things, by owner

| Thing | Owner | Taken by | For | Built |
|---|---|---|---|---|
| `stage` | station | rifle, timer | the rifle's rows and time; the timer's time | ADR-035, step 6 (the rifle); the timer with ADR-036 |
| `card` | rifle | station | the card's size and names, which stage it holds | ADR-035, step 6 |
| `countdown` | rifle | timer | the Companion | with the unit's side of ADR-036 |
| `heading` | rifle | station | Line up with the rifle | the ADR after this one |
| `run` | timer | station | a run kept on the station, the squad's timing | ADR-036 |
| `shooter` | station | timer | who shoots next | with board 35.15, if approved |

### `stage`, the station's

The stage as it was last sent: **Send to the rifle** makes a new one, and a wind that moves later does not change it
until it is sent again. The station keeps it on its card with the match (what went to the rifle, in the match's
`.plan.json`), so it is the same stage after a restart.

```json
{"tell":"stage","now":40961233,"is":{
  "rev":212,
  "match":"PRS Rimfire, round two","number":4,"name":"Port holes",
  "time_s":120,
  "rows":[
    {"range_m":113,"up_mil":1.3,"right_mil":0.6,"gust_right_mil":0.9},
    {"range_m":150,"up_mil":2.4,"right_mil":0.8,"gust_right_mil":1.2}
  ]}}
```

| Field | Meaning |
|---|---|
| `rev` | A number that names this version. The station never uses one twice (a count kept in its flash) |
| `match`, `number`, `name` | The stage's match, number and name. Left out where there is none (a list made by hand, the dope card) |
| `time_s` | The stage's time in seconds, when the match file gives one number. Left out when it does not |
| `rows` | The rifle's rows, in the card's order, at most 15. The rifle names them itself (A, B, C or 1, 2, 3). Targets with the same holds are already one row; with a plan, the rows hold the plan's numbers (ADR-035) |
| `rows[].range_m` | The row's range in metres |
| `rows[].up_mil` | The elevation: up is positive, down negative |
| `rows[].right_mil` | The wind's hold: right is positive, left negative |
| `rows[].gust_right_mil` | The gust's hold, the same way. Left out when it is not known |

Holds are given to 0.01 mil, and one smaller than that as 0.01 on its side, so 0.00 is no wind; the rifle rounds to its card's 0.1 mil and keeps the side of a hold that rounds to 0.0.

**The rifle** takes a stage only on **Pull**: its rows replace the card, as a Kestrel pull does, and its time goes to
the stage timer. A stage told with the `rev` the card already holds is nothing new to pull. A stage that needs more
rows than the card has is not sent; the station knows the size from `card`.
**The timer** takes the time, the number and the name, and skips the rows.

### `card`, the rifle's

```json
{"tell":"card","now":93400,"is":{"rows":12,"names":"letters","stage":{"from":7654321,"rev":212}}}
```

| Field | Meaning |
|---|---|
| `rows` | The card's size: 10, 12 or 15 |
| `names` | How the rows are named: `letters` or `numbers` |
| `stage` | The stage the card holds, as it was taken: the station's number and the stage's `rev`. Left out once the card is changed on the unit (by hand, a Kestrel pull, the unit's own resolver), or was never taken from a station |

The station shows **Waiting for Pull** from its `stage` until a `card` names that `rev`, then **On the rifle** with
the time it first heard so, kept with the match. A `card` that names another station, or a `rev` the station does
not hold, is a stage not on the rifle.

### `countdown`, the rifle's

The rifle's stage timer (ADR-006). The rifle owns it; a linked timer asks.

```json
{"tell":"countdown","now":89012,"is":{"state":"running","time_s":90,"started_at":88862}}
```

| `state` | Meaning | With |
|---|---|---|
| `idle` | No timer armed | `time_s`: the time it would arm with |
| `armed` | Armed, waiting for the start | `time_s` |
| `running` | Counting down | `time_s`, `started_at`: the moment it started |
| `paused` | Stopped before its end | `time_s`, `left_ms`: what was left |
| `ended` | The time ran out | `time_s` |

| Request | Meaning |
|---|---|
| `countdown.arm` | Arm it, as a tap on a preset does. `with.time_s` gives the time; without it, the time it would arm with |
| `countdown.start` | Start it from the moment `with.at`. Refused unless armed |
| `countdown.stop` | Stop a running one where it is: `paused` |
| `countdown.disarm` | Take it away, in any state: `idle` |

Every start the unit has today stays; these are one more way. A paused timer is continued on the unit, as today; the
Companion's boards have no continue. The states and requests are drawn from boards 36.6 to
36.9, and are settled with the unit's side of ADR-036.

### `heading`, the rifle's

```json
{"tell":"heading","now":90210,"is":{"bearing_deg":123.4,"accuracy":"high"}}
```

The bore's magnetic bearing, 0 to 360 clockwise from magnetic north, about five a second while wanted, and the
compass's own word for how good it is: `low`, `medium`, `high`. `is` is `null` while the unit has no bearing to give
(held too steep).

### `run`, the timer's

A run: a string or a stage timed. Told at each change while it runs, and whole when it is done.

```json
{"tell":"run","now":5107020,"is":{
  "id":17,"timer":"companion","state":"done","stage":4,"time_s":120,"beep_at":5018870,
  "shots":[{"t_ms":3210},{"t_ms":11400,"call":"hit"},{"t_ms":19800,"not_a_shot":true}]}}
```

| Field | Meaning |
|---|---|
| `id` | The run's number on this timer, never used twice |
| `timer` | Which timer timed it: `ipsc`, `prs`, `companion` |
| `state` | `standby` (waiting for the beep), `running`, `done` |
| `stage`, `shooter` | As the station gave them, when it did |
| `time_s` | The stage's time, where the timer counts one down |
| `beep_at` | The beep's moment |
| `shots` | Each shot heard: `t_ms` from the beep; `call`, `hit` or `miss`, where one was made; `not_a_shot` when it was struck in review |

| Request | Meaning |
|---|---|
| `runs.after` | Tell every kept run with an `id` above `with.id`, the oldest first |

The timer keeps the day's runs. A station that was away asks for the ones it lacks when it is back, so a dropped link
loses no run.

### `shooter`, the station's

```json
{"tell":"shooter","now":40999000,"is":{"name":"Sam"}}
```

### Where the timer's stage time comes from

One rule, so the rifle and the timer never show two times:
1. With the Companion chosen and a rifle linked and in reach: the rifle's `countdown`.
2. Else, with a station linked and in reach: the station's `stage`.
3. Else its own setting.

## The owner's use, message by message

**The dope and the stage's time to the rifle.**

```
station → rifle   {"hello":{"link":1,"kind":"station","number":7654321,"version":"1.7.0","tells":["stage","shooter"],"now":40960100}}
rifle → station   {"hello":{"link":1,"kind":"rifle","number":1234567,"version":"1.7.0","tells":["card","countdown","heading"],"now":88120}}
station → rifle   {"want":["card"]}
rifle → station   {"want":["stage"]}
rifle → station   {"tell":"card","now":88150,"is":{"rows":12,"names":"letters"}}
station → rifle   {"tell":"stage","now":40961233,"is":{"rev":212, ...}}
                  Pull is pressed on the rifle
rifle → station   {"tell":"card","now":93400,"is":{"rows":12,"names":"letters","stage":{"from":7654321,"rev":212}}}
```

The station keeps the stage it sent and tells it again at every connection, so nothing is lost if the link drops
before Pull. A rifle that is dark is not reached: the station says **Rifle not connected** (ADR-035, board 35.2).

**The stage's time to the timer.** The same `stage`, told to the timer when it wants it.

**No station: the Companion.**

```
timer → rifle   {"want":["countdown"]}
rifle → timer   {"tell":"countdown","now":88150,"is":{"state":"armed","time_s":90}}
                the officer's beep, heard at 5018870 on the timer's clock and known 130 ms later
timer → rifle   {"ask":"countdown.start","id":3,"now":5019000,"with":{"at":5018870}}
rifle → timer   {"ok":3}
rifle → timer   {"tell":"countdown","now":89012,"is":{"state":"running","time_s":90,"started_at":88862}}
```

Arming on the unit reaches the timer as a `tell`; arming on the timer reaches the unit as `countdown.arm`. Either way
the rifle's `countdown` is what both show.

## When something goes wrong

| What happens | What each does |
|---|---|
| The link drops | Each carries on alone and shows the other out of reach. At the next connection both say `hello`, send `want`, and tell everything wanted, whole |
| The rifle goes dark after a stage is sent, before Pull | The stage waits on the station. The rifle connects when it wakes; Pull then takes it |
| Pull with no station in reach | The dope tile says so, as it does for a Kestrel that did not answer |
| The timer hears the beep with the rifle out of reach | The timer runs its own countdown. The unit starts on a tap, as now. When the two meet again the rifle's `countdown` wins (36.9) |
| A request arrives that the owner cannot do | `no`, with why; nothing changes |
| One end forgot the other while they were apart | The other keeps its bond. It says not linked (the device reached forgot) or out of reach (the device that reaches out forgot), until it is linked again or forgotten there too |
| The link's numbers differ | `hello` only; each says the other needs an update |
| A line is not JSON, or longer than 4096 bytes | Dropped and logged; the connection stays |

## What it does not carry

- **Files.** A match file goes to the station over Wi-Fi at home, or on the card (ADR-035). Firmware is not in scope
  (the owner).
- **Messages passed on, or one device speaking to many.** No use needs either.
- **The Kestrel's own traffic.** A Kestrel is read by its own protocol, by the station, or by a unit with no station.

## Measured first

- **The unit's memory with Bluetooth up while it is awake** and two devices connected: free internal RAM and the
  largest DMA block against the build before, with `state_change` and `layer_tour --min-largest-dma 70000`. With the
  Kestrel's Stream up, `layer_tour`'s mark fails today (ADR-026). If it fails here too, the unit opens its link only
  for a job (Pull, an armed timer, a linking page). The protocol allows that: nothing in it needs a standing link.

  **Measured 2026-12-22** on `owmc-3861330` (v1.5.0-206 with room for three connections; this service, open while awake
  and closed at idle; a PC connected, sending 1 KB every 2 s and taking a line a second; Wi-Fi on):

  | Internal RAM | Bluetooth off | On, a device connected |
  |---|---|---|
  | Free, steady | 147 KB | 113 KB |
  | Free, the lowest | 136 KB | 110 KB |
  | Largest DMA block, steady | 70 KB | 39 KB |
  | Largest DMA block, the lowest (after a wake) | 57 KB | 32 KB |
  | The largest piece anything asked for | 8.8 KB (idle's task) | 9.4 KB (Bluetooth's own start) |

  `layer_tour`, `state_change` with its three idles and wakes, a snap over Wi-Fi and a check for an update all did their
  work: no request for memory failed, no restart; the PC was connected again 9 to 10 s after each wake. The 70 KB mark
  fails with Bluetooth on, and with it off in this build: it was set when that much was free, and nothing asks for a
  piece a seventh of it. **The link stays open while the unit is awake** (the owner, 2026-12-22), and the mark becomes 20 KB, twice
  the largest piece asked for. Not measured: two devices connected at once (one cost nothing over none, as the stack
  takes its room for three at its start), and what the open link costs the battery.
  **Measured again as built** (2026-12-22, the Tab5 linked): free 113 KB, the largest DMA block 37 KB, `state_change`
  passes. With nothing linked Bluetooth stays off and nothing changes: 148 KB and 70 KB.
- **How soon they meet:** the pipes open 0.5 s after connecting; a rifle that wakes is met again after about 3 s.
- **The Kestrel beside the link on the unit.** With the unit as the Kestrel's phone, a pull runs with the station
  connected (2026-12-22, the emulator). Not tried: whether the owner's Kestrel still takes the unit as its HUD with the
  link's service in the same table. Receiving from the phone app has the radio alone: the link closes for it and comes
  back by itself.
- **The start's lateness** over a real link against the Companion's 0.1 s, and the connection timing that gives it.
- **Three links at once through the Tab5's C6:** a rifle and the Kestrel run together (2026-12-22); a timer with them is
  not tried.
- **The StopWatch's Bluetooth:** its product page lists Wi-Fi only (ADR-036).
- **How soon the timer finds its rifle after a wake,** and what the search costs its 450 mAh cell.

## Trying it without the devices

`tools/link/link_check.py` builds the shared part (`components/owmc_link`) on a PC and gives it every message written in
this page: whole, cut short at each byte, and with a byte changed. It then has a station and a rifle talk over a line that
cuts, drops and fills up. This page and the code can't part without it failing.

`tools/link/link_run.py`, run from the venv on a PC with Bluetooth, plays a station to a real unit: `link` asks to be
linked, `stage 4` sends a stage and waits for its Pull, `forget` forgets both ways, and `stranger` tries what must be
refused. Windows keeps the bond as the station would, but may ask for encryption late or drop the connection as it makes
a new bond, so linking again after one side forgot is tried between the two devices.
