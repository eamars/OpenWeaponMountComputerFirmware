# The station's case: the plan

ADR-035 step 7. Direction approved by the owner (2026-12-18); modelled, splash-resistant, in `build_station_case.py`.
No IP rating is claimed: a printed case is made as tight as it reasonably can be, not to a rating (the owner,
2026-12-18).

![The case, front](case_front.png)
![The left side: the USB-C door, flush, and the power button, 0.4 mm out](case_left.png)
![The back](case_back.png)
![How it goes together](case_exploded.png)

The screen in the pictures is the station's own stage screen (35.2), as its firmware draws it on a PC
(`screen_35.2_stage.png`).

The case makes the planning station one piece for the hands and a bag: the M5Stack Tab5, its NP-F550 battery, the
Tab5 keyboard and the M5Stack GNSS module. It must look good (slick, uniform, minimal), print on the owner's Bambu Lab
X2D, and keep out splashes; sealed against water is the ideal, not the target.

## The owner's direction

- 2026-12-17: splash-resistant is good enough; make it look good. The battery need not be removable: the Tab5 charges
  it.
- 2026-12-18:
  - every part in a light colour, never dark;
  - no corner bumpers: the case is disposable;
  - a slick, uniform, modern, minimal design: nothing standing out of the sides, no gaps at the front face, openings
    with soft shapes;
  - the inside fitted closely, solid at a low infill, with tolerance in mind, not thin ribs;
  - more than one piece is fine if it covers more of the front (the screen's and keyboard's borders) for drops;
  - in the field, only the **power button** and **USB-C** (to charge) stay usable; every other opening is closed,
    reached with the case opened; water that gets in drains out;
  - two options, both explored: **sealed** (the ideal, a keyboard skin allowed, a coating allowed, acetone not) and
    **splash-resistant** (the one likely built). The GNSS antenna both ways: inside the case, or outside on a sealed
    SMA;
  - fit and tolerance by design, not by test prints;
  - approved, with the kit's unmeasured numbers as parameters; "we cannot make the design IP67 rated so let's do
    our best".

## The design: a front housing and a back cover

The kit no longer drops into an open box. A **front housing** covers the front's borders and the four sides; a **back
cover** closes it from behind. Both are ASA, natural.

| Part | What it does |
|---|---|
| Front housing | A skin 1.6 mm thick over the screen's black border and the keyboard's frame, with one opening over the screen and the keys, and the four walls down to the parting line. It takes the drops on its face and edges, and hides every gap the open box left at the front |
| Back cover | The back and the last part of the walls. Its inside follows the kit's back: the battery, the GNSS module and the keyboard sit in pockets in a solid block (printed at 15% infill), not on thin bosses. The kit is screwed to it |

- **The section is uniform all the way round:** a 1.5 mm 45° chamfer on the front edge, straight sides, a 0.6 × 0.6 mm
  reveal at the parting line, a 1.5 mm 45° chamfer round the back, as the front; R8 corners in plan. Only the
  power button stands out of a side, by 0.4 mm; the USB-C door sits flush in its pocket.
- **Two colours, with meaning:** natural ASA for the housing; the two things a hand works (the USB-C door and the power
  button) in orange TPU 95A.
- **No screw on the front.** The kit's eight enter from the back, deep in their bores; the housing's six are flush
  countersunk heads in a row 5.8 mm above the seam, three on each side (see Holding the housing on).
- **The parting line is 7.8 mm above the back** (23.8 mm behind the front face), below the GNSS antenna's SMA, so
  every opening in the sides is in the front housing and the SMA bulkhead's nut clamps a whole wall. The back cover is a
  plate with a block rising from it inside the housing's walls (0.2 mm off them) up to the kit's back. The skin lies
  0.6 mm in front of the kit's face, on foam: 2.2 mm from the kit's face to the housing's.
- **Overall:** 134.0 × 138.0 × 31.6 mm.

### How it goes together

Every step is done face down, on a soft cloth: the front housing is the tray the rest drops into. Nothing is glued.

![1. The housing face down; the button cap from inside, the door from outside](assembly_1_housing.png)

