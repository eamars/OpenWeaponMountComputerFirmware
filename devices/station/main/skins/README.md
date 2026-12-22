# The station's skin art

The skins' art (ADR-035 "Skins"), written by `tools/skins/make_station_skins.py`, most as C arrays, so the station builds it the same on the Tab5 and on a PC. Regenerate, do not edit.

- **Her trim on the main action:** the unit's own action trims (`devices/rifle/main/skins/<girl>_action.bin`, a flower and a whale), under the firmware's licence.
- **The picture under the screen and the rail (35.18):** in `st_backdrop_art.c`, for every skin, as the boards draw them (`station_boards.backdrop_pictures`): the page's picture and Standard's rail glass, small, for the station to stretch; in her skins, her own rail picture at the rail's size (the boards' `art/<girl>_rail.jpg`), and her two moods beside it (`_rail_sent.jpg`, `_rail_worried.jpg`; 35.20). Her rail picture is hers, under the same terms as her other pictures (`devices/rifle/main/skins/README.md`), not the firmware's licence.

- **The screen before the first page (35.23), and the loader's pages:** `<skin>_start.jpg` and `<girl>_page.jpg`, by the same script, read by the P4's JPEG decoder (`st_start_art_esp.c`). A viewer shows them pale: they are in video's range, as that decoder takes them. Her pictures are under the same terms as her others.

Her colours are in `ui/core/st_theme.c`.
