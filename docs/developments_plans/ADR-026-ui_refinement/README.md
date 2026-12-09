# ADR-026: the screens refined, then one test session for them and ADR-025

Status: **Built**, closed by the owner 2026-12-09 ([progress](progress.md), "Closed"). Stream in Match's band; the boards as a manual, the firmware brought to them; skins; the compass routine in full turns, judged once, with the field shown; no light sleep with a PC on the USB line (the freeze's only shared condition, not proven its cause); one test session on the final build, ADR-025's hand tests in it. Approved by the owner 2026-12-08.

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
4. **The firmware brought to the boards** (owner, 2026-12-08: "after all views are through, update the firmware accordingly"). Built once the owner has been through every board; each change the owner makes on a board while reviewing joins this list. So far, all from boards 3.6 (settings) and 00 (buttons):
   - **The settings tree** (board 3.6): five rows at the root, each named by what the user came to do, so one name leads to each setting (owner: the confusion comes from few rows a screen; similar settings together, so the wrong root is not entered).
     - Screen: Foreground, Background, the two gains (with the Level background), Level threshold, Brightness, Rotation, a Colours page (the four colours), Reset Screen.
     - Stage: Timer step, Start timer on a shot, Target names, Card size, Next target on a shot, Shot sensitivity (the recoil trigger level, always shown), Reset Stage.
     - Kestrel: as today.
     - Calibrate: the level zero shown (set by holding the angle box, as today), the Compass page as it is (moved from the root).
     - Unit: Wi-Fi; Power, with the USB current limit and the charge current and voltage back in it (owner: Advanced is not the place to hide settings); Version and update (was About); Developer (was Advanced: the log level, the two remote controls, the sensor's three reports, then Factory calibration, its row saying whether the unit is calibrated; owner: factory calibration goes last, with the developer options).
     - Each root row's second line says what is set now. A shot switch turns on the sensor report it needs. Update available stays the first row when a newer firmware is found.
   - **A careful row asks first** (board 3.6): a row marked ⚠ asks before any change but one back to its default, its question saying what could go wrong, on the confirmation screen the resets use (`ui_confirm`), its action named for what it does. The charge rows, Wi-Fi remote control and the sensor's reports are careful; any row can be made so by giving it a question.
   - **Red asks first** (board 00): red is for what cannot be undone or can do harm; `ui_theme.h` says so.
   - **Check for update** (boards 3.6 and 5.1, owner: feedback at once): a row in Version and update. A tap shows Checking at once, counting seconds, and asks the update's own task; the outcomes are Up to date, the version found (the offer opens), No answer, Wi-Fi is off, Wi-Fi not set up, Waiting for Wi-Fi. A check that reaches no source gets its own outcome (today it ends as nothing to offer). A remote control command starts a check; `ota` reports it.

   No stored setting changes: the rows move, each setting stays in its module's struct. Reset Screen, Reset Stage and Reset Power reset what their pages hold. Afterwards `tools/remote_control/ui_snaps.py` (its list of pages) and AGENTS.md (Settings, Advanced) follow the new names.
5. **The test session, on a unit, each test ending in a verdict:**
   - this ADR: Stream live, with an old hold and waiting, in both rotations, against Match; `scenario state_change`; `scenario layer_tour --min-largest-dma 70000` (a foreground changed);
   - ADR-025's eleven hand tests ([its progress](../ADR-025-user_imu_calibration/progress.md), "Step 1: the hand tests"), the routine's `CC_*` thresholds set from their numbers, and test 8's answer: whether a failure must write the old calibration back. If test 9 finds the level's zero moved, the accelerometer question goes back to the owner.

6. **The compass routine's moves and still step** (owner, 2026-12-09, from trying ADR-025's routine by hand: "fix any issue reported now so I can test straightaway"). The routine hung on board 2.3: a move counted only when the unit came back within 30° of the whole pose it started from, which a hand does not do, and each move started where the last was judged done, sometimes mid-swing. And the still step passed in a steady hand. A move now counts when its own turn comes back within 30°, the screen says "Now back" once the ring is full, and the still step counts only while the sensor's stability classifier says on table. Boards 2.2 and 2.3 follow.

