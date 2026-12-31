# ADR-039: progress

## Built, 2026-12-31

| What | Where |
|---|---|
| The receiver's messages, and when a position is good | `devices/station/components/gnss_module/gnss_receiver.c` |
| The barometer | `gnss_barometer.c`, beside it |
| On, off, asleep while the screen is dark; the latitude kept | `devices/station/main/services/st_gnss_esp.c` |
| The clock by satellite; the pressure each second | `st_board_esp.c` |
| The switch in the corner's sheet, the status line, Settings, GNSS, and Weather's names | `st_corner.c`, `st_frame.c`, `st_part_pages.c`, `st_weather_page.c` |

**On the PC:** every state drawn beside board 35.35, in two skins, and with no module, where nothing of it shows. The reader on
made-up streams and the barometer on its datasheet's example: `tools/compass/compass_check.py`.

## On the owner's Tab5, indoors under a roof, the antenna's cable on the module

| What | Measured |
|---|---|
| As delivered, all switches off | Not a byte; none of the four pins held high |
| TX 1 and RX 1 on | Messages at once; firmware EXT CORE 4.04; the antenna good, no spoofing |
| A position | 9 to 11 satellites, its own error 16 to 25 m, the strongest signal 27 to 30 dBHz (open sky gives 40 and more) |
| Switched off | The last message within 1.5 s, and none in the 9 s watched; the compass and the barometer go on |
| Switched on again | 26 to 41 s of searching before a position, with these weak signals |
| The screen dark, then lit | Asleep meanwhile, and awake at once: searching again within 2 s |
| The barometer | 998.1 to 998.3 hPa over two minutes |
| Weather by hand, no pressure and no latitude typed | Both from the module, and marked so |
| Internal memory | 6 KB, of 266 KB free |

## Left

- Outdoors: the time to a position after a night and after a dark screen, and how good it is.
- In the closed case, with the antenna in its pocket: the same against out of it.
- The barometer beside the Kestrel's pressure.
- The clock by satellite with Wi-Fi off: the station here is reached by Wi-Fi, which sets it first.
- Whether the receiver moves the compass, with ADR-038's calibration.
