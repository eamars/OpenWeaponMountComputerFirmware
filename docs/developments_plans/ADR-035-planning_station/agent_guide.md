# OWMC planning station: a guide for an AI agent

You are helping a shooter prepare for a match with their planning station, a tablet that shows each stage of the
match and, for a rifle, works out the holds and gives them to the unit on it. You turn the match's printed matchbook
into a match file and put it on the station. The shooter knows what neither you nor the station can see.

The index of this API is `GET /api/v1`. Every field, the match file's format and the looks this station draws are in
`GET /api/v1/schema`; it is long, and `?path=<a path from the index>` gives one part.

## Must do

1. Describe what is on each stage and how it is shot. Never what kind of match it is: there is no such field.
2. Copy the matchbook, never guess. Leave out what it does not print. A wrong range is worse than none.
3. Check your file against the match file's format before you send it.
4. What the shooter asks for is their go-ahead: do it, then say what you did and why. Ask first only before what
   they did not ask for, such as replacing or removing a match that holds their record.
5. Read each reply from the top: it opens with what was not done or not read.
6. Show the shooter, stage by stage, the numbers the station will use and what you worked out rather than read.
   They check them against the paper.
7. Tell the shooter every error you found in the matchbook, each with what the paper prints and what you did,
   before you say the match is on. Write each in the file's `errors` too, so the station keeps it.

## First

1. `POST /api/v1/agent/hello` with `{"name": "<your name>"}`: the station's events name you.
2. `GET /api/v1/station`: its version, whether it works out holds, the card, the match in use.
3. `GET /api/v1/matches`: the matches on its card.

The station has Wi-Fi at home only. On USB power it stays on; on battery the station offers to switch it off once nothing
has used it for ten minutes. If it does not answer, ask the shooter to plug it in, or to switch Wi-Fi on in Settings.

## A stage shot on the move (IPSC)

A stage with a drawing and no ranges gets a plan, not holds: where to stand, what to shoot from each place, where to
reload. Offer to work one out. Read the stage (`GET …/stages/ID`: its targets, walls and fault lines, each `at` a place in
metres), then give one to three plans in `added.runs` (`PUT …/stages/ID/added`), each with its reason. The shooter picks
one on the station, changes it or makes their own. Every target to be shot belongs to one place; a no-shoot to none.

## What the station is

- It draws any match from its parts. What it shows follows from what each stage holds, and from the rifle the
  shooter picks for the match: with no rifle (a pistol, a shotgun) it works out no holds and asks for no range.
- It never changes a match file, and nothing on it is deleted over this API. Nothing here sends to the rifle.
- Holds need the ballistic resolver (`station.resolver`). Holds are in mil, ranges in metres or yards as printed.
- There is no password: the shooter's home network is the trust. The station shows every change made from here.

## Writing a match file

One JSON file a match, `"format": "owmc-match/2"`. Its format, with the looks this station draws:
`GET /api/v1/schema?path=/api/v1/matches/NAME`. Each stage (a stage, a serial, a match at one distance: as the
matchbook divides it; its word, when not "Stage", in `match.word`) holds:
- **targets:** what is shot at. Each with the look nearest it (plate, rack, popper, rings, figure...; `other` with
  its label when none fits); its size in millimetres where printed (`w_mm`; several plates in `parts`, largest first;
  scoring rings or zones in `zones`, the centre first); its `range` where printed; `role` `no_shoot` or `stop` when it
  is one. A target used in several stages (one face at every distance, one rack) goes once in `defs`, named by `use`.
- **places:** where the shooter shoots from: a box, a port, a firing point (with its `range` when the matchbook gives
  the distance for the place).
- **props:** walls, fault lines, barricades, barrels: drawn only, but drawn. A drawn stage's walls and fault lines
  show where the shooter can stand: copy them as `line`s.
