# ADR-035: what is built, what is open, and what comes next

Checked in the code and on a Tab5 on 2026-12-22. This page says what the station does and what it still lacks. The
decisions, and the proof each part needs before the ADR closes, are in the [README](README.md).

**The goal of this ADR:** one stage of a real match, with its holds, from the station to the dope card on the rifle.
Reached 2026-12-22, at the desk: a stage sent from the Tab5 and pulled on owmc-3861330, its holds the same on both. Not yet
at a range, nor with the rifle's unit on its battery.

## Next

Numbered in the order to build. **1:** the goal needs it. **2:** needed to rely on the station at a match. **3:** better
to have.

| # | What is missing | Priority | What it waits for |
|---|---|---|---|
| 1 | ~~Weather by hand~~ built 2026-12-22 (below) | | |
| 2 | ~~Weather and wind from the Kestrel~~ built 2026-12-22, with a real Kestrel 2026-12-23 (below) | | |
| 3 | ~~The resolver's care, shared~~ built 2026-12-22 (below) | | |
| 4 | ~~The station's holds~~ built 2026-12-22 (below); Send waits for the link (9) | | |
| 5 | ~~The unit's memory with Bluetooth on~~ measured 2026-12-22 ([link.md](link.md), Measured first): there is room for the link to stay open while the unit is awake | | |
| 6 | ~~The link's protocol approved~~ by the owner 2026-12-22 ([link.md](link.md)): linked once with a question on the rifle, open while the unit is awake, a stage taken only on Pull, Bluetooth only | | |
| 7 | ~~The screens for the link~~ approved 2026-12-22, board 35.27 | | |
| 8 | ~~The unit's side of the link~~ built 2026-12-22 (below) | | |
| 9 | ~~The station's side of the link~~ built 2026-12-22 (below) | | |
| 10 | ~~End to end~~ 2026-12-22, between the owner's Tab5 and owmc-3861330 (below) | | |
| 11 | ~~The clock sets itself~~ built 2026-12-22 (below) | | |
| 12 | ~~The log and the weather's record on the card~~ built 2026-12-22 (below) | | |
| 15 | **The first release with the station's files:** until then a station updates only from the local host | 2 | The ADR closed and merged |
| 16 | **Proofs with hands** (below) | 2 | The owner |
| 17 | A stage that can't be planned has no How to shoot (Next passes it since 2026-12-22) | 3 | Nothing |
| 19 | ~~North opens on Rifle~~: it opens on Bearing since 2026-12-22, and Rifle says it is not connected; lining up with the rifle is the ADR after this one | | |
| 20 | ~~Every error in a matchbook reaching the shooter, rehearsed with agents~~ 2026-12-23 (below; agent.md) | | |
| 35 | ~~The matchbook's mistakes on the station's own pages~~ built 2026-12-23 (below) | | |
| 21 | The boards drawn from match format 2 | 3 | Nothing |
| 27 | The screen's two fixed waits at a start (1.3 s), in M5Stack's board support | 3 | Nothing |
| 29 | ~~The unit's settings against the station's~~ checked 2026-12-22: [settings.md](settings.md) | | |
| 30 | ~~What the check found missing~~ built 2026-12-22, board 35.26 (below) | | |
| 31 | **Line up with the rifle** (the unit's `heading`): North offers it and says the rifle can't say yet | 2 | The next ADR, as [link.md](link.md) has it |
| 32 | **The link and the battery:** what the open link costs the unit; two hours on battery, linked and not | 1 | The unit on battery, with the owner |
| 33 | **The shot timer at a range**, from ADR-036 (below) | 2 | A range, with the owner (parked by the owner, 2026-12-23) |
| 34 | **The shot timer in the owner's hands**, from ADR-036 (below): its network from a phone, off by itself on its battery | 2 | The owner |

**For the owner to try blind, without being shown (built 2026-12-23):** Practice and the dope card (35.13), an IPSC
stage's plan (35.14), the squad (35.15) and truing from hits (35.16). Their boards are approved, changed or taken back by
what that shows. A made-up IPSC match, "Club IPSC, level one", is on the owner's card for it.

**Waiting for the owner's decision, not built:** the ideas (35.17). Settings (35.12) is built on the owner's word, its
board not yet approved.

**The shot timer (33, 34).** Taken over from [ADR-036](../ADR-036-shot_timer/README.md), closed 2026-12-23 with the timer
built and proven at the desk. What it needs from here on is in the owner's reach without a new build: the line a shot must
reach, how far apart two shots are, the beep's tone and loudness are all set on the timer.
- At a range, against a commercial timer on the same strings: the last shots' times agree within a hundredth.
- Shots of a known number are counted right: unsuppressed, suppressed, a .22 rifle, a suppressed .22, as they come. The
  last two guns' lines (-20 and -32 dB) are estimates: write down the ones that work, and they become the guns' own.
- The next bay's shots are not counted; an echo is not either (Shots at least).
- The beep is heard at the shooter's place through passive and through electronic earmuffs, at 2.7 kHz and at the
  1.9 kHz the finder picks (Sound, Tone); its level at 1 m and at the shooter's ear, if there is a meter. Too quiet, the
  way out is a louder beeper on the StopWatch's port, or its vibration for the officer.
- Then one decision: whether From the range (board 36.4: the line found from the bays' shots and one here) is still
  wanted now that the line is set by hand. If not, its board goes.
- At home: Forget network, then a phone gives the timer its network from the Set-up code page.
- At home: unplugged and left alone it goes off after 30 minutes; and on an empty battery by itself. Both seen on a PC
  only.
- Not measured, and nothing waits for it: how long its battery lasts.

**Proofs with hands (16):**
- the clock over a power-off, and the motion sensor's directions against the station's;
- gloves, and water on the screen and the keys;
- a card written while the battery is pulled;
- the light theme in full sun;
- a gun sent from the Kestrel LiNK app on a phone, once more: the first one restarted the station (below);
- the shared remote control on a rifle unit, over its USB cable, and a Kestrel pull and Stream on it: the Kestrel
  service they share gained the station's stream;
- the loader with a finger on the screen as it is switched on (switched on without one: proven, 2026-12-23);
- the light's fade to dark: how fast it should be (its rise on waking looks right to the owner, 2026-12-23);
- the case on the real kit.

## Built

"On the Tab5" means seen running there; "with" says what was behind it.

| What | Board | Where it has run |
|---|---|---|
| The first page, the match's page, a stage as its matchbook page (holds missing) | 35.0, 35.1, 35.2 | On the Tab5, with the rimfire match |
| Targets: a range typed, a direction, From above; aim with the station; north | 35.3 | On the Tab5; aiming and north not yet tried against the real world |
| How to shoot, and a stage changed at the match, As printed asking first | 35.10, 35.7 | On the Tab5, the holds missing |
| Weather by hand: each value typed by the keys or on the numpad, refused outside the unit's limits, deleted, kept over a restart | 35.4 | On the Tab5 |
| Weather and wind from the Kestrel: connected as the phone app is, a reading a second, found again after a dropped link, giving way to a search or a read of its guns; Read on a stage | 35.4, 35.3 | On the Tab5, with the Kestrel emulator and a real 5700 Elite |
| Rifles: found by typing; Remove deletes, the one in use too, and asks first | 35.5 | On a PC in the three skins; on the Tab5 the question and Cancel |
| A rifle from a Kestrel 5700 | 35.5 | On the Tab5, with the Kestrel emulator through the C6; a real Kestrel's 11 guns read in 36 s, none kept |
| A rifle from the Kestrel LiNK app | 35.5 | Built; not yet tried on the Tab5 |
| Load a match, with what the file holds and lacks | 35.6 | On the Tab5 |
| Files written to break the screens | 35.9 | On a PC |
| The frame without the rail, in the three skins, her band following the stage | 35.18, 35.20 | On the Tab5 |
| The keyboard, its two lights, the screen's numpad and keyboard, held keys | 35.8 | On the Tab5, typed on by the owner |
| Settings: skin, brightness, sleep, Wi-Fi, sound, power, motion sensor, version, the card | 35.12 | On the Tab5 |
| Wi-Fi set up from the phone; the update over the air, the C6's radio with it | | On the Tab5, from the local host |
| The agent's interface over Wi-Fi: a match stored, read, changed, removed and put back | | On the Tab5, an agent given only the station's name |
| The clock, set from the internet once Wi-Fi is up and every hour after, kept by its own chip | | On the Tab5; over a power-off not yet tried |
| Written on the card, a file a day: the log (its starts, what is done to the matches and by whom, the Kestrel and Wi-Fi coming and going) | | On the Tab5, read back over the agent's interface |
| The start: the first page lit in 3.9 s; the ring or a bar while there is something to wait for (a new radio, an app loading), in the three skins | | On the Tab5; the ring on a PC |
| The screen's light fades: to dark after Sleep after, on waking, at the start, to a new brightness | | On the Tab5, its level read every 25 ms; waking, a straight line in 0.25 s, looks right to the owner; the fade to dark is still theirs to judge |
| One input box on every page: where typing goes it is boxed, with a cursor that blinks | | On the Tab5 (Find, its cursor); every page on a PC, with the keyboard and without |
| Wi-Fi as phones have it: a switch, the networks heard, one page for each network's password and settings, the phone's way a page of its own; several kept, in the Tab5 only | | On the Tab5, on the owner's network: the one from before taken over, a wrong password said (10 s) and back on its own (3 s), a hidden name nobody answers to, the switch, Join by itself off over a restart, the phone's network opening and closing with its page, Forget and a restart. Not yet: a new network joined with its password typed, a second one kept, a phone going through the set-up again |
| One part for each look (a switch, work under way, a value read, Wi-Fi's symbol) on every page | | On a PC, in the three skins; Settings on the Tab5 |
| A page that changes by itself waits for the finger to lift: the button under it was made again and its tap lost | | On the Tab5: 7 of 14 finger-long taps were taken on the Power page, now 14 of 14 |
| The page behind a dialog blurred whole, once, as it opens; the remote control's snap is what the panel shows | | On the Tab5, read from the panel's memory: no edges; it opens in 0.30 s |
| The shared Wi-Fi service on the unit: its own network kept, joined, lost and found again, the switch, the window running out; idle, wake, rotation | | On owmc-3861330 over USB (v1.5.0-206), no restart; `state_change` passes but for the 70 KB mark for the largest DMA block, which reads 63 KB on the build before too. Not tried: the phone's set-up, and on battery |
| The resolver's care, one for every device (`components/resolver`, `resolver_rifle`): one caller at a time, the rifle in use kept through a gun only looked at | | On owmc-3861330: 64 shots over its four rifles, level and 15 degrees up, 50 to 1200 m, and its stage with each: every digit as before |
| **The station's holds:** drop, wind and gust on the stage, the targets, the plan and the match's cards, for the rifle and the weather in use, a target's angle up or down included; none without a temperature and a pressure (the stage then leads to Weather) | 35.1, 35.2, 35.3, 35.10 | On the Tab5, against the unit with the same rifle and weather: 27 shots, 50 to 1200 m, level, 15 up and 10 down: within 0.01 mil to 500 m, 0.03 at 1200. A build without the resolver shows none, as before |
| **The link:** linked once with the question on the rifle; connected again by itself after a sleep (3 s), a restart of either; Send, Waiting for Pull, On the rifle and when; a stage with a plan sends the plan's numbers, the letters the same on both pages; a card changed on the rifle seen on the station; forgotten from either end, together or apart, and linked again; Not now | 35.27, 35.2, 35.10 | On the Tab5 and owmc-3861330, on their own screens; the holds the same on both. The unit's side also with a PC as the station |
| **The unit with a station:** its Station page, one Pull for the station and the Kestrel, the stage's time first on the timer | 35.27 | On owmc-3861330, both ways up; `state_change` passes with the link open |
| **A real Kestrel's link opens:** the C6's radio says its clock is good to 500 ppm, no longer 60 (`devices/station/radio/sdkconfig.defaults`); an opening that fails is tried again at once, and a link left by an attempt called off is ended | | On the Tab5, Wi-Fi on and the rifle linked. At 60 ppm 0 of 33 openings, the C6's sleep off 0 of 35, its Bluetooth 5 features off 0 of 33; at 500 ppm alone 7 of 7, and 8 of 8 as built, live in 5 to 9 s. A PC opened it 3 of 3, and the unit, as a phone, 5 of 5: the station reads both as claiming 500 ppm. The emulator could not show the fault: its radio is an ESP32-C6, not the Kestrel's. Why the Kestrel's radio needs it was not looked at on the air. The shared part is built for the unit, not run on it |
| **One owner for Bluetooth** (`components/bt_host`) | | A pull, the Kestrel's stream and receiving from the phone app beside the link, on both devices, with the emulator |
| **What the settings check found:** off by itself after an hour untouched, the empty battery's warning and its count, agents let in by a switch, the date and time by hand, upside down | 35.26 | On the Tab5: the hour waited out; the battery pretended (`power pretend`), so the last step, the power going off, is Settings' Switch off, not yet tried by hand. An update that did not start: on a PC only |
| The loader: apps from the card, the station and M5Stack's demo; a copy cut short recovered; each app's settings kept | | On the Tab5 |
| Applications: the loader's list with each app's details, the station's row in Settings that opens it, the app in use saved to the card before another takes its place | | On the Tab5, in Standard; the other skins, no card and nothing to start on a PC |
| **A corrected match file on a stage changed at the match:** the stage's card asks Keep change?, the stage shows both orders with what each changed, one is kept; an agent at work named in the status | 35.22 | On a PC, a corrected file put on through the station's own interface; its look on the Tab5 not yet seen |
| **Practice and the dope card:** targets typed by hand, held and sent as a stage is; the rifle's holds for many ranges, sent for one wind or saved as a page to print. Each a stage of the station's own beside the matches (`services/st_own.c`), the match in use as it was after them | 35.13 | On a PC, with the keyboard and without, in Standard and Claude; on the Tab5 to owmc-3861330: two targets and an 11-row card pulled, the numbers the same |
| **An IPSC stage's plan:** its places in order, the rounds and where to reload for the magazine typed, the walk a place at a time; an agent's plans (`added.runs`), the matchbook's course, or the shooter's own made by touch on the drawing | 35.14 | On a PC, a plan given through the station's own interface and one made by touch; on the Tab5 an agent's two plans taken, its pages not yet tried by hand |
| **The squad:** who shoots, each one's time by the station's own clock (a beep, and one at the stage's time) or typed, the hits, or IPSC's zones and hit factor. The shot timer's link, with each shot, is a later ADR's | 35.15 | On the Tab5: the clock started, stopped and stopped by Back; the score on a PC |
| **The calls and the velocity they fit:** a hit, or how far low or high, on each target; the velocity from a match's calls or one range, and how sure it is; kept only on Keep, beside the Kestrel's record, which stays | 35.16 | On the Tab5 with the resolver, 60 ms for two calls, kept over a restart; not against real shots |
| **Internal memory:** the station's large tables are in the PSRAM (`ST_LARGE`), Load a match's alone 109 KB | | On the Tab5, Wi-Fi and both links up: 290 KB free, 59 KB before |
| **A stage that went, and what was typed since:** a range, a direction or a size changed after Send is offered to the rifle as it is now, and asks Send again once pulled; the wind kept is the one the holds were sent for; a stage of another match on the rifle takes the mark off this one's | | On the Tab5: a range changed after the Pull asks Send again |
| **Wi-Fi on the battery:** off by itself after ten minutes with no network, as the unit; with one that nothing has used for ten minutes the station asks, once; on again when plugged in | | On the Tab5, the battery and the ten minutes pretended (`power pretend`, `wifi unused`) |
| **The agent's interface held to the owner's principles:** the squad and the calls read, the guide 8.4 KB and true, every refusal says where to read | | Two blind agents on a PC; the doors on the Tab5 |
| **Two independent reviews, of the screens and of the code** (2026-12-23), and what they found put right: a change an agent makes to a stage on the rifle asks Send again on the screen; a match's record that can't be read is never written over, and a change the card did not take is said; an upload that stops is let go after 20 s, where it blocked every agent for good; the old match file goes only once the corrected one is whole on the card; a switch-off that does not take gives the light back | | 22 checks of the interface on a PC; the stopped upload and the pages on the Tab5 |
| **The record has one door** (`services/st_plan.c`): the screens and the agent's interface read and write it there. `st_api` and `st_data` are three files each, by what they answer | | The same 22 checks |
| **The screens after the review:** the map's names beside their dots, a wind from behind on it, and targets told from T1's line before north is set; Switch off asks; the notes as large as two lines hold them; DeepSeek's cards apart from her page; a page's title on her paper with no edge, where it looked like a button; P, D and O | 35.2, 35.3, 35.7, 35.8, 35.16, 35.18, 35.28 | On the Tab5 in Claude; the others on a PC |
| **A crash with Bluetooth on keeps its dump** (`components/crash_report`): on the ESP32-S3 the Bluetooth's interrupt runs from the flash, which is shut while the dump is written, and the unit lost every one | | On owmc-3861330, linked: a frozen screen's dump lost before, kept after, with its task and path |
| **The status corner:** Wi-Fi, Bluetooth and the Kestrel switched, Restart, Switch off | | On the Tab5: Bluetooth off, the rifle away in 4 s, and back in 9; the Kestrel let go and back |
| **Targets:** the matches and the lists made by hand in one place; a new list, renamed, removed, sent; New says how an agent is asked. An agent sees a list as a match, and can make one of it | 35.30 | On the Tab5 with owmc-3861330: a list of three typed, sent, pulled and shown on the unit's dope card by its name, then removed. With an agent, and in the three skins, on a PC |
| **The resolver:** one target's holds, now or in a wind asked about, from the first page or a target's Holds | 35.29, 35.3 | On the Tab5 in Claude, its weather pretended (`weather pretend`), as no Kestrel answered: a plus held 2.5 s gave 26 steps. The angle by the station's tilt not tried by hand |
| **Aiming follows the station:** the direction and the inclination on Aim stood still while the page was open | 35.3 | Found while building the angle's page; not tried by hand |
| **New holds, said on the rifle's level** beside the tilt box, until pulled; the station says where Pull is | 35.31, 35.2, 35.11 | On owmc-3861330 with the Tab5: a stage, one sent again after the wind moved, and a dope card, each sent, seen and pulled, by a tap and by a swipe up from all four foregrounds; both ways up and in the three skins; hidden while a one-minute timer was armed, ran and was paused, back when it ended; still waiting after a restart. Every background and foreground with it on: no memory lost, the largest DMA piece 36 KB. Not tried: a real thumb, and the station forgotten while it shows |
| **Another stage pulled starts at target A;** the same one sent again stays where the shooter is | 35.31 | On owmc-3861330 with the Tab5: stage 5 stepped to C, sent again in a new wind, still C with its new holds; then stage 7, at A on the level and its Dope foreground. Before the change it opened at C |
| **The same for a Kestrel's pull and the rifle's own Send,** told apart by the targets' ranges | 35.31 | On owmc-3861330. Send, the level at C of another card: A; the wind changed and sent again: still C, with its new hold; C's range 1 m more: A. Pull from the Kestrel emulator, the level at C: A; stepped to B and the same three pulled again: still B; two pulled: A. The unit put back as found |
| **A match file's own faults are all named:** a known field written the wrong way (`"rounds": "10"`, a range that is only a number) or an unknown one inside a time, a frame, a variant was dropped without a word; so was all past the 64th, and a long mistake was cut at 500 characters | | On a PC: each field of a file with every field broken in turn, 359 breaks, each named or the file refused; the owner's 48 files read with nothing named. On the Tab5, over Wi-Fi: a real match and a badly written one answer as on the PC, in 0.2 s |
| **Every mistake in a matchbook reaches the shooter:** the guide now counts a value printed two ways on two pages, and a doubt | | On the PC stand-in, blind agents (Sonnet 5.6, low effort), five matchbooks: agent.md, "The matchbook's mistakes" |
| **The matchbook's mistakes on the station's own pages:** on their stage, in a list where a tap ticks one settled, and from Targets | 35.32 | On the Tab5 in Claude: a match with five put on over Wi-Fi, three ticked from Targets while another match was in use, still ticked after a restart; its corrected file kept the two that read the same, not the one worded anew, and stage 6 then showed that one alone. The list made in 80 ms. In the three skins, by keys, with words of 1,100 characters, 79 mistakes and the shooter's notes beside them, on a PC |
| **A wind asked about stays** when a page opened from the resolver is closed; **Enter goes to the next target's range,** not to the direction. Both found by the AI shooters trying the station on 2026-12-23 | 35.29, 35.3 | On the Tab5 in Claude: a wind set to 9:00, the angle's page and back, still 9:00; stage 9's four ranges typed with Enter are four ranges with no direction, the wind R1.0 at T1. The screen's numpad, ranges and directions, on a PC |
| **The title on the page, her picture coming in after it,** in place of a patch of her paper; the loader's too | 35.18, 35.21 | On the Tab5 in Claude; both skins, her moods and the longest title on a PC |
| **What nobody had asked for, cut** (the owner, 2026-12-23): Remove on Targets deletes the match, its record with it; no reason on Change; no plate and no line under the resolver's wind; no weather files, stage pictures or event list; the card's free room is in This station; the second lines under questions and rows that only explained, on the three devices | 35.7, 35.12, 35.24, 35.26, 35.28, 35.29, 35.30 | On the Tab5: a match put on over Wi-Fi and removed by touch, its folder gone. The agent's interface on a PC, 31 checks; the pages in the three skins on a PC. On owmc-3861330: Forget the station's question and the weather's Update. The timer's words are built, not yet on a timer |
| **Busy is in use:** the station neither goes dark nor switches off while it works or waits for a phone, the rifle or a Kestrel | 35.5, 35.12, 35.25, 35.27 | On the Tab5, waiting for Kestrel LiNK: its time untouched stayed at 0 for the 5 minutes it waits, then counted. The others by the same test, not each waited out |
| **A second tap on a list's open row takes the page's next step,** the same on every list | 35.5, 35.14, 35.15, 35.24, 35.30 | On the Tab5: a rifle used by two taps. Targets, plans, the squad and the loader's applications on a PC |
| **A gun from Kestrel LiNK restarted the station** (the owner, 2026-12-23): a rifle's file is written on the Kestrel service's stack, 6144 bytes as on the unit, and that takes 7 KB. Each device now gives the size, the station 12 KB. The rifles on the card were as before it | 35.5 | On the Tab5, a PC in the phone's place: two guns added, then two in place of all others; 5300 bytes never used. The 11 guns of the owner's Kestrel were kept before it |
| **An elevation with its letter first,** U2.2 or D0.5, on the unit and the station | 35.2, 35.3, 35.10, 35.13, 35.16 | On owmc-3861330, both ways up: the level, its Dope foreground, the dope card, the editor and the resolver, with D0.5 and U12.2; Stream not, for want of a Kestrel. The station's pages on a PC: on the Tab5 it is flashed, but the emulator was down and no hold could be shown |
| **Every key by what the page is doing;** Backspace and Del; the keyboard's light in the skin's colour | | On the Tab5 by the remote control's keys; by hand, and the light, not yet |
| Starts on the first page; Match opens the matches with none in use; the battery's picture; an update's tag | 35.0 | On the Tab5; the tag on a PC only |
| **Notes** on How to shoot, shown on the stage | 35.10, 35.2 | On the Tab5; the screen's keyboard on a PC |
| **Remote control over Wi-Fi,** and the log kept over a restart (`components/rc_net`) | 35.12 | On the Tab5: a frozen screen's last lines read after it |
| **Switching on:** starts at the first try, its converter given time (the bootloader); the loader sees the touch from cold | | On the Tab5, its power really cut (`off`): 1 ms failed 7 times of 7, 2 ms and more never |
| **Why it started:** the reset, a crash's task and path, the watchdog's tasks, how it was switched off (`components/crash_report`, `services/st_started_esp.c`); the screen's task watched | | On the Tab5: a frozen screen 7 times, a bad read, a stack outgrown, each in the card's log and read back to its line of code; an update over Wi-Fi with the watchdog on |
| **The card after a crash:** told to stop sending before it is started (`services/st_sd_esp.c`, the loader's too) | | On the Tab5, crashed 9 times while it read: 3 times the card was left sending, and it started at the first try each time, in 46 ms. Without it: refused for 3 s, or for good |
| **The loader's saves:** a full card and a card gone in the middle leave the app in use as it was, and nothing half written after the next save | | On the Tab5, its card filled to 2 MB free; the card's clock cut for one taken out |
| **The screen while an app loads:** steady, the panel fed through each flash write (it went cyan for moments) | 35.23 | On the Tab5, by the frames sent: none more than 17.5 ms after the one before, up to 115 ms before |
| **The sizes at which the chip's picture copier stops, gone around:** the PPA, which turns each part drawn into the panel, now and then stops for good at a part whose last piece, of 16 by 64 pixels, has 96 to 127 of them; the screen then stands still until the watchdog restarts the station. Such a part now goes over in two to five that have none (`board/st_display_esp.c`). Found in another application on the same Tab5, which draws in the internal memory. The station draws in the PSRAM, and from there it was never seen: this is for a stop too rare to be met in a test, and for the day its buffers move. The loader does not use the PPA | | On the Tab5, by jobs made for it, both ways up, parts to 64 high and higher. As it was, from the internal memory: stopped in each of the eight cases, after 10 to 4,529 parts; from the PSRAM, 350,000 parts of those sizes: none. As it is, from the internal memory, 266,000 parts of those sizes: none; the sizes it leaves whole, 425,000 jobs: none. 7,120 parts read back from the panel, 4,591 of them sent in several: every pixel right. A page 84.0 ms, 83.4 before; a scroll frame 19.6, 19.4 before |
| **Loading an app from a PC, by an agent too:** `rc_run.py load <file.bin>`, one command; the loader says what it is and does (`help`), takes the file over USB, and comes back to its list after a reset | | On the Tab5, by two agents that knew nothing of it |
| **The loader on Wi-Fi:** firmware put on the card, managed and loaded over HTTP, by an agent, a browser or `rc_run.py load --host`; the station's own way there (`POST /api/v1/applications`); a damaged file never loaded | 35.24 | On the Tab5: the station and XiaomanHID each way by the network alone, every refusal, the loader's own update, the start's time as before; by an agent that knew nothing of it |
| **The release has the loader,** built in CI and in the file for a first flash (`scripts/flash_package.py`) | | The file made on this PC; CI's own run waits for the push |
| **The C6's radio put on only when it changed:** its identity is its code's alone (`components/radio_image/radio_id.py`) | | Built twice, in two folders: the same; the Tab5 flashed five times since with no radio put on |
| **Directions after a restart, a north typed late, and the Kestrel's wind,** each counted from its own zero now, by the unit's rules; a wind given by hand stays (`services/st_aim.c`; [ADR-038](../ADR-038-station_compass/progress.md#faults-found-and-fixed)) | 35.3 | On the PC, 17 walks; on the Tab5, restarted between two targets and the third |
| The match file, format 2, read and drawn | | On a PC, the owner's 48 files; one on the Tab5 |
| A drawn page in 80 to 115 ms, a scroll frame in 22 ms, a tap drawing only what it changes | | On the Tab5 |
| Shared with the unit: the Kestrel service, Wi-Fi, the update, the settings' storage, the remote control's core | | Both devices; the remote control's core not yet on a unit |
