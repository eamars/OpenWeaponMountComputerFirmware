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
- **Not yet seen:** Stream live and with an old hold. That needs a Kestrel linked, and is part of step 5's session.

## Step 2, seen live: the Kestrel's link fixed on the way (2026-12-08)

Trying Stream live, the HUD link would not hold, with the owner's Kestrel and with the emulated one. A defect, not a design question, and it blocked this step, so it was fixed here.

- **What the unit logged with the owner's Kestrel:** each connection reported with status `0x1a` (the Kestrel's Bluetooth 4.0 radio refuses the unit's feature request; the link is up, ADR-007), then exactly 10 s with nothing, then "the link did not open" and the unit closing the link (`0x216`). Once, a supervision timeout (`0x208`) 2 s in. Wi-Fi quiet made no difference.
- **Why:** ESP-IDF 6.1.1 (ADR-022, after ADR-020's steady run of 118 readings) added `CONFIG_BT_NIMBLE_DEFER_CONN_EVENTS_UNTIL_CONNECT`, on by default. NimBLE now holds every request the central sends until it has reported the connection, and when that report carries an error it throws them away (`ble_gap_event_connect_call` in NimBLE's `ble_gap.c`: "Failure: drop the deferred queue"). With a Kestrel the report always carries `0x1a`, so the Kestrel's first request while it reads the unit's services is never answered; it never subscribes, and the unit gives up at its 10 s subscribe timeout.
- **The fix:** the option off (`sdkconfig.defaults.esp32s3`), so requests are answered as they come, as before the upgrade. The unit no longer clears the Kestrel's subscription when the connection is reported, only when a link ends: the subscription can come before that report. The log now says which step a link that did not open stalled on, and each subscription.
- **On the turret unit with the emulator** (`v1.4.1-131-g6a89ffb-dirty+resolver`, over the air): its bridge had stopped scanning since a drop at 19:10 (the Kestrel's screen said Searching, the bridge heard nothing); restarted on the same port, and the unit picked again from a search. Then:
  - linked at once: subscribed 0.9 s after the connection, live 4 s later; 30 readings and no drop in the first minute (the emulator runs at about a third of real time, so fewer than one a second);
  - after the unit's restart for the next build, the emulator came back to it by itself, live with no new pick;
  - the bridge stopped: the hold greyed ("Not answering", its age), the link counted one drop, and the unit advertised again; the bridge started again: its first connection (status `0x0`) did not subscribe in 10 s, as ADR-023 saw on the emulator; the unit closed it, and the next subscribed 1.2 s in and was live 6 s later, with no new pick.

  The emulator's radio answers the feature request (status `0x0`), so it shows the fix breaks nothing but cannot show the `0x1a` path.
- **With the owner's Kestrel** (linked by the owner, the same build): connected with status `0x1a`, subscribed 0.76 s later, live 3 s after the connection. Then 74 readings in about 80 s, about one a second, with no drop, following the Kestrel's range and holds as they changed (500 to 511 m). The `0x1a` connection now opens.
- **Stream on the unit** (snaps in `logs/rc/snaps/adr026`): live and with an old hold, in rotations 0 and 3, the holds where Match's are. Portrait first showed the range centred under the name: the header's column centred its lines. Fixed: both lines start at the left edge in portrait, as board 04 draws them.

## Step 3a: the resolver's screens put right before the boards (2026-12-08)

The owner reviewed ADR-023's mockups beside the unit's screens (snaps in `logs/rc/snaps/adr026/review`) and chose what moves: the unit's defects fixed here, the mockups to follow the unit where ADR-025 changed it on purpose (the aim screen's layout; no clock dials). The boards are drawn next, with the owner.

- **The card in portrait:** with no gust, the wind sat a line above the elevation (its empty gust line under it still took a row). An empty gust is hidden, on the card and the target's page, so the wind sits on the elevation's line.
- **The wind's clock to the nearest 0:30** (owner): the wind kept as a bearing (ADR-025) showed as "from 12:48", which reads like a time of day and is finer than a wind can be judged. Every clock shown is rounded to the half hour, as the aim screen already sets it; the holds are still worked out from the bearing.
- **The wind page:** "From, at B" wrapped in landscape. A cell's side padding is 6 px (was the theme's), so 105 px of caption fits a third of the landscape width. The Kestrel cell held four lines in a two-line cell; it now reads as its neighbours, "Read from" over "Kestrel", and during a read its message fills the cell, ending in an ellipsis where it is too long.
- **The target page:** "Elevation" and "Wind • 1:00" ran into each other in landscape, white at 24 px; they are the card's grey captions at 20 px.
- **The aim screen's title:** "Aim at B" (was "B  Aim").
- **On the turret unit** (`v1.4.1-133+resolver`, by OTA; snaps in `logs/rc/snaps/adr026/after`): the card, the wind page, the target page and the aim screen in both rotations, every text inside its box. A read from the wind page with the Kestrel away: "Waiting for the Kestrel (HUD-8…" and, after its 60 s, "Kestrel not found: on, in HUD …", both inside the cell but the failure's advice cut.

