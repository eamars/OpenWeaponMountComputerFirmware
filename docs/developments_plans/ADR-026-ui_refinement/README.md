# ADR-026: the screens refined, then one test session for them and ADR-025

Status: **Open**, approved by the owner 2026-12-08. Progress in [progress.md](progress.md).

## What we want

The level reads the same whichever foreground is chosen: Stream's numbers where Match's are, in the same rows and sizes, so changing the foreground moves nothing and no number sits across the level's colour edge. Then the user manual's boards match the unit again. Then one test session on a unit covers this ADR's changes and ADR-025's routine, which was closed without its hand tests.

## Owner's direction (2026-12-08)

- "The stream view moves everything to the center of the screen. I want the layout to be the same as Match view."
- ADR-025 closed without its tests; this ADR is the UI refinement; the tests come afterwards, as this ADR's last step.

## What we know (checked in the code, 2026-12-08)

- **Match** (`ui/views/level_band.c`, ADR-007) is a band from 252 px in portrait and 164 px in landscape (20 px under the level's ticks) to the bottom edge, its text 16 px from the sides, left-aligned:
  - the timer's bar, 8 px high, which keeps its place while hidden so the dope does not move;
  - a header: the target's name in orange (28 px), then its range and the next target in grey (20 px), the time at the right;
  - the elevation (84 px digits in portrait, 64 in landscape) with U or D small after it, and the wind (48 px, 40 in landscape) with "/ gust" after it: two rows in portrait, one in landscape.
- **Stream** (`ui/views/level_stream.c`, ADR-020) is a column of its own from 86 px down to 8 px from the bottom, everything centred:
  - the status (20 px): the Kestrel's gun name in orange while live, otherwise the stream's state, with the age of the hold shown;
  - the range (48 px, 40 in landscape), the elevation (84 px digits) and the wind with its gust, one under another in portrait, side by side in landscape.
  - So its numbers sit higher than Match's and across the middle of the screen, where the Level background's edge runs (board 04: "603 m" on the tilt colour, "3.8" across the edge).
- The two share their fonts and their number formatting (`dope_format_*`), not their layout.
- Stream's states (`services/kestrel_service.c`): "Waiting for the Kestrel (HUD-n)", "Kestrel has no solution now", "Kestrel is not answering", and the service's start-up and refusal lines (board 04's table). The longest are about 37 characters, which at 20 px is wider than portrait's 248 px.
- No stored setting changes.

## What we do

1. **Stream in Match's band, drawn first.** Board 04 (and Stream on board 03) redrawn in Match's layout for the owner before any code:
   - live, portrait: the gun's name in orange on its own line, starting in the timer bar's place (Stream has no timer), the range in grey under it, then the elevation and the wind rows exactly where Match's are; a name too wide for its line ends in an ellipsis (owner, 2026-12-08: the name can be too long to share a line with the range);
   - live, landscape: the name and the range on Match's header line (two lines do not fit landscape's band);
   - the stream's state in the header's place, in grey; with no hold shown it may take two lines (the rows below are empty), with an old hold shown it is the age and the shortest state that fits one line;
   - no touch, as now.
2. **One band layout in the code.** The band's place, rows and fonts built in one place that both foregrounds use (Match adds the timer and the touch, Stream fills it from the Kestrel), so the two cannot drift apart again. Stream's own column removed.
3. **The boards brought up to date** (carried from ADR-025): the aim screen and the stage card changed; on the wind page "From, at B" wraps onto two lines and the From the Kestrel cell's text is cut.
4. **The test session, on a unit, each test ending in a verdict:**
   - this ADR: Stream live, with an old hold and waiting, in both rotations, against Match; `scenario state_change`; `scenario layer_tour --min-largest-dma 70000` (a foreground changed);
   - ADR-025's eleven hand tests ([its progress](../ADR-025-user_imu_calibration/progress.md), "Step 1: the hand tests"), the routine's `CC_*` thresholds set from their numbers, and test 8's answer: whether a failure must write the old calibration back. If test 9 finds the level's zero moved, the accelerometer question goes back to the owner.

Other refinements found while the owner reviews the boards join this ADR as steps only when the owner adds them.

## How the unit shows it works

- Snaps of Match and Stream in both rotations: the elevation's and the wind's numbers at the same place in both, and none across the level's colour edge when level.
- `ui_snaps.py capture` against the capture before: only Stream's screens differ.
- `scenario state_change` and `layer_tour` pass.
- ADR-025's tests, each with its verdict, and the thresholds set from them.

## Open for the owner

- The stream's state in the header: two lines while no hold is shown, one short line with an old hold (step 1 draws both).
