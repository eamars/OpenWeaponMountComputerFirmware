# ADR-033 progress

## Built (2026-12-14)

- **The record:** `services/pmic_settings.c` keeps it in the NVS namespace `PWROFF`, a new struct, so no saved setting changes. It holds the way, the battery's percentage and voltage, whether USB was in, and the uptime.
- **The save:** `pmic_power_off()` (`services/pmic_axp2101.cpp`) reads the PMIC once more, saves the record, then switches off.
  - `pmic_request_power_off(way)` takes the way: the power menu passes `menu`, the Sleep timeout `sleep`.
  - The low-battery path passes `low_battery`.
- **The read:** at start-up, before the PMIC is set up, the record is read once and erased.
  - After a POWERON it becomes `off=<way> soc= vbat= usb= ran_s=`, or `off=none` with no record.
  - After any other reset it is dropped.
  - Once the PMIC is read, `off=none` gains `pmic=<reason>` from 0x21.
- **`lastreset`** adds it after the reset reason. The boot logs it under the tag `PowerOff`, on the USB console only, like the boot's other first lines.
- **Builds:** with and without the resolver, no warnings from our code. The generated `sdkconfig` is the same as main's.

## On owmc-3861330 (over Wi-Fi, the unit on a desktop charger)

Put on the unit over the air without the resolver, then kept (`pending=0`).

| Test | `lastreset` |
|---|---|
| Sleep at 1 min, `idle 300` at 20:16:14; off by itself, then on with the button | `reason=POWERON off=sleep soc=100 vbat=4180 usb=1 ran_s=231` |
| Power off in the menu, then on | `reason=POWERON off=menu soc=100 vbat=4179 usb=1 ran_s=233` |
| Unplugged, the button held 10 s (first build, before `pmic=`) | `reason=POWERON off=none` |
| A temporary build with the low-battery level at 101% and 5000 mV, unplugged | `reason=POWERON off=low_battery soc=100 vbat=4125 usb=0 ran_s=4` |
| The final build, the button held 10 s | `reason=POWERON off=none pmic=button` |
| After each update's restart and a `reboot` | `reason=SW`, no `off=` |

- **The unit's settings put back:** Sleep at Never again (Idle stayed at Never throughout).
- **`scenario state_change --min-largest-dma 70000`:**
  - first run FAIL at 69,632 bytes, from a start that followed an update's restart (see below);
  - after a `reboot`, PASS, the block at 73,728 throughout.

## Found on the way

- **The PMIC's power-off source (0x21) holds the latest power-off's,** not a value stuck since November.
  - It read 0x02 after the menu's power-off and 0x01 after a 10 s press.
  - So the dark unit of 2026-12-14 09:09, which read 0x02 afterwards, was switched off by the firmware. With Sleep at Never and nobody at the menu, that leaves the low-battery power-off, after a night at a 100 mA input limit (ADR-024).
- **A 10 s press restarts the unit** (0x22 bit 0 set: restart, not power off).
- **The low-battery power-off's "on USB" reads false in the first seconds after a power-on from plugging in.**
  - The temporary build went off twice: once when unplugged (as meant), then 4 s after the charger was plugged back in (`ran_s=4`), on a charger that works.
  - The real build acts on it only below 5% and 3.6 V, which is exactly a flat unit just plugged in: it may start and switch itself off again.
  - "On USB" is `isVbusIn()`: VBUS good and not in VINDPM. Which of the two is false at that moment is not known. Left for its own ADR.
- **A start right after an update's restart has a 4 KB smaller largest internal DMA block** (69,632 against 73,728).
  - Seen on v1.5.0's release build and on this ADR's builds alike.
  - A `reboot` or a power-on gives 73,728.
  - It is below `state_change`'s 70,000 mark. Not this ADR's change; left for its own ADR.
