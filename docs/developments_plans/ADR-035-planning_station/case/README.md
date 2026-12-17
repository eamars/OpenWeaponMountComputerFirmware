# The station's parts, modelled for its case

The station's case is designed around four bought parts. This folder holds them as one Fusion model, so the case can be
drawn against them: the Tab5, its NP-F550 battery, the Tab5 keyboard and the GNSS module.

## What the model is for

A case is drawn against outlines, openings and fixings, not against chips. Each part is modelled as a solid with what a
case must respect, and nothing inside:

- its outline: size, corner radii, thickness;
- what must stay open: the screen, every port, the card slot, the buttons, the speaker, the antenna's connector;
- where it fixes: screw holes, the tripod nut, latches;
- where the hand goes: the battery's release button and the space to slide the battery out.

## Where the numbers come from

Read 2026-12-17. Every size is M5Stack's or the battery maker's own. M5Stack's size drawings of the GNSS module and
the keyboard are vector PDFs drawn 1:1, so their sizes are read off the lines themselves, to 0.01. The Tab5's and the
battery's drawings are pictures: sizes they do not dimension are read off their pixels, and marked so. Two of the
battery's details are judged from its photos, and marked so too.

| Part | Source | What it gives |
|---|---|---|
| Tab5 | M5Stack's dimension drawing (`C145_Model_Size`), its page | 128 × 80 × 12, R4 corners, the four M3 × 10 holes on the back (4, 51, 124 across; 4, 76 down), the module's square (44 × 44 at 52 and 96 across from the edge, 18 and 62 down), the 1/4" nut, two Ø2 holes 114 apart |
| Tab5 | M5Stack's mesh (`M5_Hardware/Products/C145_Tab5/Structures/Tab5.stl`) | the housing in six pieces: two 128 × 80 × 12 shells (with and without the back plate on the module side), that 79 × 76 plate, the bay's cover (38.2 × 70.4), and two pieces of the release button. Every opening in its walls and its back |
| Tab5 kit | its page | 26.7 thick with the battery fitted |
| NP-F550 | FB-NP-F550-B specification (in M5Stack's battery report): its mechanical drawing and photos | 70.4 × 38.4 × 20.5 (± 0.2); the end's D shape; the contacts, Ø2.5; the latch notch, 32.75 from the contact end |
| Keyboard | M5Stack's size drawing (`a164-Tab5-Keyboard.pdf`, vector, 1:1), its page | 128 × 59.4 × 13.19; every key; the body's profile (9.8, a 45° chamfer, 12 next to the Tab5, two feet); the latch arms, the two pegs, the 2 × 5 header; the speaker's openings; the screw holes |
| Keyboard | M5Stack's mesh (`A164_Tab5_Keyboard/Structures/Tab5_Keyboard.stl`) | an older keyboard; where it sits against the Tab5 |
| GNSS module | M5Stack's size drawing (`M135-and-M146-model-size-GNSS-1.pdf`, vector, 1:1), its page | 54 × 54, R5; the body 6.6 and the plate on its pin side 1.0; the M3 and M2 holes; the 2 × 15 header and its pins; the SMA and its bracket; the notch and holes in its left side |

## How it is built

1. **One design, one component per part:** `Tab5`, `NP-F550`, `Tab5 Keyboard`, `GNSS Module`, placed as fitted: the
   battery in its holder on the Tab5's back, the keyboard latched to its long edge, the GNSS module on the M5-Bus in
   the Tab5's back square. Millimetres; the Tab5's screen faces +Z.
2. **M5Stack's meshes go in first,** as reference bodies in their parts, to find which piece is which and where each
   port is along each edge.
3. **Each part is then drawn as a solid** from the drawings' numbers, with its openings as separate keep-out bodies
   (a port's opening, the battery's path out), so a case can subtract them directly.
4. **Checked against the meshes:** the solid and the mesh of the same part must agree on the outline and on every
   opening; a difference is either fixed or written below.
5. **Exported to this folder:** `station_parts.f3d` (the Fusion model, with its history) and `station_parts.step` (for
   any other CAD). The meshes are not copied: they are M5Stack's, linked above.

`build_station_parts.py` builds the model in an empty Fusion Assembly design. Each number in it says where it came from.

## The model

**The frame is the Tab5's:** the screen faces +Z, the front is z = 0 and the back z = -12. x runs 0 to 128 along the
long edge, y runs 0 to 80 from the bottom edge (the keyboard's) to the top edge (the battery's end). Seen from the front:

| Where | What |
|---|---|
| Front | the screen's active area (110.7 × 62.3), the camera (Ø5, right of the screen), two microphones (top) |
| Left edge | Port A, the 3.5 mm jack, USB-C, USB-A, the power button |
| Bottom edge | Ext.Port1 (the keyboard's 2 × 5) and the two holes for its pegs, the microSD, the 1/4"-20 tripod nut, the speaker; all behind the keyboard |
| Top edge | the two MMCX antenna ports, a pair of openings no source names, the battery's end |
| Right edge | a slot beside the battery's release button, its purpose not known |
| Both sides | the keyboard's latch grooves, 0 to 7.5 up |
| Back, right half | the NP-F550, its rail side 6 into the pocket, 14.5 proud of the back (26.5 in all with the Tab5); its release button beside it |
| Back, left half | the GNSS module on the M5-Bus, 7.6 proud, against the battery, its SMA pointing up at the top edge; windows in the back plate to the board, the GNSS module covering most |
| Back | the Tab5's own six M3 × 10 screws (4, 77, 124 across; 4, 76 up): where a case can fix to it with longer screws |
| Keyboard | under the bottom edge: 70 keys, the speaker's slot along its top edge on both faces, two M3 holes and two feet on its back |

**Keep-outs** are bodies named `Keep-out: …`, in red: room the case must leave open, 10 mm out from each opening, so a
case can subtract them. They cover the screen, the camera, the microphones, each port on the left edge, the antenna ports,
the battery's path out through the top edge (it slides along its rails), the release button, the GNSS antenna's plug
and cable (Ø10, an allowance for an SMA plug, not a measurement), the keys and the speaker's slot on the keyboard's
front. A STEP file drops body names, so the
keep-outs are named only in the f3d.

## How it was checked (2026-12-17)

- **Sizes against M5Stack's numbers:** the Tab5 is 128 × 80 × 12 and 26.5 thick with the battery (M5Stack: 26.7; the
  battery's own tolerance is ±0.2). The keyboard is 128 × 59.4 × 13.2 (drawing: 13.19). The GNSS module is 54 × 63.6
  × 12.5 over its pins (drawing: 54 × 63.6; its label says 13.1 over the pins, its lines 12.5).
- **The battery against its drawing:** 38.4 × 70.4 × 20.5. A section across it has the drawing's end view: the flat
  rail side, a plinth 6.8 deep and 0.9 in from each long side, the back's corners R7, the groove along the back. The
  latch notch, 32.75 from the contact end, lies over the Tab5's release button: that is how the contacts are known to
  be at the bottom end, the battery sliding down onto them and out through the top.
- **The GNSS module and the keyboard against their drawings:** each was rebuilt from the 1:1 vector drawing's lines.
  A section through the keyboard has the side view's profile: 9.8 thick, the 45° chamfer from 34.05 to 36.25 up, 12
  above it, the feet down to 12.
- **Each fixing lands in its partner:** the module's M3 holes on the Tab5's module holes, its header in the Tab5's
  M5-Bus slot, the keyboard's pegs in the Tab5's Ø2 holes and its pins in Ext.Port1.
- **No part overlaps another:** Fusion's interference check finds none.
- **M5Stack's housing mesh against the Tab5 solid:** every point of the mesh lies inside the solid or on its surface,
  except where the difference is known:
  - the bay's cover: the mesh fills the battery pocket with the blank that M5Stack fits to a Tab5 sold without a
    battery (why the bare Tab5 is 12 thick and the kit 26.7);
  - the release button's housing, 1.6 into the pocket beside the battery;
  - the two top front corners, 0.5 at most.
- **M5Stack's back face against the Tab5's drawing:** the drawing's module holes were first read as 56 and 100 from
  the first hole; the mesh has them at 52 and 96 from the edge, which is what the drawing's dimension lines measure.
  The model follows both. The module's header then lands in the mesh's M5-Bus slot, as the module's own drawing places
  it.
- **The keyboard against M5Stack's mesh of it:** that mesh is an older keyboard, 56 keys in 4 rows and 43 deep. The
  drawing and the product page give today's: 70 keys in 5 rows and 52 deep, one row more. The model follows the drawing;
  both agree on the latch arms (3 wide, 5.9 tall) and on where the keyboard sits against the Tab5.
- **Both files open:** the f3d and the STEP were each imported into a new design. All four parts and their bodies came
  back, and the f3d kept its 179 steps of history.

## Not known yet

For a measurement on a real Tab5, keyboard and module:

- The slide the battery needs before it lifts off its rails. The keep-out allows its whole length out through the top
  edge, which the pocket's open end permits.
- The battery's details that its drawing shows but does not dimension (the plinth, the R7, the groove, the slots, the
  notch's size) are read off it by its pixels, to about 0.3. The slots' depth (2) and where the groove stops (6 from
  each end) are judged from its photos. Its metal ID tab and the faces' shallow recesses are not modelled.
- The pair of openings on the top edge, and the slot on the right edge: no source names them.
- **RS-485 (Ext.Port2) may be under the GNSS module.** The Tab5's back has a window 4 × 10 at x 62.5, y 35, the size
  of Ext.Port2's HC1.25-6P, and the module covers it. If that is the port, a wind meter on RS-485 and the GNSS module
  cannot both be plugged in as the model stands. The other windows in the back plate are not named by any source.
- The Tab5's socket inside its M5-Bus slot is not modelled: the slot is cut as deep as the module's pins reach.
- The keyboard: the depth of its M3 holes (marked 2) and of its M2 screws' holes (marked 1); where the back set of its
  speaker openings ends (11 from the front, judged); two 12 × 1 slots on its mating edge and a 12 mm slot on its back
  over the Tab5's tripod nut, not modelled since their depth is not drawn. The rows of bars between its keys are drawn
  as lines with no height in its side view, so they are not modelled. Its LEDs are not on the drawing.
- The GNSS module: the steps in its pin-side plate are simplified to one plate, and the lid's M2 counterbores are left
  out; both face only the Tab5 or the lid's own screws.
- Sizes read off a picture's pixels (the Tab5's screen area, the battery's undimensioned details) are good to about
  0.3. For a fit, measure the real part.

## The case: a concept (2026-12-17)

ADR-035 step 7's option, drawn around the parts to be judged before it is drawn in detail: a flat ASA frame screwed to
the kit's back, and a TPU 95A sleeve stretched over the kit and the frame. `build_station_case.py` builds both in the
parts' design; `case_frame_asa.step` and `case_sleeve_tpu95a.step` are the two parts alone.

| | |
|---|---|
| ![Front](case_concept_front.png) | ![Back](case_concept_back.png) |
| ![Left edge](case_concept_left.png) | |

**The frame (ASA), 33 cm³:** one flat plate, 3.0 thick, over the whole back, 128 × 132, printed on its back.
- Screwed by seven M3 button heads (ISO 7380) in 1.8 deep counterbores, with the skill's stacked bridge layers: five
  of the Tab5's own six back screws, and the keyboard's two M3 holes. It holds the keyboard's joint, which today only
  its latches and its header's pins hold.
- The Tab5's sixth screw (77, 76) is between the antenna's way out and the battery's, both open to the top edge, so
  the plate cannot reach it.
- Three pads on its front bear on the keyboard's back, which is 2.2 shallower than the Tab5's.
- Windows: the GNSS module stands through it, 4.6 proud; the battery's channel is open to the top edge, so the battery
  slides out with the case on; the antenna's way out; the battery's release button; the keyboard's speaker slot.

**The sleeve (TPU 95A), 30 cm³:** walls 2.5, a lip 3 wide over the front (1.6 proud of the screen, so the screen does
not lie on a table face down) and 5 wide over the plate's back.
- Its outer corners are R4 over the kit's R4 and R5, so they are about 4 thick where a drop lands.
- The left edge's four ports are under one flap, cut free on three sides by a 0.6 slit, hinged along the back, with a
  pull tab. The power button is pressed through the wall, on a nub.
- Open: the battery's way out through the top edge, the antenna cable's slot (open to the back, so the cable slides
  in), the two MMCX ports, the release button, the slot on the right edge (its purpose not known), the camera and
  the two microphones.

**Checked:** neither part touches any of the four parts (Fusion's interference check). Of the keep-outs, only those
meant to be covered are covered: the four ports under the flap, the power button under the wall. The skill's checker
on the frame: no failure, all holes from the table.

**For the detailed design, not yet done:**
- the frame's bottom-edge chamfer and its outside edges' fillets (the checker's two warnings);
- how the sleeve prints: its two lips face each other, so one prints as a 5 mm overhang; a 45° underside on it, or a
  split sleeve;
- the sleeve's stretch (how much smaller than the kit), the slit and the flap's hinge in TPU: from the test pieces;
- the screws' lengths: the Tab5's own are M3 × 10, from its drawing; how deep they go into it, and how deep the
  keyboard's M3 holes are, is measured on the real kit;
- laid flat on its back, the station rests on the battery (14.5 proud) and the GNSS module (7.6): feet on the plate
  to level it, if the owner wants it to lie flat.
