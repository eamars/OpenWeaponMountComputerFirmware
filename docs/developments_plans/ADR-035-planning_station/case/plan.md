# The station's case: the plan

ADR-035 step 7. Proposed, not yet approved by the owner (2026-12-17). Modelled in Fusion: `build_station_case.py`.

The case makes the planning station one piece for the hands and a bag: the M5Stack Tab5, its NP-F550 battery, the
Tab5 keyboard and the M5Stack GNSS module. It must look good, print on the owner's Bambu Lab X2D, and keep out
splashes; waterproof is not required (the owner, 2026-12-17).

![The case, front](case_front.png)
![The case, back](case_back.png)
![How it goes together](case_exploded.png)

## What it must do

- **Held in both hands** at about 40 cm, thumbs on the keys, or laid on a bag or a table. A tripod is a later mode.
- **Take a drop on a range:** the keyboard and the GNSS module stay on, the corners take the hit.
- **Tie the keyboard to the Tab5.** Today only its two latch arms and the ten pins of its header hold it.
- **Stay open to use:** the screen to its edges, every key with gloves, the left edge's ports and power button, the
  GNSS antenna's cable, the camera, the microphones and the speaker.
- **Keep out splashes:** the ports are covered when not in use, and no pocket holds standing water.

**The battery stays in.** The owner does not need it removable if the Tab5 charges it (2026-12-17). It does: the
Tab5 charges the NP-F550 through its USB-C port (an IP2326 charger), but only while it is switched on. M5Stack's
page says a pack run below 6 V must come out and go back in before it charges again; for that, and for a new pack,
the case comes off with its eight screws. So the shell closes over the battery and the GNSS module, and the back is
flat.

## Why the first concept is replaced

