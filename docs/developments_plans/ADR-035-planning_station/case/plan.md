# The station's case: the plan

ADR-035 step 7. Proposed, not yet approved by the owner (2026-12-17).

The case makes the planning station one piece for the hands and a bag: the M5Stack Tab5, its NP-F550 battery, the
Tab5 keyboard and the M5Stack GNSS module. It must look good, print on the owner's Bambu Lab X2D, and keep out
splashes; waterproof is not required (the owner, 2026-12-17).

## What it must do

- **Held in both hands** at about 40 cm, thumbs on the keys, or laid on a bag. A tripod is a later mode.
- **Take a drop on a range:** the keyboard and the GNSS module stay on, the corners take the hit.
- **Tie the keyboard to the Tab5.** Today only its two latch arms and the ten pins of its header hold it.
- **Stay open to use:** the screen to its edges, every key with gloves, the battery changed with the case on (it
  slides out through the top edge), the left edge's ports and power button, the GNSS antenna's cable, the camera, the
  microphones and the speaker.
- **Keep out splashes:** the ports are covered when not in use, and no pocket holds standing water.

## Why the first concept is replaced

The first concept (`build_station_case.py`, README's "The case: a concept") is a flat ASA plate under a one-piece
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

## The design: a rigid shell with TPU corners

| Part | Material | How many | What it does |
|---|---|---|---|
| Rear shell | ASA | 1 | The back and all four walls in one piece. Holds the Tab5 and keyboard, which drop in from the front. Pockets for the GNSS module and the battery; the battery's channel open to the top edge |
| Corner bumpers | TPU 95A | 4 | Slide onto the shell's corners, where drops land. 1.5 mm proud of the screen, so the station can lie face down |
| Port door | TPU 95A | 1 | A plug strip over the left edge's four ports, tethered to the shell |
| Screws | M3 button head (ISO 7380) | 7 | Five into the Tab5's own back screw holes, two into the keyboard's M3 holes |

- **A shell, not a plate:** a back with four walls is a closed box, far stiffer than a plate with a large window. It
  holds the keyboard's joint, and every wall prints straight up from the bed.
- **The look:** a graphite shell with coloured TPU corners, chamfered edges, and the parting line between shell and
  bumper drawn as a feature. Two tones are the rugged-device look, and they hide the small steps printing leaves.
- **Kept from the first concept:** the screws, the battery's open channel, the windows for the GNSS module, the
  release button and the antenna's way out. The Tab5's sixth back screw (77, 76) stays unused: no part can reach it
  between the antenna's way out and the battery's.

## What covers what

Positions in the parts model's frame (mm; x along the long edge, y up from the keyboard's bottom edge).

| Opening or part | Where | The case there |
|---|---|---|
| Screen | Front | Open to the edges of its active area; the corner bumpers stand 1.5 mm proud of it |
| Keys | Keyboard front | Open; nothing within 1.5 mm of the outer keys |
| Camera, 2 microphones | Front, right and top | Open |
| Port A, jack, USB-C, USB-A | Left edge, y 9 to 62 | Shell opening, closed by the TPU port door |
| Power button | Left edge, y 64 to 72 | Shell opening or a pressed TPU nub (decided at the test print) |
| Battery | Back, right half | Pocket in the shell, open to the top edge; the battery slides out with the case on |
| Battery release button | Back, beside the battery | Open through the shell's back |
| GNSS module | Back, left half | Pocket in the shell, 4.6 mm proud of it |
| GNSS antenna cable | Top edge, x 61 | Slot in the shell's top wall, open to the back |
| Two MMCX antenna ports | Top edge, x 16 and 65 | Holes in the shell's top wall |
| Slot on the right edge | Right edge, y 40 to 60 | Open, its purpose not known |
| Keyboard's speaker slots | Keyboard top edge | Open through the shell's back |
| microSD, tripod nut | Tab5 bottom edge | Behind the keyboard; not reachable with or without a case |
| Corners | All four | TPU bumpers; the top right one kept short, clear of the battery's way out |

## How it goes together

1. Latch the keyboard onto the Tab5's bottom edge, as without a case.
2. Take out the Tab5's five back screws the shell uses: (4, 4), (4, 76), (77, 4), (124, 4), (124, 76).
3. Drop the Tab5 and keyboard into the shell from the front.
4. Screw them in from the back: five longer M3 button heads into the Tab5, two into the keyboard.
5. Fit the GNSS module through its pocket onto the Tab5's M5-Bus, with its own M3 screws, and connect the antenna's
   cable through its slot.
6. Press the four TPU corner bumpers onto the shell's corners, and the port door into the left edge.
7. Slide the battery down its channel from the top edge until it clicks.

No glue; every step is undone in reverse.

## How each part prints

Every part prints without supports on the X2D.

| Part | On the bed | Nozzle | Main risk | How it is handled |
|---|---|---|---|---|
| Rear shell, ASA | Its back; walls rise straight up | 0.4 | Warping: about 134 × 138 mm with no heated chamber | Outside corners R5 or more, 0.3 mm bottom chamfer, even 2.4 mm walls; a test print of one corner first |
| Corner bumpers, TPU 95A | Open face up | 0.4, main hotend | A loose or tight fit on the shell | Start at 0.2 mm a side; a test bumper on a test corner first |
| Port door, TPU 95A | Flat | 0.4, main hotend | Tether tears; plug falls out | Tether 0.8 mm; plug fit from the test piece |

The `design-for-3dp` skill's rules apply: the 0.2 mm layer grid, its hole table, fillets on vertical edges, stacked
bridge layers over the screw counterbores. Its numbers are for ABS; ASA's and TPU 95A's come from the test pieces and
are written into the skill.

## The steps, in order

Each step ends in a check on something real.

1. **Read the three Printables Tab5 cases,** as reference only (done 2026-12-17, below).
2. **The owner approves this design,** or picks another option.
3. **Model the shell and corners in Fusion** around the parts model, in the same design. Done when Fusion finds no
   part touching the kit, only the meant keep-outs covered, and the skill's checker passes each part.
4. **Print the test pieces:** one shell corner in ASA with its bumper in TPU 95A, and a port-door strip. Done when the
   bumper holds and comes off by hand, the door plugs and stays, and the corner did not lift.
5. **Print the whole case** with the fits the test pieces gave.
6. **Fit it to the real kit, in the owner's hands.** Done when:
   - the battery changes with the case on;
   - every port and the power button are used;
   - the keys and the screen's edges work with gloves;
   - the antenna is connected;
   - the keyboard's joint is firm in the hand;
   - water poured over it as rain falls leaves the ports dry under their door.

## Not known yet

Measured on the real kit before the case is printed for keeps.

| Question | What the answer changes |
|---|---|
| Is the window under the GNSS module the RS-485 port (Ext.Port2)? | If it is, the module and a wind meter cannot both be fitted where they are; the module's pocket moves |
| How far does the battery slide before it lifts off its rails? | The length of the battery's channel and of the top-right bumper |
| How deep do the Tab5's back screws and the keyboard's M3 holes go? | The seven screws' lengths |
| Should the station lie flat on its back? | Feet on the shell: today it would rest on the battery (14.5 mm proud) and the GNSS module (7.6 mm) |
