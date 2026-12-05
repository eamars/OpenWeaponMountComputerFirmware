# ADR-020 progress

## Step 1: the field case on the bench (started 2026-11-13, at the owner's direction)

The owner has the Kestrel and no rangefinder on hand; the library's rangefinder emulator stands in for one.

### Set up

- **The rangefinder:** `kestrel_lrf_emulator` (the Kestrel library, `private/firmware`) flashed from its existing build onto the ESP32-S3 dev board on COM10 (console on its USB-UART bridge, 921600 baud). It starts, advertises as `LRF-EMU1`, and takes `st <yards> <bearing> [inclination]` on its console; with no Kestrel linked it answers "not sent, Kestrel not subscribed".
  - That board ran the library's `kestrel_emulator` (the dummy Kestrel, `ELITE - 2613497`) before. It goes back the same way, from `private/firmware/kestrel_emulator/build`.
- **The unit's side, a probe:** the live solution is decoded in the link component (`kl_decode_remote_solution`, ICD 7.8) and read by the Kestrel service as a job beside the pull (`kestrel_request_live`): the same link, checks and authentication as a pull, then `GetRemoteSoln` about once a second for a set time, each reading logged. The card and the last pull's result are not touched. On the remote control: `kestrel live <seconds>`.
- Build: no warning from our code. COM13 runs it.

### Measured so far

- `kestrel live 15` on COM13 in its saved mode (Phone, `ELITE - 2613496` picked), the Kestrel not answering: Bluetooth up in 20 ms, "Kestrel not found" after the 15 s connect timeout, Bluetooth down in 4 ms. Free internal RAM 161,991 before, 127,899 with Bluetooth up (the lowest 95,852), 161,839 after.

### With the owner's Kestrel (2026-11-13, 22:15 to 22:40)

The Kestrel in Bluetooth, Conct = Device, linked to the emulator (Device Connect); the owner paired COM13 as `HUD-3861330` (HUD Connect) while the unit advertised. COM13's Kestrel mode was set to HUD in memory only (`kestrel mode 1`). The probe was changed on the way to come back after a dropped link (`hud_link_reopen`).

| Run | Rangefinder link | The unit's HUD link |
|---|---|---|
| Before the HUD was paired, 60 s | up throughout, a solution a second | never connected (not paired yet) |
| The rangefinder emulator held off the air, 60 s, before pairing | off | never connected (not paired yet) |
| The owner pairing the HUD | down while the HUD link was up; up again 1.3 s after it dropped, then up and down twice (dropped after 3.7 s and 2.2 s) | connected 22.9 s after the unit began advertising, authenticated, read three live solutions, dropped after 7 s (reason 0x208) |
| Both advertising, 64 s | up throughout; four ranges went out | never connected |
| The rangefinder emulator held off the air, 60 s, after pairing | off | never connected |

- **The live read works:** over the HUD link the unit read gun `TAC22-16`, range 86.0 m, elevation -1.63, wind 1.18 and 1.28 mil, wind 6.5 and 7.1 m/s from 233 degrees, direction of fire 52 degrees; about 1.1 s a reading. The same solution the Kestrel was sending the rangefinder (`:AB,1,-1.63,1.18,1.28,94,...`: 94 yards).
- **The rangefinder's range drives the Kestrel's solution:** 400 yards from the emulator gave `:AB,1,-21.42,4.71,5.13,400,...` within a second, and 94 yards brought the first solution back.
- **The two links were never up together.** The one time the HUD link was up the rangefinder link was down, and came up as soon as the HUD link dropped. With the rangefinder linked, the Kestrel did not come to the unit in 64 s. The owner saw the same on the Kestrel ("only one unit can be connected, either LRF or OWMC").
- **Not understood:** after pairing, with the rangefinder off the air, the Kestrel did not come back to the unit's HUD in 60 s either; in ADR-007 it reconnected to a paired HUD within 0.6 s. The Kestrel was alive (it took the rangefinder back at once afterwards).
- **The Kestrel sends its solution back over the rangefinder link** about once a second, in clear text and unasked: elevation, the two windage holds, the range, both wind speeds and the wind's direction. That is how a rangefinder with a display shows the hold.
- Memory with Bluetooth up: free internal 127,899 (the lowest 95,060); back to 161,579 to 161,839 after each run.
- The emulator's last range and bearing were put back to what the Kestrel had before the test (94 yards, 52 degrees).

### The pairing done properly (22:29 to 22:33)

The owner: the unit was not discoverable; it advertises as a HUD only while a pull or the probe runs. With COM13 advertising again, the owner paired `HUD-3861330` on the Kestrel; the rangefinder emulator stayed on the air throughout.

- **The HUD link, once paired, is steady:** the Kestrel connected 18 s into the second advertising window, and the unit read 118 live solutions in 140 s, about one a second (0.9 to 1.2 s each), with no drop. The link ended when the probe's time was up.
- **The rangefinder link was down for all of it.** The emulator was advertising and was given 300, 500 and 700 yards; none went out ("Kestrel not subscribed"). Every one of the 118 readings was the same, 86.0 m.
- After the HUD link ended, the Kestrel had not come back to the rangefinder emulator 12 s later.

