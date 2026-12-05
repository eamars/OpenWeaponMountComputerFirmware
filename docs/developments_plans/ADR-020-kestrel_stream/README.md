# ADR-020: a Stream foreground, one live target mirrored from the Kestrel

Status: **Built** 2026-12-05, closed by the owner. Step 1 (the bench test) was done on 2026-11-13 ([progress](progress.md)); the owner then set the scope (one target, updated live on the Kestrel, mirrored by the unit) and approved steps 2 to 4 ("Yes, build it"). They were built the same day and checked by the owner on a unit: "It works fine last time I checked". The device tests listed under "How the unit shows it works" were not run; the owner closed the ADR without them, and further Kestrel work goes to a later ADR ([progress](progress.md), "Closed").

## What we want

A foreground that mirrors the Kestrel's present target as it changes: the range, the elevation and the wind holds the Kestrel shows are on the rifle within a second or two. One target, read from the Kestrel again and again while the foreground is chosen.

## Owner's direction (2026-11-13)

- "Stream (one target, continuous polling)."
- HUD or Device mode, whichever works. The protocol is in `kestrel_5700_connect_library`.
- **What it is for:** field shooting. The Kestrel has the range and measures the wind itself or takes it from an external wind meter; the unit shows the Kestrel's answer. So the unit polls the Kestrel, or receives a stream from it if the Kestrel supports one.
- The Kestrel is on hand, a rangefinder is not: a mock device from the library's `private/firmware` stood in for one on the bench.
- **After step 1:** "I'd accept that. One target mode, and the target may be updated live, and OWMC mirrors the value." The Kestrel holds one link at a time, so while the unit is linked a rangefinder is not; the target is changed on the Kestrel, and the unit follows.
- This reverses one decision of ADR-007 (2026-11-07): "no live view and no continuous link", made because at a PRS match the Kestrel is often switched off after the dope is worked out. Match and its one-off Pull stay as they are; Stream is a separate foreground for when the Kestrel stays on.

## What we know

- **The Kestrel holds the rangefinder link or the HUD link, not both** (step 1, the owner's Kestrel, seen in both directions; the manual's "its own concurrent link" did not hold). With a rangefinder linked the Kestrel did not come to the unit in 64 s; with the unit linked it did not come to the rangefinder in 140 s.
- **The live read works and is steady** (step 1): over the HUD link the unit read 118 solutions in 140 s, 0.9 to 1.2 s each, with no drop: the gun's name, the range, the elevation, two windage holds, two wind speeds, the wind's direction and the direction of fire. Holds are always mil and range always metres, whatever the Kestrel displays (ICD 7.8).
- **Poll, not stream.** The vendor app's live screen polls the same read about once a second; it changes nothing on the Kestrel. The protocol also has a streaming command (`0x0092`), but what its arguments mean is not known, and the one time it was sent with non-zero arguments the owner's Kestrel stopped recalculating its solution until the gun profile was changed (ICD 6.5).
- **The unit can be found by the Kestrel only while it advertises,** and it advertises as a HUD only while a pull or a live read runs. Pairing (Bluetooth, Conct = Device, HUD Connect, Name, New) has to happen in that window; the first connection came 18 to 23 s after the unit began advertising. A paired Kestrel came back within a second in ADR-007.
- **How long a connection takes** (ADR-007 and step 1, HUD mode): about 1 s to subscribe and 1.2 s to authenticate once the Kestrel has connected; about 3 s from starting Bluetooth to the first reading with a paired Kestrel in range.
- **What a live view must survive** (ADR-007, the ICD): on other days the link dropped every 2 to 70 s and came back in about 1.5 s, authenticating again each time; while a value is edited on the Kestrel the solution reads NaN; a disabled gun gives no solution; a Kestrel left alone goes to sleep and is then not found.
- **Memory** (step 1): free internal RAM 127.9 KB with Bluetooth up (34 KB for the stack), the lowest 95 KB, against the 60 KB pass mark; back to where it started after each run. So Stream costs internal RAM only while it is the chosen foreground.
- **The radio:** Bluetooth with Wi-Fi connected is a stable mix; with the unit's set-up access point it is not, and a Pull is refused during set-up and updates (ADR-007).
- **Idle:** the unit stops its radio when it idles and sleeps between uses (ADR-009).
- **What exists in the firmware after step 1:** the live solution's decoding in the link component, and a probe in the Kestrel service (`kestrel live <seconds>` on the remote control) that links, authenticates, reads about once a second, logs each reading, and comes back after a dropped link in HUD mode.

## What we do

1. **The bench test.** Done: the live read proven, the one-link limit found ([progress](progress.md)).
2. **Stream as a job of the Kestrel service, beside the Pull.** The probe becomes the job: while the Stream foreground is chosen and the unit is awake, the service keeps Bluetooth up, advertises as the Kestrel's HUD, authenticates, reads the solution about once a second and keeps the last reading with its time, which the foreground reads through a getter four times a second (as the Kestrel page reads a pull's status); after a dropped link it advertises again and waits for the Kestrel. No LVGL in the service. It stops when Stream is left, and the internal RAM comes back. Not during Wi-Fi set-up or an update, as for a Pull.
3. **The Stream foreground shows the Kestrel's one target, large:** the range, the elevation, the wind and the gust (the Kestrel's second wind hold), the four numbers the Kestrel HUD shows. Mil and metres, as the rest of the unit.
   - **Live or not, said plainly.** A reading is live while readings keep arriving. When they stop (a dropped link, the Kestrel busy or switched off), the last hold stays, greyed and marked with its age, and is blanked after 30 s: a three-second gap should not wipe the hold about to be shot from, and an old hold must not pass for a current one. Before the first reading it says what it is waiting for.
   - With Stream chosen the level tile offers neither the timer tile nor the dope tile: Stream uses neither.
4. **The rules around it:**
   - **Stream never writes the dope card,** and the card's Pull is not available while Stream holds the link.
   - **Idle:** Bluetooth stops when the screen sleeps and starts again at the wake, about 3 s before the first live reading. Keeping the link through idle would stop the unit sleeping.
   - **The mode:** Stream uses the HUD link, with the Kestrel page's mode set to HUD. In another mode it says so on the screen. (Phone mode could carry the same read, as it carries the Pull; not in this ADR unless the owner wants it.)
   - **Pairing:** the Kestrel page says that the unit can be found only while a pull or Stream runs.

## How the unit shows it works

With the owner's Kestrel, on COM13:

- A range changed on the Kestrel shows on the unit within two readings; so does a wind change.
- The Kestrel switched off: the hold greys with its age, then blanks; switched on again: live again without touching the unit.
- A value being edited on the Kestrel, and a disabled gun: the screen says the Kestrel is busy or has no solution, and shows no number as live that is not.
- Leaving Stream and coming back; an idle and a wake.
- Memory: `scenario layer_tour` with Stream in the round (free internal RAM back to where it started, the lowest above 60 KB while Bluetooth is up); `scenario state_change` passes.
- Snaps in both rotations, over each background.
- The owner's check by hand.

## To measure, not to ask

- Whether Wi-Fi has to go off while Stream is chosen, for the radio time and the battery.
- The battery cost of Bluetooth held up.

## Not in this ADR

- A rangefinder linked to the Kestrel at the same time. The Kestrel does not hold both links. The one route seen is the unit sitting on the rangefinder link itself and passing it through (the Kestrel sends its solution back over that link, unasked, once a second); the owner set it aside.
- Changing anything on the Kestrel from the unit.
- The Kestrel's own streaming command, until the library knows what it does.
- More than one target at a time: that is the card, ADR-018.