1. **The housing.** Lay it face down. Stick the foam strip (closed cell, 1.0 thick, 4 wide) on the inside of the
   skin, round the one opening over the screen and the keys. Press the power button's cap into its hole from
   inside, its flange in the recess. Push the USB-C door's pin through its hole from outside until the knob pops
   through; press the plug home.

![2. The back cover, block up: the six inserts into its sides](assembly_2_inserts.png)

2. **The inserts.** Six brass heat-set inserts (Voron M3 × 5 × 4), three in each side of the back cover's block.
   - Lay the cover on the bench, block up, one long side toward you; wedge it so it can't slide.
   - A soldering iron with an M3 insert tip, at the heat you use for inserts in ASA or ABS.
   - Stand an insert in a seat's chamfered mouth, its narrow end in; set the tip in it.
   - Press straight in, slowly, letting the heat do the work, until the insert's face is flush with the block's
     face. Lift the iron straight out.
   - Check each with a straight edge across the block's face: none may stand proud. The housing's wall passes
     0.2 mm from that face at step 4.
   - Turn the cover round for the other side. Let all six cool before any screw goes in.

![3. The kit face down; the back cover onto its back](assembly_3_cover_on_kit.png)

3. **The kit onto the cover.** Latch the keyboard onto the Tab5, fit the GNSS module and slide the battery in, as
   without a case. With the antenna outside, screw the SMA adapter's male end onto the module's SMA, finger tight.
   Take out the Tab5's six back screws. Lay the kit face down; set the back cover on its back, the battery and the
   module in their pockets; eight M3 × 16 socket heads into the counterbores on the cover's back: six into the Tab5's own holes, two
   into the keyboard's. These hold the keyboard's joint too.

![4. The kit on its cover into the housing](assembly_4_into_housing.png)

4. **Into the housing.** Hold the kit by its cover, face down, and lower it into the housing: the USB-C port to the
   door's side, the adapter into the top wall's slot. The cover's tongue-groove meets the housing's tongue, its key
   drops into the slot under the adapter. The Tab5's own button, just touching it, keeps the button's flange in place.

![5. Closed: six screws into the housing](assembly_5_closed.png)

5. **Close it.** Six M3 × 8 countersunk (ISO 10642), three a side, through the side walls, 5.8 mm above the seam,
   into the inserts. Snug: the head sits flush. With the antenna outside, the O-ring and nut on the adapter's
   bulkhead thread outside, then the antenna or the dust cap.

**Taking it apart** is the same backwards: six screws out, lift the kit on its cover out of the housing. The battery
comes out only with the kit off its cover: it charges inside through USB-C (only while the Tab5 is on, and a pack
run below 6 V must be taken out and put back to wake).

## The openings, one by one

Each opening of the kit, and what each option does with it. Closed means a solid wall: reached with the case opened.

