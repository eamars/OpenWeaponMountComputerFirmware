# ADR-034: low battery, how the unit starts and stops

Status: **Built**. Approved by the owner on 2026-12-14 ("Approve ADR-034"); built and proven on owmc-3861330 on 2026-12-15.

## What we want

- **Start only with a margin.** A nearly flat unit does not start the whole system only to switch itself off again a few minutes later.
- **Charge first.** Plugged in with too little charge, it charges first, showing only its battery, and starts on a press or by itself once it has enough.
- **Stop cleanly before the battery is empty, whatever feeds it.** That covers a supply too weak to run the unit too.

## Owner's direction (2026-12-14)

- A minimum charge to start, "just like normal laptop and phone does": with the shutdown at 5%, the start at 8% or 10%. "In the charge mode the device will stay mostly in charge, and turn on after the threshold exceeds some number."
- It is meant for a supply that cannot run the unit with everything on, such as a PC's port at the 100 mA input limit.
- "Design the mockup first." The charging screen darker, about half the brightness, with fewer elements, the girls' versions especially: "turn off almost everything except for the battery indicator".
- On starting by itself at the start level: "I'm on the fence of auto turn on, I need supporting evidences to support either decision."
- "Perhaps don't change the layout, so when the charge is above the threshold then you can show the bootscreen. And I want the transition to be seamless."
- For the girls' editions: "you don't need to keep the girl's image while charging, as AMOLED should be more power efficient when the background is black." Then: "keep all three versions layout the same while charging -- the colour can be different to match the theme. Then on boot, the girls image will kick in."
- Asked whether to turn off the unit's start when USB is plugged in: kept (it cannot be switched off; see below).
- On the line "Press to start, or at 30%": "reads confusing to me"; then "Consider the minimalism design, I don't think we need to show 'starts at 30%'."
- After step 1, two levels: "auto power on at 30%, and can be pressed turn on at 10%, and <10% on press the screen should shows insufficient battery." And "when charging the screen shall has the brightness of 50% or even less. This amoled is almost invisible so perhaps just set to the minimum the menu supports." The menu's lowest is 50%.

## What we know

From ADR-033's tests on owmc-3861330 (2026-12-14), the code and the AXP2101 datasheet (`components/XPowersLib/datasheet`):
- **The clean low-battery power-off asks the wrong question.**
  - It fires when the unit is not on USB, at most 5% and under 3.6 V, two readings in a row (`services/pmic_axp2101.cpp`).
  - "On USB" is `isVbusIn()`: USB power good (0x00 bit 5) and not in VINDPM (0x01 bit 3, the PMIC holding a sagging supply up).
  - So on a supply too weak to run the unit, the battery runs down with "on USB" true. There is no clean power-off then; the PMIC's hard cut at 3.0 V VSYS (0x24) ends it instead.
  - The PMIC says whether the battery is charging, idle or discharging (0x01 bits 6:5). That is the question the power-off means to ask.