## Step 4 added: the firmware follows the boards (2026-12-08)

The owner added a step: once every board has been reviewed, the firmware is brought to them. The changes made on the boards so far (the settings tree, careful rows, red widened, Check for update) are listed in the README's step 4; the test session is now step 5. Board 07 drawn and published as the proposed tree; nothing of it is built yet.

## The boards as a manual, by chapter (2026-12-08)

The owner set the manual's order, as a consumer device's manual runs from unboxing: 0 the unit at a glance, 1 setting up, 2 calibration (the compass off the rifle, then rotation and zero on it), 3 the functions, 4 when something goes wrong, 5 updating the firmware, 6 developers (factory calibration and the Developer page last). The boards are numbered by chapter (0.1 to 6.1; 00 stays the design rules). Board 09 split into 1.1 (setting up) and 6.1 (developers); 2.5 (on the rifle) and 4.1 (what the unit says when something goes wrong, gathered from the Stream, pull, compass, Wi-Fi and update boards) are new. Board 14 (what the sensor is told) left the boards: it was for the developer, and ADR-025 holds it. In step 4, Factory calibration moves from Calibrate to the end of Developer.

## Step 6: the compass routine, from the owner's hand test (2026-12-09)

The owner ran the routine by hand (ADR-025) and hung at the third move; the unit's own log of the run (`logs/rc/rc_send_20261209_005917.log`) shows why.

- **The still step passed in the hand:** it waited for 3 s turned less than 1°, which a steady hand holds; the unit stayed within 1° for another 4.6 s after the beep.
- **The moves hung:** a move was done when the unit came back within 30° of the whole pose it began at. Upside down was done at 19.5 s. Tip it over came back on its own turn at 27 s (twist 26°) but the whole pose was still 108° off; it was done only by chance at 59 s, mid-swing, and that pose became the next move's start. Turn it away came back on its own turn at 68 s, the whole pose 81 to 89° off throughout; Cancel at 95 s.
- **Built:** a move is done when its own turn (the twist about its axis) is back within 30°; by the log that is 19.5, 27 and 68 s, all three done. Once the ring is full the line says "Now back. It beeps when done." The still step counts its 3 s only while the sensor's stability classifier says on table (its own judgement, read 10 times a second while the routine runs, each change logged as `stability=`); 1° of our own is gone. Boards 2.2 and 2.3 say so.
- **On the unit:** `v1.4.1-155+resolver`, by OTA to HUD-8626470.
- **The owner's hand test** (`logs/rc/rc_send_20261209_011019.log`): a pass in round 3 (field 49.6 uT, steady within 9.3), every move done. In the hand the classifier said stationary (2) or stable (3), never on table; on the table it said on table (1), and the still step passed 3 s after. The first move hung at the full ring: on the way back the owner stopped at 106° for about 1.6 s, the ring still full, and it beeped 4.4 s after the far side. The ring now empties, orange, as the turn comes back (`v1.4.1-156+resolver`, by OTA).

## Step 4: the firmware brought to the boards (2026-12-09)

