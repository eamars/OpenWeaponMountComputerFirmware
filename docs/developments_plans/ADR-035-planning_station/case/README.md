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

Read 2026-12-17. Every size is M5Stack's or the battery maker's own. Two of the battery's details are judged from
the photos in its specification, and are marked so below.

| Part | Source | What it gives |
|---|---|---|
| Tab5 | M5Stack's dimension drawing (`C145_Model_Size`), its page | 128 × 80 × 12, R4 corners, the four M3 × 10 holes on the back (4, 51, 124 across; 4, 76 down), the module's square (44 × 44 at 56 and 100 across, 18 and 62 down), the 1/4" nut, two Ø2 holes 114 apart |
| Tab5 | M5Stack's mesh (`M5_Hardware/Products/C145_Tab5/Structures/Tab5.stl`) | the housing in six pieces: two 128 × 80 × 12 shells (with and without the back plate on the module side), that 79 × 76 plate, the bay's cover (38.2 × 70.4), and two pieces of the release button |
| Tab5 kit | its page | 26.7 thick with the battery fitted |
| NP-F550 | FB-NP-F550-B specification (in M5Stack's battery report): its mechanical drawing and photos | 70.4 × 38.4 × 20.5 (± 0.2); the end's D shape; the contacts, Ø2.5; the latch notch, 32.75 from the contact end |
| Keyboard | M5Stack's dimension drawing (`a164-Tab5-Keyboard`), its page | 128 × 59.4 × 13.19 (11.99 body), keys 123.6 wide, two M3 holes on the back 96 apart, the 2 × 5 header at 2.54 into the Tab5's Ext.Port1, latches on both ends |
| Keyboard | M5Stack's mesh (`A164_Tab5_Keyboard/Structures/Tab5_Keyboard.stl`) | the keyboard in five pieces |
| GNSS module | M5Stack's dimension drawing (`M135-and-M146-model-size-GNSS`), its page | 54 × 54 × 13.1 (6.6 body, 7.6 with the lid), R5 corners, M3 holes 44 apart, the antenna's SMA on one edge (63.6 over it), the M5-Bus' 2 × 15 pins below |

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
| Bottom edge | Ext.Port1 (the keyboard's 2 × 5), the microSD, the 1/4"-20 tripod nut, the speaker; all behind the keyboard |
| Top edge | the two MMCX antenna ports, a pair of openings no source names, the battery's end |
| Right edge | a slot beside the battery's release button, its purpose not known |
| Both sides | the keyboard's latch grooves, 0 to 7.5 up |
| Back, right half | the NP-F550, its rail side 6 into the pocket, 14.5 proud of the back (26.5 in all with the Tab5); its release button beside it |
| Back, left half | the GNSS module on the M5-Bus, 7.6 proud, its SMA pointing up at the top edge |
| Back | the Tab5's own six M3 × 10 screws (4, 77, 124 across; 4, 76 up): where a case can fix to it with longer screws |

**Keep-outs** are bodies named `Keep-out: …`, in red: room the case must leave open, 10 mm out from each opening, so a
case can subtract them. They cover the screen, the camera, the microphones, each port on the left edge, the antenna ports,
the battery's path out through the top edge (it slides along its rails), the release button, the GNSS antenna's plug
and cable (Ø10, an allowance for an SMA plug, not a measurement) and the keys. A STEP file drops body names, so the
keep-outs are named only in the f3d.

## How it was checked (2026-12-17)

- **Sizes against M5Stack's numbers:** the Tab5 is 128 × 80 × 12 and 26.5 thick with the battery (M5Stack: 26.7; the
  battery's own tolerance is ±0.2). The keyboard is 128 × 59.4 × 13.2 (drawing: 13.19). The GNSS module is 54 × 63.6
  × 7.6 without its pins (drawing: 54 × 63.6, 13.1 over the pins).
- **The battery against its drawing:** 38.4 × 70.4 × 20.5. A section across it has the drawing's end view: the flat
  rail side, a plinth 6.8 deep and 0.9 in from each long side, the back's corners R7, the groove along the back. The
  latch notch, 32.75 from the contact end, lies over the Tab5's release button: that is how the contacts are known to
  be at the bottom end, the battery sliding down onto them and out through the top.
- **No part overlaps another:** Fusion's interference check finds none.
- **M5Stack's housing mesh against the Tab5 solid:** every point of the mesh lies inside the solid or on its surface,
  except where the difference is known:
  - the bay's cover: the mesh fills the battery pocket with the blank that M5Stack fits to a Tab5 sold without a
    battery (why the bare Tab5 is 12 thick and the kit 26.7);
  - the release button's housing, 1.6 into the pocket beside the battery;
  - the two top front corners, 0.5 at most.
- **The keyboard against M5Stack's mesh of it:** that mesh is an older keyboard, 56 keys in 4 rows and 43 deep. The
  drawing and the product page give today's: 70 keys in 5 rows and 52 deep, one row more. The model follows the drawing.
  It takes from the mesh what both keyboards share: the thickness, the latch arms and the header, which land where the
  Tab5's grooves and Ext.Port1 are.
- **Both files open:** the f3d and the STEP were each imported into a new design. All four parts and their bodies came
  back, and the f3d kept its 156 steps of history.

## Not known yet

For a measurement on a real Tab5, keyboard and module:

- The slide the battery needs before it lifts off its rails. The keep-out allows its whole length out through the top
  edge, which the pocket's open end permits.
- The battery's details that its drawing shows but does not dimension (the plinth, the R7, the groove, the slots, the
  notch's size) are read off it by its pixels, to about 0.3. The slots' depth (2) and where the groove stops (6 from
  each end) are judged from its photos. Its metal ID tab and the faces' shallow recesses are not modelled.
- The pair of openings on the top edge, and the slot on the right edge: no source names them.
- RS-485 (Ext.Port2): M5Stack's pin map puts it under the battery side of the back, not on an edge; it is not modelled.
- The keyboard's two M3 holes: their depth (marked 2 deep). Its two LEDs, bottom left of the keys, are not modelled.
- The GNSS module's side notch (a semicircle between two holes 12 apart, on its drawing) is not modelled. Its pins are
  not modelled: they are inside the Tab5's M5-Bus socket.
- Sizes read off a drawing by its pixels (the screen's active area, the key rows, the SMA's height, the keyboard's M3
  holes' height) are good to about 0.3 to 0.5 mm. For a fit, measure the real part.
