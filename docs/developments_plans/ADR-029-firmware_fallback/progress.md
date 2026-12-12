# ADR-029 progress

## Built (2026-12-13)

- `sdkconfig.defaults.esp32s3`: `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`. The regenerated `sdkconfig` differs from the old one in that option and its two compatibility names only (`CONFIG_APP_ROLLBACK_ENABLE`, and anti-rollback stays off).
- `services/firmware_check.c/.h` (new): at the end of `app_main`, reads the running slot's state and the last slot a firmware failed in. While pending, a task of its own keeps the firmware once it has run 60 s and, with Wi-Fi on and set up, `ota_mode` says a source answered (none, offered, or what followed); asks the check again every 30 s while no source answers; gives up at 180 s. It holds off idle with its own reason bit in `low_power_mode` (`prevent_idle_for_firmware_check`): the old `prevent_idle_mode_enter` is one shared flag, and a calibration page clearing it would have ended this one's hold too.
- `ota_mode.c`: a manifest whose version is the one that failed here is not offered (unless `ignore_version`); installing an offer keeps a pending firmware first (`firmware_check_keep_now`).
- Version and update page: a status row, shown only after a fallback: "The update to v1.4.9 did not start: back on v1.4.1-225".
- Remote control: `ota` adds `fallback=`, `pending=`, `fellback=`; `lastreset` adds `fellback=`.
- AGENTS.md: the services table, `ota`, `lastreset`, and the line that said there is no app rollback. `docs/releases/README.md`: the next release's corrected known limit.

## Measured on the hand unit (owmc-3861330, on battery, over Wi-Fi), 2026-12-13

Its bootloader came from one `idf.py flash` over USB; settings in NVS were kept. Test firmwares were built with temporary edits (not committed) and served by `scripts/ota_host.py --package`, marked critical so the offer opens by itself.

| Case | What the unit did |
|---|---|
| The good build over the air | `pending=1` at 25 s; kept at 62 s, "it ran a minute and an update source answered"; a restart then boots it as valid (state 2), not pending |
| Crashes at the end of `app_main` (declared v1.4.9) | Panic in `main`, one restart, back on the good build by itself: `lastreset reason=PANIC ... fellback=v1.4.9`. With v1.4.9 still served, Check for update: "v1.4.9 did not start on this unit: not offered", the row says Up to date, and the page shows the fallback line |
| Never joins Wi-Fi (declared v1.5.0) | Offered after the fallback above (a newer version still is); installed; "No update source answered in 180 s" at 182 s; back on the good build and reachable over Wi-Fi 3 min 35 s after its restart; `fellback=v1.5.0` |
| A bootloader without the fallback (built from this tree with the option off, written over USB) | The good build over the air boots as *new* (state 0): `fallback=no pending=0`, runs as before; a second update over the air installs as well |
| The new bootloader written back | The same firmware, still *new*, booted pending and was kept at 62 s |
| An offer installed while pending | "kept: an update is being installed over it" at 26 s, and the update installed |

Every case ran in under 10 minutes. The unit ends on the good build, kept, with the fallback bootloader; its skin and level colours untouched. Taps meant for an offer that a normal (not critical) package did not open landed on the level's dope card and stepped its target twice; the target lives in RAM and the next restart reset it.

Both builds (with and without the resolver) print no warning from `main/` or `components/`.

## Not seen

- The turret unit: not on the network. Its first update to this firmware is the old-bootloader case above.
