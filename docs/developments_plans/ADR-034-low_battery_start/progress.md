# ADR-034 progress

## 2026-12-14: approved; step 1 measured

- Approved by the owner ("Approve ADR-034").
- Step 1 on owmc-3861330 with a temporary probe build (kept out of the repo): the PMIC's status every 100 ms for 10 s after a start, and the battery's direction every second for 5 minutes, running and in a half-waiting state. Results in the README's "What we know":
  - At a plug-in, "on USB" was never wrong: every false reading was USB really gone (0 V). The owner's pogo cable bounces; one gap was 0.7 s, and the low-battery power-off's "two readings in a row" fitted twice inside it (89 ms apart). Step 2 therefore holds its condition for 10 s rather than counting readings.
  - Five plug-ins were enough for that verdict; the planned tenth was dropped.
  - At the unit's 100 mA input limit, running and half-waiting both take the whole input; the running drain is about 100 mA (the night of 2026-12-14). The charger run was not repeated: the limit, not the supply, decides.
- The owner's choice after step 1: two levels, a press from 10% and a start by itself at 30%; under 10% a press says too low; the waiting screen at the menu's lowest brightness, 50%. Boards 34.1 and 34.2 redrawn in all three skins.