| Opening | Kept in the field? | Splash-resistant (built) | Sealed (explored) |
|---|---|---|---|
| Screen | Yes | Opening 1.0 mm outside the active area each side, a 0.8 mm 45° chamfer and R2 corners; the camera's opening a lobe of it (the skin between them would be under 1 mm); a closed-cell foam strip (1.0 thick) on the black border, so no gap shows and no dust gets under | The same, the foam squeezed 40% as the seal |
| Keys | Yes | The screen's opening runs on over the key field (the keyboard butts against the Tab5, so no strip of skin is kept between them), symmetric about the case's middle: as wide as the keys over the keyboard, stepping in at the seam to the screen's width, R2 corners, the foam strip round it; a notch below it over the keyboard's two LEDs; the keys stand 1.2 mm proud of the keyboard, the housing's face 2.2: the keys sit 1.0 below it, guarded (the skin thinned there if gloves need it) | A TPU 95A skin over the keys, 0.6 mm, a pocket over each key; its flange held between the housing and the keyboard's frame |
| Keyboard's speaker slot | Its sound | Open, inside the opening over the screen and the keys | An adhesive acoustic membrane (ePTFE, IP67) over it |
| USB-C | Yes, to charge | Flush TPU door: a rounded plug pressed into a rounded opening (0.05 mm a side), its face flush in a 1.2 mm pocket with 45° sides, a diamond nail notch at its end; a pin at its other end through the wall, a knob behind it, so open it hangs beside the port and is never lost | The same door, its plug 0.3 mm larger than the opening all round: TPU takes the interference |
| Power button | Yes | A TPU cap 0.4 mm out of the wall (2.8 tall), its inside just touching the Tab5's button (which stands 0.6 mm out of the Tab5's edge): all of a press goes into that button. The owner tried it and a flush one, 2.2 tall and 0.2 off the Tab5's button, whose press had to go into its hole: this one works better; its flange, 0.3 mm wider than the hole, kept inside by that button; the wall's recess clears the Tab5's button by 0.3 mm a side | The same, its flange squeezed as a gasket |
| Port A, jack, USB-A | No | Closed | Closed |
| Microphones, camera | Yes (the ADR keeps them open) | Two Ø1.5 holes over the microphones; a Ø7 end to the screen's opening round the camera's Ø5 window, 1.0 past it; both with the screen's 0.8 mm 45° chamfer. `OPEN_MICS` and `OPEN_CAMERA` close them | The microphones under an adhesive acoustic membrane (ePTFE), as the speaker; the camera behind a clear window bonded in the opening |
| MMCX ports | No | Closed | Closed |
| GNSS antenna | Inside or out | Either way below: outside, a U-slot under the bulkhead, filled by the back cover's key | The same, the bulkhead's O-ring |
| microSD, tripod nut, battery | No | Inside | Inside |
| Parting line | | Tongue in groove, 0.2 mm a side: a labyrinth, and the drains below | A silicone O-ring cord, Ø1.5, in the groove, 25% squeezed |
| Screw holes | | Counterbores, open | The kit's eight screws with bonded sealing washers; the housing's six side screws with a dab of sealant under their heads |
| Breathing | | The drains | An adhesive ePTFE vent on the back: a sealed box must breathe, or it pumps water in as it warms and cools |

**Water that gets in drains out** (splash-resistant): it enters at the keys and the seam between the Tab5 and the keyboard, runs down the gaps
inside to the parting line. Four drain slots, 1.9 × 8 mm, sit in the reveal at the parting line, two at the bottom
edge's corners (held in the hands, the lowest point) and two at the top corners (lying on its back). In the reveal they
hardly show. Outside, the screen's recess is 1.6 mm deep with
chamfered edges, so rain runs off it when the station is tilted.

**The GNSS antenna, two ways:**
- **Outside:** a straight SMA adapter, male to bulkhead female, screwed onto the module's SMA, its bulkhead thread
  through the top wall, an O-ring and nut outside; a dust cap on it when no antenna is screwed on. There is no room
  for a pigtail: the module's SMA ends 4 mm inside the wall. The adapter is on the module before the housing goes on,
  so the wall's hole is a U-slot open at the parting line, and a key on the back cover fills the slot below the
  thread. The nut covers both. The better fix, if the adapter's coupling nut clears the Tab5's back (Not known yet).
- **Inside:** a ceramic active patch inside the case, no opening. Behind the Tab5 it looks through the back only, so
  its sky is behind the station; a sky above the screen needs a bay along the top edge, about 20 mm taller. Which one
  is good enough is decided by the fix on the real kit (Not known yet).

## Fit by design

No test prints. The fit holds for the printer's and the parts' whole spread, by these rules:
- **One datum.** The kit is located by its eight screws into the back cover, its back on the back cover's flat lands.
  Nowhere else does rigid meet rigid on the kit: the sides have clearance, the front meets foam.
- **Printed parts mate with printed parts** at the tongue, the side screws' holes and the antenna's key. Both halves are ASA from
  the same printer, so they shrink alike and these fits hold whatever ASA's shrink is.
- **The shrink is taken out where printed meets bought.** ASA shrinks 0.4 to 0.7% across the bed and the profile does
  not compensate: across the kit's screws (120 mm apart) the end holes would land up to 0.42 mm off, more than an M3
  clearance hole's 0.2 play, and the screws might not start. So the ASA parts' print files are made 0.55% larger in X
  and Y (SHRINK_XY in the builder; not in Z, which stays on the layer grid); what is left is ±0.15%, 0.09 mm at the
  end holes. The STEP files are at true size; the slicer takes the print files as they are, with no shrink of its
  own.