- **"On USB" read false 4 s after a plug-in.** ADR-033's temporary build, with its low-battery level above any battery, switched itself off 4 s after the charger was plugged back in (`ran_s=4`), on a charger that works. Step 1 found why (below): it was not a flag misread.
- **Step 1, at a plug-in** (five plug-ins from off, every 100 ms for 10 s; four on the desktop charger, one on the PC's port):
  - Every time "on USB" was false, USB was really gone: the PMIC measured 0 V on it, with power good and VINDPM agreeing. No flag ever misread.
  - Twice the power really went: the owner's cable is a pogo connector, and its contact bounces. Once USB was gone for 0.7 s, 2 s after the start. Once it was gone from 0.2 s on: a touch had started the unit, and it then ran on its battery until the plug was reseated.
  - The low-battery power-off counts readings, not time. It reads every 2 s, and every plug or unplug wakes it for an extra reading at once: in that 0.7 s gap two readings came 89 ms apart. So "two readings in a row" can take a tenth of a second, and one contact bounce at 5% switches the unit off. That is the "went off twice".
- **The dark unit of 2026-12-14 09:09 was most likely this path.**
  - The PMIC's power-off source said software, after a night on the PC's port at a 100 mA input limit with Idle and Sleep at Never.
  - That the battery drains at 100 mA with the unit running was not measured. On a desktop charger at 100 mA, with a full battery, the battery sat idle with the input at its limit (0x00 bit 0).
- **Step 1, running and waiting on the PC's port** (5 minutes each, read every second; battery full, charge done; the unit's saved input limit 100 mA):
  - Running (the level, Wi-Fi on): the input at its limit 300 s of 300, the battery standby 296 s and discharging 4 s, 4179 to 4177 mV.
  - The probe's waiting (the screen at half, Wi-Fi off, the sensor still on): the input at its limit 290 s of 300, the battery standby, 4177 mV throughout.
  - So at 100 mA in, the unit takes all of the input whether running or half-waiting: nothing is left to charge with. A full battery hides how much is missing; the night of 2026-12-14 shows it: 100% at 00:00 to 5% at 09:09 on the same port, running, about 100 mA short on average.
  - The limit is the unit's own setting (ADR-024, set for the PC's weak port), so it applies on every supply: on the desktop charger it is the same 100 mA (ADR-033's test saw the same: the input at its limit, the battery standby). The supply is not what decides; the limit is. The charger was not measured again.
  - From 10% to the cut at 5% at about 100 mA short is about half an hour of running, not a few minutes.
- **The unit's start when USB is plugged in cannot be switched off.** The datasheet lists "VBUS low go high" among the power-on sources as "configured by customization" (6.5.4.2): set at the chip's factory, with no register. The same goes for a start when the battery is charged above 3.3 V. So nothing but the ESP32 can start the unit at 10%: the waiting must be done by the firmware, with the ESP32 on.
- **The cell:** a Vapcell T9, 950 mAh (ADR-009). 5% is about 47 mAh, so the margin from 10% to the cut at 5% is about 20 minutes of use. The gauge's level is the PMIC's (`getBatteryPercent()`); the low-battery warning is already at 10%.
- **The boot screen comes up right after the PMIC** (ADR-032). That is where a start can stop and wait.

## Starting by itself at 10%, or waiting for a press: the evidence

What others do (read 2026-12-14):
- **Phones that charge, then start by themselves.**
  - Microsoft's charging design for Windows phones charges in firmware, then "boots to the main OS as soon as the battery reaches" a "Boot to Main OS threshold". OEMs must keep the firmware-charging threshold below the boot threshold ([Microsoft](https://learn.microsoft.com/en-us/windows-hardware/drivers/bringup/battery-charging-in-the-boot-environment)).
  - Apple says a deeply discharged iPhone may need 20 to 30 minutes on the charger before it turns on ([Apple](https://support.apple.com/en-gb/101969)).
- **Devices that wait for a press.**
  - Android's off-mode charging shows its charging screen and starts the system when the power button is held ([Android's charger mode](https://android.googlesource.com/platform/system/core/+/fd1574b/healthd/healthd_mode_charger.cpp)).
  - A Windows PC in its off state "does not automatically boot when power is applied", except on lab systems ([Microsoft](https://learn.microsoft.com/en-us/windows-hardware/design/device-experiences/automated-lab-testing-considerations)).
- **The failure a margin prevents:** phones that boot-loop when critically low, starting and dying over and over ([postmarketOS](https://gitlab.com/postmarketOS/pmaports/-/issues/2594)).

What is particular to this unit:
- **For starting by itself:**
  - **One behaviour on a plug-in.** Plugged in with 10% or more, the unit already starts by itself, and that cannot be changed. Starting by itself at 10% means a plug-in always ends in a running unit. Waiting for a press gives two behaviours, depending on a charge the user does not see beforehand.
  - **In the field,** a unit plugged into a power bank between stages comes back with no hands on it.
  - **It cannot loop.** After a power-off the PMIC stays off on the same supply until it is plugged in again or the button is pressed. So on a weak supply, starting by itself gives at most one start, which ends in a clean power-off; it never cycles.
- **For waiting for a press:**
  - On a supply that cannot run the unit, the start by itself gives a run that only goes back down to 5%.
  - A unit left to charge comes on by itself, with its radio, when nobody may want it on. The same already happens today when a charged unit is plugged in.

What decides it, measured in step 1:
- **Whether the waiting unit charges on a weak port.** If it does not (its draw above the input), it never reaches 10% there, and on that port the question does not arise.
- **How long a start by itself lasts on a port that charges the waiting unit but not the running one.** That is the run that ends at 5%.

My recommendation was to start by itself at 10%. Step 1 found about half an hour of running from 10% to 5% at the 100 mA limit, not a few minutes. The owner chose two levels instead (step 3): a press from 10%, by itself at 30%. That keeps the press for a user who wants the unit now, and gives a start by itself a margin of about 25% (some 2 hours of running at 100 mA short), so even on a supply too weak to run it, it is useful before it stops.

## What we do

1. **Measure first,** on owmc-3861330, with a probe build and the remote control.
   - **At a plug-in:** which of USB power good and VINDPM is false in the first seconds, read every 100 ms for 10 s, five plug-ins on the desktop charger and five on the PC's port.
   - **Running and waiting:** whether the battery charges, idles or discharges (0x01 bits 6:5), and its level and voltage over 15 minutes, on the PC's port at 100 mA and on the desktop charger:
     - running as now (the level, Wi-Fi on);
     - in a waiting state: the screen at half brightness showing one still picture, Wi-Fi, Bluetooth and the sensor off.
   - This decides the start (above) and the power-off's test (step 2).
2. **The clean low-battery power-off asks about the battery.**
   - At most 5% and under 3.6 V while the battery is discharging (0x01 bits 6:5), whatever the USB, held for 10 seconds without a break, not for a count of readings.
   - A unit on a supply that keeps the battery up keeps running. One on a supply too weak to run it stops cleanly, instead of at the PMIC's hard cut.
   - A contact that bounces (step 1: gaps under a second) no longer switches it off; a cable that is really out does, 10 s later.
3. **Two levels: a press from 10%, by itself at 30%,** read at start-up right after the PMIC, before the boot screen, and only after a start from no power (a restart goes on as always). The PMIC's power-on source (0x20) says whether a press (bit 0) or a plug-in started it.
   - **Started by a press:** 10% or more starts as now. Under 10% with the battery discharging (on its battery): board 34.2, the charge in the alert colour for three seconds, then the unit powers off, saved as a new way off, `off=too_flat` (ADR-033's record; its layout is unchanged). Under 10% on a charger: it goes on to wait, as below.
   - **A start by a plug-in is on a charger,** whatever the battery reads at that moment. The pogo contact bounces, and pulling it out starts the unit too (seen on the unit, 2026-12-14): it is a plug-in to the PMIC. If the charger is really gone, the wait finds out in 10 s (below). So pulling the plug on an off unit under 30% shows the waiting screen for 10 s, then it is off again; at 30% or more it starts, as it does today.
   - **Started by a plug-in:** 30% or more starts as now. Under 30%: board 34.1. It is the boot screen itself (ADR-032), waiting:
     - at the menu's lowest brightness, 50%, whatever the setting;
     - the battery in the ring's place; the two lines say what it is doing and the charge ("Charging" under 10%, "Press to start" from 10%; the 30% is not shown, owner 2026-12-14, for a plainer screen), and the version stays where it is;
     - Wi-Fi, Bluetooth, the sensor and the UI are not started;
     - a press under 10% says "Too low to start" in the alert colour for three seconds, then the line comes back; from 10% a press starts it;
     - at 30% it starts by itself;
     - if the battery discharges for 10 s without a break (the charger taken away, or too weak to charge it), it powers off, saved as `off=not_charging`;
     - the screen goes dark after 30 seconds (an AMOLED showing one still picture, and every milliamp to the battery); a touch or the button shows it again;
     - if the charge falls to 5% while waiting, it powers off as in step 2.
   - **The start from waiting is seamless.** The ring takes the battery's place, the lines become the first step ("Starting · Motion sensor"), and the brightness rises to the setting through the panel's own fade (ADR-031). Then the start goes on as ADR-032's.
   - **In all three skins (ADR-028), one layout:** the Standard boot screen's, in each skin's colours, on black (which an AMOLED draws for the least power). When it starts, a girl's skin goes on to her own boot screen, with her picture and band (owner, 2026-12-14). So in her skins the lines move to her layout as her picture comes in; in Standard nothing moves.
   - **What it does not do:** a unit that powered itself off while on a charger (at 5%, or from the menu) stays off as it charges. The ESP32 is off, so nothing watches for 30%; a press starts it. That is also why it cannot loop.
   - **A change on purpose:** plugged in with 10% to 29%, a unit no longer starts at once as it does today; it waits for a press or for 30%.

Nothing stored changes but ADR-033's record, which gains two ways off (`too_flat`, `not_charging`); its layout is unchanged. A pending firmware's check (ADR-029) now times its minute and its 3 minutes from when the start goes on, not from boot: a unit that waited to charge first would otherwise have fallen back at once. The boards come first: [34.1](boards/charging_boards.py) and 34.2, with both girls' editions (`girl_boards.py claude|deepseek --charging`). Both draw ADR-032's boot screen through its own board script (`boot_boards.boot`, which takes the battery in the ring's place and the dimming), so the two screens cannot drift apart.

## How the unit shows it works

On owmc-3861330:
- [x] **Step 1's measurements** recorded, with the owner's choice (two levels).
- [x] **A plug-in under each level** (a temporary build whose levels, for one start, were set around the battery's 100%): under 10%, the waiting screen as board 34.1, dim, a press said "Too low to start" for three seconds, dark after 30 s and back on a touch; from 10%, a press started it; at "30%" (the level dropped to 0 after 40 s), it started by itself, her boot screen coming in. The unit was absent from the network while it waited.
- [x] **Unplugged while it waits:** off 10 s later, `off=not_charging soc=100 usb=0`.
- [x] **A press from off, on a charger, from 10%:** it started at once, with no waiting.
- [x] **A press under 10% on the battery:** "Too low to start" for three seconds, then off; `lastreset` gave `off=too_flat soc=100 usb=0`.
- [x] **The power-off at 5%** (a level above the battery's, kept across starts):
  - on its battery, off 12 s after a restart, `off=low_battery soc=100 usb=0 ran_s=12`;
  - on the PC's port at 100 mA it kept running for 3 minutes: the battery charging, then standby, never discharging. The weak-port case did not show at a full battery (as in step 1); the rule that would catch it is the one that fired on the battery;
  - three quick bounces of the pogo plug: it stayed on; unplugged and left out: off 10 s later.
- [x] **Pulling the pogo plug out of an off unit starts it** (the PMIC sees a plug-in): with a plug-in start taken as on a charger, it waits and then goes off as not charging, instead of starting on its battery.
- [x] **By the owner's eye:** the waiting and too-low screens in DeepSeek, in the unit's rotation (landscape). The glyph "·" showed as a box (the font has ASCII only): the lines became "Charging" and "Press to start". Standard and Claude, and portrait, were not looked at on a unit: the screen is one code path in every skin, coloured by the theme, and the layout is the boot screen's (ADR-032), checked in every skin and rotation there.
- [x] `scenario state_change --min-largest-dma 70000` passes on the final build (after a `reboot`: largest DMA 73728).
- [x] Clean builds with and without the resolver. The final build, installed over the air, was kept by the firmware check timed from the start.
