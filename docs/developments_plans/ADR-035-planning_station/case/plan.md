# The station's case: the plan

ADR-035 step 7. Direction approved by the owner (2026-12-18); modelled, splash-resistant, in `build_station_case.py`.
No IP rating is claimed: a printed case is made as tight as it reasonably can be, not to a rating (the owner,
2026-12-18).

![The case, front](case_front.png)
![The left side: the USB-C door and the power button, flush](case_left.png)
![The back](case_back.png)
![How it goes together](case_exploded.png)

The screen in the pictures is the station's stage screen (35.2), cut from its board (`screen_35.2_stage.png`).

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
| Front housing | A skin 1.6 mm thick over the screen's black border and the keyboard's frame, with two openings (the screen, the keys), and the four walls down to the parting line. It takes the drops on its face and edges, and hides every gap the open box left at the front |
| Back cover | The back and the last part of the walls. Its inside follows the kit's back: the battery, the GNSS module and the keyboard sit in pockets in a solid block (printed at 15% infill), not on thin bosses. The kit is screwed to it |

- **The section is uniform all the way round:** a 1.5 mm 45° chamfer on the front edge, straight sides, a 0.6 × 0.6 mm
  reveal at the parting line, a 2 mm 45° chamfer round the back; R8 corners in plan. Nothing stands out of a side: the
  USB-C door and the power button sit flush in pockets.
- **Two colours, with meaning:** natural ASA for the housing; the two things a hand works (the USB-C door and the power
  button) in orange TPU 95A.
- **No screw on the front or the sides.** All screws enter from the back, their heads in counterbores.
- **The parting line is 7.8 mm above the back** (23.8 mm behind the front face), below the GNSS antenna's SMA, so
  every opening in the sides is in the front housing and the SMA bulkhead's nut has a whole wall. The back cover is a
  plate with a block rising from it inside the housing's walls (0.2 mm off them) up to the kit's back. The skin lies
  0.6 mm in front of the kit's face, on foam: 2.2 mm from the kit's face to the housing's.
- **Overall:** 134.0 × 138.0 × 31.6 mm.

### How it goes together

1. Latch the keyboard onto the Tab5, fit the GNSS module and the battery, as without a case.
2. Take out the Tab5's six back screws. Lay the kit face up onto the back cover's block and screw it from the back:
   six M3 socket heads into the Tab5's own holes, two into the keyboard's, each deep in its bore on a 3 mm web.