- **Bought parts meet clearance or something soft:** the walls stand 0.6 mm off the kit a side; the screen's opening
  is 1.0 mm outside the active area a side; foam takes the front, TPU the door and button.
- **The battery** (70.4 × 38.4 × 20.5, ±0.2 by its drawing) sits in a pocket 0.6 mm larger a side; the Tab5's latch
  holds it, the pocket only stops it moving.
- **Z on the 0.2 mm layer grid** and holes from the `design-for-3dp` hole table (M3 clearance 3.4, M3 into plastic 2.8,
  head 6.0).

Worst case, adding every error at its limit: shrink ±0.15% after the print files' scale, the kit's outline ±0.1 a
side (not yet measured), the kit's float on its screws ±0.2 (Ø3.4 holes), the housing's float on the tongue ±0.2.

| Fit | Nominal | Worst case | Still works because |
|---|---|---|---|
| Kit's screws in the back cover's holes (120 × 72 mm apart) | 0.2 radial | 0.01 (shrink 0.09, the kit's holes ±0.1) | Every screw starts |
| Wall to the kit's side | 0.6 a side | 0.0 (shrink 0.1, kit 0.1, float 0.2 and 0.2) | At worst the kit touches a wall, nothing is forced |
| Screen opening to the active area | 1.0 a side | 0.4 (float 0.4, the drawing ±0.2) | The pixels stay uncovered |
| Skin to the screen's border | Foam 1.0 squeezed to 0.6 | 0.4 to 0.8 (the kit's thickness ±0.2) | Foam works from 0.2 to 0.6 squeeze |
| Tongue in groove | 0.2 a side | 0.15 to 0.25 | Both parts shrink alike |
| Battery in its pocket | 0.6 a side | 0.3 | The latch holds it |
| USB-C plug in its opening | 0.05 interference a side | 0 to 0.1 | TPU 95A gives; the tether keeps the door anyway |
| USB-C door in its pocket | 0.1 a side, on 45° sides | 0 to 0.15 | TPU 95A gives |
| Power button cap in its hole | 0.15 a side | 0.1 | Its flange, 0.3 wider than the hole, keeps it in |
| Power button to the Tab5's button | 0: just touching (the Tab5's button 0.6 proud of its edge) | 0.4 either way (float 0.2 and 0.2) | It works on the owner's station. Closed with the kit hard over to the left, it could hold the Tab5's button in: loosen the side screws and shift the housing, or print a flange 0.2 thinner under a cap 0.2 taller |
| The wall's recess round the Tab5's button | 0.3 a side, round the larger of the mesh's opening (8 × 6.75) and M5Stack's render (7.8 × 8.1) | 0.3 or more | The two sources disagree by 1.3 mm in height: the recess clears both |

## How each part prints

