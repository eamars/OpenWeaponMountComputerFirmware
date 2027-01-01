# Working on this repository

Firmware for the Open Weapon Mount Computer and the devices that work with it (see [README](README.md)). This page is for anyone, person or agent, about to change it.

## The devices and the layout

Each device is a folder in `devices/`, its own ESP-IDF project (ADR-035):

| Folder | The device | Its hardware | Where it stands |
|---|---|---|---|
| `devices/rifle/` | **The unit**, on the rifle: the level, the timer, the dope card | An ESP32-S3 with an AMOLED touch screen, a BNO085 motion sensor and an AXP2101 power manager ([technical brief](docs/technical_brief.md)) | Released; units are in the field |
| `devices/station/` | **The planning station**, beside the shooter (ADR-035) | An M5Stack Tab5: an ESP32-P4, with an ESP32-C6 as its radio | Runs on the owner's Tab5, linked to a unit; no release yet |
| `devices/timer/` | **The shot timer** (ADR-036) | An M5Stack StopWatch: an ESP32-S3 with a round AMOLED | Builds, and its screens run on a PC; runs on a StopWatch, driven over USB or Wi-Fi |

```
devices/<device>/    one device: CMakeLists.txt, main/, sdkconfig.defaults*, partitions.csv, dependencies.lock,
                     and in its components/ the drivers only it uses
components/          the parts two devices or more use: resolver, kestrel_link, bt_host, link_service, owmc_link
cmake/device.cmake   what every device's project includes: the shared components, the resolver's switch
tools/  scripts/     host tools; tools/sim/<device> is a device's own screens on a PC
docs/                the ADRs, the user manual and its boards, the releases
```

- **A device is a folder, never a switch.** Another board or another job is another folder in `devices/`, not an `#if` in a device's code.
- **A part is shared once a second device uses it.** It then moves to `components/`, in the change that first needs it there, and not before. A shared part has no board in it and includes nothing from a device's folder. One with no ESP-IDF call in it (a protocol, a file's format) also builds on a PC, as `devices/station/components/match` does.
- **One stack for every device:** the ESP-IDF of the [build workflow](.github/workflows/firmware.yml)'s container, and the same LVGL version in every device's `dependencies.lock`, so a screen draws the same on each device and on a PC. Each device keeps its own `sdkconfig.defaults*`, partitions and lock.
- **One version:** a device's version is the repository's (`git describe`), so one tag names every device's firmware. A release carries the unit's files, the station's and the timer's, each with its own manifest (ADR-035). CI builds each device and fails on a warning from its code or from `components/`.
- **A new device** is a folder with the same shape, a line in the build workflow's list of devices, and a row in the table above.

Most of this page is about the unit, the one device in the field. Where it says "the unit", it means `devices/rifle`.

## Build, flash, update

- **Build:** ESP-IDF, at the version the [build workflow](.github/workflows/firmware.yml) uses (its container image). Clone with `--recursive`; the unit's `components/XPowersLib` and `components/bno08x/sh2` are submodules.
  - A device is built in its folder: `cd devices/rifle`, then `idf.py build` and `idf.py -p <port> flash`; or from the root, `idf.py -C devices/rifle build`. The commands below are run in the device's folder. Flashing and opening the unit's serial port can reset it.
  - `sdkconfig` is generated and not tracked. Change the device's `sdkconfig.defaults` (the target) or its `sdkconfig.defaults.<target>` (everything else; the unit's is `sdkconfig.defaults.esp32s3`), then delete `sdkconfig` and run `idf.py reconfigure`. Compare the old and new `sdkconfig`: only the change you meant should appear.
  - A device's `main/` is built by a recursive glob: after adding or removing a source file, run `idf.py reconfigure`.
  - `dependencies.lock` is tracked; a build must not change it.
  - **The ballistic resolver** (ADR-023) is built only where the environment variable `OWMC_RESOLVER_DIR` names its component folder; everywhere else, CI included, `components/resolver` gives a stand-in and the unit has no stage card. The switch is the same for every device (`cmake/device.cmake`). The configure step prints which it builds, and a build with it has `+resolver` in its version. After setting or clearing the variable, run `idf.py reconfigure`: a build alone keeps the last choice.
