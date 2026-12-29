# ADR-040: progress

## Step 1, the pairing test: passed

2026-12-29 and 30, the owner's Tab5 and his Xero C1 Pro (software 3.32), with a station built for the test in a temporary
folder and loaded as an application of its own, "Xero pairing test". It asked the Xero only for its list and its sessions, the
two requests a PC had sent it before.

| Question | Answer |
|---|---|
| Does it pair with the Tab5? | **Yes,** by the number on both screens, 6 s from the connection to the bond with the owner's Yes in it |
| Does it remember more than one device? | **Yes, two at least.** The PC paired before still connects and lists; then the Tab5 again, with no new pairing |
| After the Tab5 restarts? | **Yes,** after a restart and after a real switching off |
| After the Xero is switched off and on? | **Yes,** the Tab5 and the PC both |
| Does the owner's phone still connect? | **No.** It had since the PC was paired (28 December); after the Tab5 was, ShotView lists the Xero and does not connect, nor pair again. So the Xero seems to keep two devices; not proven, and left at that: the owner does not use the phone's app |
| Can all sessions be read? | **Yes.** All 49, each the same to the byte as the PC's copy |

**How long it takes from the Tab5**

| | |
|---|---|
| Heard | 3 to 6 s, once 15; up to 14 s of silence was measured from the PC |
| Connected | 0.2 to 2.8 s |
| Encrypted with the bond kept | 0.4 s |
| Its service opened, the opening exchange, the list of 49 | 1.4 s |
| A session | 0.3 s (0.27 to 0.51); all 49 in 16 s |

So the first sessions are on the screen some 5 to 10 s after a tap, 20 at worst, and all of them 16 s later.

**What the build has to do** (steps 2 and 4)

- **Pairing again by itself is off** in the test's build (`MYNEWT_VAL_BLE_RESTART_PAIR=0` as a compile option of the project; it
  has no setting). The station's own build still has it on.
- **A Xero that does not offer to pair is left alone:** the Tab5 connected to it with no bond, saw there was none, and let go.
  It did not restart.
- **A number is compared** with the host set to a screen with yes and no, and to ask for protection, only while the Xero is being
  paired (`sm_io_cap`, `sm_mitm`), and set back after.
- **The Xero's packets are 23 bytes,** as from the PC, though the station offers 256. That is its limit.
- **Its address does not change,** and its name need not be read: the product number in its broadcast says it is a Xero C1 Pro.
- **A Kestrel picked but not there takes turns:** the station tries to connect to it for 5 s of every 30, and the Xero is heard
  only after that.
- **The list's times move when the Xero restarts:** all 49 by an hour, the sessions themselves the same. The PC's tool, which names
  its files by them, took every session for a new one. A session in use is found again by its first shot's time, not by its
  id in the list.
- **Internal memory** is back where it was after each reading.

**Afterwards** the Tab5 forgot the Xero and went back to its own station, the test's builds taken off its card. The Xero still
holds the Tab5's bond; the station pairs anew when it is built.

**The number's dialog** has the question as its title and the number large under it (the owner, during the test), as board 35.34
has its page.

## Steps 2 to 5, built

2026-12-30, beside ADR-035. The station's build has no warning of ours and 4% of its place in the flash free. Its `sdkconfig`
differs by the paired devices remembered alone, 8 for 3. The rifle's own firmware, which shares the Bluetooth code, builds with
no warning too, and was not changed on the unit.

| What | Where |
|---|---|
| A number compared only while a Xero is being paired | `bt_host_compare_numbers()` in `components/bt_host` |
| No pairing again by itself | `MYNEWT_VAL_BLE_RESTART_PAIR=0` in the station's `CMakeLists.txt` |
| A rifle that has forgotten the station is noticed by the error | `components/link_service`; [link.md](../ADR-035-planning_station/link.md), Linked once |
| The Xero's protocol and its files, with no ESP-IDF in it | `devices/station/components/xero` |
| Its check on the PC, against a pretend Xero that fails it when asked for anything but its list and a session | `tools/xero/xero_check.py` |
| The service: look, pair, list, read, let go | `st_xero.h`, `st_xero_esp.c`; on the PC `st_xero_sim.c` |
| The pages: Links' Chronograph, Pair a Xero, the one paired, its sessions | `st_xero_page.c`, `st_links_page.c`, `st_rifles_page.c` |
| Beside the velocity: the number of shots and the session's time | `measured_shots`, `measured_at` in the rifle's file |
| For tests, how it stands and the i-th session read | the remote control's `xero [i]` |

**The files read on the PC:** the component against Garmin's own SDK on the owner's 50 (never in this repository): the same
shots, averages and spreads.

**Two things the tests on the Tab5 changed**

- **The Kestrel missed a word** in 2 of the first 3 readings ("write failed"; it connects again by itself). The Xero's
  acknowledgements used up the dozen packet buffers that all of Bluetooth's users share. The Xero now has 6 at most: once in 28
  readings since.
- **The Xero let go at once** in 1 reading of about 20. The station now reaches it again by itself, three times at most within the
  45 s. It happened once more in some 50 readings since, and all 49 came.

## Step 6, the proof

2026-12-30, the owner's Tab5 and his Xero, the rifle's unit HUD-3861330, and the Kestrel's emulator (the owner's own Kestrel was
not there).

| What | Seen |
|---|---|
| Paired by the number | **Yes,** by the owner on the station's own page, which then went back to Links by itself |
| Still paired | **Yes,** after every restart of the Tab5. With the Xero switched off and on: in step 1 |
| A Xero that does not offer to pair | Never asked. The pairing page opened and left ten times beside it |
| All 49 sessions | **The same** as Garmin's SDK reads from the PC's copies: first shot, shots, average, spread, slowest, fastest; newest first |
| How long | The list 1.5 to 2 s after the tap, all 49 in 17 to 20 s more. Up to 18 s to the list while the station also looks for a Kestrel that is off |
| The newest session on the Xero's own screen | **The same** average and spread (the owner). Its time there is 16:06 for the station's 15:03; the README says why |
| Cut on the way | "Try again, 14 of 49 read", and what had come is there to use; a tap read the other 35 alone. Three times to the end, the cut made by taking the station's Bluetooth away (Kestrel LiNK needs it alone), not by switching the Xero off |
| A tap while the sessions arrive | 25 of 25 answered, the page drawn again three times a second |
| Beside the Kestrel's stream | Its readings go on |
| Beside the rifle's link | Connected in 10 of 10 readings; a dope card sent after a reading, and after one left midway, arrived both times |
| A rifle that forgot the station | "forgot this station" on the Links page, by the error; linked again, and again by itself after a restart |
| The holds | At 300 m: 1.330 mil with the Xero's 838 m/s; 1.491 with Back to the Kestrel's, 806; 1.330 again with Use |
| Memory | Free internal memory the same after ten readings, and after the pairing page opened ten times |
| The skins | All three, on the PC |

**Not seen with the real Xero:**

- One that has forgotten the station. It is the same error as the rifle's, which was seen.
- One switched off while it is read. The owner has not tried it yet.

**One tap of 32 did nothing,** the first on Try again. Repeated six times, twice as the first tap after a start as it had been, it
worked each time. The cause is not known.