The owner's profile (X2D, 0.4 nozzle, 0.2 mm layers, 4 walls, 5 top and bottom, supports off). Each part was sliced
with Bambu Studio on that profile, supports switched on (from the bed, the profile's 30° threshold) to show what would
need them: see Printability, by the slicer, below.

| Part | On the bed | Time, filament | Notes |
|---|---|---|---|
| Front housing, ASA | Its front face | 1 h 38 min, 37 g | The face is the cleanest surface the printer makes; the front edge's and the openings' chamfers are on the bed. The walls rise straight, nothing inside them; the side screws' holes and countersinks are side holes under 7 mm; the tongue is on top. No support |
| Back cover, ASA | Its back | 2 h 2 min, 138 g at 40% infill | The kit screws' Ø6.0 counterbores on the bed, 4.4 deep, with stacked bridge layers; the pockets rise from it; the inserts' Ø4.7 seats are side holes; the groove is on top. The block is a spacer: 15% infill saves about 40 g, not time |
| USB-C door, TPU 95A | Its outer face | 2 min, 0.5 g | Main nozzle, 0.4; the tapered edge narrows upward |
| Power button, TPU 95A | Its flange | 2 min, 0.2 g | |
| Keyboard skin (sealed), TPU 95A | Its inside face | | Each key's pocket is a 9 mm bridge |
| Coating (sealed) | | | A brushed epoxy coat (XTC-3D or like) on the outside, the groove and the foam's land; kept off the fits |

The print files are in `print/`, each turned to its print orientation and standing on z = 0, so the slicer needs no
turning and no shrink setting.

## What it takes

| | Splash-resistant | Sealed adds |
|---|---|---|
| Printed | Front housing, back cover (with drains), USB-C door, power button | A back cover without drains, a keyboard skin |
| Bought | 8 M3 × 16 socket heads (the kit), 6 M3 × 8 countersunk, ISO 10642, and 6 heat-set inserts M3 × 5 × 4 (the housing), closed-cell foam strip 1.0 × 4 mm, about 0.7 m | Silicone O-ring cord Ø1.5, 8 M3 bonded sealing washers, an acoustic membrane, an ePTFE vent, a brush-on coat |
| Antenna, outside | SMA male to bulkhead female adapter, straight, with its O-ring and nut; a dust cap | |
| Antenna, inside | Ceramic active patch with its cable | |

The sealed option is the splash-resistant one plus its column: the same front housing, the same door and button. Built
splash-resistant first, it can be sealed later by printing a new back cover and adding the bought parts.

## Not known yet

Measured on the real kit (not test prints) before modelling, or decided on it:

| Question | What the answer changes |
|---|---|
| How deep the Tab5's back screws and the keyboard's M3 holes go (at least 3 is assumed) | Nothing while they give 3: the kit screws take 3 of thread |
| The keys' height above the keyboard, and the screen border's real width | The skin's thickness over the keys; the screen opening |
| How warm the Tab5 gets charging inside a closed housing | Sealed: whether it needs a heat path or is charged open |
| Whether the GNSS fix is good with an antenna inside | The antenna inside or outside, and the top-edge bay |
| Whether a wind meter on RS-485 will be cabled to it | A sealed cable gland in the back cover |
| Whether an SMA plug's coupling nut (9.2 mm across its corners) clears the Tab5's back on the module's SMA: drawn, it reaches 0.75 mm past the Tab5's back plane | The antenna outside as drawn, or a lower SMA (a right-angle adapter) |
| The SMA adapter's length to its bulkhead flange | Where the flange sits against the wall inside |

## Modelled (2026-12-18)

`build_station_case.py` builds the four parts around the parts' model, and writes them out (`export_parts()`):
`case_front_housing_asa.step`, `case_back_cover_asa.step`, `case_usb_c_door_tpu95a.step` and
`case_power_button_tpu95a.step` at true size, and their print files in `print/`.

- **Parameters for the kit.** The numbers not yet measured on a real kit are named at the top of the builder (KIT):
  the screen's active area, the key field, how deep the Tab5's and the keyboard's screw holes go, where the USB-C
  port, the power button and the SMA are, and the antenna inside or out. The clearances and ASA's shrink are named
  under FIT. A measurement changes a number there and the builder is run again.
- **Screws** at today's numbers: 8 × M3 × 16 socket heads for the kit, 6 × M3 × 8
  countersunk for the housing (through the 2.4 mm wall and the 0.2 gap, through the whole 3.85 mm insert; its tip
  stops 1.0 mm short of the seat's floor).
- **The way in is checked too:** `assembly_check()` walks step 4, the kit on its cover sliding into the housing, and
  lists anything in the way. The case goes in clear.
- **The screws and inserts are the owner's fastener library's, walked in:** the builder links the library's
  M3x8 SHCS, M3x8 FHCS and Voron M3 insert where they seat (or, where the library can't be reached, models them to
  the standards' largest heads). The library's countersunk head has a 0.36 mm straight band above its cone, as ISO
  10642 heads do, so it sits by its cone, its top 0.04 mm under the wall's face. `fastener_check()` moves each in
  along its axis (step 3 for the kit's, step 5 for the housing's) and lists what it touches. Each touches only what it
  threads into, over its last millimetres: the kit's screws the Tab5 or keyboard from 2 mm short of home (their holes
  are drawn 2 deep, the real depth not known), the housing's their inserts from 4 mm short (the insert's bore is
  Ø2.9).
- **The kit's screws** (2026-12-18): the kit's holes give at least 3 mm of thread (assumed: neither drawing gives their
  depth; the Tab5's own screws are M3 × 10), so each screw takes 3. With that, M3 × 16 is the longest standard screw
  whose head stays under the back: it sits in a Ø6.0 counterbore 4.4 deep (Ø5.5 head: a smooth fit), its top 1.4 under the back, on 13 mm of
  the cover's block, and any 2.5 mm hex key reaches it. (Drawn first as M3 × 8 on a 3 mm web, the heads sat 11.4 down
  deep bores; 5 mm of thread put the keyboard's two screws under its top row of keys, and the Tab5's corner screws
  clipped the keyboard's latch arms in the model.) The kit's holes are modelled 2 deep, so the check shows each
  screw's last 1 mm as a touch.
- **Checked in Fusion:** no part of the case touches the kit or another part of the case, but the door's plug in its
  opening (the press fit). The keep-outs it covers are the closed ones (Port A, jack, USB-A, the MMCX ports, the battery's
  way out), the USB-C port and the power button under their door and cap. The
  camera's and the microphones' keep-outs are clear.
- **Every edge looked at** (2026-12-18): every place two faces meet at a corner, sorted by where it is and
  whether it faces out.
  - **Vertical edges** (along the print's Z; `round_vertical()` in the builder): every one is filleted, outside
    corners r0.8, inside r0.3, smaller where the faces beside it are narrow (never more than half the narrower face,
    so the tongue's 0.8 rib keeps its ends). A fillet follows the edges tangent to it, so a hole's mouth is rounded all
    round. Left sharp on purpose: the USB-C opening, both its mouths (the door's plug presses in it the whole way; the
    contact check showed rounding its inside mouth halving that press); the antenna slot's outer mouth is r0.3, not
    more (the bulkhead's O-ring seals on that face); the kit screw bores' stacked bridge layers (one layer each, in the
    bore).
  - **Knife edges found and removed at their cause:** the GNSS, SMA and battery pockets ran only 0.1 past the face or
    pocket they open into, so the ends of their rounded corners were cut off and left edges 26° thin (the corner by the
    antenna). Each now runs on past it by its corner radius, its walls meet the face square, and the corner is filleted.
  - **The other edges** (`soften()`): chamfered where they show or where a part slides past them: the door pocket's rim, the button's hole and the drains' outside edges (0.3), the antenna key's top
    (0.2) and the button cap's face (0.3), the tongue's tip (0.2), the housing wall's inside edge at the seam, the
    block's top and its pockets' mouths, the keyboard plateau and the insert seats' mouths (0.4, lead-ins), the lands
    (0.2). Left sharp: hole exits on inside faces, the USB-C plug's seat, the door knob's lip, the button's flange, the
    skin's inside round the openings (it presses the foam; a chamfer would thin the 1.6 mm skin). The groove's mouth is
    not chamfered: it is 0.2 mm from the seam's V, and a chamfer there leaves a knife edge.
  - **Checked after:** every contact with everything home is as before (each insert's knurl in its seat, the door's
    plug), the kit goes in clear, each screw touches only what it threads into, and the slicer's time, weight and
    support are as before.
- **The `design-for-3dp` checker,** each part in its print orientation: no failure. It notes the camera's Ø7 and the
  microphones' Ø1.5 as holes outside the table: openings, not fits. It warns of the housing's four sharp
  vertical edges, the USB-C opening's, kept for the door's plug, and of the door's tether knob, which steps out 0.3 mm
  from its pin in TPU (it reads the step as a hole in a ceiling); the slicer prints the door without support. The
  back cover and the power button pass.
- **Volumes:** front housing 38 cm³, back cover 239 cm³, door and button under 1 cm³.

## Holding the housing on (2026-12-18)

**The dead end.** The kit and the back cover's block go into the housing through the parting line, and the kit fills
the room in plan. Walking the step that puts the kit into the housing in Fusion (the kit on its cover moved in a few mm at a time) showed the corbels in
the way: from 18 mm short of home the Tab5 and the keyboard hit four of them, from 10 mm the block hits all six. The
insert bosses before them had the same fault. The checks until then only looked at the case closed.

**The rule:** whatever holds the housing to the cover lies outside the kit's outline, in the 2.4 mm wall and the
0.6 mm gap.

Screened against it and left out: M2 screws from the back into the 2.4 mm wall (0.3 mm round a Ø1.8 hole; the skill
asks 1.9); hooks on one wall and screws on the other (tilting in with 0.6 mm to spare leaves under 0.4 mm of hook, and
screws still show); a sleeve sliding on from the top edge (a seam across the face, an end cap); bonding tape (the
battery could not be reached); magnets (weak at Ø2 mm, and the GNSS module carries a magnetometer). Built as
`FASTENING` in the builder and checked the same way (the way in, closed, the checker, the slicer on the owner's
profile):

| | Side screws (built) | Snap beads | Thick walls, screws from the back |
|---|---|---|---|
| Size | 134 × 138 × 31.6 | 134 × 138 × 31.6 | 145.6 × 149.6 × 31.6 |
| The way in | Clear | Clear for the kit; the block springs the walls 0.2 mm past the beads, by design | Clear |
| Closed, checker, slicer | No contact, no failure, no support but the bores' bridge layers | The same | The same, and its own counterbores' bridge layers |
| Print, ASA at 40% | 3 h 37 min, 174 g | 3 h 34 min, 174 g | 4 h 57 min, 239 g |
| How well it holds | 6 × M3 in brass inserts (first drawn cutting 5.4 mm of thread in the block) | About 100 N for all four by hand calculation (the wall a plate held by the skin, E 2 GPa, 0.2 mm spring, 45° ramp); 50 to 200 N with the wall's stiffness and the fit's ±0.1 mm. Only a print would tell | 6 × M3, 4 mm in the wall |
| Opening it | Six screws | Prying at the drains; the beads wear | Six screws |
| Looks | Six flush heads 5.8 mm above the seam, three a side | Nothing shows | Nothing shows; a border 6 mm wider |
| Knock-on | None | None | USB-C at the end of a 9 mm tunnel; the antenna bulkhead's thread cannot pass the wall |

The owner chose the side screws (2026-12-18). The other two stay as `FASTENING = 'snaps'` and `'wall_screws'`.

**How high on the wall.** First drawn 4.0 mm above the seam, the countersink ended 0.2 mm (one layer) above the seam's
chamfer. It prints, but a countersunk head pushes outward on its cone, across the layers, into that edge: it would
chip on the first tightening. At 5.8 mm there is 2.0 mm of face between them, and the pilot keeps 2.2 mm of the block
above it and at least 1.9 mm of solid all round (checked in Fusion against every pocket); the thread in the block is
the same 5.4 mm.

**Heat-set inserts** in place of the cut thread were measured in Fusion at the side screws. The block's side has
room, but its top is close: the pilot's centre is 3.6 mm under it, so a Ø4.7 seat (the Voron M3 × 5 × 4) leaves
1.25 mm above it and a Ø4.0 seat (a short M3 insert) 1.6 mm, both under the 1.9 mm the skill asks. The block's top
is 0.2 mm under the Tab5's back, so melt pushed up by the insert would press on the kit. Lowering the screws trades
that edge for the countersink's edge at the seam: with the Ø4.0 seat both come to 1.9 mm exactly, no margin.

**So the seam moved instead** (the owner's choice, 2026-12-18): 0.8 mm toward the back, to -22.4, the screws still
5.8 mm above it. The case is as thick as before (31.6 mm); the housing is 0.8 mm deeper and the cover's rim 0.8 mm
shallower, the antenna's slot and key 0.8 mm longer. The Voron insert's Ø4.7 seat, 6.0 deep, now keeps 2.05 mm to
the block's top and at least 1.9 mm all round (checked in Fusion); the countersink keeps its 2.0 mm to the seam.
The screws thread into brass, which outlasts any number of battery changes.

## Printability, by the slicer (2026-12-18)

The checker in `design-for-3dp` reads every flat face that points down as a bridge, so it cannot tell a bridge (held
at both ends) from a ledge held at one. The slicer can. Each part's print file was sliced with Bambu Studio 2.9 from
the command line, on the owner's X2D, process and filaments (ASA, TPU 95A), with supports switched on, from the bed
only, at the profile's 30° threshold; then where the G-code lays support was mapped back to the model.

| Part | Before | Now |
|---|---|---|
| Front housing | Support towers 17 mm tall from the bed, through the screen's and keys' openings, under four of the six insert bosses (each a ledge 7 mm out from its wall, held on one side); the other two have only the skin under them, so they would print in the air. Support at the USB-C door pocket's top edge, a 1.2 mm ledge | No support. The bosses became corbels at 45°, then went (they blocked the way in: Holding the housing on); the pocket's sides are at 45° under a 0.4 rim. Short overhang walls remain at the pocket's rim, the button's hole and the side screws' holes, each under 0.5 mm |
| Back cover | Support in the kit's eight screw bores, under their stacked bridge layers | The same, and only there (since the M3 × 16 screws, 4.0 to 4.8 above the bed, in place of about 15): with supports off, as the owner prints, these are the stacked bridge layers the skill describes, which need none |
| USB-C door, power button | None | None |

The support interface was to be HIPS on the second nozzle, as the owner prints. The command-line slicer crashes when
the interface is on a second filament (either way round), so the analysis ran with ASA's own support; nothing now
needs support, so the interface never comes into it.

## The steps, in order

1. **The owner approves this direction** (done 2026-12-18).
2. **Model it in Fusion,** splash-resistant, the kit's unknowns as parameters (done 2026-12-18, above).
3. **Measure the real kit** for the questions above, set the parameters, run the builder again.
4. **Print and fit it on the real kit, in the owner's hands.** Done when it closes with its screws and nothing forced;
   the power button and USB-C work through their door and cap; the keys and screen work with gloves; the antenna has a
   fix; water poured over it as rain drains out and leaves the inside dry where it matters.

## Before this design

**Three Tab5 cases on Printables** (read 2026-12-17). None covers the keyboard or the GNSS module, none keeps out
splashes, and none gives print settings.

| Case | What it is | Borrowed | Avoided |
|---|---|---|---|
| [Back cover with sliding storage](https://www.printables.com/model/1617277-m5stack-tab5-back-cover-with-sliding-storage-compa) | A rigid back box and a sliding lid, 6 × M3 × 16 into the Tab5's six back screws. It closes over the battery; a maker thinned the tight lid by 0.1 mm | The Tab5's own back screws as the mount | Closing over the battery: it cannot be changed with the case on |
| [Back plate with keyboard](https://www.printables.com/model/1847555-back-plate-for-m5stack-tab5-with-keyboard) | A work in progress: a back plate with a perforated grid for modules and a C-shaped spacer; the battery bare, the ports open | A grid on the back for add-on modules, for later | A mesh with no notes or fits, not a source |
| [Open back case](https://www.printables.com/model/1791811-m5stack-tab5-open-back-case) | One TPU 85A shell around the edges and the bezel, 6 × M3 × 8 through the back, open around the battery for any NP-F size. A maker: "it doesn't fit"; the author: take the battery out and bend the shell on | An open back that leaves the battery's slot free | A whole shell bent on with the battery out; here the kit drops into a rigid shell |

**The single shell (modelled 2026-12-18, superseded):** one ASA box the kit dropped into from the front, its rim 1 mm
in front of the screen, and a TPU door over the ports. It worked on screen but left gaps at the front face, and its
door stood out of the side. It is in this folder's history.

**The first concept (2026-12-17, replaced):** an ASA plate under a stretched TPU 95A sleeve. Too hard to print: the
sleeve's two lips face each other, so one always prints as an overhang, and a stiff kit is hard to stretch TPU over.
It is in this folder's history.