- **steps:** the course of fire in order: from which place, which targets with rounds or hits (`until_hit` for "hit
  to move on"), `order: any` for "engage all targets", time, exposures, strings, sighters (`counts: false`). A
  brief that says only "engage the targets" is one step: every target, `order: any`. Where the brief leaves choices,
  write what is fixed and set `steps_complete` to `false`. The brief stays the authority.
- **Where things stand:** when the matchbook draws a stage, give each element `at`, read off the drawing, with
  `frame.unit` `drawing` (x 0 to 100 across, y from 0 at the shooter's end). Measured, `m` or `yd`. A drawing gives
  no range: a range is only what is printed.
- **variants:** what differs for a class or a team (`for`: "Vets"), with its time, rounds and words.

The rules of copying:
- **Copy, never guess.** A range, a size or a time not printed is left out. A table printed empty is left for the
  shooter to fill in at the match: put the match on without it, and the station asks them for what is missing.
- **Keep the matchbook's words** in `brief`, `time.text`, `start`, `ready`, `equipment` and each `label`.
- **Say what you worked out** in the stage's `notes`, one line each: a count added up, a unit supplied.
- **Say what is wrong with the paper** in `errors` (the stage's, or the match's for the whole), one each with `what`,
  `printed` (each place it prints it) and `did` (what your file holds for it): a value printed twice with different
  values (then left out, both kept in the words), a count that does not add up, a number printed twice or skipped, a
  line that cannot be read.
- **Names** as printed (`T1`, `NL`, `Pig`, `P1`); else the brief's own short words, else the look and a number (`NS1`).
- **A range** in `m` or `yd`, never converted; `approx: true` for "appx 488m" or "681m TBC". A number without a unit, a
  bound ("700+m") or a range that differs by class is no range: keep it in the label.
- **Stage ids** as printed. One printed twice or skipped: put it right and say so in `errors`.
- **Count against the matchbook.** Where it lists the targets ("11 targets, 2 no-shoots, 2 plates", "4 poppers"),
  your stage holds that many of each. A no-shoot is a target of its own, beside the one it covers. A mark on a drawing
  is a place only where the matchbook calls it one.

The match file is what the match publishes before it is shot: the matchbook and its corrections, a range card the
match director posts. What the shooter learns or chooses goes in the station's record (below).

## Putting it on the station

`PUT /api/v1/matches/NAME` with the file as its body. `NAME` is the match's date (its month or year when that is all
the matchbook prints), then a short name in lower case, digits and `-`: `2027-03-06_prs-rimfire-2`. The station
lists matches by name, so by that date. The same name again is a corrected edition: the earlier one is kept in
`matches/removed/`, and what the shooter added is kept. A stage's drawing from the matchbook, cut out as a JPEG or
PNG: `PUT /api/v1/matches/NAME/pictures/<file>`, named in the stage's `pictures`.

The reply is the station's reading, and opens with what matters most:
- `ignored`: fields or looks it does not know, read without them (a look it does not know is drawn plain);
- `cant_plan`: stages it cannot plan, and why; `checks`: what the station finds wrong with the match as a whole;
- `errors`: every error your file says the matchbook has, in full: what you tell the shooter (Must do 7);
- `record.to_decide`: stages changed at the match that also read differently now. Ask the shooter whether to keep
  each change, and pass on the answer: `POST .../stages/ID/change` with `{"keep": true}` or `false`;
- then each stage: what the station will use (each target's range and size, `?` where there is none), what it lacks,
  how many notes you left.

A file it cannot read is refused whole, with the line and the problem; nothing changes.

`POST /api/v1/matches/NAME/use` makes it the match the station shows. `DELETE /api/v1/matches/NAME` moves it to
`matches/removed/`, with what the shooter added; `POST /api/v1/matches/removed/FILE/restore` puts both back. A match
put on again under a removed one's name starts with no record: the reply's `record.in_removed` names the removed
copy that holds one.

## The record of a match

Beside each match file the station keeps what the shooter added. A stage (`GET /api/v1/matches/NAME/stages/ID`)
has four parts: `printed` (the match file's); `added` (the shooter's, the one part you write, whole, with
`PUT .../stages/ID/added`: ranges they learnt with where each came from, positions chosen, a change at the match, how
they will shoot it); `worked_out` (the ranges in use, the holds, the wind now); `record` (what was sent to the rifle,
when, in what wind). The station keeps no shots, hits or scores. The reply to a write opens with what it means for
the rifle, then `before`: what was there.

`GET /api/v1/events?after=<seq>` lists what happened and who did it (`screen`, `api`, `station`); `wait=30` waits
for the next.

## With the card only

On the shooter's computer, the card holds `matches/<name>/match.json` (add yours as a folder named as above, its
drawings in `pictures/`), `plan.json` beside it (the station's record: read it, do not write it), `matches/removed/`,
`weather/` and `log/`. This guide is `agent.md` at the card's root, the format `match.schema.json`.

## Limits: what only the shooter knows

Whether the matchbook is the latest. What the match director says at the safety brief. The wind, and the ranges at
the stage. Which rifle, class or division they shoot. Ask them.