- **Careful rows:** `settings_row_careful()` marks a row with a warning sign and asks before any change but one back to its default, the new value in its question, its action named for what it does, on the confirmation screen the resets use. The settings' own copy of that screen is gone: Settings uses `ui_confirm`, as the dope card and the resolver do. Careful: USB current limit, Charge current, Charge voltage, Wi-Fi remote control, Game rotation, Linear accel, Rotation vector. `ui_theme.h`: red is for what cannot be undone or can do harm. Every red button found asks first (the resets, Forget network, Clear and Clear all, the resolver's Delete and Clear; Power off is the held button's menu).
- **The tree:** Screen, Stage, Kestrel, Calibrate, Unit (Wi-Fi, Power, Version and update, Developer), each root saying what is set now. Each module adds its rows to the page they belong on; no setting moved between structs, nothing stored changed. Reset Screen, Reset Stage, Reset Power and Reset Developer reset what their pages hold. Shot sensitivity is always shown; switching on Start timer on a shot or Next target on a shot switches on the linear acceleration report. Factory calibration says whether the unit is calibrated.
- **Check for update:** a row on Version and update, and `ota check` over the remote control. A tap answers at once (Checking… n s, or Waiting for Wi-Fi…, Wi-Fi is off, Wi-Fi not set up) and wakes the update's own task, which now stays for the unit's life and checks again on each ask; a check no source answered ends as `no_answer` ("No answer"); a newer firmware found by a check opens its offer. `ota` reports `check=`.
- **A boot that never finished:** the first build of this step, put on the turret unit over the air, restarted by the task watchdog at every start (CPU 1's idle task starved; the main task in LVGL's layout). Measured over USB: building the UI takes 3.8 s on CPU 1 (the dope card 0.7 s, the resolver 1.3 s, the settings 1.3 s, each laying out the whole screen once), then the first layout of the 1048 objects 0.93 s: 4.8 s against the watchdog's 5 s, crossed by this step's few rows. The layout itself settles in one pass. Fixed by its cause: the start-up gives CPU 1's idle task a tick between tiles (`boot_yield()` in `main_tileview.c`). Three restarts after it, each clean. There is no app rollback, so the unit could only be brought back by USB; the owner plugged it in.
- **On the unit** (`v1.4.1-158+resolver`, by USB to HUD-8626470; snaps in `logs/rc/snaps/step4` and `logs/rc/snaps/careful`): every root and page in portrait; a careful toggle asks ("Game rotation off? The level stops.", Turn off) and Cancel keeps it on; a careful choice asks with its value ("Charge at 900 mA? More than the cell is made for can damage it.", Change); Check for update went from "Checking... 0 s" to "Up to date" (GitHub's v1.4.1 answered). A careful toggle's label broke mid-word ("Rotatio n vector"): rows with an icon or a switch now keep 16 px at that edge and 12 px between parts, as board 3.6 draws them. The level zero read +358.8°: shown within a half turn (−1.2°).

## Step 7: skins (2026-12-09)

- **Built:** the theme's colours are a palette (`ui_palette_t` in `ui_theme.h`), one for each skin, Standard among them; every `UI_COLOUR_*` reads the palette worn, set once at start from the saved skin, before any screen is built. No path is the default's own. The skin is one byte appended to the screen's settings (`load_config_grown`: a unit's saved settings load as before, Standard). The level's colour list grew from 20 to 28 (each skin's four appended), so its stored picks keep their meaning. The Skin row in Settings › Screen asks ("Wear the Claude skin? The unit restarts in it, and the level takes its colours.", Restart, in the action colour: a restart is not harm), sets the level's four colours to the skin's and restarts. Her picture is drawn on the Level background when levelled, over the top half (`main/skins/`, 190 KB each; the app is 3.25 MB of its 4 MB slot). The pictures' terms are in `main/skins/README.md`.
- **Buttons as the editions draw them** (owner, on the first look: the skins' buttons did not look like the posters): each look's fill runs from the edition's top colour to its bottom one, its words in the look's own ink (dark on Claude's gold, as her boards have it), and the neutral look has the edition's ring just inside its edge; Standard's top and bottom are one colour and it has no ring, so its buttons stay as they were. A label made on a button takes its look's ink, pressed and selected included. The editions' small trims (flowers, hearts, the whale) are pictures and are left out. At first the fills were flat and darkened so white words stayed readable; that was a guess, not the posters.
- **Her picture, each pixel painted once** (owner: the units did not show her; she must not be laid over a background already painted): she showed only on the Level background, and there the view painted the theme's card, then the levelled colour over the whole screen, the bottom half again, then blended her over the top half. Now a skin's levelled screen is one opaque picture, as her edition's boards draw it: her laid on the levelled colour over the top half, the level's foreground colour below her (where Match's readings sit), built once in PSRAM (250 KB) when a colour or the rotation changes, so she still sits on any levelled colour the user picks. (The board script had been changed in this step to fill the screen with the levelled colour below her, as the unit then did: the board was brought to the code, the wrong way round. It is back as the owner approved it.) Level draws that picture alone, before LVGL's own drawing, which then stops (no card under it), and tells LVGL it covers its area (nothing behind it drawn). Chevrons, whose levelled screen is also one whole fill, shows it as its image, which covers the view, so the view's colour is not drawn under her. Block's levelled screen is its centre block only: no picture, as the boards draw it. Seen on unit 3861330 in DeepSeek and Claude, portrait, on Level and Chevrons, against the canvas's levelled screens; tilted, both backgrounds draw as before.
- **On the unit** (`v1.4.1-158+resolver`, by USB to unit 3861330, the replacement for the turret unit): each skin chosen by its row, the unit back in it after the restart; every tile and settings page snapped in both rotations in each skin (`logs/rc/snaps/skin_standard`, `skin_claude`, `skin_deepseek`; side by side `skin_all_r2.png`, `skin_all_r3.png`): no text lost on any background. The level's colours follow the skin and the Colours page still changes them (DeepSeek blue, the 25th colour, opens its list). `scenario layer_tour --min-largest-dma 70000` passes in Claude and in DeepSeek. Her picture when levelled is not yet seen: the unit lay flat on the desk.

## The independent review (2026-12-09)

A reviewer with none of this session's context read everything ADR-023 to ADR-026 changed. Fixed:

- a choice list held 24 options; the level's 28 colours would have written past it (`SET_OPTIONS_MAX 32`);
- the remote control's `solve` ran the resolver without its lock (`ballistics_resolver_solve()`);
- Check for update waited for ever when the Wi-Fi's time had run out (it now starts a new window), and showed "Wi-Fi is off" after it was turned on;
- Reset Stage could leave a shot switch on without its report;
- a confirmed change did not lay the page out again when rows came or went;
- a compass pass refused because the sensor restarted said "Did not settle" (now "Sensor restarted");
- `ota` said offered before the offer was on screen;
- the version line hid a development build (now `v1.4.1-158`);
- a stale comment in `compass.c`.

Left for the owner, each a change of who does the work (ADR-024's rule):

- the resolver's card is solved on the LVGL task, up to about 1.5 s with a full card;
- the compass's save and reset run on the LVGL task, and an `esp_timer` callback makes a blocking call to the sensor;
- the dope card has its own confirmation screen, a copy of `ui_confirm`.

## The boards against the unit (2026-12-09)

The owner asked for every screen to be checked against its board, in layout and size. Boards 0.1, 1.1, 3.3, 3.6, 5.1 and 6.1 were set beside the unit's snaps at the same scale:

- **The boards are the spec** (owner: the code matches the mock-up, not the other way round): the first pass brought three board scripts to the unit (the settings' sizes, "No answer", her band). All three are back as approved, and the unit was brought to them instead.
- **The unit drew the row icons large:** 28 px against the boards' 20, the ⚠ mark 24. Both are 20 px now.
- **The build date** read "Dec  9 2026" (the compiler pads a day under 10); the space is taken out.
- **Brought to the boards** (a reviewer set every snapped screen beside its board; colour and layout, not pixels):
  - Settings pages: values and status lines in 18 px (Montserrat 18 added to `sdkconfig.defaults.esp32s3`; the regenerated `sdkconfig` differs by that font alone), the title and status placed as board 3.6 places them, the scroll bar in the skin's own colour (`scrollbar` in the palette). "No answer: try again" as board 4.1 says it.
  - The level's angle box 80 x 48. The armed bar 210 px in portrait (the band's width in landscape), its time 24 px (the boards' 22; Montserrat has no 22).
  - The armed preset's tick 24 px beside the time, not 40.
  - The careful question 8 px in from the margins, its lines 30 px apart. At that size a question holds 5 lines in portrait and 4 in landscape; two ran to 6 and their first line reached the screen's top edge. Owner: shorten them. "USB limit 2000 mA? Too low, it may not charge; too high can overload a weak port." and "Reset the Stage settings? The presets go back to their defaults; the targets stay." (the times went: a line can break at their colon). Every question was measured, at its longest value, with LVGL's Montserrat 24 widths and its word wrap; the rest fit. Seen on unit 3861330, each opened and cancelled.
  - The dope card: captions 18 px, the range in the text colour; in landscape the cells at x 104 and 282, 12 px apart. The value editor's title names the target in the accent colour.
  - The compass routine's first words in the text colour ("Off the rifle, outdoors,", "It moved."); the factory calibration's steps centred.
  - Skins: each button has the editions' gloss (a light lip along the top, a shade along the bottom), Claude's neutral its faint gold glow, and her trims over the fill and under the words: Claude's flower on gold, a heart on Done, the heart popping while pressed; DeepSeek's whale on blue, a heart on Done, lace along the navy buttons, bubbles while pressed. The trims are rendered from the boards' own drawings by `tools/skins/make_button_trims.py` (`main/skins/*_action.bin` and the rest, 11 KB in all) and placed where the boards' CSS places them; Standard stays flat.
  - The editions' boards draw their screens in Montserrat, as the unit does (owner's choice over a rounded font on the unit); their font link now loads it.
- **On the unit** (`v1.4.1-163+resolver`, by USB to unit 3861330): the tour in DeepSeek, Claude and Standard (timer, settings, routines, the dope card in landscape) and the armed band with one target, set beside boards 2.2, 3.5 and 00 of each edition; each skin chosen by its row, no restart but the skin's own (`lastreset` SW). The canvas carries the editions in Montserrat.
- **The Level background's two white marks** (20 x 8 px at each edge, at mid-height, moving with pitch: the only cue for pitch while level) were on the unit and on no board. Owner: keep them, and draw them on the boards. `screens.py` draws them on every Level screen, level or leaning, in every skin; on unit 3861330 in DeepSeek, Level levelled, they sit where the board draws them, at the edge of her picture. Chevrons and Block have none, on the unit or the boards.
- **Left as they are, for the owner:**
  - "…": Montserrat has no such glyph, so the unit writes "...".
  - The value editor is drawn twice on the boards: board 3.4's (a white 18 px title, the value 40 px) and the timer's and the pull's (a grey 20 px title, 46 px). The unit has one editor: grey 20 px and 48 px.
  - Not yet snapped against their boards: the landscape power menu, Wi-Fi before set-up and its QR page, the Kestrel pairing pages, the compass routine past its start, Rotation, Hold to set zero, the tilted level screens, the Dope, Stream and Off foregrounds, the timer running and ending, the charge rows, the failures of board 4.1, an update offered and installing.

## Step 9: the compass routine's full turns, one try, the field gauge (2026-12-09)

- **Built:** each move a full turn, its twist about the move's axis added up report by report, done at 330°; one round, ending in Pass, Strong field (Try again, Cancel, Save), Did not settle or Not steady, steadiness by the strength's standard deviation (under 5 µT); the field gauge on the first screen of a unit calibrated before, and on Pass and Strong field. The moves' arrows are two arrows chasing each other on the move's axis, off the unit (owner), the unit off the centre so the two sit together. Boards 2.2 to 2.4 and 4.1 were redrawn and approved first.
- **The high field was the charger** (owner, by trying it): the second unit's 130 to 176 µT came from charging over USB. On USB power the first screen now asks to unplug it ("On the charger").
- **On the unit** (unit 3861330):
  - `v1.4.1-167+resolver`, by USB: the first screen and the still step snapped as board 2.2 draws them. The owner's hand run passed: record 55.8 µT, pass 1.
  - `v1.4.1-169+resolver`, by USB: the charger screen and move 1's arrows snapped as boards 2.2 and 2.3 draw them. The owner's hand run passed: record 53.8 µT, pass 2. Neither run's log was kept: the replug restarts the unit, and the kept log records only while Wi-Fi remote control is on.
  - The same build, unplugged, its log read over Wi-Fi (`logs/rc/rc_send_20261209_201048.log`): a pass in 23.6 s from Start. The still step 3.0 s (on table from the first reading); the steering wheel done at 11.1 s, the somersault 17.7 s, the revolving door 23.6 s, about 6 to 8 s each, the last turned the other way round (the count negative, done all the same). The turn's count rose steadily through each move. Accuracy high (3) throughout, the field 51.6 to 58.4 µT, mean 55.5, standard deviation 1.2 (the limit 5); record 55.5 µT, pass 3. Afterwards, unplugged and still: 56.0 µT, where the charger had read 137.
  - Near steel, unplugged (`logs/rc/rc_send_20261209_201318.log`): the three moves done at 12.1, 18.9 and 25.8 s, the field 69 to 155 µT (mean 116), the compass's accuracy low (1) for all 101 readings. It ended in **Did not settle**, telling the owner to turn it all the way round, which they had: the strength was judged only on readings at medium accuracy or better, and near steel there were none, so Strong field could not show where it was meant to. Fixed by its cause: the strength is judged first, from every reading of the moves whatever the accuracy (logged as `all_n`, `all_mean`); Save is always offered (owner, asked whether to offer it only at medium accuracy). Board 2.4's notes say so. On the unit as `v1.4.1-172+resolver`, by USB.
  - Near steel again, two runs (`logs/rc/rc_send_20261209_202005.log`), the steel further away: neither reached 80 µT. The first **passed**: at medium accuracy or better 252 of 446 readings, mean 65.5 µT, standard deviation 4.1; every reading 77.0 µT; saved as 65.5 µT, pass 4, in place of the clean 55.5. The second ended in **Not steady**: mean 69.0, standard deviation 6.9 (every reading 76.4); nothing saved.
  - Tighter limits were proposed (Strong field above 65 µT, the Earth's own maximum; or steadiness under 3 µT). **Owner: no.** The routine must not fail users again and again; a calibration good enough for use is fine. The limits stay at 80 µT and 5 µT. Whether a pass like the first is good enough is a bearing within the 20° the holds need (ADR-025), checked against a landmark, not a field strength.
  - The owner checked the bearing against a landmark, then calibrated again away from the steel (`logs/rc/rc_send_20261209_202421.log`): a pass in 20.0 s, accuracy high, mean 50.4 µT, standard deviation 1.3; record 50.4 µT, pass 5. **Owner: the routine is fine now.**
- **Not yet seen on the unit:** Strong field and its Save (the owner could not make the steel bend the field past 80 µT again); the gauge on the first screen is not snapped.
- **The editions** (`explore/girl_boards.py`): boards 2.2 to 2.4 and 4.1 rendered again for Claude and DeepSeek, their speech bubbles saying the full turns, unplugging the charger and the Strong field choice; on the canvas's Editions page, its rows moved down to fit.

## Step 8: the freeze in light sleep (2026-12-09)

On the turret unit (`owmc-8626470`) on the PC port that flickers, by USB (COM11), the owner at it. Its USB input limit set to 1000 mA in RAM (`pmic ilim 1000`), as ADR-024 did to make the port flicker: 13 changes of USB power in a minute, USB in 64% of the time, the battery full. Each try: the USB console open and read, `idle` sent over it the moment the PMIC read USB out (`logs/rc/freeze_repro_*.log`).

| Try | What | Result |
|---|---|---|
| 1 | `idle 60`, the console read for 150 s | The unit idled, light-slept (USB read out for 1.7 s of it) and woke on its timer, well (uptime ran on). The console sent nothing more: not after a `reboot` either, until the owner replugged |
| 2 | The same, `state` sent over the console every 5 s for 3 minutes, as `state_change` does | The same: the unit well, the console silent |
| — | `hang` over Wi-Fi with the console in that state | Restarted in 10 s, `lastreset reason=TASK_WDT wdt="lvgl (CPU 0/1)"` with its dump and backtrace: a dead console does not stop the watchdog's record |
| 3 | `idle` with no timer (as `state_change`), `wake` over the console a minute later | The `wake` arrived (the unit left idle at once), but no line came back: the console still received and no longer sent |

- **The broken rule:** no light sleep while a cable is in. The firmware judged the cable by the PMIC's VBUS-good bit alone, and on this port the bit drops for 2 to 6 s at a time with the cable in. USB Serial/JTAG does not survive a light sleep on the S3: its sending side stays dead until a replug.
- **The freeze itself was not reproduced** (3 of 3 tries the unit stayed well). Both freezes on record (2026-12-06 22:05, 2026-12-09 02:32) happened in this one condition only, after longer idles. The fix takes the condition away; it does not prove it was their cause.
- **The fix** (`sdkconfig.defaults.esp32s3`): `CONFIG_USJ_NO_AUTO_LS_ON_CONNECTION`, ESP-IDF's lock against light sleep while the host's 1 ms frame pulses arrive, beside the firmware's lock on VBUS-good. Either one keeps the chip awake. ADR-009 had tried ESP-IDF's lock alone: it let the chip sleep when the PC paused its pulses. Both together let it sleep only when both say the cable is out. No code changed; `sdkconfig` differs by that one line.
- **On the unit** (`v1.4.1-176+resolver`, by OTA; ELF in `logs/elf/step8_usj_lock.elf`):
  - The same try (`idle 60`, `state` every 5 s for 3 minutes, USB read out for 1.7 s of the idle, as in try 1): **pass**, 35 of 35 replies, the console live at the end, 0 light sleeps.
  - Unplugged, over Wi-Fi, `idle 60`: **pass**, light sleep 49.5 s of 60 (80%; ADR-024 measured 81% on battery), 3,828 sleeps, back on its timer, no restart.
  - Left on a flickering PC port: the unit no longer light-sleeps while the PC talks on the line. A port the PC has left idle (no pulses) while VBUS-good also drops could still let it sleep; the console is not in use then.
  - Plugged in again, `scenario state_change` over USB (`logs/rc/rc_state_change_20261209_210313.log`), the run that froze the unit at 02:32: **PASS**. Its second idle ran 18 s with USB read out; no light sleep (the sleep counter unchanged since the run unplugged), the `wake` over the console answered, no restart.

## Step 5: the test session (2026-12-09)

The final build (`v1.4.1-176+resolver`, step 8's included) on both units over the air: the turret unit (`owmc-8626470`, on the PC port that flickers) for the runs, unit 3861330 in the owner's hands for ADR-025's tests, read over Wi-Fi.

**The runs:**

| Test | Verdict |
|---|---|
| `scenario state_change` over USB (step 8) | PASS |
| `scenario layer_tour --min-largest-dma 70000`, Standard skin, over USB and over Wi-Fi | FAIL on the mark only, as ADR-024 recorded: the largest DMA block is 47,104 B while Stream's Bluetooth is up. New: after the first Stream of a boot it stays at 53,248 B (73,728 before), the free total back to within 108 B, the same on every later round: one small allocation kept from the first start, splitting the block. Over USB two of the replies to `layer fg 3` were lost while Bluetooth started (the console, not the unit: none over Wi-Fi) |
| Stream against Match, rotations 0 and 3 (`logs/rc/snaps/adr026/step5`) | Pass: waiting, Stream's message on Match's header line (portrait) and in Match's band (landscape); live and old hold seen with this layout on 2026-12-08, since changed only in colour |
| Her picture when levelled (step 7's last) | Seen: the turret unit in the Claude skin, level in rotation 3 |
| The first screen's live gauge (step 9's last but one) | Seen on 3861330: "Calibrated, 48 uT", "Field here 50 uT", Clear, as board 2.2 |

**ADR-025's tests**, against the routine as step 9 left it. Tests 2 to 5 were covered today by step 9's runs: the moves recognised (many runs), passes in one round at 55.8, 53.8, 55.5, 50.4 and now 47.7 µT, the bearing checked by the owner against a landmark. The routine's limits stay as the owner decided (step 9).

| Test | Result | Verdict |
|---|---|---|
| 1. Level zero before (`grav`, three placements on the owner's mark) | cant 0.94, 0.87, 0.90°; pitch 0.04 to 0.11° | Reference |
| (a pass between) | pass 6: 20.3 s, accuracy high, mean 47.7 µT, steadiness 1.5 µT | |
| 6. A restart | 48.4 to 49.2 µT at high accuracy at once | Pass |
| 7. Switched off and on (power menu, button; `lastreset reason=POWERON`) | 45.9 to 46.5 µT at high accuracy | Pass: the sensor's saved calibration survives a power-off |
| 8. A failure keeps the old one (the routine near steel, about 90 µT at accuracy 0, Cancel during the somersault) | Back where pass 6 passed: 49.3 to 50.4 µT at high accuracy | Pass: the old calibration is kept; a failure need not write it back. (Read first at the desk, it showed 88 µT at accuracy 0: that spot had become disturbed; a restart left it the same, the clean spot did not) |
| 9. Level zero after | cant 0.65° and pitch −0.42° on all three placements: 0.25° and 0.47° from test 1 | Repeated: restarts and a sensor reset with the unit untouched moved nothing; then the unit as it stood (0.65°, −0.43°), one routine (pass 7), back on the mark: 0.59°, −0.30°, within placing. **Pass:** the routine does not move the level's zero; the first difference was how it sat on the mark. The accelerometer question does not go back to the owner |
| 11. The beeper on the heading (the unit upright, still; `compass 30`, `beep 200 200 25` from 10 s to 20 s) | Heading 48.7 to 49.1° before, 49.0 to 49.3° beeping, 48.7 to 49.2° after; the field up to 2.4 µT higher while beeping, accuracy high throughout | Recorded: at most 0.3°, about the heading's own jitter |
| 10. The gyroscope after (`aim 60`, untouched) | About the vertical: 0.57 mil settled to 0.26 mil over the minute, 0.13 mil a minute over its last 45 s (5 s means within ±0.05); 0.03 and 0.01 mil a minute about the other two axes | Pass in practice: the class of ADR-019's good starts (+0.02, −0.09 mil a minute), not its drifting state (8 to 43 mil a minute); above the planned 0.05 mil a minute, which ADR-019's own good start already exceeded |

The sensor was reset after `compass 30` (which runs the magnetometer's self-calibration), back to pass 7's saved calibration.

**Strong field, its Save, and what they showed** (3861330, a strong magnet on the desk):
- Strong field seen as board 2.4 draws it (`logs/rc/snaps/adr026/step5/strong_field.png`): every reading's mean 555 µT, none at medium accuracy. Save recorded it ("Saved anyway: 554.6 uT", pass 9). A first try passed: the magnet was near for the steering wheel only, the mean of every reading 78.8 µT, under the 80 µT mark, and the pass judged on 150 readings in a normal field (51.3 µT).
- **A pass reported saved when it was not** (found here, fixed): the save began, the sensor's I2C bus timed out, the driver reset the sensor, `compass_routine_end` returned `ESP_FAIL`, the record kept the magnet's 323.6 µT; the view refused a pass only for a restart caught before the save, so it showed Pass. Any failed save now shows "Sensor restarted", "Not saved", "It restarted before the pass was saved. Try again." The bus's timeout was seen once in about fifteen saves; not reproduced.
- **The Compass page froze** (the owner's magnet did not move the field): Settings refreshed its top page twice a second whichever tile was on screen (a tile scrolled away is not hidden), so Settings › Compass, left on top, kept the compass's watch on for ever; then the remote control's `compass 30` (test 11) switched the field report off at its end, under the watch, and nothing switched it on again. Fixed at both: Settings refreshes a page only while its tile is on screen; `compass <s>` hands the report and the self-calibration back to the compass (`compass_resume()`). On the unit: with the page on top and the level tile showing, the field's count stops; back on Settings it runs; `compass 2` with the page open leaves the field reported.

**Test 8 settled from the sensor's own record.** Field readings could not tell whether a failure keeps the old calibration (a run's start depends on where it stands). `compass dcd` reads the calibration data as the sensor's flash holds it (FRS record 0x1F1F, 65 words), logs its words and answers its CRC-32. On the unit:
- every sensor restart rewrites the record: words 1 to 3, 12 to 14 and 37 to 42 (small values, by their size the gyroscope's zero-rate offset and its certainty) and word 64 change; everything else stays bit for bit;
- a routine cancelled in the revolving door: the same, and nothing else;
- a pass (pass 14, 47.8 µT): words 15 to 36 and 44 to 58 change, the calibration learnt.

So a failure keeps the old calibration, and the failure screens' "Old calibration kept" is true. Writing it back is not needed.

Build `v1.4.1-177+resolver` (ELF `logs/elf/step5_fixes.elf`) on 3861330; the turret unit runs `v1.4.1-176`.

## Closed (2026-12-09, the owner)

Every step built and run on a unit; the test session above is its proof. What it leaves, each a candidate for a later ADR, none approved:
- **For the owner** (README, "Open for the owner"): Stream's state line (two lines with no hold, one short line with an old hold); the From the Kestrel cell's failure message, cut.
- **Work on the wrong task** (the review, ADR-024's rule): the resolver's card solved on the LVGL task (up to about 1.5 s); the compass's save and reset on the LVGL task, Save on Strong field among them; the dope card's own copy of `ui_confirm`.
- **Memory:** the first Stream of a boot keeps a small allocation that splits the largest DMA block (73,728 B to 53,248 B until a restart).
- **The boards against the unit:** "…" drawn as "..." (the font has no ellipsis); the value editor drawn two ways; the screens not yet snapped against their boards (listed above).
- **The Claude skin:** pale text on its periwinkle stripes, portrait, tilted, reads weakly (Match's header, Stream's message); the owner's call.
- **The sensor's bus:** one save timed out on I2C (about fifteen saves); now reported as not saved, its cause not found.
- **Not checked:** whether ADR-023's mockups were brought to the unit in step 3.
- The turret unit runs `v1.4.1-176` (before the test session's three fixes); it takes the next build.
