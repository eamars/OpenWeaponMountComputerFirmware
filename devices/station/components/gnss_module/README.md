# M5Stack's GNSS module

`gnss_module.c` reads the BMI270 and the BMM150 of M5Stack's GNSS module for the station (ADR-038).
`gnss_receiver.c` reads its satellite receiver, a u-blox NEO-M9N, and `gnss_barometer.c` its BMP280 (ADR-039); both are
ours. The receiver is heard only with the module's switches TX 1 and RX 1 on, which come off.

Bosch Sensortec's drivers, BSD-3-Clause (each folder's `LICENSE`), copied unchanged:

| Folder | From | Commit |
|---|---|---|
| `bmi270_sensorapi` | [BMI270_SensorAPI](https://github.com/boschsensortec/BMI270_SensorAPI) v2.113.0 | `41129fcfe39c583ee5462d79195741945d51c1fe` |
| `bmm150_sensorapi` | [BMM150_SensorAPI](https://github.com/boschsensortec/BMM150_SensorAPI) | `0dce0617873cda1f6d51f6b7b961fdc2641e0c7c` |

Espressif's BMI270 driver, which reads the Tab5's own sensor, has no way to the bus the BMM150 is on. It holds the same
8 KB under the same name, so this component's copy is renamed as it is compiled.

`tools/compass/compass_check.py` runs it on a PC against a pretend module. With a real one: ADR-038's
[commissioning.md](../../../../docs/developments_plans/ADR-038-station_compass/commissioning.md).
