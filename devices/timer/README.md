# The shot timer (reserved)

This folder is kept for the shot timer's firmware: an M5Stack StopWatch, the device of the kind `timer` on the OWMC link (ADR-035).

Nothing is built here yet. ADR-036 (`docs/developments_plans/ADR-036-shot_timer`, a draft on the branch `adr-036-shot-timer`) decides its project and what it shares with the other devices.

When it is built it has the shape of every device (ADR-035 step 1; [AGENTS.md](../../AGENTS.md)):
- its own ESP-IDF project in this folder: a `CMakeLists.txt` that includes `cmake/device.cmake`, `main/`, `sdkconfig.defaults*`, `partitions.csv` and `dependencies.lock`;
- a line in the build workflow's list of devices (`.github/workflows/firmware.yml`);
- its screens on a PC, with the PC's stand-ins for its hardware in `tools/sim/timer/`;
- the parts it shares in `components/` at the root.
