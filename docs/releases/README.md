# Releases

Each release has its notes here:
- `<tag>.md`: the release page's text;
- `<tag>_note.txt`: the short note a unit shows when it offers the update (up to 1023 bytes).

How a release is made:
1. Write both files and commit them to `main`.
2. Tag that commit (`git tag -a v1.2.0 -m "Firmware v1.2.0"`) and push the tag.
3. The [build workflow](../../.github/workflows/firmware.yml) builds the tag and checks that the firmware reports exactly the tag's version. It then creates a **draft** release with the notes, the firmware, the OTA package, the release's manifest (`manifest.json`, with the firmware's address on the release), the files for flashing over USB, and their SHA-256.
4. Try the update on a unit from the draft's OTA package: `python scripts/ota_host.py --package <ota.zip>`, then restart the unit and install.
5. Publish the draft. It then becomes GitHub's latest release, and `releases/latest/download/manifest.json` leads to its manifest.

## For the next release's notes

Its known limits change from v1.4.1's (ADR-029): in place of "There is no automatic rollback after a bad update", say:

- A unit goes back to its previous firmware by itself when a new one does not start, or cannot reach an update source within 3 minutes of starting, but only once its bootloader can. An update over the air never changes the bootloader: one update over USB gives a unit the new one. Until then, a unit that cannot start its new firmware needs USB.
- A unit switched off or restarted in its first seconds on a new firmware, before it has reached an update source, also goes back to the one before, and says the update did not start. Leave it on for a minute after an update.

Remove this part once those notes are written.
