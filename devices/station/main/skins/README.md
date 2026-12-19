# The station's skin art

Her art in the Claude and DeepSeek skins (ADR-035 "Skins"), written as C arrays by `tools/skins/make_station_skins.py` so the station builds it the same on the Tab5 and on a PC. Regenerate, do not edit.

- **Her trim on the main action:** the unit's own action trims (`devices/rifle/main/skins/<girl>_action.bin`, a flower and a whale), under the firmware's licence.
- **Her face beside the one-line words** and **her picture on the empty Match page:** the boards' own, made by `station_boards.face` (her smile from XiaomanHID's expression set, cut round on her field colour) and `station_boards.picture` (the editions' sticker). These are her pictures, under the same terms as her other pictures (`devices/rifle/main/skins/README.md`), not the firmware's licence.

Her colours are in `ui/core/st_theme.c`.
