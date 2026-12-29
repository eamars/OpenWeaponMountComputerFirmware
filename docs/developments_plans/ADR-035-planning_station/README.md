# ADR-035: the planning station, a second device for the match

Status: **Open**. Approved by the owner on 2026-12-19, as formal development: boards 35.0 to 35.11 are the spec the
station is built to; the proposals 35.12 to 35.17 are left out until the owner decides on each. On 2026-12-20 the
owner approved the girls' parts of them: the Skin row of 35.12, her picture on the empty Match page of 35.13, and her
face beside the one-line words. Later that day the owner had the screens redrawn in one frame (board 35.18) and
approved the redraw for the firmware: 35.0's first page and tree, 35.1 to 35.11 and 35.18 are the spec in that frame
(step 4d); the proposals stay proposals. In that frame her face and her picture on the empty Match page give way
to her picture as the rail.

## What we want

A station beside the shooter, not on the rifle, plans the match: the rifles, the weather and the wind from sensors on
it or near it, and each stage's targets. It works out the holds for each stage and gives them to the rifle's unit,
stage by stage. The unit on the rifle stays what it is: the level, the timer and the dope card, read at a glance.

The station is an M5Stack Tab5. Its larger screen is for planning; it is never mounted on the rifle.

This ADR settles four things before any code: where the station's code goes, which of the Tab5's two chips does what,
the station's screens, drawn on boards and approved, and how the unit, the station and the shot timer talk to each
other. It then builds the smallest station that works end to end: one stage planned on the station arrives on the
unit's dope card, with the stage's time. It also plans the case that holds the station's full kit
together (the Tab5, its battery, the keyboard and the GNSS module), designed and printed once that plan is approved.

## Owner's direction

- 2026-12-09 (ADR-027): the resolver "later runs on a dedicated device, a hub that takes in the Kestrel, a wind meter or
  a phone app and streams to other units as a Kestrel does. A Kestrel set up as a weather station that streams its
  weather is one more source."
- 2026-12-17: the Tab5 runs "the match planning, and target identification modes". "Ultimately I want the Tab 5 to only
  run the planning, as it has larger screen and will not be mounted to the rifle. It will be served as the station to
  gather barometric, wind data from external sensors, and report the DOPE, information, stage by stage to the rifle
  mounted OWMC."
- 2026-12-17: "focus on planning": the project's layout for two targets, the split between the P4 and the C6 ("can some
  of the service handled by C6, for example, OTA, Kestrel service etc?"), and the UI mockup, drawn now without the device.
- 2026-12-17, on the first boards: "Yes we can utilize the Kestrel protocol. In that mode I'd assume OWMC is a hud of the
  station." "For the station, I want smarter interface, and utilize the larger screen. I think the current phone based
  ballistic calculator, including AB quantum, and other apps are not utilized for match, and not friendly in terms of
  the touch UI. I think you can do better than that." Two real matchbooks given as the reference. "Eventually I will ask
  the AI agent to consume the matchbook, and push the serialized data to the station."
- 2026-12-17: "the Tab 5 supports the SD card. So space isn't a constraint anymore but how to utilize the storage system
  is something you need to consider in the design."
- 2026-12-17: the Tab5 with its NP-F550, the GNSS module and the keyboard modelled in Fusion "to help with designing the
  case", "perhaps in one file". Then: "later I will ask you to design a case to hold those modules together, perhaps to
  be printed in TPU", with the 3D-printing skill copied into this repository for it; and this ADR to "include the plan
  to design the case for the full kit".
- 2026-12-17, on the case's material: "TPU 85a is one of the option, but i also accept the rigid material like ABS.
  Waterproof is ideal but not strictly mandatory. Additional means like TPU cover or rubber o ring are also options."
  After the research below, step 7's frame and sleeve to be written in "as option".
- 2026-12-17, on that first concept: "the current design might be too hard to print"; others' cases for reference
  only, "A lot of them are poorly modelled"; "the splash resistance is good enough"; "make it look good". Then: "If the
  Tab 5 can charge the battery itself then I don't need a removable battery."
- 2026-12-18: no dark colour for any part, never black: "VERY HARD TO READ"; natural ABS for the base printed part.
  On corner protection: "Considering the enclosure are disposable, protection against the case is unnecessary."
  Then: slick, uniform, modern and minimal; nothing standing out of the sides; mind the gaps at the front; the inside
  closely fitted at a low infill; more than one piece if it covers more of the front; only the power button and
  USB-C kept in the field, water drained; two options, sealed (ideal, "less likely to take that path") and
  splash-resistant; "consider tolerance and fitment by design, not by test print". Approved, with the kit's
  unmeasured numbers as parameters: "we cannot make the design IP67 rated so let's do our best".
- 2026-12-19, on how the devices talk: a protocol between the unit, the station and the shot timer, "to allow them to
  talk in the same protocol, in a sort of mesh way, to work together, with minimum dependency"; "The OWMC is not
  released so you can make breaking changes." The use intended: "1. Match info, or dope is calculated and stored in
  the station. 2. Station is receiving the weather, wind information from the environment sensors etc. 3. Dope and
  timer sent to the OWMC on rifle. 4. Timer is sent to shottimer." "In the absence of the station, the shot timer can
  communicate with OWMC on the rifle for synchronization". "Companion mode is the one I want to support." Others'
  devices are not supported for now, "but those should belong to one of the device category we are designing today,
  rifle, station, or timer". "Firmware upgrades are not in the scope. I don't expect to use wifi in the field from
  power perspective."
- 2026-12-19, on the link as designed: "The station CAN imitates a Kestrel to fetch data from Kestrel LiNK, but I
  don't have strong opinion of using Kestrel protocol for our eco system communication." "If the rifle is dark then I
  don't expect the BLE to work. But that may subject to discussion. This is OWMC firmware change, not the protocol."
  The rest of the design taken as proposed, the boards brought in line with it.
- 2026-12-19, on the girls' skins (ADR-028) for the station and the timer: real skins, each device's own setting
  ("Real skins, own setting"); where her picture goes, "I want you to be smart and creative on this. You can use the
  qwen image to generate more girls if needed. Xiaoman HID is also a project of storing those assets."; and the
  editions drawn for every board, "Everything, proposals too".
- 2026-12-19, on the AI agent: an interface for an agent to "1. Decode the match book. 2. Upload match book to the
  station. 3. Manage and run the book keeping of the match book", designed on paper now, "I don't have the Tab 5
  hardware yet", with "all use cases that an AI agent will need to interface with the station" mapped first.
- 2026-12-19, on that design: "the station is primarily for preparation purposes", so no scores or results; "make
  sure all shooting discipline are captured, not just PRS"; "I don't want the agent to hard code discipline of the
  match": the match decoded "as the target placement, target type etc", the station providing "storage, interface and
  widgets", the agent "serialized data", rendered by the station from the file ("like the draw.io", an analogy, not an
  instruction). And: a renderer written now to verify the interface, to "become the foundation of the part of the
  station firmware".
- 2026-12-20, on the girls' version of the station: "build the skins for girls' version"; asked which parts, as the
  approved boards already had her colours and trim, the girls' parts of the proposals, approved as recommended: the
  Skin row (35.12), her picture filling Load a match on the empty Match page (35.13), her face beside the one-line
  words. The rest of 35.12 and 35.13 stays a proposal.
- 2026-12-20, on the repository's structure: "take a serious look at the project structure, in particular, how to
  manage different hardware platform and software stack", for the unit, the station and the shot timer; the change
  "founded into the ADR-035", with a place reserved for ADR-036. Asked whether the unit moves out of the
  repository's root into a folder of its own, as the other devices have: "Move it".
- 2026-12-20, on the screens' layout: "the lack of consistent layout. The layout confuses between information, buttons,
  input and page hierarchy"; then, from the drawing board, one frame of two parts: the rail, which "replaces the hard
  coded four actions" and "is dynamically built based on the content", and the content; the status lines numbered from
  the rail's foot; what can't be undone "a popup dialog, with confirm in red, equal size, and make the background
  blurry"; no page of its own for typing: "When the keyboard is detected and functional, then the typing should be in
  place. When the keyboard is missing, then there should be a float keyboard widget, or num pad"; a drop-down that
  opens upwards from the bottom right corner; long text capped, a scrolling list made generic. Words left out of the
  old boards are left out "intentionally to not make the UI wordy". On the rail's background, after a white band and a
  frosted strip were rejected, read against Apple's and Android Auto's guides: one picture under the whole screen and
  the rail as glass on it. In the girls' skins, the rail is her own picture.
- 2026-12-20, on building it: "build the LVGL part of the firmware based on the new design, including girls' skin";
  asked how far, the approved set only (the frame, the first page, 35.1 to 35.11, the girls' parts); the first page
  shows only the places that open a built page.
- 2026-12-21, on the station's rifles: "the station should use the same way the OWMC is built, take rifle data from
  either Kestrel LiNK, or Kestrel. I don't have plan to build the rifle on the station, as least for now. This way,
  the station calculates the dope based on the cleanroom resolver, send dope to rifle." So the Kestrel's record is the
  rifle, as on the unit, and the resolver takes it as it is; nothing typed on the station changes a rifle. Asked
  whether Kestrel LiNK is in this ADR: "LiNK after Kestrel". And: "You should reuse the code if possible. Please avoid
  making your own copy of code." Then: "the rifle build kept maximum number of 6 rifles. For you, I don't want you to
  set a limit", "the station and the rifle build shall share the same code base", and "For the rifle storage, you
  should start utilize the SD card, similar to the stage plans etc." Asked that the build support "the custom curve
  other than G1 and G7, per clean room resolver".
- 2026-12-21, before the Tab5 came: "This is not only the UI we designed, but also the house keeping settings similar
  to what OWMC offers there too, including screen, audio, beeper, camera (?), house keeping supply, IMU, battery
  management etc." And the M5Stack GNSS module (a GNSS receiver, a BMI270, a BMM150 compass and a BMP280 barometer on
  the M5-Bus): "the support should be considered during design stage. I need this add on for the IMU, but later ADR
  will include the actual GNSS integration."
- 2026-12-21, on the station's update: "Prepare the OTA as well. This includes the C6 chip." Asked how the station is
  given its Wi-Fi network: as the unit, through the phone's provisioning app, now; a list of networks typed on the
  station later, with Settings' board.
- 2026-12-23, on the shot timer: "I'm happy to close, and handle the rest in the ADR-035." ADR-036 is closed with the
  timer built and proven at the desk; its checks at a range and in the owner's hands are this ADR's.
- 2026-12-23, on the wind and the directions: "I will add the m5 stack GNSS module later, so the wind bearing and
  directional measurement can be performed using the IMU and magnetometer later. The design should support both
  manual, and automatic measurement."

## What we know

**The Tab5** (M5Stack's page, read 2026-12-17):
- An ESP32-P4 (two RISC-V cores at 360 MHz, no radio of its own), 16 MB flash, 32 MB PSRAM.
- An ESP32-C6 module beside it as its radio, on SDIO. M5Stack lists "2.4 GHz Wi-Fi 6, Thread, Zigbee" and does not
  mention Bluetooth. The C6 has Bluetooth LE in silicon, 512 KB SRAM, 4 or 8 MB flash, no PSRAM.
- A 5" IPS screen, 1280 × 720, MIPI-DSI, touch in the panel's driver (ST7123 or ST7121; older units ILI9881C with a
  GT911).
- A BMI270 (accelerometer and gyroscope, no magnetometer), an RX8130CE real-time clock, an INA226 measuring the
  battery's current, an IP2326 charger and an NP-F550 battery (7.4 V, 2000 mAh), removable.
