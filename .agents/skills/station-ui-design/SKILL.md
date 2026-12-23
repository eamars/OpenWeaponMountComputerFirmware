---
name: station-ui-design
description: Design rules for the planning station's screens (ADR-035: an M5Stack Tab5, 5" 1280 x 720 touch screen with a latched keyboard, used at a match bench and at the stage walk, read at arm's length, with gloves). Use before drawing, building or reviewing any station screen, board or control: sizes, the one look for each state (selected, where you are, the keyboard's place), the main action, warnings, confirmations, motion, and the board checks. The rifle-mounted unit has its own rules in embedded-ui-design.
---

# Station UI design

The station: an M5Stack Tab5, 1280 x 720 px on 5" (about 0.0865 mm a pixel, 110.7 x 62.3 mm), a keyboard latched under it, held on a knee or set on a bench, read 40 to 70 cm away outdoors and through shooting glasses, touched with gloves. It plans; the unit on the rifle shows. The boards in `docs/developments_plans/ADR-035-planning_station/boards/station_boards.py` are the spec, and its helpers are the only way a board draws a thing.

## Rules

1. **Sizes for the eye, in the hand at about 40 cm, in IBM Plex Sans Condensed** (the unit keeps Montserrat). A word that is acted on or warns (a button's label, a row's name, a tag, the rail) is 32 px, 16 minutes of arc (the FAA displays standard's minimum for critical text); 24 px only for what is not critical (a caption, a value's source, a second line, the keys' words); values 32 to 40 px; the holds 48 px. Width estimates go through `plex_len()`: Plex's letters are about 0.84 of Montserrat's, its figures all one width. What doesn't fit at these sizes goes to its own page, not smaller.
2. **Every button at least 96 px on its short side, 16 px apart.** A row that is read and not pressed (the dope table) is drawn with `card(..., tap=False)` and nothing in it reacts to a finger; what changes it is a visible button beside it (Ranges, Change).
3. **One look for each state, everywhere.** Never two looks for one meaning, never one look for two:

   | Look | Means | Never used for |
   |---|---|---|
   | Pale fill (`CURRENT`) | where you are: the rail's part, the row whose page is open beside a list, the shot being changed | chosen, in use, on |
   | A tick, before the words | chosen or in use (a choice of a set, the rifle in use, the 2 min window) | where you are; status (a link, the battery); a check passed |
   | The orange ring | the keyboard's place, **shown only while keys are pressed**: the first key brings it on the screen's next step, a touch puts it away | anything on a touched screen |
   | The input box, open: a box in orange, its name in orange, a cursor that blinks | what is typed goes here, now; the value it held marked whole while nothing is typed. One part for every page (`st_input` in `ui/core/st_kit.h`; its states on board 35.18) | a box nothing can be typed into: without the keyboard, only the one its numpad or keyboard types into |
   | The switch (`st_switch_row`) | on or off, and the whole row is touched | a choice of two values that are not on and off |
   | Three running dots after words (`ST_DOTS`) | work under way: waiting, joining, reading | an ellipsis in their place |
   | Solid orange | the screen's one main action | titles, values, picked things (a picked hour on the wind's ring included) |
   | A yellow tag (`tag()`) | look here: something missing, moved or to check | decoration, counts that need no action |
   | Red (`DANGER`) | can't be undone, and asks first | anything that can be undone |
   | Running dots (`WORKING`) | work under way (Waiting for Pull) | a state that is done |

   No live effect over a page (LVGL's blur, a layer's opacity over much of the screen): the Tab5 draws in strips of 56 lines, and an effect that looks at its neighbours starts afresh at each. What needs one is made once into a picture (`st_backdrop_behind`).

   Each look is one part in `ui/core` (`st_kit.h`, `st_frame.h`, `st_list.h`), and one function in the boards' kit: a page uses it and never draws its own. A look a page needs that is not there is added there first.

   A state is never colour alone: the tick and the tag are shapes, red has its words. Information (a brief, the wind in use, a total) has no fill and no outline, so nothing looks pressed or picked that is not. Status is never a tick, whose absence nobody sees. A link (the rail's Rifle and Kestrel) is its icon, a colour and a shape: grey with a slash, not connected; orange, connected and quiet; green with two waves, messages flowing, steady, never blinking (`link_line()`). Green is used for nothing else. The battery is plain, and a tag when low ("12%"). A value's source is caption words ("by hand", "typed", "aimed"), not a tag. What a file holds is plain words, what it lacks a tag; nothing is marked for passing. In a picture, orange draws the wind in use, as a line, never a fill. No row carries a ›: a grey card is already a button. A picture of the stage (From above, the wind's ring) sits on a panel, `panel()`: white with a thin grey edge, so it stands out from the page and is neither a button (grey fill) nor a choice (pale fill, tick). Boards draw the station touched, so no ring shows; `keys_in_use()` draws a screen as it is with keys (35.8, 35.11).
4. **The actions in one row at the content's foot (35.18), in the order the page is worked, its next step last.** No main action and no orange button: every action looks the same, and Enter presses the next step. What a stage lacks first is said as a tag (Ranges?). A button that can't act is not drawn; a step that can't be taken says why in its place.
   In a list with its open row beside it, a second tap on the open row takes that same next step (`st_list_on_tap` in `ui/core/st_list.h`; every such list uses it), never one that can't be undone.
5. **What can't be undone is a plain button that asks first** (Apple, alerts): red Confirm, Cancel, and a title that is the whole question ("Remove TAC22-16?"). A press by mistake is met by the button's place, away from the next step, and by the question; not by an undo, a Removed list or a second page. The line under the title only says a loss the title does not.
6. **No words that explain the screen.** "Tap one to change it", "6 at most" belong in a board's notes. A screen's words name things and say what is so.
7. **Draw only what was read or worked out.** A missing value reads missing ("Range?", "Line of fire?"); readings are never joined or animated between; a count says what an average is of ("average of 3 readings"). The rifle gets a stage whole or not at all, never a "?".
8. **Motion only where it tells something, and never between pages:** work under way and a change the shooter didn't make, each on its own small part of the screen; eased, never in the way of a tap, never the only sign, nothing looping but work under way. A page changes at once: no slide, fade or grow, which would redraw the whole 1280 x 720 screen to say nothing new.
9. **The keyboard and the finger reach everything.** No line of keys along the bottom (35.18): Enter, Esc, Tab and the arrows do the same on every page, and the ring shows where they act; every key action has a touch target and every touch target a key path. When the keyboard fails, the screen's keypad opens by itself and says so.
10. **Write a hold as the unit does:** "1.3", "R0.6", the gust after it; a column says mil once.

## Checks before a board is shown

- A page added, moved or renamed changes 35.0, the menu tree, in the same change: the tree is every page and row, each with the board that draws it.
- A page not yet approved is a proposal: drawn in `proposal_boards.py` with `proposal()` (its title marked "Proposal, not approved"), and in the menu tree in a dashed box with its board. Approved, it moves to `station_boards.py` and loses both marks.
- Run `station_boards.py` (and `match_render.py` on the samples, the extremes and the owner's match files in `logs/matchbooks/all/`). Each board's line must show nothing after its height: no word under 24 px, nothing clipped, spilling or outside its box, no button under 96 px. The probe measures in Chrome once the fonts have loaded, with "…" turned off and exact widths; a board that fills the 12000 px window stops the build.
- Look at the board yourself as someone who hasn't read the notes: does each state look like the rule says, and only that?
- A board change redraws the canvas from its live copy, and the ADR's words beside it.

## Sources

- Apple HIG, read in a browser 2026-12-17: toggles (state by appearance, not colour alone), lists and tables (a highlight for where you are, a checkmark for an option chosen), segmented controls, alerts (no alert for what can be undone; a destructive action beside a Cancel), motion (purposeful, brief, optional, cancellable): https://developer.apple.com/design/human-interface-guidelines/toggles, .../lists-and-tables, .../segmented-controls, .../alerts, .../motion
- Samsung One UI: layout (viewing area above, interaction area below), buttons (grey for moderate emphasis, colour for high), dialogs, motion (100 to 500 ms, eased): https://developer.samsung.com/one-ui/layout/basic.html, .../comp/button.html, .../comp/dialog.html, .../motion/basic.html
- The web's focus-visible model: the keyboard's place drawn only when keys are in use.
- The unit's rules, which this follows where the devices share a meaning: `.agents/skills/embedded-ui-design`.
