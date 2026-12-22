# The girls' faces

Each girl's face in layers, for the timer's round screen (ADR-036, board 36.10): `claude.bin` and `deepseek.bin`, about 2 MB each. `idf.py flash` writes each to a partition of its own, and a release's package for a first flash carries both; an update over Wi-Fi leaves them as they are. The skin is chosen on the timer, in Settings, Screen.

Baked by `tools/her_face/bake_her.py claude|deepseek` from XiaomanHID's layer sets (its checkout is needed); bake again, do not edit.

**They are not under the firmware's licence**, as the unit's pictures of the girls are not (`devices/rifle/main/skins/README.md`):

- `deepseek.bin`: the DeepSeek whale girl, a design by 上善无形 (ZipZipPipe), [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/); these pictures are redrawn from it and shared on the same terms.
- `claude.bin`: the Claude girl, fan art, drawn with a LoRA by the same author as the whale girl's; non-commercial use only.