### Step 1's verdict

**The Kestrel holds one of the two links at a time.** Seen in both directions on this Kestrel: with the rangefinder linked it did not come to the HUD (64 s); with the HUD linked it did not come to the rangefinder (140 s). The owner saw the same on the Kestrel. The manual's "its own concurrent link" does not hold here.

So Stream as written, the unit as a HUD beside a rangefinder, cannot serve the field case it was for. What was proven on the way:

- the live read over the HUD link, steady at one reading a second;
- the rangefinder's range driving the Kestrel's solution;
- the Kestrel sending its solution back over the rangefinder link, unasked, in clear text, once a second.

The decision, to stop or to reach the solution another way, is the owner's.

## Steps 2 to 4: Stream built (2026-11-13, late), not yet run on a unit

The owner accepted the one-link limit ("One target mode, and the target may be updated live, and OWMC mirrors the value"), approved the build ("Yes, build it"), and parked the test for the next day.

### What was built

- **The service** (`kestrel_service`): the probe is gone; in its place a stream job beside the pull and the search.
  - `kestrel_stream_set(wanted)`: wanted, the job runs whenever it may (HUD mode, the unit awake, no Wi-Fi set-up, no update, no pull or search running); while it may not, its message says why and the service tries again every 5 s by itself.
  - Running, it starts Bluetooth, advertises as the HUD, waits for the Kestrel for as long as it takes, authenticates, then reads the solution once a second (3 s allowed for an answer). A lost link: it advertises again. A link that does not open: closed, and again after 2 s.
  - A refusal (the gun off) and a record with no numbers in it (a value being edited) are "Kestrel has no solution now", not readings.
  - `kestrel_stream_get()` gives the state, its message, the last reading and when it was read. A pull and a search are refused while the stream runs ("Not while Stream is on").
  - Waiting for the Kestrel does not count as use of the unit, so the unit still idles. `kestrel_stream_suspend()` is called beside the Wi-Fi's suspend: going idle it returns once Bluetooth is off; at the wake a wanted stream starts again.
- **One fix in the service's own wait** (`wait_link`): a cancelled job waiting for its link to close was woken again and again by the cancel itself until the link closed, a busy loop of up to 2 s. A stream is stopped by a cancel every time, so the wait now sleeps only on what ends it. A cancelled pull takes the same path.
- **The foreground** (`level_stream.c`): under the tilt box, the status line (the Kestrel's gun while live), the range, the elevation in the band's large digits with U or D, the wind and the gust. One under another in portrait, side by side in landscape. Live is white; not live is grey with "N s ago" and what the stream waits for; after 30 s only the message. Nothing to tap.
- **One conversion** (`dope_target_from_kestrel`): the Kestrel's holds to the card's signs and 0.1 mil, used by the pull and by Stream, so one solution reads the same on every foreground.
- **Wiring:** Foreground on the Level page is now Match, Dope, Stream, Off (Stream stored as 3; the level tile offers neither the timer nor the dope tile with it). The Kestrel page's "How to pair" says when the unit can be found. `kestrel stream` on the remote control gives the stream's state and last reading. `layer_tour` goes round four foregrounds.
- Build: no warning from our code; the service and UI boundary check prints only the two older modules.

### Changed from the ADR as first written

- The foreground reads the service's last reading through a getter; no event and no UI bridge subject. The README says so now.

### Still to do, in this order

1. Flash COM13. Its saved Kestrel mode is Phone: Stream needs HUD, so it should say "Stream needs Kestrel mode HUD" first, then work after the mode is set on the Kestrel page (the owner's setting to change, or `kestrel mode 1` in memory only).
2. With the owner's Kestrel, each line of "How the unit shows it works" in the README: a range and a wind changed on the Kestrel; the Kestrel off and on again (this is the first run of the reconnect after a lost link); a value being edited and the gun off; leaving Stream and coming back; an idle and a wake.
3. Memory: internal RAM before, with Stream on, and after leaving it; `layer_tour --min-largest-dma 70000` (it may measure before Bluetooth is down after leaving Stream: Bluetooth stops a moment after the foreground goes); `state_change`.
4. Snaps in both rotations: the layout's widths were worked out from the font files, not seen on a screen yet.
5. The two "To measure, not to ask" items in the README.
6. `kestrel stream` into AGENTS.md's command list; then the close (README, this file, the index) and the owner's check.

## Closed (2026-12-05)

The owner closed the ADR: Stream "works fine last time I checked", on a unit with the owner's Kestrel. More Kestrel work is coming, in a later ADR, so nothing more is done here.

- Done for the close: a build of the branch on ESP-IDF v6.1, with no warning from our code and `dependencies.lock` unchanged; `kestrel stream` added to AGENTS.md's commands.
- Not run, and not claimed: items 1 to 5 above as device tests by an agent (the mode message, each check of "How the unit shows it works" one by one, internal RAM with Stream on and `layer_tour` with Stream in the round, `state_change`, snaps in both rotations), and the two "To measure, not to ask" items (whether Wi-Fi has to go off while Stream is chosen; the battery cost of Bluetooth held up). A later Kestrel ADR picks up whichever of these it needs.
