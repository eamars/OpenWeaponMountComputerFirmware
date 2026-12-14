# ADR-034 progress

## 2026-12-14: approved; step 1 measured

- Approved by the owner ("Approve ADR-034").
- Step 1 on owmc-3861330 with a temporary probe build (kept out of the repo): the PMIC's status every 100 ms for 10 s after a start, and the battery's direction every second for 5 minutes, running and in a half-waiting state. Results in the README's "What we know":
  - At a plug-in, "on USB" was never wrong: every false reading was USB really gone (0 V). The owner's pogo cable bounces; one gap was 0.7 s, and the low-battery power-off's "two readings in a row" fitted twice inside it (89 ms apart). Step 2 therefore holds its condition for 10 s rather than counting readings.
  - Five plug-ins were enough for that verdict; the planned tenth was dropped.
  - At the unit's 100 mA input limit, running and half-waiting both take the whole input; the running drain is about 100 mA (the night of 2026-12-14). The charger run was not repeated: the limit, not the supply, decides.
- The owner's choice after step 1: two levels, a press from 10% and a start by itself at 30%; under 10% a press says too low; the waiting screen at the menu's lowest brightness, 50%. Boards 34.1 and 34.2 redrawn in all three skins.

## 2026-12-15: built and proven

- Step 2: the clean power-off at 5% asks whether the battery is discharging, whatever the USB, held 10 s (`services/pmic_axp2101.cpp`).
- Step 3: `app/low_battery_start.c` decides after the PMIC, before the display, and only after a start from no power; the boot screen (`ui/core/boot_screen.c`) gains its waiting form, at the menu's lowest brightness, and the start from it. Two ways off join ADR-033's record: `too_flat`, `not_charging`.
- Found on the unit and changed: the "·" was not in the font; the owner asked for plainer lines (no "starts at 30%", no mark on the battery); pulling the pogo plug out starts an off unit, so a plug-in start is taken as on a charger.
- The firmware check (ADR-029) is timed from its start, not from boot, so a unit that waited to charge is not sent back to the firmware before.
- Proven on owmc-3861330 with temporary test builds (kept out of the repo); the list is in the README.
