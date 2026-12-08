# ADR-026 progress

## Opened (2026-12-08)

Approved by the owner as drafted. Step 1 first: Stream drawn in Match's band on boards 03 and 04, for the owner, before any code.

## Step 1: Stream drawn in Match's band (2026-12-08)

Boards 03 and 04 redrawn and published to the canvas for the owner, no code yet. The boards' scripts now draw Match and Stream with one band (`band()` in `screens.py`), as the firmware will.
- Live: the range in orange where the target's name is, the gun's name after it in the second slot, then Match's two rows. The owner's point (2026-12-08): the gun's name can be too long to share a line with the range. The Kestrel sends at most 12 characters of it (`KL_GUN_NAME_SIZE`, a fixed field in its live record), but 12 wide capitals do not fit portrait's 248 px even alone at the header's size. So the range, needed at every target, comes first and always whole; the name, a check that the right gun is selected, takes what is left and ends in an ellipsis (LVGL's `LV_LABEL_LONG_MODE_DOTS`). Not scrolled: moving text on the level would draw all the time. Landscape fits every name. (Board 04 drew the widest name for a while; taken off, owner 2026-12-08: the boards are the visual guideline and the manual's candidate, so they show no failure case. The rule lives here.)
- An old hold: its age where the name is and the state in one short word after it (waiting, connecting, no solution, not answering; new words in the Stream view, one per stream state), the numbers in the theme's dim grey.
- No hold: the state in the band's first line, on two lines in portrait ("Waiting for the Kestrel (HUD-n)" is 37 characters).
- The timer's bar is not drawn; its place is kept, so the numbers sit where Match's do.

**The gun's name on its own line** (owner, 2026-12-08: "Can we put them in the different line?"). Whether it fits was worked out from the fonts' line heights (`line_height` in the font files; the band's pads and gaps in `level_band.c`):
- Portrait, Match: inside the band's 8 px pads, the bar 8, 10, the header 35 (the time's 32 px font), 10, the elevation 61, 6, the wind 52: 182 of 188 px, the numbers from 63 px in. No room for a line more.
- Portrait, Stream: no bar, so the name (28 px font, 30) and the range (20 px font, 22) take the bar's and the header's place with 6 px between: the numbers from 64 px in, 1 px from Match's.
- Landscape: Match uses 97 of 100 px; two lines would need 111. The name and the range share Match's header line there: 424 px holds the widest name and the range.
- The boards drew Match's band about 40 px higher than the unit (its header at 238 px, the unit's at 278). They now draw the bar at 260 and the header at 278, as the unit does, so Stream's first line is not drawn across the level's edge where the unit would not.
- An old hold now reads the state in a word on the first line (Not answering) and its age under it.

## Step 2: one band in the code; Stream built on it (2026-12-08)

- **One band:** `level_band.h` now gives the band's frame (place, pads, column) and its holds (the elevation and wind rows, their fonts per rotation, and `level_band_holds_show` for a target's holds in a colour). Match builds the timer bar, its header and the touch on them; Stream builds its gun's name, range and state line on them. Stream's own centred column is gone.
- **Stream:**
  - portrait: the name (28 px, orange, ellipsis when too wide) and the range (20 px) one under the other in the bar's place, 6 px apart;
  - landscape: an empty bar's height, then the name and the range on one line;
  - an old hold: the state in a word (Not answering, No solution, Waiting, Connecting, Off) and its age, the holds dim;
  - no hold: the stream's message in the header's place, wrapping.

  The Kestrel's gust shows only when it sends one (`DOPE_HOLD_NONE` otherwise), as before.
- **Build:** no warnings from our code. Built with the resolver for the turret unit: `v1.4.1-130-g3252e3c-dirty+resolver`, put on it over the air (`ota_host.py --force --importance 1`, Install and Restart tapped by `tap`); `lastreset`: reason SW, uptime 18 s.
- **On the unit, without a Kestrel linked** (snaps in `logs/rc/snaps/adr026`, the level's chevrons background):
  - rotation 3: Match's header and holds on the band, Stream's "Waiting for the Kestrel (HUD-8626470)" on Match's header line;
  - rotation 0: Stream's state on two lines in the bar's place, above Match's header line.

  The unit was put back to rotation 3 and Match.
- **Not yet seen:** Stream live and with an old hold. That needs a Kestrel linked, and is part of step 4's session.