3. Put the foam strips on the Tab5's screen border and round the keyboard's keys (and, sealed, the O-ring in the back cover's groove).
4. Lower the front housing over the kit. Its tongue drops into the back cover's groove.
5. Six M3 button heads from the back, through the back cover, into heat-set inserts in bosses inside the front
   housing's walls, below the kit.
6. The power button's flange sits in a recess inside the wall, held there by the kit; the USB-C door hangs on a pin
   through the wall, its knob behind it. No glue.

## The openings, one by one

Each opening of the kit, and what each option does with it. Closed means a solid wall: reached with the case opened.

| Opening | Kept in the field? | Splash-resistant (built) | Sealed (explored) |
|---|---|---|---|
| Screen | Yes | Opening 1.0 mm outside the active area each side, a 0.8 mm 45° chamfer and R2 corners; a closed-cell foam strip (1.0 thick) on the black border, so no gap shows and no dust gets under | The same, the foam squeezed 40% as the seal |
| Keys | Yes | One opening round the key field, R2 corners, the foam strip round it; the keys stand 1.2 mm proud of the keyboard, the housing's face 2.2: the keys sit 1.0 below it, guarded (the skin thinned there if gloves need it) | A TPU 95A skin over the keys, 0.6 mm, a pocket over each key; its flange held between the housing and the keyboard's frame |
| Keyboard's speaker slot | Its sound | A grille of five slots in the skin above it | The grille, with an adhesive acoustic membrane (ePTFE, IP67) behind it |
| USB-C | Yes, to charge | Flush TPU door: a rounded plug in a rounded opening, its face flush in a 1.2 mm pocket, a nail notch at its edge; a pin at its other end through the wall, a knob behind it, so open it hangs beside the port and is never lost | The same door, its plug 0.3 mm larger than the opening all round: TPU takes the interference |
| Power button | Yes | A TPU cap flush in the wall, a plunger 0.3 mm off the Tab5's button; its flange held inside | The same, its flange squeezed as a gasket |
| Port A, jack, USB-A | No | Closed | Closed |
| Microphones, camera | No | Closed (the skin over them) | Closed |
| MMCX ports | No | Closed | Closed |
| GNSS antenna | Inside or out | Either way below | The same, the SMA bulkhead with its O-ring |
| microSD, tripod nut, battery | No | Inside | Inside |
| Parting line | | Tongue in groove, 0.2 mm a side: a labyrinth, and the drains below | A silicone O-ring cord, Ø1.5, in the groove, 25% squeezed |
| Screw holes | | Counterbores, open | The kit's eight screws with bonded sealing washers; the housing's six screws outside the O-ring, into blind inserts |
| Breathing | | The drains | An adhesive ePTFE vent on the back: a sealed box must breathe, or it pumps water in as it warms and cools |

**Water that gets in drains out** (splash-resistant): it enters at the keys and the grille, runs down the gaps
inside to the parting line. Four drain slots, 1 × 8 mm, sit in the reveal at the parting line, two at the bottom
edge's corners (held in the hands, the lowest point) and one each at the top corners (lying on its back), and the back
cover's inside floor slopes to them. In the reveal they do not show. Outside, the screen's recess is 1.6 mm deep with
chamfered edges, so rain runs off it when the station is tilted.

**The GNSS antenna, two ways:**
- **Outside:** an SMA bulkhead (female, O-ring, a D-hole) in the top wall, a short pigtail inside to the module's SMA;
  a cap on it when no antenna is screwed on. The better fix.
- **Inside:** a ceramic active patch inside the case, no opening. Behind the Tab5 it looks through the back only, so
  its sky is behind the station; a sky above the screen needs a bay along the top edge, about 20 mm taller. Which one
  is good enough is decided by the fix on the real kit (Not known yet).

## Fit by design

No test prints. The fit holds for the printer's and the parts' whole spread, by these rules:
- **One datum.** The kit is located by its eight screws into the back cover, its back on the back cover's flat lands.
  Nowhere else does rigid meet rigid on the kit: the sides have clearance, the front meets foam.
- **Printed parts mate only with printed parts,** at the tongue and groove. Both are ASA from the same printer, so
  they shrink alike and their fit holds whatever ASA's shrink is.
- **Bought parts meet clearance or something soft.** ASA shrinks 0.4 to 0.7% on cooling and the profile does not
  compensate: 0.9 mm across the 129 mm inside. So the walls stand 0.6 mm off the kit a side, which stays open at full
  shrink and the kit's own +0.1; the
  screen's opening is 1.0 mm outside the active area a side, which stays clear of the pixels at full shrink and the
  screws' play (±0.2) together.
- **Soft parts take up what is left:** the foam on the screen border (1.0 thick, squeezed 0.4, works from 0.2 to 0.6),
  the TPU door's plug, the button's flange.
- **The battery** (70.4 × 38.4 × 20.5, ±0.2 by its drawing) sits in a pocket 0.6 mm larger a side; the Tab5's latch
  holds it, the pocket only stops it moving.
- **Z on the 0.2 mm layer grid** and holes from the `design-for-3dp` hole table (M3 clearance 3.4, insert 4.7, head 6.0).

| Fit | Nominal | Worst case | Still works because |
|---|---|---|---|
| Wall to the kit's side | 0.6 a side | 0.1 (shrink 0.45, kit +0.05 a side) | Never touches; the screws locate the kit |
| Screen opening to the active area | 1.0 a side | 0.4 (shrink 0.4, screw play 0.2) | The pixels stay uncovered |
| Skin to the screen's border | Foam 1.0 squeezed to 0.6 | 0.4 to 0.8 | Foam works from 0.2 to 0.6 squeeze |
| Tongue in groove | 0.2 a side | 0.15 to 0.25 | Both parts shrink alike |
| Battery in its pocket | 0.6 a side | 0.4 | The latch holds it |
| USB-C plug in its opening | 0 (splash) / 0.3 interference (sealed) | ±0.15 | TPU 95A gives |

## How each part prints

All on the X2D, no supports, 4 walls, 15% gyroid inside.

| Part | On the bed | Notes |
|---|---|---|
| Front housing, ASA | Its front face, on the smooth plate | The face is the cleanest surface a printer makes. The front edge's chamfer and the openings' chamfers are on the bed (45°, as the skill asks; no fillet on the bed). The walls rise straight; the tongue and the inserts' bosses are on top. The USB-C and button openings in the side wall have 45° roofs. Warping: R8 corners and a brim |
| Back cover, ASA | Its back | Counterbores on the bed with stacked bridge layers; the pockets rise from it; the groove is on top, a top surface, so it comes out clean |
| USB-C door, power button, TPU 95A | Flat | Main nozzle, 0.4 |
| Keyboard skin (sealed), TPU 95A | Its inside face | Each key's pocket is a 9 mm bridge |
| Coating (sealed) | | A brushed epoxy coat (XTC-3D or like) on the outside, the groove and the foam's land; kept off the fits |

## What it takes

| | Splash-resistant | Sealed adds |
|---|---|---|
| Printed | Front housing, back cover (with drains), USB-C door, power button | A back cover without drains, a keyboard skin |
| Bought | 6 M3 heat-set inserts (5 × 4), 6 M3 × 8 socket heads, 8 M3 button heads (length from the kit), closed-cell foam strip 1.0 × 4 mm | Silicone O-ring cord Ø1.5, 8 M3 bonded sealing washers, an acoustic membrane, an ePTFE vent, a brush-on coat |
| Antenna, outside | SMA bulkhead with O-ring, pigtail, dust cap | |
| Antenna, inside | Ceramic active patch with its cable | |

The sealed option is the splash-resistant one plus its column: the same front housing, the same door and button. Built
splash-resistant first, it can be sealed later by printing a new back cover and adding the bought parts.

## Not known yet

Measured on the real kit (not test prints) before modelling, or decided on it:

| Question | What the answer changes |
|---|---|
| How deep the Tab5's back screws and the keyboard's M3 holes go | The eight kit screws' lengths |
| The keys' height above the keyboard, and the screen border's real width | The skin's thickness over the keys; the screen opening |
| How warm the Tab5 gets charging inside a closed housing | Sealed: whether it needs a heat path or is charged open |
| Whether the GNSS fix is good with an antenna inside | The antenna inside or outside, and the top-edge bay |
| Whether a wind meter on RS-485 will be cabled to it | A sealed cable gland in the back cover |

## Modelled (2026-12-18)

`build_station_case.py` builds the four parts around the parts' model; `case_front_housing_asa.step`,
`case_back_cover_asa.step`, `case_usb_c_door_tpu95a.step` and `case_power_button_tpu95a.step` are the parts alone.

- **Parameters for the kit.** The numbers not yet measured on a real kit are named at the top of the builder (KIT):
  the screen's active area, the key field, how deep the Tab5's and the keyboard's screw holes go, where the USB-C
  port, the power button and the SMA are, and the antenna inside or out. The clearances are named under FIT. A
  measurement changes a number there and the builder is run again.
- **Screws** at today's numbers: 8 × M3 × 8 socket heads for the kit (3 mm web plus 5 mm into the kit), 6 × M3 × 10
  button heads for the housing (6 mm through the back cover, 4 mm into the insert).
- **Checked in Fusion:** no part of the case touches the kit or another part of the case. The keep-outs it covers
  are the closed ones (Port A, jack, USB-A, the MMCX ports, camera, microphones, the battery's way out), the USB-C
  port and the power button under their door and cap, the antenna's plug under its bulkhead hole, the speaker slot
  under its grille.
- **The `design-for-3dp` checker,** each part in its print orientation: no failure. What it warns of: small sharp
  vertical edges at the drains and the door's pocket, the door's tether knob (it steps out 0.3 mm a layer, in TPU),
  and six bed edges of the back cover still without their 0.4 chamfer.
- **Volumes:** front housing 38 cm³, back cover 238 cm³ (printed at 15% infill), door and button under 1 cm³.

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