- Ports for sensors: Port A (I2C, 5 V), RS-485 with its own 6 to 24 V supply, the M5-Bus, a USB-A host port and microSD.
- The C6 runs ESP-Hosted on M5Stack's own firmware (their demo uses version 2.12.12).
- **ESP-IDF:** M5Stack's demo builds with ESP-IDF 5.5.5 and says 6.x is not supported, because the camera panics at
  start on P4 chips below revision 3.0. The station does not use the camera. Whether 6.1.1 (the unit's) runs the rest
  of the Tab5 is not known until it is tried on one.
- A board support package, `espressif/m5stack_tab5` (1.3.4), gives the display, touch, audio and SD card, with
  `esp_lvgl_port` 2.x as the unit uses; it lists ESP-IDF 5.4 or later.

**ESP-Hosted, which joins the P4 to the C6** (Espressif's `esp-hosted-mcu`, read 2026-12-17):
- Wi-Fi: the P4 runs the network stack and sees the C6's Wi-Fi as if it were its own.
- Bluetooth LE: the P4 runs NimBLE (the unit's stack) and the C6 is its controller, carried over the same SDIO link.
- The P4 can update the C6's firmware over that link: its image fetched over HTTPS or kept in a partition.
- A channel for the application's own messages between the two chips, up to 8166 bytes a message.
- Running code of our own on the C6 beside ESP-Hosted is not documented, though its firmware is an ordinary ESP-IDF
  project. ESP-NOW through ESP-Hosted is not listed.
- The host's and the C6's ESP-Hosted versions must match. M5Stack's demo calls a mismatch out by the C6's version
  reading `0.0.0` at start.

**This repository** (checked 2026-12-17):
- The repository's root is the unit's ESP-IDF project. Its `components/` holds the unit's own drivers (`bno08x`,
  `esp_lcd_touch_ft3168`, a patched copy of ESP-IDF's `esp_driver_usb_serial_jtag`, the submodule `XPowersLib`) and two
  parts with no board in them: `kestrel_link` (the Kestrel's protocol) and `resolver` (the resolver's interface, with
  the stand-in CI builds; ADR-023).
- The rifles, the weather and the stage (`main/services/ballistics.c`) are not shareable as they are: they call
  `kestrel_service`, which calls the unit's low power, update, PMIC and Wi-Fi modules.
- The unit's side of the Kestrel's link already plays both parts: it reads a Kestrel 5700 as the phone app does (Phone
  mode), and it answers the Kestrel LiNK app as a meter does (ADR-027 step 5). The dope card's Pull reads a Kestrel's
  Target Card in Phone mode (ADR-007).
- The release workflow builds one project and publishes one `manifest.json`, which every unit reads for its updates
  (ADR-015).

**The layout, looked at again with the station built and the timer drafted** (2026-12-20):
- The root was two things at once: the unit's project (`main/`, `sdkconfig.defaults*`, `partitions.csv`,
  `dependencies.lock`) and the folder that holds every other device. A reader with no context took the repository for
  one firmware.
- `components/` held the unit's own drivers beside the shared parts, so the station named each shared part it used,
  to keep the unit's patched copy of an ESP-IDF component out of its build. The timer would have done the same.
- CI had one job a device, each a copy of the other with its own paths and its own rule for warnings.
- The three boards are two families. The StopWatch is nearer the unit than the station: an ESP32-S3 driving a QSPI
  AMOLED of the CO5300 family, as the unit's panel is (`bsp.c`), where the Tab5 is an ESP32-P4 on MIPI-DSI with
  Espressif's board package. What two boards have in common is known only once the second is built.
- The stack already agrees: both `dependencies.lock` pin ESP-IDF 6.1.1 and LVGL 9.6.0~1 (`esp_lvgl_port` 2.9.2 on
  the unit, 2.9.3 on the station).
- No branch but this one holds changes to the unit (`main` is not ahead of it), and ADR-036's holds only its README
  and boards: moving the unit's files collides with nothing.

**The radios, for a link between the devices** (checked 2026-12-19):
- **All three carry Bluetooth LE and 2.4 GHz Wi-Fi on one radio:** the unit's and the StopWatch's ESP32-S3, the Tab5's
  ESP32-C6. The StopWatch's page lists Wi-Fi only; ADR-036 (a Draft, on its own branch) checks its Bluetooth on the
  device.
- **What listening costs** (the ESP32-S3's datasheet, v2.2, tables 5-7 and 5-8): 88 mA while the Wi-Fi receiver is on,
  93 mA while the Bluetooth one is. The difference is how long it is on. A device waiting for ESP-NOW, Espressif's
  Wi-Fi with no access point, keeps the receiver on; two devices on a Bluetooth link meet at set moments and switch
  the radio off between them. The unit's cell is 950 mAh, the StopWatch's 450 mAh.
- **ESP-NOW through the Tab5's C6 is not Espressif's to promise:** ESP-Hosted's own pages (its README, features and
  API reference; the newest version seen is 3.1.0) list Wi-Fi, Bluetooth and OpenThread, and no ESP-NOW. ESPHome says
  its own build of the C6's firmware carries it. So it would rest on a C6 firmware that is not Espressif's, which
  step 2 decides against.
- **Bluetooth is the one radio others' devices share with ours:** the Kestrel, the Calypso wind meter, and the
  commercial shot timers whose links are documented (AMG, SG).
- **The unit's Bluetooth today** (`kestrel_service.c`, `sdkconfig.defaults.esp32s3`): NimBLE, one connection at a
  time, started for a job (a pull, Stream, a receive from the Kestrel app) and stopped after it, off while the unit
  idles; no bond is kept. The unit is a HUD the Kestrel connects to, a meter the Kestrel app connects to (from a
  second address, so a Kestrel paired with the unit does not take that link), or it connects out to a Kestrel as a
  phone does. With Stream's Bluetooth up, `layer_tour`'s memory mark fails (ADR-026).
- **What the boards ask of a link** (35.2, 35.3, 35.12, 35.15, and ADR-036's 36.5 to 36.9), mapped in
  [link.md](link.md): eight uses, each between two devices a few metres apart. The timer and the unit must work with
  no station (the Companion), the station and the unit with no timer. None needs a message passed on by a third
  device, or one device speaking to many.

**What a matchbook holds** (two real ones read 2026-12-17: a rimfire match of 10 stages, a centre-fire match of 15):
- Per stage: a name, the time (one number, or "10 sec per target set per shooter"), rounds and points, the positions in
  words ("five ports in the wall: two low, two in the middle, one at the top"), the start, the placards' colour, a
  target table and the course of fire in prose.
- The target table's DROP and WIND columns are printed empty: the shooter fills them in by hand.
- Ranges are given in one book (53 to 210 m) and in none of the other's 15 stages: there the targets are identified and
  ranged at the stage. Sizes come as millimetres (`125mm`, `100/50mm` for a big and a small plate) or as names (`Pig`,
  `KYL Rack`, `3pl KYL`, wolf heads, critters).
- Targets are named `T1` to `T5`, or by place (`NL`, `NR`, `FL`, `FR`, `C`, `NC`).
- The course of fire is the hard part to carry in the head: "P1: T1, T2, T3, T4 / P2: T2, T3, T4, T1 / P3: T3, T4, T1,
  T2"; "FL, NC, FR, NC, FL, NC, FR"; "until an impact is achieved"; positions of the shooter's choice.
- Plates shrink within a stage (150 down to 50 mm at 113 m), where a gust matters for some plates and not others.

**The two screens are about as dense, but not read from as far:** the unit's is 280 × 456 on 1.64" (about 326 pixels
to the inch), the Tab5's 1280 × 720 on 5" (about 294, 0.0865 mm a pixel; the screen is 110.7 × 62.3 mm). A size in
pixels is about the same size to the finger on both, so buttons and rows keep the unit's sizes (96 px and more). Not
to the eye: the unit is read 20 to 30 cm away, the station about 40 cm, in the hand, outdoors and through shooting
glasses. An 18 px caption is 1.6 mm, about 60% of a phone's body text. So no word on the station is under 24 px; which
words need 32 is set below. What doesn't fit at those sizes leaves the screen for the page it belongs to. The cheapest
check without a Tab5: a board's screen shown full height on a phone in landscape is within a few percent of real size.

**The type, checked against a standard** (2026-12-17). The station is read in the hand, about 40 cm away, in most
cases (the owner, 2026-12-17); on a tripod is another mode, for later. The FAA's displays standard (DOT/FAA/TC-07/11,
5.1.8.10, from HFES, DoD and ISO) asks a character to subtend at least 10 minutes of arc where it is not critical, 16
where it is critical or readability matters, 22 to 24 preferred, at the longest viewing distance. At 40 cm on the
Tab5, with capitals 0.70 of the size, 16' is 31 px and 10' is 19 px. So:
- **every word that is acted on or warns is 32 px** (17'): a button's label, a row's name, a tag, the rail;
- **24 px (12') is for what is not critical:** a caption, a value's source, a button's second line, the keys' words;
- values are 32 to 40 px, the holds 48 px (25', above the preferred size).

Two places stay under 16' to fit, for the owner to judge at real size: a long match name, on two lines at 28 px (15'),
and the stages' names on a page of 16 to 20 stages, at 24 px.

**The font is IBM Plex Sans Condensed** (the owner, 2026-12-17; open font licence), at weight 500; the unit keeps
Montserrat. The owner found Montserrat too wide. Sixteen open fonts were compared at the same capital height, the
size the standard measures, and by the characters the station must tell apart. Plex Sans Condensed sets the station's
words about 20% narrower than Montserrat, and its I (with serifs), l (with a tail) and 1 differ, where in Montserrat,
Inter and Barlow the I and l are the same bar. Its 0 differs from O only by width; on the station a 0 is nearly always
among figures ("R0.5", "110 m"). Its figures are all one width, so numbers shrink little (about 5%) but the holds line
up in their columns. The firmware gets it from lv_font_conv at the sizes above, as the unit's `main/fonts/` gets Montserrat.

**The full kit, modelled** (`case/`, 2026-12-17; its README gives every source and check). The four parts are in one
Fusion model, fitted as they are used, with keep-outs for what a case must leave open:
- Together they are 128 wide and 132 tall, the keyboard's 52 under the Tab5's 80, its latch arms 7.4 up the Tab5's
  sides.
- 26.5 from the screen to the battery's back, 27.7 over the keys. The NP-F550 stands 14.5 behind the Tab5's back, the
  GNSS module 7.6, beside the battery, its antenna's SMA pointing out of the top edge.
- The keyboard covers the Tab5's bottom edge: its microSD, its tripod nut and its speaker, which sounds through slots
  in the keyboard's top edge on both faces.
- The battery slides out through the Tab5's top edge once its release button is pressed.
- Where a case can fix: the Tab5's own six M3 screws on its back (longer screws), and the keyboard's two M3 holes.
- A window in the Tab5's back the size of Ext.Port2 (RS-485) lies under the GNSS module. Whether it is that port is
  not known yet.

## What we do

### 1. Where the code goes: one repository, a project for each device

Every device lives in this repository, as an ESP-IDF project of its own in `devices/`. The station is not the unit's
firmware with a board switch: a different chip, screen, sensors and job would turn `main/` into products tangled by
`#if`.

They belong in one repository because the devices must agree on the data they exchange and on the holds. A stage sent
by the station must read the same on the unit, and the same rifle and weather must give the same holds on both. In one
repository the exchange's format and the resolver change in the same commit on every side. In two, a shared submodule
would carry them, and a station and its units could disagree in the field.

```
devices/
  rifle/                                   the rifle's unit
    CMakeLists.txt  main/  sdkconfig.defaults*  partitions.csv  dependencies.lock
    components/                            its own drivers: bno08x, esp_lcd_touch_ft3168, XPowersLib
  station/                                 the station: the Tab5
    CMakeLists.txt  main/{app,services,ui,tools,fonts,skins}  sdkconfig.defaults*  partitions.csv  dependencies.lock
    components/match/                      the match file's reader, the station's own
    components/radio_image/                the C6's radio, carried in the station's image
    radio/                                 the C6's radio, a project of its own, built with the station
  timer/                                   reserved for the shot timer (ADR-036): no project yet
components/                                the parts two devices or more use
  resolver/  kestrel_link/  kestrel_service/  common/  wifi_service/  ota_update/  rc_snap/  rc_core/
  esp_driver_usb_serial_jtag/              the patched copy of ESP-IDF's, for the unit's and the station's consoles
  owmc_link/                               reserved: the link's messages, written in step 6
cmake/device.cmake                         what every device's project includes
tools/                                     host tools
  sim/<device>/                            a device's own screens on a PC, with the PC's stand-ins for its hardware
  link/                                    reserved: a PC playing a station or a timer (step 6)
```

- **Every device has the same shape, the unit included** (the owner, 2026-12-20). On 2026-12-17 the unit was left at
  the root: moving it "would change every path in CI, the scripts, AGENTS.md and the release for symmetry alone".
  That was for two devices, before the station was built. Built, the cost of the root showed (What we know), and a
  third device would have paid it again. The move is paid once, while one branch holds every change to the unit.
- **The folders are named as the link names the kinds of device:** `rifle`, `station`, `timer`. One word names a
  device in the tree, on the link and on the station's screens ("Send to the rifle").
- **The unit's firmware is what it was.** Its project and its image keep their names, and `manifest.json` its name
  and place, so units in the field update as before. Built before and after the move with the same `sdkconfig`,
  the two images differ in 74 bytes: the version's `-dirty`, the build's time and the two checksums.
- **A device's own parts are in its own `components/`; the shared ones in `components/` at the root,** which
  `cmake/device.cmake` gives to every device whole. Only what a device's `main` requires is built, so a shared part
  costs a device nothing until it uses it. The station no longer names each shared part: the reason it did, the
  unit's patched copy of an ESP-IDF component, is now in the unit's folder.
- **A part is shared when a second device first needs it, not before,** and moves in the step that needs it. A shared
  part has no board in it and includes nothing from a device's folder. One with no ESP-IDF call in it (a protocol, a
  file's format) builds on a PC too, as the station's `match` does. Where the sharing is expected, each decided in
  the step named:

  | Part | Where it is | The step that would move it |
  |---|---|---|
  | The link's messages (`owmc_link`) | not written | Step 6: written as a shared part |
  | The rifles, the weather and the stage, out of `ballistics.c` without its calls into the unit's services | the unit's `main/services` | Step 6, when the station gives the resolver a rifle |
  | The Kestrel's Bluetooth side (`kestrel_service`) | `components/kestrel_service`, each device filling in its port | Moved in step 6, when the station read a Kestrel |
  | The settings' storage and a device's number (`common`) | `components/common` | Moved in step 6, with the Kestrel service |
  | Wi-Fi (`wifi_service`) and the update's engine (`ota_update`) | `components/`, each device filling in its port | Moved in step 6, for the station's Wi-Fi and update |
  | The patched USB console (`esp_driver_usb_serial_jtag`) | `components/` | Moved in step 5, for the station's remote control |
  | The remote control's snap (`rc_snap`) | `components/rc_snap` | Moved for the station's remote control (step 5) |
  | The remote control's core (`rc_core`): the reader of lines on the USB console, the step that runs a command in the LVGL task, the pointer behind a tap | `components/rc_core` | Moved after the review of 2026-12-21, which found the station's `st_remote.c` had written each again |
  | The remote control's commands, and the unit's Wi-Fi transport (`rc_net`) | each device's `main/tools` (`remote_control.c`, `st_remote.c`) | Not moved: a device's commands are its own. `rc_net` moves when the station is to be driven over Wi-Fi |
  | The QSPI AMOLED's flush and its LVGL port | the unit's `main/board` | ADR-036, if the StopWatch's panel takes the unit's path; measured there |
  | IBM Plex Sans Condensed and its generator | the station's `main/fonts` | ADR-036: the timer's face is set in it, at its own sizes |

- **A board is its device's own.** The unit brings its board up in `main/board`; the station through Espressif's
  board package. Two boards that have a part in common share it as a component, never as a switch in one device's
  code.
- **A device's screens on a PC** are its own UI sources built against the same LVGL (`tools/sim`). What a device
  reads from its hardware goes through one header (the station's `st_platform.h`), implemented on the device in
  `*_esp.c` and on the PC in `tools/sim/<device>/`. The timer, which has no hardware yet, is drawn the same way.
- **One stack.** One ESP-IDF for every device, the build workflow's container, if 6.1.1 runs the Tab5 (step 5 finds
  out). If it does not, the station pins its own version and CI runs two containers. That cost is known before
  anything else is built on the station. The same LVGL version in every device's `dependencies.lock`, so a screen
  draws the same on each device and on a PC. Each device keeps its own `sdkconfig.defaults*`, partitions and lock.
- **One version for all.** A device's version is the repository's, and one tag and one release carry every device's
  image. The station reads its own manifest (`station_manifest.json`), so no device is ever offered another's
  firmware. The unit's update path does not change.
- **CI builds every device** from one job and a list of devices, in the same container, and fails on a warning from
  a device's code or from the shared parts. A release is drafted only when every device builds.
- **Host tools stay in `tools/`,** named for what they do. `scripts/ota_host.py` stays where the published release
  notes say it is.
- **Names:** the station goes by `owmc-station-<n>` on the network, by its own 7-digit number, as the unit's names do.
- **Reserved for the shot timer** (ADR-036, a Draft on its own branch): the folder `devices/timer/`, its line in
  CI's list of devices, `tools/sim/timer/`, and its place in the table above. ADR-036 decides its project (its step
  4) and what of the unit's board it shares. Nothing of it is built here.
- **The ADRs before this one name the unit's files from the root** (`main/...`, `components/bno08x`). They are records
  and are not rewritten: read them as under `devices/rifle/`.
- **AGENTS.md** opens with the devices and this layout.

### 2. The P4 and the C6: who does what

**The C6 is the radio, and runs Espressif's ESP-Hosted firmware, version-matched to the P4's. Everything of ours runs on
the P4.**

| On the P4 (our firmware) | On the C6 (ESP-Hosted, not ours) |
|---|---|
| The screens (LVGL on the MIPI-DSI panel), the plan, the resolver | Wi-Fi |
| The network stack, the update (the station's own, and the C6's) | Bluetooth LE's controller |
| NimBLE: the Kestrel's link, and the OWMC link to the unit and the timer | |
| Sensors on Port A and RS-485, the clock, the battery, storage | |

Asked whether the C6 could take services such as the update or the Kestrel's link: it could. ESP-Hosted's firmware is
an ESP-IDF project, and its message channel could carry a service's results to the P4. It is not worth it now:
- **The update** cannot live on the C6. The P4's image is several megabytes, and it must land in the P4's flash. The
  C6 has no room to keep it and no PSRAM, and every byte would still cross SDIO. What the C6 adds is TLS on a slower
  core.
- **The Kestrel's link** would work on the C6: NimBLE runs there too. But Bluetooth's host runs on one chip only, so
  every Bluetooth job moves with it, the link to the unit included. The code would then split across two chips and a
  private protocol, where on the P4 it runs as it does on the unit, through the same NimBLE calls.
- **The cost of any code of ours on the C6:** a second firmware to build, version with the P4's and push to the C6 on
  every update; faults that cross a link to find; 512 KB and no PSRAM to fit in; and ESP-Hosted's own updates merged
  into our fork.
- **What it would buy:** the P4 asleep while the C6 keeps a link. The station's 5" backlit screen costs far more than
  the P4 awake, so the saving does not show.

This is revisited only on a measured need. Either Bluetooth through ESP-Hosted fails step 5 (the Kestrel not found or
its link too slow), or a later link needs something ESP-Hosted does not carry, such as ESP-NOW.

### 3. The station's screens, on boards first

The boards are drawn with the manual's kit (`docs/user_manual/tools`) in the unit's style, its parts, sizes and
colours (the light theme below), at the Tab5's 1280 × 720 in landscape. They are kept in this ADR's folder (`boards/station_boards.py`) and
published to the boards' canvas. They are iterated with the owner until approved, before any screen is built. The
match they draw is laid out as the rimfire matchbook is.

**What makes it a match tool, not a phone calculator:** a phone ballistic app is built around one shot: a range in, a
hold out, typed into small fields. A match is ten or fifteen stages, each a matchbook page whose DROP and WIND columns
the shooter fills in by hand, a course of fire to carry in the head, and ranges found at the stage walk. So the station
starts from the matchbook:
- the whole match on one screen, each stage saying how far its targets are and where it stands with the rifle;
- each stage as its matchbook page, with DROP and WIND filled in, in the paper's own columns: the dope;
- each plate's size in mil at its range;
- the course of fire spelled out, step by step, and the shooter's own plan on it: what is dialled, what is held;
- ranges found at the stage typed one after another on a keypad the size of the unit's buttons, the dope following;
- nothing the matchbook does not say is made up: what is missing reads as missing, with a tag, with what it costs.

The boards:
- **35.0 The menu tree:** every page and row of the station under the rail's four parts, drawn as the unit's tree
  (the manual's board 3.6), each with the board that draws it; pages still to draw and later ADRs marked.
- **35.1 The match:** a card a stage, the whole match at once: its number and name, its targets on a line to the
  match's farthest, and where it stands (Ready, On the rifle, Sent, or a tag: Send again, Ranges?). On top, the
  rifle and the wind in use.
- **35.2 A stage:** the dope (the matchbook's target table filled in by the resolver, each target's row on the
  rifle's card, the holds biggest, and what it was worked out from: the wind as the clock at T1), the course of fire
  as printed (its first lines, and a page to read it whole) with Targets and Change, How to shoot, and the step to
  the rifle in its states.
- **35.3 The stage's targets:** the unit's resolver (ADR-023, ADR-025, ADR-027) at the station's size: its target
  card (each target's range, direction, wind clock and holds), the open target's range and direction, From above,
  aiming, the wind (typed as a bearing, aimed into, read from the Kestrel, or the clock at T1 as a ring), north, and
  the screen's keypad when the keyboard fails or a glove is too thick.
- **35.4 Weather and wind:** the sources (a Kestrel 5700 as a weather station, or by hand, as the unit has them), the
  values with their source said once, and the wind of the last ten minutes, from which the one wind in use is taken:
  drawn for a Kestrel's readings now and then, and for a wind meter's every second.
- **35.5 Rifles:** each as a Kestrel sent it, from a Kestrel 5700 or the Kestrel LiNK app, as the unit takes one
  (ADR-027 steps 5 and 6), its values read only: a rifle is changed on the Kestrel and read again (the owner,
  2026-12-21). Any number, kept on the card, found by typing and sorted by use; Remove
  deletes one, the one in use too, and asks first, as on the unit (the owner, 2026-12-23; until then it went to a
  Removed list with Put back, which nobody had asked for). Until 2026-12-21 a rifle was also typed or taken from a file, its values edited in place, with
  Duplicate and Rename.
- **35.6 Loading a match** is Targets since 2026-12-23 (35.30).
- **35.7 Changing a stage at the match:** a target pulled, its shots moved or more added, as the match director says,
  and the stage's page after it.
- **35.8 The keys:** what each key does on the station, and which a gloved thumb uses.
- **35.9 Extremes, bad input and exceptions:** the screens the rules make from match files written to break them.
- **35.10 How to shoot:** the shooter's plan on the dope: three ways (dial each target, dial once then hold, hold
  everything), each step switched between dial and hold, the holds worked out, what to dial before the start.
- **35.11 States and motion:** one look for each state on every page, and where motion carries something.

Proposals, drawn for the owner to judge and marked so on each board (2026-12-18; step 8 says what each holds):
- **35.12 Settings**, **35.13 The dope card** (with Practice until 35.30), **35.14 An IPSC stage: the plan, with the agent's help**,
  **35.15 The timer and the squad**, **35.16 Truing from hits**, **35.17 Ideas: the rifle's rounds, the match as
  shot, the squad's updates**.
- **35.22 An agent at work** (approved and built 2026-12-23): a stage changed at the match and in a corrected match file, both
  orders side by side and one kept (agent.md's one question on the screen); and a connected agent's name in the status.
- **35.23 Starting up, and loading an application** (approved and built 2026-12-22, `ui/core/st_start.c`): the unit's boot
  screen (ADR-032) at the station's size. A ring while the station can't say how long; a bar and its percent when it can:
  an app from the card, and the first start after an update that brings a new radio, which ends in a restart. An app not
  loaded: why, and Try again or Applications. In the girls' skins her world whole, the scene her band is cut from grown
  downwards, so her head is where the band shows it once the page arrives. **Changed in the building:** the ring was drawn
  for every start's last second. What it covered is now done while the panel wakes, so the first page is the first thing
  lit; the ring shows only when the pages are not ready by then.
- **35.24 Applications** (approved and built 2026-12-22): the loader's page in the station's frame, the applications a
  list and the open one beside it, so a tap by mistake opens one and never loads it. The one in use first, with Start, no
  card needed; another says how to come back to the list, as it can't itself. The station's way there is one row in
  Settings, which closes the station and opens the same list: one list, not two.
- **35.25 Wi-Fi** (approved and built 2026-12-22). The owner: "given the Tab5 has big screen, I want you to add the
  secondary way to provision the unit"; then, on the first drawing, "refer to the android/ios design": a switch for Wi-Fi,
  the networks heard under it; setting up with the phone a step of its own, beside the button for a hidden network's name;
  and one page for a network's password and settings, "shared by all path, including first time setup or change of wifi".
  A tap joins one joined before; its i opens its page. Up to 16 are kept, and the station goes back to one it knows when
  another is lost or does not let it in. Their passwords stay in the Tab5, with the loader's settings: the station's own
  go to the card when another application is loaded, so they can't be there. A network known and not heard now is at the
  list's end, so it can still be forgotten. The firmware's update moved from Wi-Fi to This station, and the station's name
  on the network with it. The unit keeps its one network as before: a device says whether it keeps its own
  (`wifi_port_keeps_networks`), and none of this runs on one that does not.
- **35.26 Settings the station did not have** (approved and built 2026-12-22), from the check of every setting on the unit
  ([settings.md](settings.md)): off by itself when untouched for hours and on an empty battery, a switch that lets agents on
  the network in, an update that did not start said, the date and time by hand, the screen upside down.
- **35.27 A station and a rifle, linked** (approved and built 2026-12-22): linking from both ends, Pull from a station, the stage's
  time on the unit's timer. Three things it settles beyond the plan. The unit's Station row is always in Settings, not only
  while a station is linked: it is the way in the first time, and the unit can be found only while its page is open. One
  Pull serves the station and a Kestrel, and the line over it says what it would take: a stage sent and not taken yet comes
  first. Pull never arms the timer: the stage's time is the first of the timer's times until its stage leaves the card, as
  a shot at the zero range would start a timer already armed.
- **The station's holds** (built 2026-12-22). Both devices reach the resolver through the same care (`resolver_rifle`),
  with the same inputs, so they agree. Three things came out of it. A target aimed at had its angle up or down kept and
  never used: it is now, as on the unit. Without a temperature or a pressure there are no holds: an air only assumed would
  give drops that look like any others, so the stage's next step is Weather, then Send, as it is Wind, then Send without a
  wind; a card then says nothing, not "Drops ready". And the gust took the wind's side: with no wind and a gust from the
  right the bullet's drift made both read left ("L0.0 /0.8"). It has its own now, written as the unit writes it, the
  letter only where it differs ("L0.0 /R0.8").
- **One look, one part** (the owner, 2026-12-22: "I don't want you to have different symbol for different view. The same
  code should be reused everywhere"). Each of these is one part of `st_kit` now, drawn the same on every page: on or off is
  the switch, no longer a word (USB-A power had one); work under way is the three dots, no longer an ellipsis on some
  pages; what is only read has no fill, in Settings too; Wi-Fi is one drawing, in the status and as a network's strength;
  the screen's keyboard has its symbols on every page.
- **The page behind a dialog** (2026-12-22). The owner: "The blurry background looks wrong to me, it seems the
  implementation is fragmented". It was: LVGL blurs within each part it draws, the Tab5 draws a page in 13 strips, and at
  every strip's edge the blur began afresh, cutting words in two. The board had it right ("its blur made once, as it
  opens"), so that is how it is made now: one picture of the panel as it stands, made small, softened and stretched back,
  over the page until the dialog closes; the page does not redraw under it. A dialog opens in 0.30 s (0.27 s before). The
  remote control's snap hid it, being a fresh drawing of the page in one piece: it copies the panel's own memory now. Every
  question in the station is the one dialog (`st_ask`); the unit's is its own one screen (`ui_confirm`), the loader asks
  none.
- **An elevation has its letter first, on both devices** (built 2026-12-23): U2.2 up, D0.5 down, 0.0 with none, as the wind
  has R and L. The owner asked for the station and the unit to read alike, and chose to change the unit too: its level had
  a small letter after the number, its dope card and resolver a bare "2.2" or "-0.5". On the unit the letter is in the
  large digits' font, and the elevation is 40 px instead of 48 in the two places too narrow for "U12.8": the level's Dope
  foreground, and a target's page held upright in the resolver. The station's column Drop is Elevation, the unit's word.
  Only the words changed: what is stored, sent and answered to an agent are the same numbers.
- **35.28 The status corner** (built 2026-12-23, for the owner to try; the words above, "The first page, the status corner
  and the notes").
- **35.29 The resolver** (built 2026-12-23, for the owner to try; first drawn the same day with several targets). The owner: "design the
  ballistic resolver interface (perhaps convert the practice into the resolver?)", then, of the first drawing, which
  kept Practice's list and Send: "multi target resolver seems heavily overlapping with the match". It does: Practice is
  kept as a match of one stage. So the resolver has one target, and several are 35.30's:
  - **The answer large,** in the running clock's 140 px digits: the elevation, the wind, the gust's. The elevation has its
    letter first, U2.2 or D0.5 (the owner, 2026-12-23), as the wind has R and L.
  - **What it stands on, under it and changed there:** the range typed or stepped by 5 m, the wind and the gust by
    0.5 m/s, the angle by the station's own tilt. Where the wind is from is a
    ring, as on a stage's ranges (35.3): the side picked is a disc under its hour, joined to the arrow that comes in
    (the owner, the same day: the arrow alone was too small).
  - **Now, or what if.** The wind in use on Weather until it is changed here; then it is a question that no other page
    takes, says so by the answer, and is gone when the page is left. Now puts the wind in use back. A page opened from
    it (the angle, Weather, Rifles) does not leave it: back from one, the question still stands (2026-12-23; until then
    a wind set by hand was dropped without a word).
  - **No Send.** The rifle holds one stage at a time: a question sent in the middle of a match would replace the stage
    about to be shot.
  - **From a target:** its Holds, on a stage's ranges or a list by hand, opens the page with its range and angle
    filled in; the target stays as it was.
  - **What was looked at** (2026-12-23): the Kestrel 5700's manual (two winds, the 5 s mean and the largest; range,
    direction of fire and wind each in a menu under the answer), its LiNK app's reviews (small text in bright sun, targets
    and wind not to be changed from the phone), Applied Ballistics Quantum's notes and reviews (a lock added against its
    wind picker changed by accident; truing without leaving the answer; one user could not change the inputs from the
    range card). Applied Ballistics' manual, Hornady's and GeoBallistics' screens could not be read.
  - **Left out:** hit probability, which needs the shooter's own spread and nobody has measured it; a moving target; a
    reticle.
  - **As built** (`st_resolver_page.c`): a step, held too, and the ring change the numbers in their places; a number typed
    makes the page's body again. One shot takes 9 ms on the Tab5, a change four or five of them, and a held plus keeps its
    80 ms a step. The units stand in the boxes' names, as "12.5 m/s" does not fit between minus and plus. The ring with
    its disc is a stage's ranges' too (35.3).
- **35.30 Targets: matches, and lists made by hand** (built 2026-12-23, for the owner to try). The owner: "perhaps we should rename
  'match' to 'targets'? So we don't necessarily tie the 'targets' with the 'match'", and whether the station should
  build everything or "only support the simplified version, and leaving the complicated stage building to ai agents".
  - **One place:** Targets stands on the first page for Match and Practice, and opens what is on the card, matches and
    lists by hand together; the first page stays at six with the resolver. Match is kept for a real one. The match file
    and the agent's interface keep their names.
  - **By hand, the simple version:** a list has a name (its date until it is renamed), ranges, plates' widths and one wind,
    up to ten targets, kept as many times as wanted. It is sent as a stage is.
  - **The rest is the agent's:** several stages, positions, the shot order, times, drawings, IPSC. The match file has 21
    kinds of value for a stage and 18 for a target. New says how: the sentence for the agent, the station's name, and the
    switch that lets agents on the network. The same page is what Targets shows while the card has none.
  - **Put right on the station:** what is built for a match at the stage stays (35.3, 35.7, 35.10).
  - **What it costs:** a small match with no agent is a list for each stage; targets off to one side or uphill need a
    stage's Aim, so an agent's match, or the resolver one at a time; the match is one tap further from the first page.
  - **It changed:** Use this match is Open; Remove asks first and deletes it, its record with it; Rename is for a list by hand; a stage's action Targets is Ranges, as its Send already called it; the keys T and H
    took the place of M and P.
  - **A list is a match file** of one stage with `"by_hand": true` (`st_lists.c`), in `matches/` beside the others, so the
    card, the agent's interface, the record and the rifle treat it as a match. An agent that writes it anew without the
    mark makes a match of it, the ranges typed kept. The dope card alone stands beside the matches (`own/dope`).
- **35.31 A stage waiting for the rifle** (approved and built 2026-12-23). In the first trial of the station by AI shooters
  one never got a list onto the rifle: "Pull on the rifle" did not say where, and the rifle's level showed nothing waiting.
  - **The station's last action after Send** says where: "Rifle: swipe up, then Pull".
  - **The rifle's level says "New holds"** in a box left of the tilt box, over no number in either rotation or any foreground. A
    tap on it, or the swipe up, opens the dope card at its top, where Pull is as today. It goes once pulled, comes back when
    something is sent again, and keeps away while the timer is armed, running or paused, until its time is up. No sound.
    While it waits, the swipe up works on every foreground, those with no way to the dope card of their own included.
  - **Another stage pulled starts at its first target.** It opened at the letter the stage before was left on, so the first
    shot could have been dialled for the wrong target. The stage on the card, sent again, stays at the target in use.
    A pull from the Kestrel and Send from the rifle's own resolver do the same: they carry no stage's name, so the
    ranges say it. The same targets at the same ranges are new holds for them; anything else starts at A.
  - **Not the stage's number:** drawn first as "Stage 4", a reader who had never seen the unit took the old holds under it
    for stage 4's; with "New holds" two others did not.
  - **Not Pull on the level itself:** it would hide the holds, and a stray touch while shooting would replace the card.
- **35.32 What the matchbook prints wrong** (approved and built 2026-12-23). The agent that builds a match finds what the
  paper says two ways, and the station keeps every one, but only the agent said them: at the match a target read Range? and
  nothing said that the paper prints two.
  - **On the stage they are about,** a button over its actions says them, two lines at most. A tap opens the match's whole
    list at that stage's.
  - **The list:** what the paper says and what the station did, whole. A tap ticks one that is settled, and it leaves its
    stage; another tap takes the tick off.
  - **From Targets,** the same list of the match picked there, in use or not.
  - **The ticks** are kept in the match's record by the stage and the words, so a corrected match file keeps the ticks of what
    still reads the same, and a mistake worded anew is to check again.
- **One input box** (`st_input`, built 2026-12-22; its states on 35.18). The owner: "I cannot tell if the input box is
  focused or not, no blink cursor or box of selection". Every place that takes typing is the one box, open where the
  typing goes and nowhere else: a box round it, its name in the box's colour, a cursor that blinks; the value it held is
  marked whole, as the first key typed replaces it. With the keyboard on, a page opens its box by itself (Find, the first
  target without a range, the first weather value missing), and the keys that reach a box open it; before, a weather
  value could wear the keys' ring and take none of them. Without the keyboard no box is open but the one its numpad or
  keyboard types into.

**The frame (35.18, 2026-12-20).** Every page has two parts. **The rail** on the right, 208 px wide: up to four actions,
the first the page's main action in orange (one or none), built from the page, so it replaces the parts' fixed
buttons; under them six status lines of 40 px, numbered from the foot (the battery Status 1, then each link; the
keyboard only when it stops answering). **The content:** a title line (Back and the page's name, none on the first
page), then a body of 1024 × 576. The first page is the root: its places (Match, Weather, Rifles, Settings), and the
station starts on the match when one is loaded, Back leading to the first page. A question puts its answers on the
rail; what can't be undone asks in a dialog over the blurred page, Cancel and a red Confirm of one size. A value is
typed where it stands, and on a numpad or keyboard floating over the page while the keyboard does not answer. A
drop-down opens to whichever side has room. Long lists and tables scroll; their words are capped, never wrapped into
paragraphs. One picture lies under the whole screen behind a thick wash, and the rail is glass on it (Apple's
sidebar, Android Auto's shades of one background); in a girl's skin the rail is her own picture, her face where the
rail is most often empty, and her paper fades in behind the status lines.

**The rail on the right (the owner, 2026-12-20).** First drawn on the left; there Back and the main action stood
16 px apart in one corner, so a slip with gloves turned leaving into sending. CarPlay and Android Auto keep an
app's Back at the start of its header and its actions at the other end. Moved to the right: Back top left, the main
action top right, the status lines bottom right. Weighed and not taken: Back on the rail (it would stand among the
actions), and a status bar at the top or bottom in place of the rail (on a 1280 × 720 screen height runs out
first: two to four fewer rows on every list, and her rail picture gone). What the rail holds is to be refined.

**Her rail on the range (35.20, the owner, 2026-12-20).** In the girls' skins she stands on a range in her own
world (Claude under a shelter at sunset among her flowers, DeepSeek at a seaside range with her whales), ear
protection on and shooting glasses, a tinted wraparound shield, never reading glasses; she looks left, at the
page, her face just under the fourth action. Her rail follows the stage, the same picture with only her face and a
hand changed: ready on every page; a thumbs-up once the stage is on the rifle; worried, a hand to her ear
protection, at what only the shooter can put right (a stage that can't be planned, a range nobody can shoot, the
rifle not linked). The stage page takes her mood from the same next step as its main action, so the two never
disagree. Two more pictures each, 1.3 MB of flash in all.

**The frame without the rail (the owner, 2026-12-21 and 22; 35.18 redrawn).** On the Tab5 the rail took a sixth of
the screen's width and stood mostly empty: most pages have one action or two. The rail is gone, and the frame is the
top row and the content. **The top row**, as high as before (96): Back, then the page's name, flexing from Back to
the status, and the status at the row's right end, two lines to a column, the battery first. The first page has no
Back and no title. **The content** has the whole width, 1248 × 576. **A page's actions** stand in a row at the
content's foot, 300 × 96 each, from its right end, in the order the page is worked (a stage: Change, Targets, How to
shoot, Send); the content above them is 1248 × 464. **There is no main action:** no orange button; Enter presses what
is ringed, and a page opens with its next step ringed, so Enter alone still walks the normal path. Weighed and not
taken: the actions in the top row beside the title (four crowd it, and her face is hidden on every full row).
Standard's top row stays plain. In the girls' skins **her band** lies behind the top row, her world in landscape with
her face after the title (DeepSeek among orcas at a seaside range, Claude under her shelter at sunset; ear muffs and
a tinted wraparound shield, no gun); it follows the stage as her rail did (35.20). **The title stands on the page, and her
picture comes in after it** (the owner, 2026-12-23): a box of her paper behind the title looked like a button, and a soft patch of it
"looks strange". Both came of one thing: she stood where most titles end. She now stands between the title and the status, the
picture moved right and faded into the page from the left as it is at its foot. The fade ends where the title does, never
nearer the left than for a short one, so she stands the same on every page, the first too; behind a title that reaches her she
goes faint, and with the keyboard lost the status covers her. Tried and not taken: an outline round the letters (a sticker),
the whole picture paler. The station makes the fade once a title from the two pictures it holds (`st_backdrop_band`).
Her band is 128 high and fades into the page over its lower 56 px (the owner, 2026-12-22): cut sharp at 128 it touched
the content's top, and at 112 it ran along the foot of Back, the title and the status, so it has no edge for either to
meet. Built in the firmware (2026-12-22) and seen on the Tab5 in the Claude skin, and on a PC in all three skins:
every page in this frame, Tab moving the keys between the content and the actions.

**The keyboard, the screen's keypad, gloves and rain** (the owner, 2026-12-17: the keyboard stays on; the screen's
keypad stays in the design, so the station still works when the keyboard fails; gloves and rain are designed for).

What the keyboard is, from M5Stack's page, its manual, its I2C protocol and its firmware's source (read 2026-12-17):
- **A slab, not a laptop:** 128 × 59 × 13 mm, 65 g, latched to the Tab5's side and plugged into Ext.Port1. No light in
  the keys (its two lights show Caps and its mode). It draws 15 to 22 mA from the Tab5. No water or dust rating is
  given.
- **70 keys, 5 rows of 14,** under 9 mm apart: `Esc 1 2 3 4 5 6 7 8 9 0 - + Del`, then a row of symbols, then
  `Tab q … p ; ' Backspace`, `Sym Aa a … l ↑ _ Enter`, `Ctrl Alt z … m . ← ↓ → Space`.
- **Numbers have their own row, no Sym held:** the digits along the top with `-` and `+` beside them, the decimal point
  on the bottom row. A range, a pressure (1004.6) or a wind (-2.5) is typed one key at a time.
- **The right thumb's keys:** Enter at the end of the fourth row, Backspace above it, the arrows under it as an inverted
  T, Space in the corner. Esc, Tab, Sym, Ctrl and Alt down the left edge.
- **Three ways to read it:** Normal (each press and each release, by row and column), HID (key codes, press and release,
  Sym and Aa not reported) and Character (key names, presses only). The station reads **Normal**: press and release
  let it repeat a held arrow or `+` and notice a key that does not let go. The key map is published with the keyboard's
  firmware (MIT), so Sym and Aa are a few lines of the station's own.

How the screens are made for it:
- **Keyboard first, touch whole.** Held in both hands, thumbs on the keys, the keys are the way; flat on a bag, touch
  is. Every action has both.
- **The field's keys are the ones a gloved thumb finds by feel:** the digits, Enter, Backspace, Esc and the arrows,
  along the keyboard's edges and corners, each one key, never a chord. A stage is ranged, changed and sent with those
  alone. A letter only jumps somewhere (W to Weather) and changes nothing: a gloved thumb hits a letter's neighbour.
- **One focus, an orange ring, always shown:** where the keys go, drawn outside the edge so it shows on an orange
  button too. **Enter** does what is ringed, and each screen opens with its next step ringed (Send on a stage, the
  next stage on the match, Use for the stage on the weather), so Enter alone walks the normal path. The arrows and Tab
  move the ring, and so does a touch. Nothing else is ringed in orange; what is picked or current is marked by a tick
  or a fill (the rail's part, a rifle or match in use, a choice).
- **No line of keys along the bottom** (35.18): Enter presses what is ringed, Esc is Back, as on every page.
- **The screen's keypad** (LVGL's button matrix, keys at least 120 px):
  - opens by itself when the keyboard does not answer or is taken off, and the station says so ("Keyboard not
    answering: the screen's keypad is on");
  - stays away while the keyboard answers: a field touched is typed into where it stands. From 2026-12-20 it opened at
    every touch of a field, keyboard or not, for a dead key or a thick glove; used on the Tab5 it covered the page and
    went at the first key, so the owner took it for a fault (2026-12-22). For a dead key or a thick glove the keyboard
    is taken off, and the keypad opens;
  - put away by Cancel, it comes back at the next field touched;
  - and the screen's text keyboard likewise for words (built 2026-12-20 for Rifles' find box, the one place the
    station takes words yet).
- **Gloves on the screen:** what the field uses is at least 96 px high (about 8 mm, the unit's own rows), the keys a
  number is typed on 112, each 16 px from its neighbour. No
  gesture: no swipe, long press, drag or double tap. A list scrolls by its arrows and by the keys as well as by a
  finger.
- **Rain on the screen:** a drop can read as a tap. So no single tap or key loses anything: every action is undone by
  another (Clear, a range kept until Enter), or asks first (As printed, Remove).
  Sending to the rifle loses nothing either: the unit takes the stage only on Pull.
- **Rain in the keyboard:** water across its matrix can press keys by itself. A key held for 10 s (no key needs that)
  or presses faster than a thumb make the station stop reading the keyboard; it says so and the keypad opens. It reads
  the keyboard again once every key is let go.
- **No light in the keys:** nothing needs a key's label read; the field's keys are found by feel.
- **Every key, by what the page is doing** (2026-12-23; the owner found Backspace doing nothing: `Del` was read and no
  page took it, and on a value not typed over yet Backspace changed nothing):

  | Key | Nothing typed into | A number | Words (notes, a name, a password, Find) | A question or the corner's sheet |
  |---|---|---|---|---|
  | Digits, `.` | the open row's number, where the page has one | typed; the first replaces the value held | typed | nothing |
  | `-` `+` | nothing | `-`: the other side of zero, where there is one | typed | nothing |
  | Letters | T H D W R S: the first page's places (H, holds: the resolver); O (on, off): the status corner; N, S on a latitude: its side | nothing | typed | nothing |
  | The symbols' row, Space | nothing; Space: the squad's clock | nothing | typed | nothing |
  | Aa or Sym, held | nothing | nothing | capitals, and the second symbol of a key | nothing |
  | Backspace | Back, a page a press | the last digit; on the value held, all of it | the last character | Cancel, Close |
  | Del | nothing | all of it | all of it | nothing |
  | Enter | presses what is ringed | keeps it, and on to the next | keeps it | presses what is ringed |
  | Esc | Back | puts the value back | puts the words back | Cancel, Close |
  | Arrows | the ring; on a list its rows | keeps it, and moves | keeps it, and moves | the ring |
  | Tab | between the page and its actions | keeps it, and moves | keeps it, and moves | the ring |
  | Ctrl, Alt | nothing | nothing | nothing | nothing |

  Held, the arrows, `+`, `-`, Backspace and Del repeat; Backspace held never walks back through pages. A field left
  empty gets its value back: no key loses anything. While the screen is dark any key lights it and does nothing else.
  One part takes what is typed for every page (`ui/core/st_number`).

**Light, not dark** (the owner, 2026-12-17: the Tab5's panel is IPS, not AMOLED). The unit is dark because its
AMOLED lights only what it draws: black costs nothing and reads well in the sun. An IPS panel is lit from behind
whatever it shows, so dark saves no power, its black is a grey glow, and pale words on it wash out outdoors. The
station is therefore light by default: dark words on a pale ground, the cards a shade darker, the same orange darkened
so it reads on pale (white words on it 4.2:1, big as they are; amber 4.6:1, every caption at least 5:1). The same
screens, the same parts: each colour is chosen by its meaning, as the unit's theme does, so a dark theme stays one
setting away for a tent at night. Whether the panel is bright enough for the light theme in full sun is looked at in
step 5.

**Skins** (the owner, 2026-12-19). The station wears the unit's three skins, Standard, Claude and DeepSeek (ADR-028),
chosen on its own, in Settings, Screen (35.12); it does not follow the unit's. A skin changes the colours, by
their meaning as the light theme's (`SKINS` in `boards/station_boards.py`), and puts her trim on the main action, as
on the unit's buttons. Two colours stay the same in every skin, because they mean the same thing: the yellow tag (look
here) and green (messages flowing). Her picture goes only where it hides nothing to be read:
- **She says the station's one-line words.** Each line of caption words on a screen gets her face beside it, a round
  picture 44 px across, the words unchanged. Her faces are her expression set from XiaomanHID (the owner's desktop
  companion, the same two girls), cut round, under the same terms as her other pictures
  (`devices/rifle/main/skins/README.md`).

The editions draw every board in each girl's skin (`docs/user_manual/editions/girl_boards.py claude|deepseek
--station`), on her own page with her words, as the unit's editions do; they are checked as the station's boards are.
Her face and her picture are the boards' own, made by `station_boards.face` and `station_boards.picture` and written
for the firmware by `tools/skins/make_station_skins.py`, so the station shows what the editions draw.

**The first page, the status corner and the notes** (the owner, 2026-12-23):
- The station starts on the first page, not on the match. Its first place is Targets: what is on the card, the one in use
  picked (35.30).
- **The status corner is a button,** on every page: Wi-Fi, Bluetooth and the Kestrel each switched, then Close, Restart
  and Switch off (which asks), what the unit's power button opens. The Tab5's own button goes to its power chip and nowhere else
  (its schematic: S1 to the PMS150G), so a press never reaches the station. Bluetooth off lets both the rifle and the
  Kestrel go, and is kept over a restart. The Kestrel let go keeps the weather as last read.
- The battery's picture fills with its charge, and is as large as the lines beside it.
- **Notes** beside Done on How to shoot: the shooter's own words, at most 200 characters, by either keyboard, kept as
  they are typed. The stage's page shows them under its table, at the words' size when two lines hold them; an agent reads them, and adds to them only when asked.

### The screens are made from the match file

No two matchbooks print the same things: one gives every range and plate, another no range at all; one stage names its
targets, another only "the troopline", another is "still to be designed". The station's screens are therefore not drawn
for a matchbook, but made from any match file by a few rules, so a new match needs no new screen:
- **A part is shown only when the file holds its data.** No empty column, no blank box, no made-up value. A stage with
  no plate sizes has no Size column; one with no ranges has no Drop or Wind column until ranges are found.
- **What is missing and matters is said where it would be, with a tag, with what it costs:** "Range?" in the range's
  place; on a stage's card, what the stage lacks in the same form: "Ranges?", "Targets?", "≈ Ranges" (ranges
  given roughly).
- **What the stage lacks first is its next step, the last of its actions:** Add targets when the matchbook names none, Find
  ranges while a target has none, Wind while the station has none at all (no Kestrel, nothing typed: it opens the wind by
  hand), then Send to the rifle. A button that cannot act is not drawn.
- **The matchbook's words** (the course of fire and the positions as printed) stood beside the table and on a page of
  their own on the first boards. The frame (35.18) gave their room to the dope, and no page of the station shows them
  now; the match file keeps them whole, and an agent reads them.
- **Room follows the amount:** the table is as wide as its columns and the brief takes the rest; the shot order's cards
  share the width, in two rows past five; a brief too long for its box scrolls. A choice every position leaves to the
  shooter is said once ("you pick each position"), not on every card.
- **Each stage's page, from its own data:** the dope, the brief, how to shoot, the main action. Ten stages
  show in two rows of five on the first page, fifteen in three, twenty in four; more go in pages.

The rules are code since 2026-12-19: `devices/station/components/match` reads a match file (format 2, below), and the
station's firmware (`devices/station/main/ui`) makes its pages to boards 35.1 to 35.11. The same sources build on a PC:
`tools/sim/sim.py` builds them with Visual Studio's compiler against the station's LVGL and IBM Plex Sans
Condensed, and shows them in a window, or draws any page of any match file to a PNG. A stage's picture
(`match_view_picture`) is drawn where a stage has no dope: from above when its places and targets are measured, as
drawn (no scale) when read off a matchbook's drawing, along the range when it has only ranges.

`boards/match_render.py` runs these rules on any match file of format 1 and draws every screen of it, the first page and each
stage, at about half size. Run on both real matchbooks (2026-12-17), all 25 stages came out whole, nothing clipped or
guessed, after the rules were put right from what the first run showed (notes overflowing the brief, a narrow range
column, "your pick" on every card). Every matchbook added later is run through it before its screens are trusted;
what it shows wrong changes the rules, not the match file.

### The match file

How a match reaches the station, written by a person or an agent from the matchbook: [match_file.md](match_file.md),
checked by [match.schema.json](match.schema.json).
- **Format 2, no discipline** (2026-12-19, the owner's direction above): each stage is its elements, `targets`,
  `places` and `props`, each with a look from the station's catalogue (a plate, a rack, a popper, rings, a figure, a
  clay; a box, a firing point; a wall, a fault line, a barrel...), where it stands (measured, or read off the
  matchbook's drawing), and `steps`, the course of fire that ties them. Kinds of target used in several stages are
  written once (`defs`); what differs by class or team is a `variant`. A look the station lacks is drawn plain and
  named. What format 1 kept only in the brief's words now has a place: any order, sighters, exposures, strings,
  teams, a pistol string, moving targets, angles, colours, points per hit, firing points at several distances,
  headings ("Range 2"), stage ids that are not numbers. The 48 files below were turned into format 2 by
  `boards/match_v1_to_v2.py`, every one passing; three kinds of source format 1 could not hold were decoded blind
  into it (agent.md: a pistol nationals' stage drawings, a fullbore programme, a service rifle shoot's score sheet).
  The boards and `match_render.py` are still drawn from format 1 (`match_v1.schema.json`).
- **One JSON file a match,** the matchbook as printed: stages, targets, plates, positions, the course of fire spelled
  out where the brief fixes it, and the brief's own words. What the matchbook does not say is left out; what the writer
  inferred, or found printed twice with different values, goes in `notes`.
- **Tried on the two real matchbooks** (2026-12-17) by an agent given only the format, then again after the format was
  put right from what it found (conflicting values, positions the shooter chooses, rounds until a hit, targets with no
  table). The rimfire book: 10 stages, 37 targets, every range, 14 plate sizes, one course of fire with a choice left to
  the shooter. The centre-fire book: 15 stages, 35 targets, no range or size at all, 10 courses of fire with choices or
  unfinished. Both files are kept outside the repository.
- **Then on every matchbook the owner has** (2026-12-17): one agent took long range, service rifle, fullbore and
  pistol, another PRS and rimfire: 48 files, every one passing the schema. PRS: 6 matches of 10 to 16 stages, up to 54
  targets a match. Rimfire PRS: 14 matches of 7 to 9 stages, up to 15 targets and 15 positions a stage. Long range: 9
  matches, 9 to 18 stages, ranges 384 to 1630 m. Service rifle and fullbore: 13 programmes of 5 to 7 serials. Pistol:
  6 matches, 1 to 18 stages. The files stay outside the repository; seven of them, rebuilt with the structure kept and every
  word replaced (no club, venue, person or date), are in `boards/samples/` for testing the screens. From what did not fit, the format
  gained a range in yards as printed (`range_yd`; fullbore prints yards), a range printed as approximate or to be
  confirmed (`range_approx`, shown "≈488 m" with its holds, the stage counting it as a range to confirm), and half
  points. A time that is not one number ("5 exposures x 3 sec", one time for A and B class and another for C) is kept
  in its words, and the stage's card says "time varies".
- **What it holds only in the brief's words:** courses that differ by class, team courses, sighters, moving and
  random targets, a shooter walking forward between exposures, shots that hang on hits ("hit to move on", "if you
  miss, back to T1"), points that differ by target or by shot, a pistol string before the rifle's, a target's angle,
  ranges given as a band ("280-700m"), round counts that vary ("12 rounds min"), one plate used by several stages at
  ranges printed differently. Stage numbers printed twice or skipped are put right by the writer and said in the
  stage's notes. The brief is always shown, so nothing is lost; the station just plans no more of it than the
  file holds.
- **Who it is for:** every kind of match, by what each stage holds rather than by name. With a rifle for the match,
  the station works out holds: several plates a stage, real ranges, a time (PRS, rimfire, long range), or a list of
  distances (service rifle, fullbore). With none (a pistol, a shotgun), it shows the stage, its drawing and its
  course of fire, and asks for no range.
- **Two ways in:** `PUT http://owmc-station-<n>.local/api/v1/matches/<date>_<name>` over Wi-Fi, answered with what
  the station read or the first problem; or copied into `matches/` on the card from a PC. Both are the agent's
  interface, below.
- **The station never changes a match file.** What the shooter adds (ranges found at the stage, places chosen, each
  stage's wind, when it went to the rifle, changes made at the match) is kept beside it, so a corrected matchbook
  loaded again keeps them.

### The rifle's card, the hand-off and the wind

From the reviewer session's review of the boards (2026-12-17), checked against the unit's code:
- **The rifle holds one stage.** Its dope card is one card of 10, 12 or 15 rows (12 by default), named A, B, C or
  1, 2, 3 (`dope_view.h`), and a Pull replaces it whole. So exactly one stage is **On the rifle**; the ones before it
  are **Sent** and done, drawn quieter.
- **Each target's row on the rifle is on the station.** The stage's table names each target with its row ("A: T1"): under the
  clock the shooter reads the rifle's letters, not the station's T1 or FR. Targets with the same holds share one row
  (Port holes' five plates at 113 m are row A), which is also less to read on the rifle and leaves room on its card
  (the owner, 2026-12-17). The cost, accepted: the shooter must know which plates share a letter, which the station's
  table shows.
- **A stage goes to the rifle whole or not at all.** While a target lacks a range or the station a wind, the corner
  is that step (**Find ranges**, **Wind**), and Send is not offered: a "?" sent would arrive as a blank or 0.0, which
  the rifle shows as no hold.
- **A stage that needs more rows than the card takes** says so on its page with a tag before the stage ("14 rows: the
  rifle's card takes 12"). It is never sent in parts: a second Send would need both hands on both devices under the
  clock.
- **The hand-off is drawn.** The step to the rifle has five states in the stage's corner: **Send to the rifle**;
  **Waiting** (Rifle: swipe up, then Pull; 35.31); **On the rifle** since when; **Send again** when the wind moved its
  holds by 0.1 mil or more, or the stage changed; and **Rifle not connected** in the action's place, a tag on
  a button, **Try again**, which reaches for the rifle at once; and the rifle's icon grey and slashed on the rail. Which of the two drops the link is found in step 6, so the words say the one that helps.
- **One wind in use.** Every stage not yet sent follows the wind in use (Weather: the last 2, 5 or 10 minutes); a
  stage sent keeps the wind it was sent with until it is sent again. The stage gives that wind as the unit does: the
  clock at T1 ("from 3:00 at T1"), and once targets are aimed, a bearing ("from 290°") and each target's own clock.
- **The stage's targets are found as on the unit** (the owner, 2026-12-17: the unit's resolver serves the same
  purpose, so its workflow is reused, adapted to the larger screen, with the station's own sensors first). A range is
  typed. A direction is typed on paper, before the match, or aimed in the field: the station upright, its back to the
  target, **Set** keeps the direction and the inclination. Turns between targets come from the station's gyroscope
  (the BMI270), as the unit's come from its gyro; the inclination from gravity. An aim replaces a typed direction, and
  each row says which it is. A target not aimed is taken on T1's line, as on the unit's reference. Paper and field
  are one page, with no mode to switch (the owner, 2026-12-17).
- **After a restart a stage's directions are lined up again,** as on the unit (2026-12-29): the gyroscope then counts from
  another zero. A target with a direction keeps it ("Aim T1 as before, tap Set"); one without waits ("Aim T1 first"), and
  the station goes to T1 and back by itself. A north typed turns the whole stage with it, not only the targets aimed after.
  Until then a new aim was kept beside the old ones, from another zero, with no word: a wrong wind hold.
- **The wind given by hand stays** until the shooter aims into it again, types it or picks Read, as on the unit
  (2026-12-29); a Kestrel's next reading no longer replaces it. After Read the Kestrel changes it, as before.
- **Enter goes down the column typed into** (2026-12-23): from a range to the next target's range, from a direction to
  the next direction; so do Next and the up and down arrows. A direction is typed after a tap on it. Until then Enter
  went from a range to the same target's direction, and four ranges typed one after another left the second as the
  first target's direction, which turned the wind on the whole stage.
- **By hand or measured, one place each** (the owner, 2026-12-23): a target's direction, the wind and north are each
  kept once, and either way of giving one replaces the other. Measured by the station, they come in where they do now:
  Aim for a target and for the wind, and north, which the GNSS module's compass would give in place of the shooter.
- **Directions are shown as on the unit** (the owner, 2026-12-17): magnetic bearings, no declination, an N on From
  above. The Tab5 has no magnetometer, so north is given, two ways: **Line up with the rifle**, the station laid
  beside the rifle pointing the same way as the bore, takes the unit's compass heading (the owner's idea, 2026-12-17);
  **This way is ___°** takes a bearing for the way the station points: 0 at north, or T1's bearing read off the unit
  (one control for both, the owner, 2026-12-17). The page says how north was set and when; the gyroscope drifts, at
  a rate a Tab5 measures in step 5, so redoing it is one press. Until north is set, directions count from T1
  ("24° right of T1") and From above has no N. The holds depend only on the angles between the targets and the wind,
  so a stage is right as long as its bearings share one north.
- **The wind's direction** is given as on the unit's wind page: typed as a bearing, aimed into, read from the
  Kestrel (its direction, relative to its direction of fire, put on T1's line as the unit does), or by hand as the
  clock at T1, a ring round the shooter with T1's line at 12, tapped or dragged, the arrows stepping 0:30. A shooter
  who calls their own wind gives 0 m/s, and the rifle carries the drops with a wind of 0 by the shooter's choice.
- **A stage's card says what is true before its walk:** **Drops ready** while its targets are still to aim, the
  wind taken on T1's line until then; it can be sent as it is. **Ready** once aimed too. Not a tag: before the walks
  that is every stage, and tags that mean "nothing to do yet" teach a shooter to ignore tags.
- **A stage with a plan sends the plan's numbers** (the owner, 2026-12-17): the hold on a held step, its elevation
  0.0 on a dialled one, the wind held as the dope's in both. So the station and the rifle never disagree: a shooter
  who dials T1 and reads the rifle for T3 reads the 1.3 to hold, not the dope's 2.0. Targets merge into rows by
  these numbers, and the stage's table and 35.10's show the same letters. The unit's card needs no change: a
  row carries a hold. The cost, accepted: the rifle can't say which row is dialled, so what to dial, and when, is
  the shooter's, from 35.10's Turret column. A stage with no plan sends the dope.
- **A hold is written as on the unit:** drop "1.3", wind "R0.6", the gust after it; the table says mil once.
- **The station's own design rules** are a skill, `.agents/skills/station-ui-design`, beside the unit's
  `embedded-ui-design`: sizes, the states, the main action, confirmations, motion, and the board checks. The boards
  are drawn on a bright frame (the owner, 2026-12-17), as the station's light theme is.
- **One look for each state, on every page (35.11):** the ring is the keyboard's place, shown only while keys are
  pressed (the first key brings it, a touch puts it away), so on a touched screen it never stands beside a picked or
  open thing; the boards draw the station touched, and 35.8 shows it in use; the pale fill is where you are
  (the part, the open row); a tick is chosen or in use, never status; a link is its icon, a colour and a shape
  (grey with a slash, not connected; orange, connected and quiet; green with two waves, messages flowing: the one use
  of green; the owner's idea, 2026-12-17, given shapes so it never rests on colour alone); solid orange is the one
  main action; a yellow tag is
  "look here"; red is what can't be undone, and asks first; running dots are work under way. Words, titles, target
  names and values are ink. A picture of the stage (From above, the wind's ring, 35.4's dial) sits on a panel, white
  with a thin edge, so it stands out from the page and is neither a button nor a choice. This follows Apple's guidance, which keeps a highlight for where you are, a checkmark for
  an option chosen and a switch for on, and asks that a state never rest on colour alone. It also follows the
  unit's rule (`embedded-ui-design`) of a tick for what is selected. The earlier boards used the pale fill for
  chosen too; that is gone.
- **A second tap, the same on every list** (the owner, 2026-12-23: a second tap did something where a Kestrel's guns are
  read, and nothing among the rifles). A tap opens a row; a tap on the open row takes the page's next step with it, as the
  last button does: a rifle is used, a list or a match opened, a plan used, a shooter started, an application loaded.
  Never Remove or Forget. A row whose page has no next step for it stays as it is.
- **Busy is in use** (the owner, 2026-12-23: the station went dark while it waited for Kestrel LiNK). One place says
  whether the station is at work, or waits for what is done away from its screen (`ui/st_busy.c`): a Kestrel searched, read
  or waited for, an update, a network joined or a phone setting one up, a rifle looked for, a run's clock, an agent. Sleep
  after and Switch off after then count from its end, as on the rifle's unit. A wait with no news for five minutes has been
  left, and holds nothing.
- **Motion only where it tells something** (35.11): work under way (Waiting for Pull) and a change the shooter
  didn't make here (the rifle took the stage; a hold the wind moved lights and fades), each on its own small part of
  the screen, never in the way, never the only sign, nothing looping but work under way. Pages change at once, with
  no slide, fade or grow between them (the owner, 2026-12-20: one rule for every page, and nothing that redraws the
  whole screen to say nothing new; a stage first grew from its card, and that is gone). Readings are never slid
  between: that would draw wind nobody read.
- **Every button at least 96 px on its short side;** a row read, not pressed (the dope table), is drawn as such.
- **The wind is drawn as it was read** (35.4). A Kestrel sends the wind set on it, or caught by its Wind Capture,
  when that is done; the unit reads it with the live solution once a second (`kestrel_service.c`), so it changes
  in steps, at no fixed pace. A wind meter on a tripod gives speed and bearing every second (the Calypso CMI1086:
  ultrasonic, 1 Hz over Bluetooth, its protocol not open). One view serves both: a dial of where each reading came
  from and a strip of speed, readings never joined, and the wind in use says how many readings it averages.
- **Rifles without a limit** (35.5): kept as one file each on the card. Remove is a plain button, the furthest from the
  page's next step; it asks "Remove TAC22-16?" and deletes. A press by mistake is met by the button's place and the
  question, not by an undo; and a question says nothing its title already says (the owner, 2026-12-23).
- **No words that explain the screen** ("6 at most", "tap one to change it"): those are the boards' notes.
- **Checked by the board script:** every word on every screen of the boards and of the 48 real files' renders is
  measured in Chrome; one under 24 px, or cut or spilling out of its box, is counted on the board's line.

### The dope and how to shoot

The owner's direction: the dope and how to shoot are two things, and the station keeps them apart. The dope is what
the ballistic resolver gives for this rifle in this weather; how to shoot is the shooter's, case by case ("dial to the
first target, hold for the second"). The dope must be there; how far the station helps with the rest is open.

- **The dope** is the stage's table: each target's range, its plate's size in mil, its drop, and its wind for the
  average and the gust. A line over it says what it was worked out from: the rifle, the wind, the weather's age. It
  carries no advice: the boards' earlier "Hold the average" and "Watch the gust" were a judgement, and are gone.
- **The course of fire** is the matchbook's, as printed, beside it.
- **How to shoot** is the shooter's: the course of fire step by step, and the plan on it when one is made (35.10).
  - A plan says, for each step, whether the turret is dialled there or the shot held. That is all it keeps.
  - The turret stays where it was last dialled; a held step's hold is its dope less the turret, said as "0.6 up" or
    "0.2 down". The wind is held at each step, the dope's own value.
  - Three ways set every step at once (dial each target, dial once then hold, hold everything), each with what it
    costs: the turret's moves and the largest hold. Any step can then be switched. The station does the sums; it does
    not choose.
  - When the weather or the wind changes, the dope changes and the holds follow, since the plan keeps only where it
    dials.
  - No plan is needed: a stage's **How to shoot** says whether one is made. A stage with no dope (no ranges yet) has
    no How to shoot.
- **What goes to the rifle** is the dope, or with a plan the plan's holds (above, under the rifle's card). The plan
  itself, what is dialled and where, is kept on the station in the match's `.plan.json`.
- **Where help might come later:** a way picked for a stage from its time, its target count and the reticle's reach,
  or a plan checked against the stage's time. None of it is needed for the dope, and none is in this ADR; the boards
  give the shooter the facts to choose with.

### Changes at the match

A matchbook is the plan, not the day: a plate is shot off and pulled, a stage is shortened for time, the match
director moves the shots of a pulled target onto others, or adds a few. The station takes these as the match director
gives them, at the safety brief or the stage, in the stage's own terms (board 35.7):
- **Change the stage,** in the stage's header, opens it for change: the targets, each with **Pull** (or **Put
  back**); the shot order, one shot picked at a time, its target and rounds under it; **Add a shot**. A jump
  away keeps an unfinished change.
- **Nothing is guessed:** a pulled target's shots stay where they were, tagged, until they are given another target
  or taken away. Done with shots still on a pulled target asks what to do with them.
- **The change is drawn over the matchbook, never into it:** the pulled target struck through ("Pulled at the match"),
  each changed shot saying what it was ("was T5"), and under the course of fire as printed, the change and
  its time. The match's first page marks the stage changed.
- **The rifle:** a changed stage that is on the rifle says **Send again** until it is sent; what is sent leaves the
  pulled targets out.
- **Its life:** a change is kept in the match's `.plan.json` with the stage as it stood when changed, the stage's
  pulled targets, its shot order as changed, the note and the time. It lasts as long as the match file is kept.
  **As printed**, on the changing screen, deletes it, after asking (the note goes with it).
- **A corrected match file** (an agent told of the change, or the match director's own) keeps the changes made here.
  Where a changed stage reads differently in the new file than when it was changed, the file may already hold the
  change: Targets then lists that stage among its checks, and the shooter keeps the change or drops it, one
  question a stage. A stage the new file leaves as it was keeps its change without asking.
- **Not only the match director:** the same screen serves a squad's own reading of an unclear brief, a stage's
  positions chosen differently, or a matchbook's mistake found at the stage.
- **A new target** (one put up in place of a damaged one) is added as a stage that names none gets its targets, its
  range found as on 35.3; it is drawn when the screens for adding targets are.

### Extremes, bad input and exceptions

The matchbooks set no limits the station can count on: a match has one stage or forty, a stage one target or a rack
of twenty, a brief two lines or two pages. A file can be written badly, a link can drop, a card can fill. So the
screens hold no number of things as given; they follow a few rules, tried on match files made to break them
(`boards/extremes/`) and on every real matchbook.

**What the screens assumed, and what they do now:**

| Where | Assumed | Now |
|---|---|---|
| The match's first page | 10 stages in two rows, 15 in three; more were not drawn | a fourth row up to 20 (the real long-range books run to 18), each card its number, name and state; past 20, pages, the last card "Later" and the first "Earlier", and the arrows run on across them |
| A stage's targets | 6 rows, then "more: scroll" | rows shrink to 56 px; past what fits, the last row is "8 more targets", a stop for the ring and a button, and the table scrolls |
| The shot order | 5 cards in a row, 10 in two | past 10, nine cards and a tenth, "14 more shots", that opens the whole order as a list |
| A stage's name | one line at 32 px | 32, then 28, then two lines, then cut with "…" and the whole name first in the brief |
| Holds | the drawn table held its last value past 225 m and its first under 50 m | holds only where the resolver can stand behind them for the rifle in use: past its reach "Beyond TAC22-16" (the rifle by name), a tag across Drop and Wind; nearer than the zero a drop below it ("-0.3") |
| The rifle's card | a stage fits one card | targets with the same holds share a row; a stage that still needs more rows than the card takes (10, 12 or 15) says so with a tag before the stage, and is never sent in parts |

**Read leniently, written strictly.** The schema is the writer's check: an agent's file must pass it. The station
reads whatever it can use and says what it could not:
- Not a match file at all (not JSON, no `format`, a later major version): refused whole, with the first problem and
  where it is ("line 212: a comma is missing"), and nothing on the station changed.
- Something this station does not know (a field from a later minor version), or a field not of its kind (a word where a
  number goes): read without it, named with its place in the file to the agent, and Targets says so.
- One stage it cannot plan (a shot naming a target the stage lacks, a stage with no number): that stage alone reads
  "Can't be planned" with the reason, its brief still shown; the rest of the match works.
- Two stages with one number, a gap, stages out of order: kept as the file has them, sorted by number, and listed among
  the checks. A range of 0 or 5000 m: kept as written, listed, and no holds.
- Text of any length is kept whole; its box scrolls.

**Typed values are checked as they are typed**, against what the value can mean (a range 1 to 3000 m, pressure 300 to
1100 hPa, temperature -40 to 60 °C, wind 0 to 30 m/s). Outside, the value is not taken, the field says the limit in
amber, and the typed digits stay to be corrected.

**An exception says what happened, what it costs and what to do,** on the screen where it matters, with a tag; red only
for what loses data. It clears by itself when its cause goes. All of them stand together on the match's first page in
one row ("2 things to check"), which opens the list Targets shows.

| What happens | What the station does |
|---|---|
| A build without the ballistic resolver | No Drop or Wind anywhere; the first page says once that holds need the resolver. Matches, ranges, courses of fire and the link to the unit all work |
| No rifle in use | Holds read "No rifle"; Rifles has a tag |
| The Kestrel goes quiet | The last reading stays, its age tagged past 10 minutes; holds say how old the weather is |
| The clock is not set | Times are left out ("On the rifle", not "On the rifle 08:42") until it is set |
| No card, a full card, a write that fails | Said where it matters; what was to be saved stays in memory and is saved when the card is back; never half a file |
| The unit's link drops during Send | The stage stays "Not on the rifle" and Send is offered again; the unit takes a stage only on Pull, so nothing half-arrives |
| The keyboard fails | The screen's keypad (above) |
| The battery runs low | The minutes left; everything kept is already on the card |

### The agent's interface

The owner's agent writes the match file from the matchbook, puts it on the station, and keeps the record of the
match with the shooter: [agent.md](agent.md) designs it on paper, and [agent_guide.md](agent_guide.md) is the guide
the station would serve. In short:
- **Its use cases mapped first:** 17 sentences a shooter will say, in three groups (decode, upload, the bookkeeping),
  each marked on record, a proposal or new, with the 48 real files' counts beside them (107 of 450 stages lack some
  range, 32 name no target, the writers left 1588 notes).
- **The agent decodes, the station reads:** the station serves the format and the writer's rules, and answers a match
  file with its reading, what must not be missed first; measured on the 48 files by a prototype, 0.5 to 3.8 KB.
- **The match file is what the match publishes; the record is the rest.** A corrected matchbook or a range card the
  match director posts is a new edition of the match file. What the shooter learns, chooses and does is the
  station's record beside it, changed by asking the station, never by writing it on the card. No scores or results:
  the station is for preparation.
- **Three doors, one guide:** the station over Wi-Fi, its card (the guide at its root) and the project's page on
  GitHub, for an agent in the cloud that cannot reach the home network.
- **Each path with one job;** every write whole and with a way back (a match file an agent replaces or removes is kept in
  `matches/removed/`, a stage's additions answered with what was there before); nothing deleted for good and nothing
  sent to the rifle over Wi-Fi; one error body; the log says who did each thing. An event list, a stage's pictures and
  the days of weather were served too until 2026-12-23: no screen showed them, and nobody had asked for them.
- **Reachable at home:** recommended, the station keeps Wi-Fi while on USB power, and on battery while Targets or
  Settings, Wi-Fi is open, which settles 35.12's open question. No PIN, as the unit's remote control has none.
- **Rehearsed before it is built** (step 4b), on a PC stand-in, by agents that know nothing, with the owner's real
  matchbooks. The decode, which needs no station, was tried already: a small model given only the card's guide and a
  real rimfire matchbook wrote a file whose every range matches the paper, and told the shooter what to check; the
  plate sizes it left in words changed the reading and the guide (agent.md, Tried already). Then, on format 2, three
  other kinds: all three files pass, a pistol stage drawn recognisably from its sheet once the guide said to copy walls
  and fault lines and to keep the matchbook's counts.

### Storage: the microSD card

The card holds what the user makes, as plain files a PC or an agent can read; the internal flash holds the firmware
and the settings, as on the unit.

```
matches/<date>_<name>/match.json   a match file, as it came; never changed by the station
matches/<date>_<name>/plan.json     what the shooter added to it: ranges, each target's direction (typed or aimed)
                                    and inclination, north (how and when it was set), winds, changes at the match,
                                    how each stage is to be shot, what went to the rifle
rifles/<name>.json                  a rifle: the Kestrel's 430-byte record, which is the rifle, and its values as
                                    read from it, for reading only; where it came from, when it was last used; one
                                    file each, no limit
matches/removed/<name>.<time>/     a match an agent replaced by a corrected edition or removed, with its record
agent.md  match.schema.json         the agent's guide and the match file's format, as the firmware has them
log/<date>.txt                      the station's own log: its starts, what was done to the matches and by whom, the
                                    Kestrel and Wi-Fi coming and going
```

- **Readable by anyone:** JSON, named by date, so a day's match, the wind each stage was sent in and what was sent can be read and
  checked on a PC after the match, or given back to an agent.
- **Written so a power cut loses nothing kept:** each file is written whole under a new name and then renamed over the
  old (the NP-F550 battery is removable, and comes out). The log is appended a line at a time.
- **No card:** the station says so on its first page and on Targets, and runs with the weather and the rifles in
  use from its flash; nothing is lost when the card comes back. It does not format a card by itself.
- **Room:** a match file is a few tens of kilobytes, the log less. Any card holds
  years of them; nothing is deleted by the station.
- **The rifles** keep their Kestrel record as the unit does (ADR-023), one file each, so the station is not held to the
  unit's six.

### The link between the unit, the station and the timer

The three devices talk over one link of our own, the **OWMC link**. [link.md](link.md) defines it: the radio, the
messages, and what each kind of device tells and can be asked. It takes the place of three plans: the station playing
a Kestrel to the unit (step 6, as first written), the StopWatch on "the unit's Bluetooth service" (ADR-036), and a
link still to be made between the station and the timer (step 8). What is decided, and why:

- **Each device does its own job alone,** and a link only adds to it. With nothing linked the unit levels, times and
  shows its card, the timer times, and the station plans.
- **Any two link directly; no device is the centre.** This is what "mesh" comes to here. Every use on the boards is
  between two devices a few metres apart, so nothing is passed on through a third, and nothing is broadcast. With the
  station away, the timer and the unit work together as the Companion (the owner, 2026-12-19).
- **Bluetooth LE, and no Wi-Fi in the field** (the owner, 2026-12-19: power). ESP-NOW was weighed and left: it is the
  Wi-Fi radio with its receiver kept on, the Tab5's C6 would need a firmware that is not Espressif's, and nothing
  outside our three devices could ever join. Wi-Fi stays for match files, at home.
- **Who reaches out:** the station reaches for the timer and the unit, and the timer for the unit. The unit only
  waits to be reached. Searching costs more than waiting, so the bigger battery searches.
- **A device is of a kind:** `rifle` (the unit), `station`, `timer`, later `sensor`. A kind is a contract: what a
  device of that kind tells, and what it can be asked. A device of another maker belongs to one of the kinds (the
  owner, 2026-12-19) and joins through an adapter that keeps the contract; the station's Kestrel reader is the first.
  None is built now.
- **Every shared thing has one owner.** The owner tells it, whole, to whoever wants it, at each connection and at
  each change; the others ask the owner to change it. So a dropped link loses nothing, and two screens disagree no
  longer than the link is down.

  | Thing | Owner | Taken by |
  |---|---|---|
  | `stage`: the rifle's rows and the stage's time, as sent | station | the unit (on Pull), the timer (the time) |
  | `card`: its size, its rows' names, the stage it holds | unit | station |
  | `countdown`: the unit's stage timer | unit | timer (the Companion) |
  | `heading`: the bore's bearing | unit | station (Line up with the rifle) |
  | `run`: a run's beep, shots and calls | timer | station |
  | `shooter`: who shoots next | station | timer |

- **The stage's time has one path.** The station gives it to the unit with the dope. A timer linked to a unit follows
  the unit's `countdown`; only a timer with no unit takes the time from the station's `stage`. So the unit and the
  timer cannot show two times.
- **With no station the dope stays the unit's:** by hand, a Kestrel pull, its own resolver. The timer has no rifle, no
  weather and no room to show a hold, so it is given none to work out (the owner asked, as a perhaps, 2026-12-19).
- **Messages are lines of JSON:** `hello`, `want`, `tell`, `ask`, `ok`, `no`. A person or an agent can read a capture,
  both projects already read JSON, and a stage is about 1 KB. Unknown keys are skipped, so a newer device can say
  more to an older one.
- **Linked once, by a person at both ends:** picked from a list on the device that reaches out, then **Link** or
  **Not now** on the device reached (board 36.7's question, the same for every pair). Bluetooth's own pairing keeps
  the bond and encrypts the link; before it, a device answers only who it is.
- **A moment is sent as a moment,** on the sender's clock with the sender's "now" beside it, so the timer's beep
  starts the unit's countdown back-dated. The lateness left is measured against the Companion's 0.1 s.
- **It carries no files:** match files stay on Wi-Fi at home and on the card; firmware is not in scope (the owner).

**What changes from the first plan:**
- **The station does not play a Kestrel to the unit.** A Target Card carries no stage time, the Kestrel's side of the
  HUD link was never written here, and a real Kestrel paired with the unit would compete for it. This reverses the
  choice of 2026-12-17 (the Kestrel's protocol, the unit as the station's HUD); the owner, 2026-12-19, has no strong
  opinion on the Kestrel's protocol between our own devices. The Kestrel's protocol stays where a Kestrel or its app
  is on the other end: the station reads a Kestrel, a unit with no station pulls from one as today, and the station
  plays a Kestrel to take rifles from the Kestrel LiNK app (the owner, 2026-12-19 and 2026-12-21), as the unit does
  (ADR-027 step 5).
- **The unit's Stream following the station's current target,** which came free with the Kestrel's link, is not
  carried: the owner's use is the dope and the time. It would be one more thing to tell, when wanted.
- **The unit does change:** its Pull gains the station as a source, and it asks before it links.

**On the unit** (settled in step 6, measured first):
- **Bluetooth has one owner,** `components/bt_host`. The Kestrel's jobs and the link are two users of one stack, on the unit
  and on the station, with room for a station (or a rifle), a timer and a Kestrel. What there is one of is shared there:
  advertising, turn about, and seeking. A job that needs a table of services of its own (a Kestrel to the phone app) has
  the stack alone, and the link comes back after it.
- **The link is open while the unit is awake and has a device linked,** and closed while it idles, as its radios are
  today: a dark rifle is not expected to answer (the owner, 2026-12-19). Should that change, it is a change to the
  unit's firmware, not to the protocol, which needs no standing link. A unit with nothing linked never starts
  Bluetooth for it: a shooter with no station and no timer pays nothing.
- **Its memory comes first.** With Stream's Bluetooth up, `layer_tour`'s mark fails today. Free internal RAM and the
  largest DMA block are measured with the link open before anything is built on it. If the mark fails, the unit
  opens the link only for a job (Pull, an armed timer, a linking page), which the protocol allows.
- **The link advertises from an address of its own,** as the receive from the Kestrel app does, so a Kestrel
  paired with the unit as its HUD does not take it.
- **Its screens** are board 35.27: the question before a station links, the Station row in Settings, what Pull says while
  a station is linked, and the stage's time on the timer.

**Shared code:** `components/owmc_link`, with no Bluetooth, no task and no allocation in it, as `kestrel_link`: lines
in and out, messages built and read. The unit, the station and later the timer each add a service that owns the
Bluetooth side. `tools/link/link_run.py` plays a station or a timer from a PC, so the unit's side is proven before a
Tab5 or a StopWatch is at hand.

**Boards brought in line** (2026-12-19): 35.12's Links page paired by "hold the device's own pairing button"; it now
pairs as the link does, by a pick and a question. ADR-036's README and its boards 36.6, 36.7 and 36.9 connected the
StopWatch "only while the unit's timer is armed or running"; two linked devices now stay connected while both are
awake. Board 35.2 stays as drawn: a dark rifle is not reached, so it reads **Rifle not connected**, with **Try
again**.

### 4. The station's skeleton, built without the device

`devices/station/` as laid out in step 1: it builds for the ESP32-P4 with the Tab5's board package and ESP-Hosted,
starts LVGL, and draws the left rail and an empty Match page. CI builds it next to the unit. The resolver's switch
moves into `cmake/device.cmake`, and the unit's build is checked to be unchanged (the same version string, and
`sdkconfig` the same).

The skeleton was first built as `station/` beside the unit at the root, with the switch in `cmake/resolver.cmake`.
On 2026-12-20 both devices moved under `devices/` (step 1), and the unit's image was compared before and after.

### 4b. The agent's interface, rehearsed on a PC

`tools/station_api/station_api.py` serves the interface of [agent.md](agent.md) from a folder laid out as the card,
with the guide and the schemas the firmware will compile in, and no resolver. Fresh agents, each in an empty folder
with `curl` and a shooter's sentence, put three of the owner's real matchbooks on it and keep their records, as
agent.md lays out. What they trip on changes the interface or the guide, never the sentence they are given. Done when
no agent is stopped, none acts on a false belief, every number the station would use from their files matches the
paper, and every error in the matchbook (listed from the paper before the run) reaches the shooter and the file's
`errors`. Passed 2026-12-20 on the first three, and 2026-12-23 on the errors; what the agents found and what changed is
in agent.md.

### 4c. The match's screens, built and drawn on a PC

`devices/station/components/match` (the match file read) and the station's pages build on a PC with `tools/sim` and draw any
page of a match file to a picture (the first renderer done 2026-12-19, for format 2; the pages to the boards since).
Every change to the format or the rules is drawn here first, on the samples and the owner's 48 files, and looked at.
Each page was built to its board and looked at beside it (2026-12-20): boards 35.1 to 35.11, the files written to
break the rules (`tools/sim/samples/extremes_*`), the motion at its moments (`--settle`), and both girls' skins.

Checked again after the move under `devices/` (2026-12-20), each screen of 35.1 to 35.10 beside its board, cut from
the board at the same scale and measured, in all three skins: the canvas's boards are the scripts' own, byte for
byte. The match page's stage cards were 6 to 8 px low inside the card (the name took LVGL's 39 px line, not the
board's 34; the state's words sat in a shorter block than the board's), and a card of the four-row match wrapped a
name the board fits on one line; both now within 2 px of the boards. What still differs, on purpose:
- the course of fire's preview shows the brief's own first lines, where boards 35.2 and 35.8 draw a shorter text
  than the brief they print in full; on a changed stage it shows three lines and the change's note whole, where 35.7
  cuts the note mid-line;
- the key line says what Enter does there ("send again", "try again"), where 35.7 and 35.9 say "send to the rifle";
- a file that can't be read says where it stops making sense, not why (35.9: "a comma is missing"): the station's
  reader knows only where;
- a three-row match's cards say their state without a range strip, which the renderer draws across a two-line name.

The boards name these, but draw no screen for them, so they are not built: each is drawn and approved first.
- **A value typed in place:** the weather by hand (35.4, "tap a value to type it"); a rifle's values until 2026-12-21,
  when a rifle became the Kestrel's record.
- **Words typed:** Rename (35.5, until 2026-12-21), on the screen's text keyboard. The change's reason is a choice of four, the last
  "Other" (it read "Other: type it" until 2026-12-20, when nothing could be typed there).
- **Add a rifle** (35.5): from a Kestrel 5700 or the Kestrel LiNK app (typed and a file on the card until 2026-12-21).
- **The question before what can't be undone:** Remove (35.5) and As printed (35.7) ask first; neither
  asks yet, and As printed puts the stage back at once. Both ask since step 4d, in 35.18's dialog.

### 4d. The screens again, in 35.18's frame

The station's pages, built to the old boards in step 4c, rebuilt in the frame, one change at a time, each drawn on a
PC beside its board in the three skins: the frame first (its sizes, the rail from the page's actions, the status
lines from the foot, the title line, the backdrop and the rail's glass or her picture, kept small in flash and
stretched once into PSRAM), with the moves between pages (the first page the root, Back, Esc and Enter); then the
pages in the tree's order (the first page, 35.1, 35.6, 35.2, 35.10, 35.3, 35.7, 35.4, 35.5, the Skin row of 35.12),
the extremes (35.9) and the motion (35.11); 35.18's own parts (the dialog over the blurred page, the floating numpad
and keyboard, the drop-down, typing in place) where a page first needs one. Done when every page draws within 2 px of
its board in each skin, the extremes' files draw as 35.9 does, and the Tab5 build is clean.

Built 2026-12-20. Every page above drawn on the PC beside its board: all of them in Standard, the stage, first page
and settings in Claude's skin, the load page, the numpad and the dialog in DeepSeek's; the frame's parts, the rail's
words and her trim, and the stage table's rows brought within 2 px; what still differs is the fonts' drawing and the
sample data. The old rail of four parts, the line of keys, the one-line words with her face and her picture on the
empty Match page went with the old frame: in her skins the rail is her picture. The extremes' files draw as 35.9 does.
The Tab5 build is clean (GCC warned on four calls the PC's compiler let pass). Where the firmware is not the board yet:
- How to shoot stays on the rail after a stage is sent: the run's own pages (35.15, 35.16) are proposals.
- The plan's shot rows keep a fill: each is tapped to switch between dialling and holding.
- North from the rifle waits for the rifle's link. (The wind row's Read did nothing either until 2026-12-22.)
- Rifles: no Add a rifle and no Edit (its page is not drawn), so nothing to remove or duplicate from there.
- A stage that cannot be planned has no How to shoot. (The match's Next skips it since 2026-12-22.)
- Weather typed by hand is not typed yet (as in step 4c). Built 2026-12-22: a value by hand is a card, typed in place
  or on the numpad, whose minus reads N / S for the latitude; its limits are the unit's.

### 5. On a Tab5: the first hour

The cheapest checks that would show the layout or the split wrong, in this order:
- The P4's revision, and whether ESP-IDF 6.1.1 starts it and runs the screen and touch.
- The C6's ESP-Hosted version against the P4's. If they differ, the C6 is updated from the P4 over ESP-Hosted.
- Bluetooth through the C6: a scan finds the Kestrel, and one read of its weather succeeds and is timed against the
  unit's.
- Three Bluetooth links at once through the C6: the station connected out to the Kestrel and to two units, which
  stand in for the unit's and the timer's side of the link until it is built.
- Wi-Fi joins a network, and the station is found as `owmc-station-<n>.local`.
- The screen in landscape: the panel's own orientation, and how smoothly the match page scrolls.
- The microSD card mounts, and a file written whole and renamed survives the battery pulled mid-write.
- The keyboard in Normal mode: every key's row and column as its firmware's map says, a press and a release, a key held.
  The owner's gloves on its keys and on the screen, and drops of water on the screen: what the touch reports.

Ready before the Tab5 came (2026-12-21), so the first hour is spent on these checks:
- **Two images**, one for each family of P4 (ESP-IDF builds for one or the other): revisions below 3, as the repository
  builds, and 3 and later. The P4's revision, read before flashing, picks one.
- **It starts with what is there:** without a card, a screen or an answering C6 the station starts all the same and says
  what it lacks. The C6 is powered and ESP-Hosted brought up after the screen, on a task of its own, with ESP-Hosted's
  own Tab5 pins; a C6 that does not answer never restarts the P4. ESP-Hosted 3.x talks to a C6 that still has its 2.x
  firmware (ESP-Hosted's migration guide).
- **The remote control on the USB-C port** (`main/tools/st_remote.c`), in the unit's protocol, so `rc_run.py` drives
  both: `state` (the version, the P4's revision, the screen, the card, the free memory, the C6), `snap`, `tap`, `key`,
  `open`, `rot`, `ls`, `lastreset`, `reboot`. Its commands are the station's own; the reader, the step into the LVGL
  task and the tap's pointer are the unit's (`components/rc_core`).
- **The screen's way up is set, not built in:** the panel stands 720 × 1280 and is turned 90 degrees; `rot 3` turns it
  the other way, and the setting is kept.

**The screen on the first Tab5** (2026-12-21): the owner found it slow. Measured with the remote control's `perf` (each
frame's time, in the LVGL task) and `swipe`: a new page took 190–210 ms to draw and a scroll 44 ms a frame. The time
went on drawing, on one core, and on turning each part drawn to the panel's portrait: the CPU, or the PPA in its port's
way, wrote a turned copy into PSRAM and the DMA then copied it into the frame buffer, about 53 ms a frame while LVGL
waited. Now (as Espressif advises for the P4, and as the espp Tab5 package does):
- the PPA turns each part straight into the panel's frame buffer, and LVGL draws the next part meanwhile
  (`main/board/st_display_esp.c`). The panel's frame buffer was checked against LVGL's drawing, pixel by pixel, in both
  ways up: no difference;
- LVGL draws on both cores (two draw units on FreeRTOS), the L2 cache in 128-byte lines, a frame every 15 ms.

A new page now draws in 80–115 ms (its build 15–35 ms before), a scroll frame in 22 ms (about 44 a second, 30 before).
Tried and left out: the C library's copies (no gain); a 256 KB L2 cache (pages twice as slow: it takes the internal
RAM the C6's link needs); draw buffers in internal RAM (too little of it). The rest of a page's time is LVGL's own
drawing: every picture on the screen together took about 40 ms of it, the page's picture alone (the wash under the
whole screen) 15-22 ms of a new page (68-86 ms without it) and 5 ms of a scroll frame (17.5). The owner, on the Tab5:
a scroll now smooth; a new
page still slow, accepted for now. If it is taken up again, the page's picture is the next part to cut.

**Landscape drawn natively, without the turn?** (the owner, 2026-12-21: the station never turns to portrait). Measured
with the drawing alone, nothing sent to the panel: a new page 87-103 ms (90-105 with the PPA's turn), a scroll frame
18 ms (22.6). The turn costs a page nothing and a scroll frame about 4 ms, LVGL waiting on the PPA's last small part:
all that drawing natively could win. It would cost much more: the panel (MIPI-DSI, video mode) scans 720-pixel lines
with no frame memory of its own, so its frame buffer stays portrait whatever is drawn; drawing into it turned means
LVGL laying out, clipping, scrolling and touching in turned coordinates, which its renderer does not do (turned fonts
and pictures are the small part), a patch carried through every LVGL upgrade, and the station's pages no longer the
PC's. Kept: the PPA's turn.

**The page's picture, in each skin:** every skin has one, stretched from 160 × 90 to the screen: on Standard a picture
blurred and washed 80% toward the page's near-white; in Claude's and DeepSeek's, her rail picture blurred and washed
86% into her paper colour, so the page carries her tint. Without it each is its flat page colour; the rail (Standard's
glass, her own picture) is another picture and stays.

**The frame kept from page to page** (the owner, 2026-12-21: "fragment the draw area so each area only update when
needed"). Every page, and every page made again in place (a tap, new data), deleted the whole screen and made it
again, so LVGL drew all of it. Now the frame's parts are kept under the page (`st_frame`): the picture, the rail, each
status line, the title line and each rail action, each made again only when what it shows changes; a page's own
objects are deleted one by one, so only their areas are drawn again. The status lines follow their state between
pages too (once a second), so they no longer go stale. On the PC every page in the three skins draws as before, pixel
for pixel; `sim.py --snap` now also keeps the screen as the redraws leave it and names any part not drawn again
(`stale`). On the Tab5, against a new page in full (87-105 ms): Home 35-63 ms, Settings 73 ms, Weather 93 ms, the same
page made again 48 ms; a scroll unchanged (22.5 ms); three rounds of every page, the worst frame 53-90 ms (82-114),
no restart. The keys and touch reach the rail's actions kept from the page before.

**A tap draws what it changed** (step 2, 2026-12-21). A page may be made of parts (`st_nav_part`), each by its own
piece of the page's build, one way to show each state as before; a tap makes again only the parts it changed, and only
they are drawn. Built on the Change page (each tap remakes its row: the targets, the shot order, the picked shot, why,
the rail) and the screen's keyboard (its words as typed; Aa changes its letters in place). Two causes of whole-screen
redraws found and removed on the way: LVGL keeps 32 areas to draw again and past that draws the screen, and each new
object marked twice more than it needs (where it starts, at its parent's corner, and where it moved from): parts and
the frame's changes are now made with their parent hidden and each object marked once where it ends (`st_quiet_*`).
And a blurred widget is drawn again whole for any change within it (LVGL): the glass of the keyboard, the numpad and
the dialog was blurred, so each key drew the whole screen; the owner: "If the full screen blur is costly then I'm happy
to remove". Without the blur the page's words read through it, so the glass is solid now; the dialog's veil kept its
blur until 2026-12-22 (below). On the PC, on the Change page a tap draws 10-28% of the screen (all of it before); every page and every tap
draws as the old build did, but the keyboard's solid glass. On the Tab5, the screen's keyboard: a letter 46 ms (225),
Aa 57 ms (257), opening it 71 ms (255); three rounds of every page, the worst frame 34-94 ms, no restart. The wind on
Stage, Plan and Match was left as it is: what the wind changes there is most of the stage's table, so a part would draw
nearly what the page draws now. The Change page's timing on the Tab5 waits for a match on its card.

**No tap lost** (the owner, 2026-12-21: "your virtual keyboard seems oddly not responsive"). The port read the touch in
LVGL's task, once for each of the controller's reports and as it stood then: a tap that began and ended while LVGL
drew was read as a finger already up, and lost. The touch is now read in its own task at each report (the
controller's interrupt) and each press, move and release queued; LVGL takes the queue in order, several in one read
(`board/st_touch_esp.c`). On the Tab5, `touch burst` queues taps as the task queues a finger's: 25 Deletes then 15
letters, each tap 10 ms down and 10 ms apart while each redraw took 47 ms, typed 15 letters; no sample dropped. The owner then
typed on it: 123 presses read, all taken by LVGL. A held Delete on the screen's keyboard steps on as a held key on
the keyboard does (`st_on_tap_held`; after 400 ms, then every 80 ms, one setting for both): held 1000 ms on the
Tab5 it took 8 letters, and a tap after it one. So does the numpad's Delete: a number typed makes again the page
under the numpad and the numpad's top (both parts), and its keys stay, held. On the Tab5, North's bearing typed 123,
then Delete held 500 ms left 1; each step drew in 91 ms.

**The Kestrel's weather and wind** (2026-12-22). With the Kestrel picked as the source, the station stays connected to it
as the phone app does and reads its live solution once a second: the unit's Stream (ADR-020), which a device may now
ask to run in phone mode (`kestrel_stream_as_phone`); the unit does not. A search or a read of its guns has the radio
first. The phone app can't connect to that Kestrel meanwhile: By hand lets it go. A Kestrel tells the wind set on it,
so the same wind told again is no reading; the wind in use is the average of the window's readings, their strongest
gust, and with none in the window the last one stands. The Kestrel's wind is always taken as its side of the line it was
read against, put on T1's line, as the unit does (since 2026-12-29 the stream's too, not only Read's).

**The keyboard, the sound and Wi-Fi on the first Tab5** (2026-12-21):
- The beep sounds, both tones heard.
- The keyboard answers on Ext.Port1's own I2C bus (GPIO 0 and 1, its interrupt on 50, firmware 1) and is read in
  Normal mode (`services/st_keyboard_esp.c`, the protocol and key map from the keyboard's own firmware, M5Stack's,
  MIT). The owner typed the arrows, a held arrow, Enter, Esc, Backspace, digits and letters: each key's row and column
  as the map says, the ring moved, Enter and Esc did what they do. The keys pressed before the station reads it are
  dropped (the first build took 32 old presses and walked to Load). A held arrow, `+`, `-` or Backspace repeats; a
  key held 10 s or more than 20 presses in a second stops the reading until every key is let go, as above.
- Its two lights are the station's (the owner, 2026-12-21: charging and the radios): one the power, green while
  charging, a slow red blink at 15% or less on the battery, fast at 5%; the other the radios, blue blinking while
  Bluetooth works, cyan while Wi-Fi is connected, blinking while it connects or waits to be set up. From 2026-12-23 the
  first wears the skin's colour while it has nothing to say of the power (the owner: one to match the theme), dark with
  the screen.
- Wi-Fi set up from the phone (ESP SoftAP Prov): connected, and found as `owmc-station-4884066.local`.
- The update over the air from `scripts/ota_host.py --device station` (`--force`: a build between releases is offered
  only so, the station comparing the release's number alone): 6.1 MB in 13 s, installed, restarted. The first try
  fell back: the new firmware put its radio on the C6 at its first start and restarted while still proving itself,
  its keep asked of a check not yet started. Every new version carries another radio (its image holds the version),
  so no update could be kept. Now a firmware proves itself on the radio the C6 runs and puts its own on at the next
  start, once kept. The same build installed over itself was kept after its minute, the host answering. A newer
  build (another radio) then: installed, started pending on the C6's radio as it was, kept after its minute, and at
  the next start put its radio on the C6 and restarted once, still on it.
- Seen once and not again: the restart right after the first install ended in a crash (its build's ELF not kept to
  read it); two installs since restarted cleanly. And an offer stands until it is installed: a host that changes its
  build meanwhile has its new image installed under the old offer's version (a test's case, not a release's).

### 6. End to end: one stage from the station to the dope card

A rifle fetched from the Kestrel, the weather from the Kestrel or typed, and the rimfire match loaded from its match
file, sent over Wi-Fi. One stage's holds are worked out on the station and arrive on the unit's dope card, with the
stage's time on its timer.

**The rifle: the Kestrel's record, as on the unit** (the owner, 2026-12-21). The station keeps each rifle as the
Kestrel's record and gives the resolver that record, as the unit does, so the resolver's interface does not change.
The unit's code does it already, and is shared rather than copied: the parts the station needs move from the unit's
`main/` into `components/` in the change that first needs them (the Kestrel's protocol is there already,
`kestrel_link`). In this order, each proven before the next:
1. **From a Kestrel 5700**, as the unit's Kestrel 5700 page (ADR-027 step 6): the Kestrel's guns a list in its order,
   the selected one ticked, Keep keeps the ticked ones; one with a kept rifle's name replaces it, the old one going to
   Removed. The station has no limit of six.
2. **From the Kestrel LiNK app,** as the unit's waiting page (ADR-027 step 5): the station advertising as a meter while
   the page is open, Override or Append as picked in the app.
3. **Its holds:** the rifle in use given to the resolver, the dope worked out on the station and sent to the rifle.
   Its first change (the owner, 2026-12-21): the unit's care of the resolver moves out of `ballistics.c` into the
   shared part, and both devices use it. The resolver holds one rifle for every solve, so one task talks to it at a
   time, and a gun only looked at (a Kestrel's guns listed) leaves the rifle in use in it. Built and proven 2026-12-22:
   on a unit every hold as before, then the station's holds on it, equal to the unit's (progress.md).

Built before the Tab5 came (2026-12-21), proven on a PC and, for the shared code, on a unit:
- **The card:** every file the station keeps is written whole under a new name and then takes the old one's place, and
  a read finishes a swap a power cut interrupted (`st_card`; each cut case tried on a PC). Folders are listed with no
  limit.
- **A rifle's file** (`rifles/<name>.json`): the Kestrel's record in hex, where it came from, when added and used, and
  its values as the resolver read them when it was kept. A real Kestrel gun with its own drag curve was kept through the
  station's code and the resolver on a PC, its record read back byte for byte; its drag reads "Custom curve".
- **The Kestrel service, the unit's,** moved into `components/` with a port each device fills in, and the settings'
  storage with it (`common`). On the unit after the move: a search, a pull and a read of the guns from the Kestrel
  emulator. On the station it runs in phone mode, its controller the C6's over ESP-Hosted; whether the C6's firmware
  carries Bluetooth is seen on the first Tab5.
- **Add a rifle, Kestrel 5700 and Kestrel LiNK** as 35.5 draws them. With no Kestrel picked, the Kestrel 5700 page
  first lists the Kestrels near to pick from, which no board draws yet. The app's Override takes the
  place of the kept rifles, as on the unit.

**The station's own hardware** (the owner, 2026-12-21). What M5Stack's own library has for the Tab5, on its internal
I2C bus: the INA226 at 0x41 with a 5 mOhm shunt, the RX8130CE clock at 0x32, the second I/O expander at 0x44 (the
charger's enable, its 1 A select, the USB-A port's 5 V, the power-off line) and the BMI270 at 0x68. Built to Settings'
proposal form (35.12) ahead of its board, so the owner can try it on the Tab5; the board follows what the owner keeps:
- **Screen:** the skin, the brightness, and sleep after a time untouched; the touch that wakes it does nothing else. The
  light fades as the unit's does (ADR-031; the owner, 2026-12-22): out in 0.6 s, in within 0.25 s from the moment the
  finger lands, at the start and to a new brightness too; a touch while it fades out turns it round and presses nothing.
  Out along a curve, most of the light first; in along a straight line since 2026-12-23, when the owner found the curve
  made waking worse: half the light came only after 0.18 s, and the rest in a rush. Stepped by the station every 5 ms:
  the P4's own curve fade ran past the top at its first use after a start and began again from the bottom, over and over.
- **Sound:** a beep on the speaker, its volume.
- **Power:** the battery's charge from its voltage (3.3 to 4.15 V a cell), its voltage and current, the charger at
  0.5 A (the default: less heat in the case) or 1 A, the USB-A port's 5 V for the keyboard, Switch off (asks first).
- **Motion sensor:** the back's inclination from gravity, the turn since start from the gyroscope, and the gyroscope's
  zero held still. It is one source behind one interface, so the GNSS module's BMI270 and compass take the Tab5's place
  when it is fitted; the module, its GNSS and its barometer come with a later ADR.
- **This station:** the date and time (kept by the clock chip in UTC, shown in New Zealand time; set from the
  internet, `pool.ntp.org`, once Wi-Fi is up and every hour after, since 2026-12-22), the version, the card's free room.
- **The camera** has no job on the station yet, so it is left unpowered.
- To check on the first Tab5: the sign of the battery's current, the BMI270's axes against the station's, the clock
  keeping its time over a power-off.

**Wi-Fi and the update, as the unit's** (the owner, 2026-12-21). The unit's Wi-Fi service and the engine of its update
(its sources, its manifest, its tasks, and the check a firmware passes before it is kept, ADR-029) are shared in
`components/`, each device filling in a port; the unit keeps its own screens. On the unit after the move: a check
answered by the release, then the local host's build offered, installed, restarted, and kept after its minute.
- **The station's own manifest,** `station_manifest.json`, on the local host (`ota_host.py --device station`) and the
  release, so no device is ever offered another's firmware. A release carries the station's files beside the unit's.
- **Wi-Fi set up as on the unit:** the phone's provisioning app, from a code shown in Settings, Wi-Fi and update. The
  station is `owmc-station-<n>.local`.
- **The C6's radio is ours:** ESP-Hosted's co-processor with Wi-Fi and Bluetooth's controller (`devices/station/radio`),
  at exactly the station's ESP-Hosted version, built with the station and carried inside its image (1.4 MB). At start
  the station puts it on a C6 that runs another, once, and restarts; an image that fails twice is not tried again, and
  `state` says so. So a station flashed over USB or updated over the air brings its C6 with it, and its Bluetooth does
  not hang on what the C6 shipped with. A station firmware still proving itself is kept before that restart: it reached
  the C6, and a fall-back there would take the C6's radio back too.
- What only the Tab5 shows: whether the C6's factory firmware takes an image over ESP-Hosted (its version, and a second
  slot as large as the radio). If it does not, the station runs on the factory radio, and the C6 needs flashing by its
  own pins.

**How the stage reaches the unit: the OWMC link** (above, and [link.md](link.md); the owner, 2026-12-19). In this
order, each proven before the next:
1. **Measured on a unit, before any of it:** Bluetooth up while the unit is awake, with two devices connected: free
   internal RAM and the largest DMA block against the build before, `state_change`, and `layer_tour` with its memory
   mark. And the owner's Kestrel still taking the unit as its HUD with one more service beside the HUD's.
2. **The unit's screens for it,** drawn on board 35.18 and approved.
3. **The link's shared part and the unit's side,** proven with a PC as the station (`tools/link/link_run.py`): linked
   once, with the question answered on the unit; a stage sent; Pull puts its rows on the card and its time on the
   timer; the PC is told which stage the card holds. The Kestrel's pulls and Stream work as before.
4. **The station's side, on a Tab5:** it finds and links its unit, and **Send to the rifle** makes the stage its
   `stage`. The unit takes it when Pull is pressed on it, and the station then says when ("On the rifle 08:42").

- **A stage sent waits on the station,** and is told again whenever the unit connects, so a link that drops between
  Send and Pull loses nothing. A unit that is dark is not reached: the station reads **Rifle not connected**, with
  **Try again**, as board 35.2 draws it.
- **The card's size and its rows' names come from the unit** (`card`) at each connection: never set twice (35.12).
- **Two kinds of link at once from the station:** the OWMC link to the unit, and the Kestrel's own to the real
  Kestrel, as a phone (its weather). Both are the station connecting out, which NimBLE allows; that it holds them,
  and a third for the timer, through ESP-Hosted is checked in step 5.
- **The agent's part** (agent.md, What is built when): every path the served guide names, from one code
  (`st_api.c`) that the Tab5 serves and the PC stand-in asks, so the guide is true on both. The rimfire match is
  sent by an agent, and the firmware answers the requests of step 4b's rehearsal as the stand-in did.
- **To settle in this step:** what drops the link most (the unit idle, or off), so **Rifle not connected** says what
  to do; and how long a unit that wakes takes to be connected again.

### 7. The case for the full kit

**What it is for.** The station is held in both hands at about 40 cm, thumbs on the keys, or laid flat on a bag (step
3); on a tripod is a later mode. The case makes the Tab5, its battery, the keyboard and the GNSS module one piece for
that: the keyboard and the module are not knocked off, a drop on a range is taken, rain and splashes are kept out of
the ports. What the shooter uses stays open:
- the screen to the edges of its active area, and every key, with gloves;
- the ports on the left edge (USB-C to charge, USB-A, Port A, the jack) and the power button;
- the GNSS antenna's cable, out of the top edge;
- the speaker, through the keyboard's slots; the microphones and the camera on the front.

**Drawn against the parts' model.** The case is drawn in Fusion around `case/station_parts.f3d`, its keep-outs
subtracted, and checked with the `design-for-3dp` skill's checker. What the parts' drawings leave open is measured on
the real kit before the case is printed for keeps (`case/plan.md`, Not known yet).

**The battery stays in.** The Tab5 charges the NP-F550 through its USB-C port while it is switched on (M5Stack's page,
read 2026-12-17), so the owner does not need it removable. A pack run below 6 V must come out and go back in before it
charges again; for that, and a new pack, the case comes off with its eight screws.

**What the research found** (2026-12-17):
- **The keyboard's joint needs something stiff.** Today only its two latch arms and the header's ten pins hold it to
  the Tab5. A case that bends works that joint loose in the hand and loads the pins; TPU 85A or 95A cannot stiffen it.
- **Rugged tablet cases are all built one way:** a hard shell inside, a soft layer outside, thick corners (Griffin,
  CODi, Pelican, Outerfactor, each claiming MIL-STD-810's drop from 4 feet).
- **Waterproof is not within reach at a fair cost.** The kit is open where a case cannot close it: the keys and the
  speaker's slots, the ports, the microphones, the battery's way out. An O-ring seals a closed rigid shell along a
  flat flange, which here would need a window over the screen, a membrane over the keys and a door over the battery.
  And FDM walls are not watertight without a coating (Formlabs, Prusa); no tested IP67 FDM case was found. A clear
  waterproof pouch over the whole station, bought, is the cheaper way to heavy rain.

**The first concept, replaced.** An ASA plate under a stretched TPU 95A sleeve was modelled; the owner judged it too
hard to print. Its sleeve's two lips face each other, so one always prints as an overhang, and a stiff kit is hard to
stretch a TPU ring over.

**The single shell, replaced** (2026-12-18): one ASA box the kit dropped into, with a TPU port door. It left gaps at
the front face and its door stood out of the side.

**The design: a front housing and a back cover** (approved and modelled 2026-12-18 in `case/build_station_case.py`;
[case/plan.md](case/plan.md) has every opening, the fits, how it goes together and prints, and what it takes).
1. **The front housing, ASA:** a skin over the screen's border and the keyboard's frame, with one opening over the
   screen and the keys, and the four walls; printed on its front face. A foam strip under the skin closes the gaps at the
   front. Every side opening of the kit is closed in it but two: USB-C, under a flush TPU 95A door that hangs on a pin
   when open, and the power button, a TPU 95A cap 0.4 mm out of the wall.
2. **The back cover, ASA:** a plate and a block rising inside the housing's walls to the kit's back, solid at a low
   infill, with pockets for the battery and the GNSS module. The kit is screwed to it by the Tab5's six back screw
   holes and the keyboard's two; the housing by six flush countersunk screws through its side walls into brass
   inserts in the cover's block (whatever holds it must stay out of the kit's way in; three ways were built and compared).
   The parting line, a tongue in a groove, has four drains hidden in its V-line.
3. **Splash-resistant, built; sealed, explored.** No IP rating is claimed. The sealed option keeps the same housing
   and adds an O-ring in the groove, a keyboard skin, an acoustic membrane, a breather vent and a coat.
4. **Fit by design, no test prints:** the kit located only by its screws, ASA's shrink taken out of the print files
   (made 0.55% larger across the bed) so the screw holes line up, clearances that hold for the shrink that is left,
   foam and TPU taking up the rest. The kit's unmeasured numbers are parameters at the top of the builder.
5. **Printable as the owner prints, checked by the slicer:** each part sliced in Bambu Studio on the owner's profile
   with supports switched on, to show where they would be needed: nowhere, but the back cover's screw bores, under
   the stacked bridge layers that need none. The assembly is drawn step by step in the plan.

**In this order, with the owner:**
1. Measure the real kit, set the builder's parameters, run it again.
2. Print the case.
3. The case on the real kit, in the owner's hands: the checks under How the unit shows it works.

### 8. What comes next: asked by the owner, planned (2026-12-17)

The owner, happy with the screens so far (2026-12-17), asked to plan the next steps. Asked for: a settings page;
a single target mode without a match, its flow like the unit's; other disciplines, such as IPSC, with no dope but a
stage plan; and the M5Stack StopWatch as an external timer, timing other shooters, like the unit's stage timer,
its connection considered now and its screens later. Where each goes, and its content, are proposals, not yet
approved.

**In this ADR, two boards still to draw, each proposed before it is drawn:**
- **35.12 Settings.** Laid out as the iPad's: the list on the left, the open page on the right. Links (Rifle,
  Kestrel, later the timer: each its state, as on the rail, Pair and Forget); Wi-Fi (the network, the station's name
  for match files); Display (light or dark, brightness, sleep); Keyboard (always the keypad, for gloves); Date and
  time; Storage (the card's space, matches, rifles); Version and update (from GitHub, as the unit). Nothing the unit
  already owns: the rifle's card size (10, 12 or 15 rows) is read from the unit at sync, never set twice.
- **35.13 Practice and the dope card.** A single target needs no new flow: on the unit it is the target card with
  one row, so on the station it is a stage made by hand on 35.3's screens (Add target, range, wind, Send). With no
  match loaded, the Match page offers **Practice**, which opens it. For many ranges at once, a **dope card**: ranges
  from, to and a step, a table of holds with the wind across, as a printed range card; Send puts it on the rifle as
  the card's rows; saved to the card as a picture for printing.
- The owner's approval then covers 35.0 to 35.13.

**Drawn as proposals (2026-12-18).** The owner asked for every feature above mapped on boards, each marked a proposal
and not approved, and for a look at other ballistic calculators first. Drawn on 35.12 to 35.17, in the menu tree
(35.0) in dashed boxes:
- **35.12 Settings** as planned above, in five pages: Links, Wi-Fi, Screen and keys, The card, This station. Keys are
  "as they come" or "keypad always", for gloves. The skin (Standard, Claude or DeepSeek) is on the same page, beside
  Light and Dark.
- **35.13 Practice and the dope card** as planned above (Practice is a list in Targets since 35.30; built 2026-12-23, for the owner to try without being shown;
  what differs from the plan: both stand on the first page, with a match or without; Save writes a page any browser
  prints, `dope cards/` on the SD card, not a picture). The dope card's table has the wind across at 1 to 4 m/s, as a printed range card; Send puts its
  ranges on the unit's card with one wind.
- **35.14 An IPSC stage.** For all divisions (the owner); the rifle's unit has no part in it. With no rifle for the
  match, the stage's own places, targets and course of fire turn the stage page into its plan (format 2 has no
  discipline; the board's words are from before it): the places in order, the targets from each, the rounds, where the
  magazine runs out. The agent, which already writes the match file from the match book, also writes the bay as a
  drawing and one to three plans with their reasons and a time (the owner asked for the agent's help, 2026-12-18).
  **Walk it** shows the plan a place at a time for the walkthrough; the plan has no Aim, as the rules allow no sighting
  aid but the hands (IPSC 8.7.2), and nothing is read during the run (8.6). Built 2026-12-23. Decided in the building:
  which stage has a plan follows from the stage (a drawing, no ranges, and paper, a popper or an area to shoot from), not
  from the rifle in use; the magazine's rounds are typed once, and nothing is said of reloads until then; the shooter's own
  plan is made on the drawing, a touch on the ground a place, on a target what is shot from there.
- **35.15 The timer and the squad** (now The squad). From a stage, Time the squad: the shooters in order, Next sends a name to the
  timer, the timer times and keeps each run, the station shows the shots as they come; hits for PRS, the zones and
  the hit factor for IPSC. The timer is the rail's third link. Built 2026-12-23 without the timer, whose link is a later
  ADR's: the station's own clock times a run, or the official time is typed. It opens from the match, on the stage being
  shot.
- **35.16 Truing from hits.** After a stage, each target's call (Hit, Low, High, by how much). Over a match, the
  velocity the calls fit is offered with its change, Keep or Not now; at one range, guided as the Kestrel does it.
  Built 2026-12-23. A velocity kept here goes beside the rifle's record on the card and is used in its place; the record
  stays the Kestrel's, and True it takes the station back to it. A call keeps the drop, the range and the air it was shot
  in. A miss counts as read to 0.1 mil, a hit only as somewhere on its plate, so many hits do not hide a few low misses;
  a change smaller than the calls can tell is not offered.
- **35.17 Ideas:** each rifle's rounds and barrel life, from what was sent; the match as shot (each stage's time,
  wind and hits); the station updating the squad's older units where there is no internet.

**What was learned, and used** (2026-12-18; summarised, with the sources the boards' notes give):
- **The IPSC rules** (the combined rules of January 2024): a medium handgun course has at most 24 rounds and 9 hits
  from one place; the hit factor is points less penalties over the time; a walkthrough allows no sighting aid but the
  hands; only the range officer's timer is official. No app was found that keeps a shooter's own plan: the scoring
  apps show results, the stage apps are for the match's staff.
- **Timers:** the AMG Commander's Bluetooth link is documented (each shot's time and split), so a commercial timer
  could fill the station's timer link.
- **Ballistic calculators** (Kestrel with Applied Ballistics, Applied Ballistics' app, Garmin, Hornady, Shooter,
  BallisticARC): the boards already have what they do best (one wind on every target's own line, the average and
  the gust side by side, aiming into the wind); 35.16 borrows the Kestrel's guided velocity truing. None of them
  keeps round counts or barrel life, and a dope card that can't be printed is a common complaint.

**After this ADR, one ADR each, in this order, each closed by its proof on the real device:**
1. **The unit's heading for Line up with the rifle** (already the next ADR's first step, under Not in this ADR).
2. **The external timer.** What is known (the M5Stack page, 2026-12-17): the StopWatch is an ESP32-S3, the unit's
   chip, with a 1.75" round touch AMOLED, two buttons and a power button, a 1 W speaker, a microphone, a vibration
   motor, a BMI270, a clock chip and a 450 mAh battery; the page lists Wi-Fi only, the S3 has Bluetooth too. Its
   factory firmware's protocol is not published. Proposed: our own firmware on it, a third project, beside the
   unit's and the station's (step 1: `devices/timer/`); the station connecting out to it over Bluetooth, as to the
   unit and the Kestrel (a range has no Wi-Fi network); the timer timing on its own, start beep, shots and the final time kept on it and sent after, so a
   dropped link never loses a time; the OWMC link (above) carrying the stage's time and the next shooter to it and its
   runs back; on
   the station a "timer" link a commercial Bluetooth shot timer could fill later. Timing others brings a squad list:
   shooters in order, each one's time and hits a stage. To prove on a range, in the owner's hands: whether its
   microphone hears shots well enough to count them (a .22 and a centre-fire), else the time stops on a button (the
   unit's recoil start proved unreliable, and its timer starts on its button, ADR-006); and whether the station holds
   three Bluetooth links at once through the C6.
3. **Other disciplines.** The match file (format 2) has no discipline: what a stage holds decides its page, and the
   rifle chosen decides whether there are holds. PRS and NRL22 keep the dope. IPSC and USPSA have no dope: the stage page becomes the stage's plan
   (the minimum rounds, the order targets are shot in, positions and reloads, steel and no-shoots, the course of fire
   as printed beside it), and with the timer, scoring (points over time, the hit factor). 35.10's plan is its seed.
   Format 2 already holds such a stage (its drawing, steel, no-shoots, the course of fire) and draws it. Its sources: the matchbooks
   researched for this ADR (outside the repository) hold one IPSC match book with its stage maps, an interclub match
   book and an action shoot's course of fire; most IPSC match books are behind a members' sign-in and were not
   collected. The rules themselves are to be read before any board is drawn.
4. **Truing from hits.** After a stage, its hits and misses a target; over a match the station sees whether the drops
   ran high or low and proposes a velocity correction, as the Kestrel's truing does.

**Ideas, not yet asked for:** each rifle's round count from what was sent (its barrel life on the Rifles page); the
wind each stage was shot in, kept beside its hits; the station as the squad's units' update host at a match (below,
under Not in this ADR).

**Learned for later sensors** (the M5Stack page, 2026-12-17): the GNSS module carries a u-blox NEO-M9N (GPS, GLONASS,
Galileo, BeiDou, up to 25 Hz, about 1.5 m), a BMI270, a BMM150 magnetometer and a BMP280 barometer, on the M5-Bus
(I2C and the receiver's UART), with an external antenna. It would give the station a compass, its latitude, the time
and station pressure. It is the owner's plan to fit one later; it shapes no screen today.

### 9. Apps from the card: a loader in the flash

The owner (2026-12-22): applications on the SD card, one picked, copied to the flash and started from there; the one in
the flash started by default; another reached from an app; a loader always in the flash, at its end, so each app has the
rest of it and other makers' firmware can be loaded too.

```
0x2000   the bootloader (ours, always)
0x8000   the app: its own partition table, then all it holds       up to 14 MB
0xE60000 the loader: its own partition table and app               1.6 MB, never written by a copy
```

- **Each app brings its own map.** The station keeps its two slots, its update over Wi-Fi and its fallback; its map
  ended before 0xE60000 already. An app with one big slot has the whole of it. A file area that reaches into the
  loader's place is made shorter; an app that does is refused.
- **The bootloader is ESP-IDF's with one choice more** (`devices/station/bootloader_components`, 80 bytes). The chip
  starts only from the flash's start, so that piece stays ours and a file's own bootloader is passed over. Switched on
  or reset: the loader. Restarted by itself: the app, unless it asked for the loader (`st_boot.h`). Whichever does not
  start, the other does.
- **The loader** (`devices/station/loader`), an ESP-IDF project of its own as the radio is: the screen, the touch, the
  card. Switched on, it starts the app at once unless a finger is on the screen; then it lists the apps.
- **An app is a whole firmware file** in the card's `apps/`, as `esptool merge-bin` writes one and M5Stack publishes
  its own. Its partition table is erased first and written last, so a copy cut short never looks whole.
- **An app's settings** go to the card (`apps/settings/`) before another takes its place, and come back with it.
- **The app in use is never lost:** when the card holds no file of the very same build, it is saved there before another
  takes its place, 1.6 s for the station. Its file is as `esptool merge-bin` would write it, the app in the first slot
  whichever it ran from, so it can be put on by a cable too; an older version's file is left as it is. When the card
  does not take it, nothing is replaced.
- **Weighed and not taken:** the copy in the bootloader (no room for a card's driver, no screen, ESP-IDF's drivers do
  not run there); two slots with the station always in one (7 MB an app, and no other maker's firmware).

**Proven on the Tab5** (2026-12-22):
- The loader starts from the flash's end; with no loader there the station starts all the same.
- It takes 1.5 of its 1.6 MB, its remote control and the station's look in it (0.9 before the look: the fonts and her
  pictures). It adds 0.5 s to a start (0.6 s from 2026-12-24, below).
- The station loaded from the card in 16 to 20 s (the flash's erasing 7.7, its writing 7.4, the card 0.5), the flash then the
  file byte for byte. Cut at 0.3, 2, 6 and 11 s, the loader came up each time with the app offered again.
- M5Stack's demo V1.0 (ESP-IDF 5.5.7) loaded and started, and ran for the 25 s watched; ESP-IDF does not promise that a
  bootloader starts an app of an older ESP-IDF. Then the station again, its settings and its match as they were.
- The station in use, not on the card, saved and brought back, the flash then the build's own bytes; the same from its
  second slot, as after an update over Wi-Fi, an older version in the first.

**Every switching on failed once** (found 2026-12-23; the owner had seen a colour, then a start that failed). The
starts above were restarts: the loader's `as_on` goes the same way with the power still on. With the power really cut,
the chip hung 2 ms into the bootloader, and its watchdog started it again 0.65 s later:
- **The cause:** ESP-IDF's bootloader switches the board's converter for the chip's core on, waits 1 ms, and switches the
  chip's own regulator off. The Tab5's converter needs up to 2 ms from cold (1 ms failed each time, 2, 4 and 10 did
  not). The bootloader now switches it on first and waits 10 ms, the regulator still beside it.
- **What it hid:** the start looked like a watchdog's, so the loader never ran and a finger on the screen did nothing,
  and the log said "after a crash". And from cold the touch did not answer the loader in its 0.6 s: it shares its chip
  with the panel, which has to be let out of its reset too. It then answers in 56 ms.
- The bootloader is not in an update over Wi-Fi: a Tab5 gets this with a cable.
- The colour was not seen again in five starts watched or run, and nothing here explains it.

**What a failure leaves** (2026-12-23, the unit's, ADR-005 and ADR-024): the station says why it started, on the console,
by `lastreset`, and in its day's log on the card.
- After a crash or a hang: the task, where in the code, and the tasks the watchdog waited for. The unit's own part,
  now shared (`components/crash_report`); the station's chip keeps no chain of calls, so its path is read off the stack.
- The screen's task is watched: frozen for 10 s, the station restarts by itself. Not while an update clears the flash,
  which holds a core for 9 s. A task that outgrows its stack stops there and then.
- Switched on: how it had been switched off (Settings, left untouched, an empty battery), or that its power went
  without it; and at which try it started, when not the first.
- `off` switches the station off and on again by its clock, so a real switching on is tried without a hand.

**A start in 3.9 s, not 5.6** (restarted through the loader to the first page; from the power, 4.3 s; the same day):
- The flash ran as the oldest chips need it, 40 MHz on two lines. A Tab5's chip is v1.0 or later (M5Stack's own firmware
  asks for that), so it runs at 80 MHz on four; and the PSRAM is no longer tested at each start. The bootloader has
  848 bytes left of its 24 KB.
- The match is read and the pages' picture made on a task of their own while the panel wakes; they are ready a second
  before it can be lit.
- Of the 3.4 s left to the station, the firmware's loading and checking take 1.4 and the screen 1.7, most of it two fixed
  waits: 0.5 s before the board is asked which panel it has, 0.8 s after the panel is switched on (M5Stack's board
  support).

**The loader's pages** wear the station's skin: read, never written, from the station's settings while it is in the flash,
and remembered by the loader for when another app is. An app is called what its file is called. A card taken out and put
back is started again by Try again and by Applications.

**The screen went cyan while an app loaded** (the owner, 2026-12-24). The panel keeps no picture: an interrupt sends it
each frame anew, 57 a second. The loader ran its code from the flash, so each erase and write held that interrupt back.
It runs from the PSRAM now, as the station does. Counted on the Tab5 over the same load:

| | Frames sent | Longest gap | Gaps over 20 ms |
|---|---|---|---|
| Before | 184 in 6.5 s | 115 ms | 112 |
| Now | 351 in 6.1 s | 17.5 ms | none |

Copying itself to the PSRAM costs 70 ms at each switching on (533 to 603 ms through the loader).

**An agent that loads an app** (2026-12-24). Another project's agent needed seven minutes and three scripts of its own to
get its app from a file to running, and picked a free place in the flash by hand to pass the file through. What it met,
and what there is now:
- **No way in:** it looked for the button on a picture of the station's screen. The station has the command `loader`.
- **The list lost:** a program that opens the USB port with its lines raised resets the chip, and the app started. A
  reset while the list is up comes back to the list.
- **`put` took an address in the flash.** It takes the file itself, over the USB port (some 125 KB/s), and keeps it only
  when it is a whole firmware file.
- **`load` took a number and said nothing after.** It takes the name; `state` says how far it is, or why it failed, in
  the page's own words.
- **No help:** `help` says what the loader is and does, and each refusal says what to do.
- **From a PC it is one command,** `rc_run.py load <file.bin> --port <port>`, which ends by saying how to bring the app
  before back.

Two agents that knew nothing of it then did it, each at the first try: one given this repository and the job (94 s), one
given only the USB port (133 s: it sent `help`, and wrote its own sender from what that says).

**Over Wi-Fi too** (the owner, 2026-12-29: an agent, or anyone, puts firmware on the card and manages it; for the station
and for XiaomanHID). While its list is up the loader is on the network, at `http://owmc-loader-<n>.local`: its address
stands under the page's title.
- **For an agent** `GET /` is the guide ([web_guide.md](../../../devices/station/loader/main/web_guide.md)): the list,
  a file in, out, renamed or removed, one loaded, the one in use started, how a load goes, and the loader's own new
  build (`PUT /loader`). **For a person** the same address in a browser is a page that does it with buttons.
- **The way there and back, by the network alone:** the station's `POST /api/v1/applications` (while agents are allowed on
  it), XiaomanHID's `POST /applications`; from a PC all of it is one command, `rc_run.py load <file.bin> --host <name>`.
- **The networks** are those the Tab5 knows already. First the one on the radio's chip, where XiaomanHID keeps its only
  one; then the station's list, which is in the loader's settings (`components/wifi_known`). The one joined is left on
  the chip when an app starts: the station wipes the chip's copy at each start, and XiaomanHID had no network after it.
- **No password:** anyone on the network can use it, but only while the list is up. A page of another site cannot: a
  request that says it comes from elsewhere is refused.
- **A damaged file never takes the place of an app that starts.** The app's own SHA-256 is looked at when a file comes
  in and again before it is loaded. Until now only its first bytes were: one with a byte changed was loaded, the
  bootloader passed over it and started an old version left in the second slot, with nothing said. A file for another
  chip is refused too.
- **It had to fit:** 1,450,560 bytes before, 1,544,832 now, of 1,638,400 (94 KB free). With the network, and LVGL's
  widgets that no page has already left out, it was 108 KB too large; the camera's tuning, the colour formats no page
  has, the words of its asserts, and calls that share their start and end gave 202 back.
- **The app in use, kept before another takes its place,** is named after its project's plain name and its version, and a
  mark of its build when another build of that version has the name: until now the names grew with each version kept.
- One buffer of 64 KB is taken at the start and kept: asked for again at each file, there was no piece that long left
  once Wi-Fi was up.

**Proven on the Tab5** (2026-12-29):
- From XiaomanHID to the loader answering, 8 s. The station's 7.1 MB onto the card in 3.9 to 5 s (57 s over USB), off it
  in 7. From the file to the station running, 69 s by one command; back to XiaomanHID, 24 s, on the network by itself.
- Refused, with nothing left on the card: a wrong SHA-256, a byte changed, half a file, an app without its partition
  table, a text, a rifle's firmware, names with a folder in them, another site's page. A sender that went away held the
  card for 1.4 s, one that only stopped for 16.5.
- The damaged file, put on the card by the build before: refused before the flash was touched.
- The loader's new build sent over Wi-Fi in 8.6 s, five times. Before it is written its name, chip and SHA-256 are
  looked at, and after it the flash is read back.
- The card started again three times with Wi-Fi up (they share the chip's SD port): both went on.
- The page's buttons, each pressed in a browser.
- An agent told only XiaomanHID's address and given a file put it on and started it at its first try, over the network
  alone, and could say how to go back. The guide was then made clearer where it had wondered.
- Switching on costs what it did: 115 ms in the loader and 174 from cold, 114 and 169 with the build before.
- Internal memory at its lowest, over all of the above: 94 KB free.

**What stays:** the first loader with Wi-Fi needs the cable once. Power lost in the 8 s of `PUT /loader` leaves the app
starting and the loader gone, until a cable. An app that crashes at each start has no way back to the list but a finger on
the screen as it is switched on.

**Found on the way:**
- The P4's JPEG decoder takes a picture to be in video's range of brightness and colour: her pictures came out too bright
  and yellow until their files were written in it (`tools/skins/make_station_skins.py`).
- LVGL's rotation was set from the start-up task without LVGL's lock, its own task already running: the loader crashed
  once at its next page, after LVGL was left with an event on a stack given back. The station did the same. Both set it
  under the lock now; the loader came up again by itself with the app offered.
- The card refuses its start after a crash in the middle of a read: it still sends, one data line low, and the driver
  waits a second for that line at each command. Trying again did not help by itself: the board support keeps the card's
  supply from the try that failed, so each next one stopped there. Both now tell the card to stop (CMD0, by hand) first.
- Wi-Fi's network is kept on the C6, not in the flash, and is one for every app. An app built on ESP-Hosted 2.x has no
  Wi-Fi on our radio (3.x; ESP-Hosted's migration guide).

**Still to do:** the owner's hands (below).

## How the unit shows it works

What the station does today, what it still lacks, what each open part waits for and which comes next:
[progress.md](progress.md).

- [x] The owner approves boards 35.0 to 35.11 (2026-12-19).
- [ ] The owner decides on each proposal, 35.12 to 35.17 (step 8).
- [ ] What only hands and a real panel judge, each in the owner's hands:
  - the type at arm's length: a screen's picture full height on a 6.1" phone in landscape is close to real size, so
    this one can be done before a Tab5 arrives;
  - on a Tab5: the light theme in full sun; gloves on the 96 px rows and the wind's ring; aiming the station at a
    target, upright, its back to it.
- [x] Every matchbook the owner has, as a match file, drawn by `match_render.py`: every stage whole, nothing
      clipped or guessed. All 48 files draw (2026-12-17); looked at: a stage of each discipline and the largest of
      each kind (most stages, targets, positions, notes, the longest brief and name), after the match page gained a
      fourth row for 16 to 20 stages.
- [x] The match files made to break the screens (`boards/extremes/`) drawn by the same rules: nothing lost without a
      count, a bad file refused with where and why, a bad stage marked alone (all six pass, 2026-12-17).
- [x] The match file holds both real matchbooks, written by an agent given only the format, and passes its
      schema; what a matchbook leaves out reads as missing, not guessed (2026-12-17).
- [ ] The owner approves the agent's interface on paper ([agent.md](agent.md)): its use cases, and the guide.
- [ ] The owner approves format 2 ([match_file.md](match_file.md)): no discipline, the catalogue of looks, where
      things stand, the course of fire.
- [x] The match's screens as the firmware's own code (`devices/station/components/match`), drawn on a PC by
      `tools/sim`: the 7 samples and the 48 files in format 2 draw, 450 stage pages, none refused; each
      stage's main action follows from its data alone (Add targets on 32, Find ranges on 107, as counted from the
      files) (2026-12-19).
- [x] Format 2 decoded blind from three kinds format 1 could not hold (pistol stage drawings, a fullbore programme,
      a service rifle score sheet): each passes the schema, and its pages were looked at beside the paper
      (agent.md, 2026-12-19).
- [x] The station's pages measured against boards 35.1 to 35.11, each screen beside its board on a PC, and in the
      Claude and DeepSeek skins beside the editions' (2026-12-20); the Tab5 build clean. Measured again after the
      move under `devices/`, the stage cards brought within 2 px (step 4c).
- [x] The station's pages rebuilt in 35.18's frame (step 4d), measured beside the boards in the three skins; the
      Tab5 build clean (2026-12-20).
- [x] Her rail on the range and as the stage stands (35.20): drawn, approved and built, each mood beside the board
      in both skins; the Tab5 build clean (2026-12-20).
- [ ] The rail's content refined, now it stands on the right (the owner, 2026-12-20): drawn, approved, built.
- [ ] What 35.4, 35.5 and 35.7 name but do not draw (step 4c: a value typed in place, words typed, Add a rifle, the
      question before what can't be undone): drawn, approved, built and measured as the rest. The question and typing
      in place are drawn in 35.18 and built (typing on the targets page), and Add a rifle and the
      weather typed by hand are built (step 6).
- [ ] The rifles as the Kestrel's records (the owner, 2026-12-21): 35.5 redrawn and approved; a rifle read from a
      Kestrel 5700, then from Kestrel LiNK, through the unit's code moved into `components/`; its holds from the
      resolver on a Tab5.
- [x] The girls' parts of 35.12 and 35.13, approved 2026-12-20, built and measured beside the editions' boards: the
      Skin row in Settings (the page holds only it, the rest of 35.12 being a proposal), her picture filling Load a
      match on the empty Match page (Practice and the dope card left out), her face beside the one-line words (on the
      stage page's "Holds need ..." line, the one such line built). The Tab5 build clean.
- [ ] The boards drawn from format 2.
- [x] The guide's decode part, tried blind by the card's door: a small model, a real matchbook, the file checked
      against the paper; what it found changed the reading and the guide, and a second run took the change
      (agent.md, 2026-12-19).
- [x] Rehearsed on the PC stand-in (step 4b): blind agents put three real matchbooks on it and keep their records; no
      agent stopped, none acting on a false belief, every number the station would use matching the paper, the
      card's folder as it was after "put it all back" (passed 2026-12-20: ten runs, Sonnet 5.5 at low effort; the
      reading is the firmware's own, `st_reading.c`; agent.md), and every error in each matchbook, listed from the
      paper first, reaching the shooter and the file's `errors` (passed 2026-12-23: five matchbooks, seven runs,
      Sonnet 5.6 at low effort; agent.md).
- [ ] Every device builds in CI from `devices/`, with no warning from our code.
- [x] The move under `devices/` left the unit's firmware as it was (2026-12-20): built before and after with the same
      `sdkconfig`, the same size in every part, and an image the same byte for byte but for 74: the version's
      `-dirty`, the build's time and the two checksums. The station builds from its new folder, and its pages draw
      on a PC as before.
- [ ] The remote control's core, shared (`components/rc_core`, 2026-12-21), on a unit over its USB cable: flashed,
      `scenario state_change` passes, and `tap`, `swipe` and `snap` answer as before. Both devices build with it with
      no warning; no unit was connected when it was moved. On a Tab5, the station's `state`, `snap` and `tap`.
- [x] On a Tab5: the station starts on the ESP-IDF in use, draws its Match page, finds the Kestrel through the C6 and
      reads its weather, and is found by its name on the network (2026-12-22, the Kestrel the emulator, running the
      real meter's firmware: its values and its wind on the station as on its own screen; the link cut, found again
      by itself; its guns read meanwhile, the weather back after; 5 KB of internal RAM while connected).
- [ ] The loader (step 9), in the owner's hands: switched on and reset, the station starts by itself; with a finger on
      the screen, the list of apps; M5Stack's demo picked, on the screen, and the station after it.
- [x] The rimfire match, sent to the station as a match file over Wi-Fi by an agent given only the station's name,
      lands on the card and on its first page; the firmware answers step 4b's requests as the stand-in did
      (2026-12-22: a Sonnet 5.5 agent at low effort, told only the station's name and where the file was, read the
      guide, said hello, stored the match and put it in use in nine requests, unhelped; the Tab5 showed its Match
      page at once. One code answers on both: `st_api.c`, served over HTTP on the Tab5 and asked by the PC
      stand-in, every path the guide names, each request answered in 60 to 250 ms on the Tab5.)
- [ ] On a unit, with the link open and two devices connected: free internal RAM and the largest DMA block as on the
      build before, `state_change` passes, `layer_tour` passes its memory mark; a unit with nothing linked never
      starts Bluetooth for the link; the owner's Kestrel still pulls and streams.
- [ ] With a PC as the station (`link_run.py`): a unit linked once, its question answered on the unit; a stage sent
      shows on its dope card after a Pull, its time on the timer, and the PC is told which stage the card holds; with
      the link dropped between Send and Pull, nothing is lost.
- [ ] A stage of it shows on a unit's dope card after a Pull, over the link from the station, with holds equal to the
      station's, and equal to the unit's own resolver for the same rifle, weather and targets, to 0.1 mil; the
      stage's time is on the unit's timer.
- [x] The full kit's four parts modelled from M5Stack's and the battery maker's drawings, fitted together and checked
      against them and M5Stack's meshes (`case/README.md`, 2026-12-17).
- [ ] What the parts' drawings leave open, measured on the real kit: the window under the GNSS module, how deep the
      Tab5's and the keyboard's screw holes go.
- [x] The owner approves the case's direction: a front housing and a back cover, splash-resistant (2026-12-18).
- [x] The case modelled around the parts, the kit's unknowns as parameters: no part touched, only the meant
      keep-outs covered, no failure from the skill's checker (`case/plan.md`, 2026-12-18).
- [ ] The case on the real kit, in the owner's hands: it closes with its screws and nothing forced; the power button
      and USB-C work through their cap and door; the keys and the screen's edges with gloves; the GNSS antenna has a
      fix; the keyboard's joint firm in the hand; charged and run a session in the case without getting hot; water
      poured over it as rain falls drains out and leaves the inside dry.
- [ ] The shot timer's proofs, taken over from ADR-036 ([progress.md](progress.md), The shot timer): at a range, its
      shots counted and its times within a hundredth of a commercial timer's, its beep heard through earmuffs; in the
      owner's hands, given its network by a phone, and off by itself on its battery.

## Not in this ADR

- Sensors other than the Kestrel (a wind meter on RS-485, a barometer on Port A): their choice and drivers, one ADR
  each once the station works end to end.
- On the link, beyond the stage: the unit showing a stage's names or bearings, the unit's Stream following the
  station's current target, a whole match sent at once, more than one unit to a station, a message passed on by a
  third device, one device speaking to many, firmware or any other file.
- The timer's part of the link (`countdown`, `run`, `shooter`): defined in [link.md](link.md), built with the timer
  (ADR-036, and the unit's side after it). The unit's side of it can be proven before a StopWatch is at hand, with
  `link_run.py` as the timer.
- **Line up with the rifle** needs the unit's `heading` on the link: defined in [link.md](link.md), built as the
  first step of the next ADR. Until then, north is set with **This way is ___°**.
- The unit's link kept open while it is dark: a change to the unit's firmware, open to discussion (the owner,
  2026-12-19).
- North from the M5Stack GNSS module's compass (its BMM150), once one is fitted:
  [ADR-038](../ADR-038-station_compass/README.md), with the unit's rules and its calibration (ADR-025). Built and
  closed 2026-12-29; a module, once there is one, is [commissioned](../ADR-038-station_compass/commissioning.md).
- A rifle's velocity read from a Garmin Xero: [ADR-040](../ADR-040-garmin_xero/README.md), built beside this one 2026-12-30.
- The station as its units' update host at a match (ADR-015's local host).
- The camera.
- Mounts beyond the hands and a bag: a tripod (the Tab5's own 1/4" nut, under the keyboard) and straps, with the
  tripod mode.
- The station's screens beyond what step 6 needs: built in the ADRs after this one, to the approved boards.
- A match file written by the station itself from a photo or a PDF: the agent writes it, off the station.
- The agent's writes to a stage's record (ranges found, changes at the match, how to shoot): designed in
  [agent.md](agent.md), built with the screens they serve, in the ADRs after this one. Calls and results with their
  proposals.
- The unit showing which row is dialled, or the turret's setting; and any help in choosing how to shoot a PRS stage
  (an agent's or the station's). An IPSC stage's plans written by the agent are proposed on 35.14.