7. **Skins** (owner, 2026-12-09: "build Claude and DeepSeek skin"; folded into this ADR, built while the owner is away; in public releases; applied by a restart). The two girls of the boards' editions on the unit itself: a skin is the screens' colours (the theme's, kept dark on the AMOLED), the four button colours, the level's four colours and her picture on the levelled screen. One firmware holds all skins:
   - a **Skin** row in Settings › Screen (Standard, Claude, DeepSeek); choosing one saves it, sets the level's four colours to the skin's (the user can change them after) and restarts the unit, which starts in it. Fonts and sounds stay.
   - The theme's colours (`ui_theme.h`, 163 uses, none outside it) become the skin's palette, read at start; the screens build in it as today. Standard is a palette like the others: no path is the default's own.
   - The level's colours are stored as picks of a list (`lv_palette_t`, 20 entries); each skin's colours join the list, so the stored format does not change. The skin is one byte appended to the screen's settings (`load_config_grown`): nothing saved resets.
   - Her picture: the edition's flat redraw over the levelled screen's top half, cut as her boards cut it, its paper clear so it sits on any levelled colour, the level's foreground colour below her, as her boards draw it: one for portrait and one for landscape, 190 KB each (`tools/skins/make_level_pictures.py`, embedded from `main/skins/`). The app grows from 2.6 to 3.25 MB of its 4 MB slot.
   - The art's terms: the DeepSeek whale girl's design is CC BY-NC-SA 4.0 (上善无形 / ZipZipPipe), the Claude girl fan-made, both non-commercial; the owner ships them in public releases.

8. **The freeze in light sleep** (owner, 2026-12-09: folded into this ADR; nothing on a unit until the owner is at it, since a reproduction leaves the unit out of reach until someone touches or replugs it).
   - **What happened:** on 2026-12-09 at 02:32 `scenario state_change` over USB sent `idle` while the PMIC read USB power out, so light sleep was allowed. The USB console died, the unit stayed dark through the night, a touch did not wake it, and it came back only on a replug, then restarted: `lastreset reason=TASK_WDT`, no late tasks recorded (`wdt=` missing). Idle and Sleep were set to Never: the idle was the scenario's, not the unit's own.
   - **What we know:** the same sequence as ADR-024's freeze of 2026-12-06 22:05 (`state_change` over USB, `idle` while USB read out, light sleep entered, a reset by the task watchdog's hardware stage with no record). ADR-024 fixed a stack overflow but did not prove it was that freeze; this one shows it was not, or not alone. ADR-024's 53 clean tries ran over Wi-Fi or hardly slept: none light-slept with the USB console open and in use. The stored dump read at the restart is probably an older crash's, as on 2026-12-06. On these PC ports the PMIC's VBUS-good bit reads 0 most of the time with 4.6 V at the input (7 of 8 readings, 2026-12-09), so the firmware takes the unit for unplugged (ADR-016, ADR-024: the port gives less than the 1000 mA input limit asks).
   - **What we do,** with the owner at the unit: reproduce it on purpose (USB console open, `idle` while USB reads out; then the same over Wi-Fi with the cable only for power), each try under 10 minutes, on a build whose ELF is kept, so a dump decodes; then fix at the cause the tries point to. Candidates to test, not to stack: light sleep with the USB host attached and its console in use (ESP-IDF keeps a guard against light sleep on a live USB connection for this reason); the power lock toggled on every flicker; the PMIC's VBUS-good bit as the only sign of a cable.

9. **The compass routine: full turns, one try, the field shown** (owner, 2026-12-09, after the routine failed again and again on a second unit: "Half turn is not friendly", "Perhaps not retry. Instead of failed, go straight to the reason"; a strong field warns and the user may override it; a gauge of the field to find a better spot. Boards 2.2 to 2.4 and 4.1 redrawn and approved before the code.)
   - **What we know:** on the second unit (never calibrated) the second round never finished its first move: the turn reached 88°, so the ring never filled. The sensor's accuracy stayed at 0 to 1 and the field read 130 to 176 µT. The owner found the cause: the USB charger, the unit charging from it (ADR-025's 186 µT before a calibration may have been the same). With the accuracy under medium no reading is judged, so three rounds end in Did not settle. On the unit that passed (01:10 the same day) rounds 1 and 2 failed only on steadiness, the highest minus the lowest strength of a round (25.2 and 16.3 µT against 10), while its typical change was 2 to 3 µT: the retries covered a check one spike fails. And with half a turn, "Now back" shows while the screen faces away.
   - **What we do:** each move is a full turn, counted by adding up the turn about the move's axis from one reading to the next (either way round; a change of grip keeps the count, turning back takes it off), done at 330°, the ring filling orange. One round, judged once: a mean strength over 80 µT, judged first from every reading whatever the compass's accuracy (near steel it never becomes sure), is Strong field, a warning with Try again, Cancel and Save (the override, always offered (owner), recorded with the field it read); then accuracy under medium, or a strength under 20 µT, is Did not settle; a standard deviation of the strength of 5 µT or more is Not steady. A gauge of the field (Clear 20 to 65 µT, Some, Strong over 80) on the first screen of a unit calibrated before, live, and on Pass and Strong field. The thresholds stay placeholders for ADR-025's tests. No stored struct changes.

Other refinements found while the owner reviews the boards join this ADR as steps only when the owner adds them.

## How the unit shows it works

- Snaps of Match and Stream in both rotations: the elevation's and the wind's numbers at the same place in both, and none across the level's colour edge when level.
- `ui_snaps.py capture` against the capture before: only Stream's screens differ.
- `scenario state_change` and `layer_tour` pass.
- Step 4 on the unit: every setting found under its root, a careful row's question before a change and none back to the default, and Check for update's outcomes, No answer among them (the local host and the internet away).
- ADR-025's tests, each with its verdict, and the thresholds set from them.
- Step 9 on a unit: the routine passed by hand with full turns; a strong field shown as Strong field, Save keeping it; each failure saying its reason after one round.
- Skins on the unit: each skin chosen, the unit back in it after its restart, every tile and settings page in its colours with no text lost on its background, the level's colours set by the skin and still changeable, her picture when level; `layer_tour` with `--min-largest-dma 70000` in each skin.
- The freeze: the reproduction that froze the unit before now comes back every time, over USB with the console in use and over Wi-Fi, on the PC port that flickers; or it restarts by itself and says why. Then `scenario state_change` over USB passes.

## Open for the owner

Carried to a later ADR when the ADR closed ([progress](progress.md), "Closed"):

- The stream's state in the header: two lines while no hold is shown, one short line with an old hold (step 1 draws both).
- The From the Kestrel cell's failure message is cut ("Kestrel not found: on, in HUD …"): a short word in the cell recommended, settled when the resolver's boards are drawn.
