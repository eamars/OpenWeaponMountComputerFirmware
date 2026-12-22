# The unit's settings against the station's

Every row of the unit's settings pages (2026-12-22, from the code: `devices/rifle/main/ui/settings` and the rows other
modules add), and what the station has for it. The owner asked, "to see if any settings should be in the station but left
out". **On the station:** it has it. **Missing:** it belongs there; proposed on board 35.26. **The unit's alone:** nothing on
the station for it to set.

**Built 2026-12-22,** all six and the clock, as board 35.26 has them.

## Was missing on the station

In the order they matter.

| # | On the unit | On the station before | Now |
|---|---|---|---|
| 1 | Switches itself off cleanly on a nearly empty battery (no setting; ADR-034) | Runs until the battery cuts out. The keyboard's light blinks at 15% and at 5% | The same: at 5% and falling it says so for a minute, then switches off, its files closed. No setting |
| 2 | **Sleep timeout:** off by itself after 1, 2 or 5 hours untouched, or never | Only the screen goes dark (Sleep after); forgotten in a bag it runs flat | **Switch off after** in Power: 1 h, 2 h, 5 h, never. 2 h to start with; never while charging |
| 3 | **Wi-Fi remote control:** a switch, off at first, that asks before it is turned on | The agent's interface answers anyone on the same Wi-Fi, with no switch: they can store, change and remove matches | **Agents on the network** in This station, under the name they reach it by: a switch. Off at first, as on the unit |
| 4 | Version and update says which version did not start, when the unit fell back to the one before (ADR-029) | Falls back the same way and says nothing | The Firmware row's second line: "v1.7.0 did not start" |
| 5 | **Rotation:** 0, 90, 180, 270 degrees | Only over the USB cable (`rot`) | **Upside down** in Screen: on or off, for a stand or a cable on the other side |
| 6 | **Kestrel:** which one it is linked to, find another, forget it | Picked while adding a rifle; which one is in use, and letting it go, are nowhere | Its row in **Links** (drawn on 35.12 with the rifle and the timer), built with the rifle's link |

Found on the way, and not a setting of the unit's: the station's **clock can't be set by hand**. Wi-Fi sets it, and at a range
there is none; its own chip keeps it, so this matters only after its battery was out. Proposed: the Date and time row in This
station opens it.

## On the station

| On the unit | On the station |
|---|---|
| Brightness | Screen, Brightness (from 20%) |
| Skin | Screen, Skin; no restart |
| Idle timeout | Screen, Sleep after |
| Wi-Fi: on or off, set up by phone, its network, name and address, Forget network | Wi-Fi, with several networks kept |
| Charge current | Power, Charge at (0.5 or 1 A, what its charger can do) |
| Power off | Power, Switch off |
| Version, Check for update, Update available | This station, Firmware |
| Kestrel: Find Kestrels nearby | Rifles, Add a rifle |
| Wi-Fi remote control | This station, Remote control (2026-12-23) |
| Reboot | The status corner, Restart (2026-12-23) |

## The unit's alone

| On the unit | Why not on the station |
|---|---|
| Foreground, Background, Roll and Pitch display gain, Level threshold, Colours (four) | The level's, and the station has none |
| Timer step, Start timer on a shot, Next target on a shot, Shot sensitivity | The stage timer and the shot are the rifle's |
| Target names, Card size | The rifle's card. The station needs both, and the link tells it (`card`): the shooter sets them once |
| Level zero, Compass, Factory calibration | Sensors the station does not have. Its own motion sensor has Calibrate |
| Kestrel: HUD or Phone mode, How to pair | The station is always the phone's side: nothing to choose, no pairing on the Kestrel |
| USB current limit, Charge voltage | The Tab5's charger sets both itself |
| Log level, Game rotation, Linear accel, Rotation vector, USB remote control | A developer's. The station's console needs the cable in it |
| Build, the other slot | A developer's; the remote control's `state` and `ota` say them |
| Reset Screen, Stage, Kestrel, Power, Developer | The station has few settings, each a tap from what it was |

## Beyond the settings

What else the unit does, against the station (2026-12-23, the owner: "check if there are good features ... still not ported").

| On the unit | On the station |
|---|---|
| Its power button: held, a menu | The status corner, on every page; the Tab5's button can't be read |
| Why it started, a crash's task and path, the tasks a watchdog waited for (ADR-005, ADR-024) | The same part, shared |
| A frozen screen restarts it | The same, after 10 s; not while an update clears the flash |
| Its log kept over a restart, read over Wi-Fi | The same part, shared, while Remote control is on |
| Why it was switched off (ADR-033) | In its log on the card and in `lastreset` |
| Memory it could not get, said | The same part, shared |
| A new firmware offered when it finds one | A tag on the first page's Settings |
| Falls back to the firmware before when a new one does not start (ADR-029) | The same part, shared, since the station's first update |
| A press on a flat battery says so and goes off (ADR-034) | At 5% it says so for a minute, then goes off, also just after it is switched on |
| Charging that does not charge, said (ADR-034, ADR-016) | Not: the Tab5's charger tells only whether it charges. Its Power page shows the current |
| Waking by movement | Not: it is carried latched to its keyboard, and would wake at every step |
