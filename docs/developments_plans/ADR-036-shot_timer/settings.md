# The unit's settings against the shot timer's

Every row of the unit's settings pages (2026-12-22, from the code: `devices/rifle/main/ui/settings` and the rows other
modules add), and what the timer has for it, as ADR-035 did for the station. The owner asked "to see if there is anything
missing in the menu that you should carry over to the shot timer". **On the timer:** it has it. **Was missing:** it belongs
there, and is built as board 36.11 draws it (approved by the owner the same day). **The unit's alone:** nothing on the timer for it to set.

## Was missing on the timer

In the order they matter.

| # | On the unit | On the timer before | Built |
|---|---|---|---|
| 1 | **Wi-Fi:** on or off, Set-up QR code, its state, Forget network | None of it on a screen. The set-up code is only on the bring-up check, which the remote control opens from a PC. So a timer can't be given a network by its owner, and its updates need one; nor can its radio be switched off for a day at a range | **Wi-Fi** in Settings: on or off with its state, Set-up code while it has no network, Forget network once it has one (asks first) |
| 2 | **Wi-Fi remote control:** a switch, off at first, that asks before it is turned on | Off at first, but switched only from a PC, and no screen says it is on | **Remote control** on the Wi-Fi page, once there is a network: a switch with the unit's mark of a setting that can do harm, asked before it is turned on |
| 3 | **Update available:** the first row of Settings, only when there is one | On the Version row, the last of five: below the edge until the list is scrolled | The same first row, in the same orange |
| 4 | Power says the battery, USB and the charge | A percent; nothing says whether it charges, and its green light is off by the owner's choice | A bolt beside the percent in Ready, and "Battery 82%, charging" on the Power page |
| 5 | **Idle timeout:** 1, 5 or 10 minutes, or never | Dark after 5 minutes, fixed | **Dark after** in Power, the same choices. Never is for a timer on a barricade, its stage time to be read |
| 6 | The remote control's `lastreset` and `ota` say which version did not start (ADR-029) | The same; its screens say nothing | A line on the Version page: "v1.6.0 did not start" |

## On the timer

| On the unit | On the timer |
|---|---|
| Brightness | Screen, Brightness (from 10%) |
| Skin | Screen, Skin; restarts, as the unit |
| Sleep timeout | Power, Off after (10 or 30 min, or never) |
| Off by itself on an empty battery | The same, between runs only |
| Shot sensitivity | Microphone, in each timer's menu: the gun, its line by hand, how far apart two shots are |
| Version, Check for update | Version |
| Reboot, Power off | The red button's menu |

## The unit's alone

| On the unit | Why not on the timer |
|---|---|
| Foreground, Background, Roll and Pitch display gain, Level threshold, Colours (four) | The level's, and the timer has none |
| Rotation | A button's word stands beside its button: turned over, the words would be on the wrong side of the round |
| Timer step, the presets | The timer has one stage time, set in steps of 5 s, a held sign faster |
| Start timer on a shot, Next target on a shot | The timer starts on the officer's press |
| Target names, Card size | The rifle's card |
| Kestrel (mode, pairing, which one) | It reads no Kestrel; the station and the unit come to it with ADR-037 |
| Level zero, Compass, Factory calibration, Game rotation, Linear accel, Rotation vector | Its motion sensor is not used |
| USB current limit, Charge current, Charge voltage | Its cell is built in, and its charger is set for it |
| Log level, USB remote control | A developer's, over the cable |
| Build, the other slot, the address on the network | A developer's; the remote control's `state`, `ota` and `wifi` say them |
| Reset Screen, Stage, Kestrel, Power, Developer | Few settings, each a tap from what it was. What a match must not have (Fixed, On the button, a par) is said in Ready |