The first concept (in this folder's history before the shell) is a flat ASA plate under a one-piece
TPU 95A sleeve. It works on screen but not on the printer:
- the sleeve's two lips face each other, so one always prints as a 5 mm overhang;
- a 2.5 mm TPU ring is hard to stretch over a rigid 128 × 132 kit;
- the plate stops short at the battery and the GNSS module, so it adds little stiffness.

Rugged and printed cases are built the other way: a rigid part inside, TPU on the corners and edges, in separate
prints. The research behind this (printing rules, how others build cases, the look) is on a design canvas, outside the repository.

**Three Tab5 cases on Printables** (read 2026-12-17). None covers the keyboard or the GNSS module, none keeps out
splashes, and none gives print settings.

| Case | What it is | Borrowed | Avoided |
|---|---|---|---|
| [Back cover with sliding storage](https://www.printables.com/model/1617277-m5stack-tab5-back-cover-with-sliding-storage-compa) | A rigid back box and a sliding lid, 6 × M3 × 16 into the Tab5's six back screws. It closes over the battery; a maker thinned the tight lid by 0.1 mm | The Tab5's own back screws as the mount | Closing over the battery: it cannot be changed with the case on |
| [Back plate with keyboard](https://www.printables.com/model/1847555-back-plate-for-m5stack-tab5-with-keyboard) | A work in progress: a back plate with a perforated grid for modules and a C-shaped spacer; the battery bare, the ports open | A grid on the back for add-on modules, for later | A mesh with no notes or fits, not a source |
| [Open back case](https://www.printables.com/model/1791811-m5stack-tab5-open-back-case) | One TPU 85A shell around the edges and the bezel, 6 × M3 × 8 through the back, open around the battery for any NP-F size. A maker: "it doesn't fit"; the author: take the battery out and bend the shell on | An open back that leaves the battery's slot free | A whole shell bent on with the battery out; here the bumpers go on last |

## The design: a closed shell with TPU corners

| Part | Material | How many | Size | What it does |
|---|---|---|---|---|
| Rear shell | ASA | 1 | 132.8 × 136.8 × 29.4 mm, 79 cm³ | The back and all four walls in one piece, 2.4 mm thick. The whole kit drops in from the front: the Tab5, the keyboard, the battery and the GNSS module all inside, 0.3 mm round, the floor 0.5 mm behind the battery |
| Corner bumpers | TPU 95A | 4 | 20 mm along each edge, 2.0 thick, 2.5 cm³ each | Pushed onto the shell's corners, where drops land; a lip 3 mm over the kit's front corner, 1.6 mm proud of the screen, so the station can lie face down. A bead inside catches in a groove round the shell |
| Port door | TPU 95A | 1 | 56 × 15 mm, 2.5 cm³ | A plug strip over the left edge's four ports, with a pull tab |
| Screws | M3 button head (ISO 7380) | 8 | | All six of the Tab5's own back screw holes and the keyboard's two M3 holes, through bosses from the shell's floor |

- **A closed box:** with the back, four walls and eight screws, the shell is far stiffer than a plate with windows, and
  it holds the keyboard's joint.
- **The look:** a graphite shell with orange TPU corners. The back's edge is a 2 mm 45° chamfer; the groove round the
  shell is the line between back and rim, drawn on purpose. Two tones are the rugged-device look, and they hide the
  small steps that printing leaves.
- **Overall:** 136.8 × 140.8 × 31.0 mm with the bumpers, against the bare kit's 128 × 132 × 26.5.

## What covers what

Positions in the parts model's frame (mm; x along the long edge, y up from the keyboard's bottom edge).

| Opening or part | Where | The case there |
|---|---|---|
| Screen | Front | Open; the bumpers' lips cover 3 mm of the bezel at each corner, outside the screen |
| Keys | Keyboard front | Open |
| Camera, 2 microphones | Front, right and top | Open |
| Port A, jack, USB-C, USB-A | Left edge, y 9 to 62 | One notch in the shell, open to the front so it prints without a bridge, closed by the TPU port door |
| Power button | Left edge, y 64 to 72 | Open, in the same notch and through the top-left bumper |
| Battery | Back, right half | Inside, behind the shell's floor and top wall |
| Battery release button | Back, beside the battery | Inside; reached with the case off |
| GNSS module | Back, left half | Inside |
| GNSS antenna's SMA and the second MMCX port | Top edge, x 56 to 68 | One opening in the top wall, its roof at 45° |
| First MMCX port | Top edge, x 16 | A 7 mm hole in the top wall and the top-left bumper |
| Slot on the right edge | Right edge, y 40 to 60 | Covered (its purpose is not known) |
| Keyboard's speaker slots | Keyboard front | Open |
| microSD, tripod nut | Tab5 bottom edge | Behind the keyboard; not reachable with or without a case |
| Corners | All four | TPU bumpers |

## How it goes together

1. Latch the keyboard onto the Tab5's bottom edge, and fit the GNSS module and the battery, as without a case.
2. Take out the Tab5's six back screws.
3. Drop the kit into the shell from the front.
4. Screw it in from the back: six longer M3 button heads into the Tab5, two into the keyboard.
5. Connect the antenna to the SMA through the top wall.
6. Press the four TPU corner bumpers onto the shell's corners until their beads click into the groove, and the port
   door into the left edge.

No glue; every step is undone in reverse.

## How each part prints

Every part prints without supports on the X2D. The `design-for-3dp` skill's checker passes each one with no failure.

| Part | On the bed | Nozzle | Main risk | How it is handled |
|---|---|---|---|---|
| Rear shell, ASA | Its back; walls rise straight up | 0.4 | Warping: 133 × 137 mm with no heated chamber | R6 outside corners, the 2 mm chamfer round the back, even 2.4 mm walls; a test print of one corner first |
| Corner bumpers, TPU 95A | Their front lip | 0.4, main hotend | A loose or tight fit on the shell | The bead 0.4 into a 0.6 groove, steps of one layer; a test bumper on a test corner first |
| Port door, TPU 95A | Its flange | 0.4, main hotend | The plug falls out | Plug 0.15 mm a side; set from the test piece |

The screws' counterbores are on the bed side, with stacked bridge layers. Every level is on the 0.2 mm layer grid.
The skill's numbers are for ABS; ASA's and TPU 95A's come from the test pieces and are written into the skill.

## The steps, in order

Each step ends in a check on something real.

1. **Read the three Printables Tab5 cases,** as reference only (done 2026-12-17, above). The owner also passed the
   sliding-storage cover's STEP files and the open-back case's OpenSCAD source; they confirm the battery's release
   button and speaker as the parts model has them.
2. **Model the shell, corners and door in Fusion** around the parts model (done 2026-12-17): Fusion finds no part
   touching the kit, only the meant keep-outs covered (the ports under the door, the battery's way out under the top
   wall), and the checker fails nothing.
3. **The owner approves this design,** or asks for changes.
4. **Print the test pieces:** one shell corner in ASA with its bumper in TPU 95A, and a port-door strip. Done when the
   bumper holds and comes off by hand, the door plugs and stays, and the corner did not lift.
5. **Print the whole case** with the fits the test pieces gave.
6. **Fit it to the real kit, in the owner's hands.** Done when:
   - the kit drops in and the eight screws pull it home;
   - every port and the power button are used;
   - the keys and the screen's edges work with gloves;
   - the antenna is connected;
   - the keyboard's joint is firm in the hand;
   - it charges and runs a session in the case without getting hot;
   - water poured over it as rain falls leaves the ports dry under their door.

## Not known yet

Measured on the real kit before the case is printed for keeps.

| Question | What the answer changes |
|---|---|
| Is the window under the GNSS module the RS-485 port (Ext.Port2)? | If a wind meter is to be wired there, the shell needs an opening for its cable |
| How deep do the Tab5's back screws and the keyboard's M3 holes go? | The eight screws' lengths (about M3 × 20 into the Tab5, through 15 mm of boss) |
| How warm does the Tab5 get charging inside a closed shell? | Vents in the back, if it does |
| Does the GNSS fix hold with the module inside ASA and the antenna outside? | Nothing, if the antenna is external as planned |