- **The station on a PC** (ADR-035): the station's pages are built from its own sources (`devices/station/main/ui` and `main/services`, all but its `*_esp.c`) for a PC: `venv/Scripts/python.exe tools/sim/sim.py` opens them in a window, or `--snap <page>...` draws them to `logs/sim/` (`start` and `start/45`: the screen before the first page; `loader`, `loader/no_card` and others: the Tab5's loader's pages) and names on stderr any part inside a button that would take a touch itself (`dead touch`); a page's keys after `+` may include `{tap:x,y}`, a touch (Visual Studio's compiler, CMake, Ninja, and SDL2 where `OWMC_SDL2_DIR` says).
- **The timer on a PC** (ADR-036): `tools/sim/sim.py --device timer` (`OWMC_HER=claude` or `deepseek` for her skin) opens the timer's round face in a window (keys for its buttons and a shot heard), or `--snap name=script...` draws each to `logs/sim/timer/` after a script of presses, the beep and shots (the steps: `tools/sim/timer/sim_main.c`). On a StopWatch, `rc_run.py scenario timer_bringup` checks its parts, its sound and its face in one run.
- **The timer on a StopWatch** (ADR-036): `rc_run.py --port <port> send <command>` as a unit; its commands are in `devices/timer/main/tools/tm_remote.h`. Scenarios: `timer_drill` (its times proven by its own clicks, 3.5 min), `timer_bringup`, `timer_keep` (over `--host`), `timer_hands` (needs a hand). `off <s>` switches it off and on again by itself. The girls' faces are in `devices/timer/main/skins` (their terms in its README; baked by `tools/her_face/bake_her.py claude|deepseek` from a XiaomanHID checkout), and `idf.py flash` writes both. `scripts/ota_host.py --device timer` updates it over Wi-Fi.
- **The station on a Tab5:** `rc_run.py --port <port> send <command>` drives it over its USB-C console as it does a unit, and with `--host owmc-station-<n>.local` over Wi-Fi while its Settings, This station, Remote control is on; its commands are in `devices/station/main/tools/st_remote.h` (`state` (`busy=` what keeps it from going dark, `untouched_s=` what Sleep after counts), `snap` (what the panel shows, from its own memory), `tap`, `key`, `open`, `rot`, `sleep [ms]` (the screen dark as its timeout makes it, touched ms later), `link` (the rifle's link; `link ask HUD-<n>`, `link forget`), `power pretend <percent>|off` (as if on a battery at that charge; switching off then only says so in the log), `weather pretend <C> <hPa> <m/s> <gust m/s> <deg>` (as if a Kestrel had just told it, the wind that many degrees right of the line, until a restart), `compass` (the GNSS module's, and where its calibration is; `compass pretend <deg>|off`: as if the module were fitted, by the Tab5's own turning, the station pointing at that bearing now; ADR-038), `gnss [on|off]` (the same module's satellite receiver, as its switch, and its barometer; of its position only the latitude, to a tenth of a degree; ADR-039), `xero [i]` (how the chronograph stands, or its i-th session read; `open xero_read` reads them; ADR-040), `agents [on|off]`, `ls`, `lastreset` (why it started, and how it had been switched off), `reboot`, `loader` (the list of applications), `off` (off, and on again by its clock within 65 s: a real switching on, which a restart is not), `hang` (its screen frozen; `rc_run.py scenario watchdog` proves the restart)).
- **An application onto the Tab5** (ADR-035, step 9), the station or another project's: `rc_run.py load <file.bin> --port <port>`, or over Wi-Fi `--host` with any of the Tab5's names (`owmc-station-<n>.local`, `xiaoman-<n>.local`, `owmc-loader-<n>.local`), one command from the file to the application running. The file is a whole firmware file, `build/merged-binary.bin` of `idf.py merge-bin`; `--name` is what the Tab5's list calls it. It goes onto the card and from there into the flash; the application before it is kept on the card with its settings, and `rc_run.py load "<its name>"` brings it back. Nothing is flashed with `idf.py flash` or esptool, which would write over the Tab5's bootloader. It starts from the station or from the loader's list, over Wi-Fi from XiaomanHID too; from any other application, open that list first (its own way there, or the Tab5 switched on with a finger on the screen). Over Wi-Fi the station must allow agents (Settings, This station, Agents on the network).
- **The Tab5's loader:** `devices/station/loader`, its own project at the flash's end (`idf.py -C devices/station/loader build`, then `esptool write-flash 0xe60000` its partition table and `0xe70000` its app; never its bootloader, the station's is the one; or, on a loader that has Wi-Fi, `curl -T build/owmc_loader.bin http://owmc-loader-<n>.local/loader`). Its place is 1.6 MB, 94 KB of it free: look at the size after a change. While its list is up it is on Wi-Fi, for agents and browsers: its guide is at that address (`loader/main/web_guide.md`, served by `web.c`). `rc_run.py send` drives it too: `help` says what there is; for tests also `load <i> [percent]` (the card tried as if it stopped answering there), `as_on` (as when switched on) and `skin <name>` (until it starts again). A reset while its list is up comes back to the list: `boot` starts the application in use. Its pages are drawn with the station's own theme, parts and start screen (`main/ui/core`); its commands are in `loader/main/loader_remote.c`.
- **Over the air:** after its Wi-Fi connects at boot, a unit asks `owmc_update.local` for an update, and only if that does not answer, the latest published GitHub release (its `manifest.json`, over HTTPS; ADR-015). The station does the same with its own manifest (`station_manifest.json`), and its update carries its C6's radio (`devices/station/radio`), which it puts on the C6 at start when the C6 runs another. `scripts/ota_host.py` is that local host: it serves a device's build (`devices/rifle/build` by default, `--device station`, or a release's OTA package) on the local network; see its docstring. A station's firmware installed over the air proves itself only once an update source answers, and no release carries `station_manifest.json` until one is made with it: while testing, keep the host running (without `--force`, once installed) until `ota` says `pending=0`. Releases: [docs/releases/README.md](docs/releases/README.md).
- **Host tools:** Python from the venv at the repo root (`venv/`, built from `requirements.txt`). Never a second venv.

## Where the unit's code goes

The unit's `main/` (`devices/rifle/main/`) is in folders by role (ADR-012), the roles the station's `main/` uses too:

| Folder | What belongs there |
|---|---|
| `app/` | `app_main`: start-up order and wiring. `app_cfg.h`: memory placement, the parts fitted (`USE_*`), task sizes and periods, profiling switches |
| `board/` | Bring-up of the board: panel and touch (`bsp`), the LVGL port and input devices (`lvgl_display`), the panel flush (`display_flush`). `board_cfg.h`: buses, pins, the panel |
| `common/` | Helpers with no UI: memory diagnostics (`mem_diag`), small data structures |
| `services/` | Each owns its state and one task, and is started at boot without the UI: PMIC, buzzer, sensor frame, countdown timer, low power, the update's screens (`ota_mode`) and the device's side of the shared services (`*_port.c`), ballistics (the resolver's rifle, weather and target; ADR-023), the compass's calibration by the user (ADR-025) |
| `ui/core/` | The boot screen, shown while the unit starts and deleted after (`boot_screen`; ADR-032), the tile view (`main_tileview_jump_to()` for jumps between tiles), the theme (`ui_theme`: every colour by its meaning, the button looks), the question before something that cannot be undone (`ui_confirm`), the settings page framework (`settings_ui`), the value editor, corner geometry, the UI bridge |
| `ui/views/` | The tiles: level (its styles, the band), timer, dope, sensor calibration (the factory's), compass calibration (the user's; ADR-025), the resolver and its set-up (only in a build with the resolver; ADR-023); three disabled tiles kept for a later decision |
| `ui/settings/` | The settings pages, one file each (`*_page.c`), the hub, and two settings records with their rows (`system_config`, `sensor_config`) |
| `tools/` | Device tests and diagnostics: the remote control's commands (`remote_control`) |
| `fonts/` | Generated fonts (lv_font_conv); regenerate, do not edit |
| `skins/` | The skins' pictures on the levelled screen (ADR-026), from `tools/skins/make_level_pictures.py`; regenerate, do not edit. The skins' colours are in `ui/core/ui_theme.c` (the screens) and `ui/views/digital_level_view.c` (the level) |

The unit's own drivers live in `devices/rifle/components/`: `bno08x`, `esp_lcd_touch_ft3168` and `XPowersLib`; the station's in `devices/station/components/`: `gnss_module` (Bosch's drivers in it unchanged; ADR-038), `xero` (a Garmin Xero's sessions, only ever read: its README says what must never be sent to one; ADR-040), beside `match`, the match file. The Kestrel's protocol (`kestrel_link`) and its service (`kestrel_service`: the pull, Stream, reading a Kestrel's guns, receiving from Kestrel LiNK; each device fills in its `kestrel_port.h`), the Bluetooth host's one owner (`bt_host`: every user of Bluetooth opens, advertises and searches through it, never NimBLE's own start; ADR-035), the link between the rifle's unit and the station (`owmc_link` its messages, `link_service` its connections, bonds and linking; each device fills in its `link_port.h`; [link.md](docs/developments_plans/ADR-035-planning_station/link.md)), the settings' storage in NVS and the device's number (`common`), Wi-Fi (`wifi_service`), the networks a device knows as they are stored (`wifi_known`: the service's list, read by the Tab5's loader too), the update and the check a new firmware passes before it is kept (`ota_update`: its sources, its manifest, its tasks, `firmware_check`; ADR-015, ADR-029; each device fills in its `ota_port.h`), the remote control's snap (`rc_snap`) and its core (`rc_core`: the reader of command lines on the USB console, the step that runs a command's screen work in the LVGL task, the pointer behind `tap` and `swipe`; a device's commands are its own) and over Wi-Fi (`rc_net`: every device's), why a boot began (`crash_report`: the reset, a crash's task and call path; the unit's and the station's), the resolver's interface (`resolver`), IBM Plex Sans Condensed (`plex_fonts`, the station's and the timer's; ADR-036) and `esp_driver_usb_serial_jtag` (a patched copy of the ESP-IDF component that the unit's and the station's USB consoles use; its README says why and how to re-apply it on an ESP-IDF upgrade) are shared, in `components/` at the root.

**Work runs on the task that owns it** (ADR-024): a task, ISR, timer or event handler that notices something (a reading, a command, a shot, an event) posts it to the owner and does not do the owner's work on its own stack. LVGL work runs in the LVGL task (`lv_async_call`, an LVGL timer reading an atomic, or the task's own callbacks). `lv_obj_update_layout`, `lv_obj_align_to`, the scroll functions and `lv_obj_clean` lay out the whole screen in the calling task, every tile's handlers included: call them only from the LVGL task. Work that maps the flash (`esp_ota_*`, `esp_partition_mmap`) needs a stack in internal RAM: asked from the LVGL task or the remote control's, whose stacks are in PSRAM, it aborts (ADR-030); `firmware_check` does it on its own task.

**The boundary between services and the UI** is guidance for new code, so services and UI stay clearly apart: a new service does not call LVGL or include anything from `ui/`, `tools/` or `board/`.
- A service publishes changes as ESP-IDF events, which `ui_bridge` turns into LVGL subjects; or it calls a listener the UI registers (the countdown timer).
- The UI reads services through their getters.
- Two older modules cross it, and stay as they are unless they need changing for another reason:
  - `low_power_mode` switches the display (it is its power switch; ADR-005);
  - `ota_mode` holds the update's screens, and fills in the shared update's port (`components/ota_update`). It works, and it is the path that delivers fixes to units in the field.

To see what crosses it:

```bash
cd devices/rifle/main && for f in services/*; do for inc in $(grep -oE '#include "[a-z0-9_]+\.h"' $f | sed 's/#include "//; s/"//'); do loc=$(find . -name "$inc" | head -1); case "$loc" in ./ui/*|./tools/*|./board/*) echo "$f -> $loc";; esac; done; done
```

Only those two older modules should print.

**Settings in NVS:**
- Each module stores one struct in its own namespace with `load_config` / `save_config` (`common/common.h`), with a CRC.
- The struct's layout is the stored format: changing it resets that module's saved settings on units in the field. If it only grows by appending, use `load_config_grown`.
- Never change a stored struct's layout without saying so in the ADR.

**Warnings:** CI fails on any compiler warning from a device's `main/` or `components/`, or from the shared `components/` (ESP-IDF's and managed components' own warnings do not count). Keep the build clean locally too: a clean build prints none from our code.

**Skins** (ADR-026, ADR-028): Standard, Claude and DeepSeek are all supported; a screen must work in each.
- The boards (`docs/user_manual/tools`, and an ADR's own board scripts) draw Standard. The editions draw the same boards in the girls' skins: `docs/user_manual/editions/girl_boards.py claude|deepseek` (`--resolver` for ADR-027's boards).
- A change to a board draws both editions again in the same change, and checks her words beside it against what the screen now does.
- A change to a skin's colours, trims or pictures is looked at in that skin on a unit; the girls' pictures are not under the firmware's licence (`devices/rifle/main/skins/README.md`).

**Style:** the skills in `.agents/skills`:
- `c-style` for all C and C++;
- `embedded-ui-design`, `lvgl-layout` and `lvgl-widget` for anything on the unit's screen; `station-ui-design` for the planning station's (ADR-035);
- `esp32-debug` for work on a unit;
- `python-venv` for host tools;
- `design-for-3dp` for a part to be printed, such as the station's case (ADR-035).

## Proving a change on a unit

Changes are proven on a real unit, not only built. `tools/remote_control/rc_run.py` drives a unit over its USB console (remote control on: Settings, Unit, Developer):
- `send <command>`: one command and its reply. Examples:
  - `state`;
  - `grav` (the sensor's live gravity and cant);
  - `pmic` (battery, USB and the charge state); `pmic regs` (the charger's registers, raw and decoded; reads only; ADR-016); `pmic dump` (every register from 0x00 to 0xA4 in hex, reads only); `pmic ilim <mA>` (the USB input current limit, RAM only; ADR-024);
  - `lastreset` (ADR-024): why this boot began (the reset reason; after a crash the watchdog's late tasks and the stored dump's task, address and backtrace, `bt=`, for `xtensa-esp32s3-elf-addr2line -pfiaC -e devices/rifle/build/OpenWeaponMountComputerFirmware.elf` of the same build), the uptime, and `fellback=` the version that did not start, if the unit fell back since the last update (ADR-029). After a start from no power (`reason=POWERON`), why the unit was off (ADR-033): `off=menu`, `off=sleep` (the Sleep timeout), `off=low_battery`, `off=too_flat` (a press under 10% on its battery; ADR-034) or `off=not_charging` (waiting to charge, the charger gone or too weak; ADR-034), with the battery then (`soc=`, `vbat=`, `usb=`) and how long it had run (`ran_s=`); or `off=none` when the firmware did not switch it off, then the PMIC's own reason (`pmic=button` for a 10 s press, `vsys_low`, `die_hot` and others). The boot's first lines go to the USB console only, so this is how to read them over Wi-Fi;
  - `snap` (the screen as a PNG under `logs/rc/snaps/`);
  - `tile <col> <row>`;
  - `settings open <page title>`;
  - `tap <x> <y> <ms>` (at most 3000 ms; held longer than 1500 ms it answers at once, `@ok tap held`, so a snap in the same session shows the button held);
  - `rot <n>` (RAM only);
  - `layer` (the level tile's background and foreground, by number); `layer bg <n>` or `layer fg <n>` shows another one (not saved; ADR-017);
  - `kestrel stream` (ADR-020): the Stream foreground's link state, its count of readings and drops, the last reading's age and its range, elevation and wind holds;
  - `kestrel rifle` (ADR-023, a build with the resolver): read the gun selected on the Kestrel and one live solution, as a pull is run; `kestrel` shows how it went. `rifle`: the rifle in use and the last comparison, `k=` the Kestrel's holds and `u=` the unit's for the Kestrel's own shot (elevation/wind/gust, mil, signed as the Kestrel sends them); `rifle list` (the kept rifles, `*` on the one in use), `rifle use <i>`, `rifle delete <i>`; `stage`: the stage's wind (`from=` a bearing; `north=` the frame's 0 as a magnetic bearing, ADR-027; `sent=`, where the dope card stands) and, for each target on the card, its range, bearing (ADR-025: the stage in one frame), wind direction on its line and holds; `weather`: the weather in use (source, how pressure is given, each value, the station pressure used and the density altitude, the Kestrel's age); `weather kestrel` reads the Kestrel once for its weather, `weather wind` for the stage's wind too; `solve <range_m> [inclination_deg [n]]`: how long the resolver takes on a unit, for one shot with the rifle and weather in use and the stage's wind, worked out n times (at most 50): `us=` the quickest and the mean of one, in microseconds, then its holds;
  - `link` (ADR-035): the link with the planning station: `open=` the radio in use for it, `air=` advertising, `station=` who is linked and whether it is connected, each connection, the stage sent (`sent=` its version, `is=` 1 new, 2 sent again, 3 pulled once, 4 on the card) and the one on the card; `link ready 0|1` as its page opened and closed, `link yes`, `link no` the question's answer, `link forget`;
  - `aim <s>` (ADR-019): 25 times a second for s seconds, the game rotation vector and the gyro rotation vector as quaternions at full resolution, in the log; `aim cal <0|1>` switches the gyroscope's self-calibration (RAM only);
  - `compass <s>` (ADR-023): for s seconds, the rotation vector (with the magnetometer, from magnetic north) and the calibrated magnetic field, with the magnetometer's self-calibration on, logged 25 times a second (quaternion, the sensor's heading accuracy and status, the field in uT); `compass` alone answers the newest values in one line; `compass save` writes the sensor's calibration data to its own flash (every sensor's, the accelerometer's included); `compass autosave <0|1>` switches the sensor's periodic saving; `compass dcd` (ADR-026) reads that data as the flash holds it: its length and CRC-32, and its words in the log (every restart of the sensor rewrites the gyroscope's words);
  - `beep <on_ms> <off_ms> <count>` (ADR-025): sounds the beeper as the UI does.
  - `skin` (ADR-028): the skin worn and the level's four colours; `skin <n>` wears skin n (0 Standard, 1 Claude, 2 DeepSeek) as Settings' row does, the level taking its colours, and restarts; `skin colours <l> <r> <v> <f>` saves the level's four colours, to put a unit back as found.
  - `ota`: where the update stands, without a snap: `state=` waiting (for the network), checking, none, no_answer (no source answered), offered, installing (with `step=` connecting, preparing, downloading or checking, and `read=` of `size=` bytes), installed or failed (`err=`), and `version=` offered. Then ADR-029's: `fallback=` yes, or no when the bootloader predates it (one flash over USB gives it), or `-` until a firmware arrives over the air; `pending=1` while a new firmware is still to prove itself; `fellback=` the version that did not start.
  - `ota check` (ADR-026): Check for update, as its row in Settings, Unit, Version and update does; `ota` then follows it, `check=` saying whether it asked (`asked`) or why not (`wifi_off`, `not_set_up`).
- `scenario state_change`: a tour of tiles, idle and wake, rotation and Wi-Fi, with a PASS or FAIL verdict. Every scenario but `watchdog` (which restarts the unit on purpose) ends by asking `lastreset` and fails if the unit restarted during the run, a crash it came back from by itself included; over Wi-Fi this is the only sign of one. `--min-largest-dma 20000` also checks internal DMA memory.
- `scenario rotation_sweep`: 2 minutes on the level in each rotation, about 8 minutes in all. Keep any one test under 10 minutes; no long soaks.
- `scenario layer_tour`: every pair of the level tile's background and foreground, three times, about a minute. Fails when free internal RAM does not come back; run it with `--min-largest-dma 20000` after adding a background or a foreground (twice the largest piece anything asks for; with a station linked, Bluetooth leaves about 37 KB; ADR-035).
- `scenario profile` (ADR-022): speed, memory, wake and sleep on the level tile in one `PROFILE` line, about 5 minutes, for before and after a change. Needs a build with `DISPLAY_PROFILING_ENABLED` and `WAKE_PROFILING_ENABLED` (`app_cfg.h`) and `CONFIG_FREERTOS_USE_TRACE_FACILITY` and `CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS` (local `sdkconfig`), none of them committed. Run it over Wi-Fi: its timed idles stop the USB console on a unit on battery.
- `idle <s>`: idle, then wake by a timer after s seconds.
- `trace <s> [now]` (ADR-014): every 50 ms for s seconds from the next wake (or now), the level's cant and pitch, the count of game rotation reports and whether the unit is idle, in the log. The unit keeps its log through an idle, so a wake's first readings can be read over Wi-Fi afterwards.

**Over Wi-Fi** (ADR-013): the same commands, snaps and log, with `--host` in place of `--port`.
- Turn it on with Settings, Unit, Developer, "Wi-Fi remote control" (off by default; "USB remote control" is its own switch). Anyone on the network can then send commands, so leave it off when you're done.
- **Finding a unit:** every name a unit goes by carries its 7-digit number (`unit_number()` in `common/`): `HUD-<n>` for the Kestrel, `OWMC_<n>` while it is set up, and `owmc-<n>` on the network, as both its DHCP and mDNS host name.
  - The unit's Wi-Fi page shows its network name and address while connected.
  - `rc_run.py find` lists the units with the switch on: name, address and firmware version.
  - Use the name, not the address: the router can change the address. Example: `rc_run.py send state --host owmc-8626470.local`. `ui_snaps.py capture` takes `--host` too.
- **The link with no station** (ADR-035): `tools/link/link_run.py` plays a station to a real unit over this PC's Bluetooth (`link`, `stage 4`, `forget`, `stranger`), every line printed; `tools/link/link_check.py` holds the messages to link.md on the PC alone.
- **The compass with no module** (ADR-038): `tools/compass/compass_check.py` runs the station's compass, its calibration and Bosch's own drivers on the PC against a pretend GNSS module: there, missing, half there, pulled out. Run it after a change to `st_compass.c`, `st_motion.c`, `st_wind.c` or `components/gnss_module`. The owner's station has a module that is not commissioned yet: whoever has one follows [commissioning.md](docs/developments_plans/ADR-038-station_compass/commissioning.md) before anyone aims with it.
- **The chronograph with no Xero** (ADR-040): `tools/xero/xero_check.py` runs `components/xero` on the PC against a pretend one that fails the check when asked for anything but its list and a session. Run it after a change to that component. A real session has the Xero's serial number in it: never put one into this repository.
- **The turret rig** (ADR-014): the unit on the OpenAutoTurret's pitch cradle (`http://rpi-turret.local:8080`, `manual_step` pitch or yaw by 0.5, 1 or 5 degrees, sent as `POST /api/command` with `{"command": "manual_step", "arg": "yaw+5"}`; never the actuator; `GET /api/state` gives the encoders, `q_yaw_rad` and `q_pitch_rad`). The owner mounts the unit one of two ways, by what is tested:
  - **The ballistic resolver** (ADR-025): as on a rifle, the screen faces the turret's rear and the turret's camera looks along the point of aim. Turret yaw is the pan, turret pitch the bore's up and down. Positive yaw turns the aim left, positive pitch tips it down.
  - **The level:** the unit turned 90 degrees clockwise from the resolver's mount. Turret pitch is the unit's cant.
  - The turret's cameras only with the owner's leave, each time.
  
  The turret unit's Idle and Sleep timeouts are set to Never (Settings, Power), so it stays reachable between runs: don't park it with `idle <s>`, which puts it out of reach until the timer or a touch wakes it. The turret's profile can't shake the unit hard enough to wake it.
- **Updating a unit with no cable** (the one on the turret): `scripts/ota_host.py --force --importance 1` serves the build, `send reboot --host ...` makes the unit check for it, then `tap` Install on the offer once `ota` says `state=offered`. Stop the host once `ota` says `state=installed`, before you tap Restart: the restarted unit checks again, and with `--force` it would be offered the same build again. A firmware installed over the air is kept only once it has run a minute and, with Wi-Fi set up, an update source has answered; a crash or hang before that, or no answer within 3 minutes, puts the unit back on the firmware before (ADR-029). So does any restart or power-off in that time, except one asked for on the unit or by the remote control (`reboot`, `skin <n>`) once an update source has answered, which keeps the firmware first (ADR-030): wait for `ota` to say `state=none` or `offered` before a `reboot`. That needs the bootloader from a flash over USB since ADR-029 (`ota` says `fallback=yes`); with an older one, a build that can't get back onto the network needs a USB cable.
- Use it to test a unit on battery: on USB power the unit never light-sleeps, because the firmware holds a power lock. Connecting doesn't reset the unit, and snaps come back whole.
- Idling stops the radio, which ends the session. Over Wi-Fi, scenarios idle with `idle <s>` and connect again after it. An idle unit can't be reached until something wakes it: a touch, the button, movement, or `wake` over USB. Over USB, the commands that change the screen (`tile`, `rot`, `settings`, `layer`, `ota`, `outline`) run in the LVGL task, so while the unit is idle they answer `@err busy`; `wake` first.
- The ROM's reset and panic lines go to the console only.

`tools/remote_control/ui_snaps.py` checks that a change left the screens as they were. `capture` snaps every tile and settings page in two rotations; `compare` diffs two captures. Live values (angle, readings, version) differ by nature.

**A unit that does not come back** (from an idle, after a restart, or at all; ADR-024): before anything else, `send lastreset` (after a power-off, its `off=` says why; ADR-033) and read the log over Wi-Fi (the unit keeps the last 256 KB of it, across idles). Open an ADR from what they show. An overflow of a task's stack now stops at the write with a core dump (the stack watchpoint), and the log over Wi-Fi keeps its lines across the restart, marked `---- restart, ... (<lastreset>)`. The freezes of 2026-12-06 and 2026-12-09 both followed a light sleep with a PC on the USB line, which the unit no longer allows (ADR-026 step 8); that this was their cause is not proven.

Session logs go to `logs/rc/`, which is not tracked.

## Decisions and ADRs

Work is planned and recorded as architecture decision records in [docs/developments_plans](docs/developments_plans/README.md). The process is in that README. The parts that trip people up:
- **Approval first:** an ADR is approved by the owner before work starts.
- **One at a time:** one ADR is open at a time; a functional change and a dependency update are never mixed in one.
- **Plain form:** plain words. What we want, the owner's direction, what we know (measured or checked in the code), what we do, how the unit shows it works. `progress.md` records what was built and measured.
- **Close before the PR:** an ADR is closed (Built, in its README, its progress and the index) in its branch before its PR is opened, so a merge never leaves one Open.
- **Legacy formats:** ADR-001 and ADR-004 are in a retired format. Do not copy them.

## Do not

- **Do not enable `CONFIG_HEAP_TASK_TRACKING`.** It deadlocks heap frees in critical sections, and the unit boot-loops.
- **Do not enable flash encryption.** This is an open-source project.
- **Do not change `LCD_QSPI_MAX_TRANSFER_SIZE` (4091) without measuring.** At 4091 a transfer is one DMA descriptor. At 4096 it becomes two, which doubles the internal DMA memory in flight (about 80 KB against 40 KB) with no gain in frame rate.
- **Do not change the display's anti-tearing (TE-synced flush) without measuring.** Turning it off was tried and the tearing was visible (ADR-010).
- **Do not reuse a log tag for something else.** The device tests match on log lines.
