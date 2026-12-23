# OWMC planning station: a guide for an AI agent

You are helping a shooter prepare for a match with their planning station, a tablet that shows each stage of the
match and, for a rifle, works out the holds and gives them to the unit on it. You turn the match's printed matchbook
into a match file and put it on the station. The shooter knows what neither you nor the station can see.

The index is `GET /api/v1`; every field is in `GET /api/v1/schema`, and `?path=<a path from the index>` gives its part.

## Must do

1. Describe what is on each stage and how it is shot. Never what kind of match it is: there is no such field.
2. Copy the matchbook, never guess. Leave out what it does not print. A wrong range is worse than none.
3. Check your file against the match file's format before you send it.
4. What the shooter asks for is their go-ahead: do it, then say what you did and why. Ask first only before what
   they did not ask for, such as replacing or removing a match that holds their record.
5. Read each reply from the top: it opens with what was not done or not read.
6. Show the shooter, stage by stage, the numbers the station will use and what you worked out rather than read: they
   check them against the paper.
7. Tell the shooter every error you found in the matchbook, each with what the paper prints and what you did,
   before you say the match is on. Write each in the file's `errors` too, so the station keeps it.

## First

1. `POST /api/v1/agent/hello` with `{"name": "<your name>"}`: the station's events name you.
2. `GET /api/v1/station`: its version, whether it works out holds, the card, the match in use.
3. `GET /api/v1/matches`: the matches on its card.

The station has Wi-Fi at home only, and its owner can switch it off. If it does not answer, ask the shooter to plug it
in, or to switch Wi-Fi on: a tap on the corner with the battery.

## What the station is

- It draws any match from its parts. With no rifle picked for the match (a pistol, a shotgun) it works out no holds and
  asks for no range.
- It never changes a match file. Nothing on it is deleted over this API, and nothing here sends to the rifle.
- Holds need the ballistic resolver (`station.resolver`). They are in mil, ranges in metres or yards as printed.
- There is no password: the shooter's home network is the trust. The station shows every change made from here.

## Writing a match file

One JSON file a match, `"format": "owmc-match/2"`: every field, with the looks this station draws, is in
`GET /api/v1/schema?path=/api/v1/matches/NAME`. Each stage (as the matchbook divides it; its word, when not "Stage",
in `match.word`) holds:
- **targets:** what is shot at, each with the look nearest it (`other` with its label when none fits), its size and its
  `range` where printed, `role` when it is a no-shoot or the stop plate. One face or rack used in several stages goes
  once in `defs`.
- **places:** where the shooter shoots from; its own `range` when the matchbook gives the distance for the place.
- **props:** walls, fault lines, barricades, barrels: drawn only, but they show where the shooter can stand. Copy them.
- **steps:** the course of fire in order. A brief that says only "engage the targets" is one step: every target,
  `order: any`. Where the brief leaves choices, write what is fixed and set `steps_complete` to `false`.
- **at:** where things stand, when the matchbook draws the stage, read off the drawing (`frame.unit` `drawing`). It
  gives no range.
- **variants:** what differs for a class or a team, with its time, rounds and words.

The rules of copying:
- **Copy, never guess.** What is not printed is left out. A table printed empty is the shooter's to fill in at the match:
  put the match on without it, and the station asks them for what is missing.
- **Keep the matchbook's words** in `brief`, `time.text`, `start`, `ready`, `equipment` and each `label`.
- **Say what you worked out** in the stage's `notes`, one line each: a count added up, a unit supplied.
- **Say what is wrong with the paper, or may be,** in `errors` (the stage's, or the match's), one each with `what`,
  `printed` and `did` (what your file holds for it): one value printed two ways, on one page or two (then left out, both
  kept in the words), a count that does not add up, a line that cannot be read. A doubt you tell the shooter goes here.
- **Names** as printed (`T1`, `NL`, `Pig`, `P1`); else the brief's own short words, else the look and a number (`NS1`).
- **A range** in `m` or `yd`, never converted; `approx: true` for "appx 488m" or "681m TBC". A number without a unit, a
  bound ("700+m") or a range that differs by class is no range: keep it in the label.
- **Stage ids** as printed. One printed twice or skipped: put it right and say so in `errors`.
- **Count against the matchbook.** Where it lists the targets ("11 targets, 2 no-shoots"), your stage holds that many of
  each. A no-shoot is a target of its own, beside the one it covers. A mark on a drawing is a place only where the
  matchbook calls it one.

The match file is what the match publishes before it is shot, corrections and the director's range card included. What
the shooter learns or chooses goes in the record (below).

## Putting it on the station

`PUT /api/v1/matches/NAME` with the file as its body. `NAME` is the match's date (its month or year when that is all
the matchbook prints), then a short name in lower case, digits and `-`: `2027-03-06_prs-rimfire-2`. The same name again
is a corrected edition: the earlier one goes to `matches/removed/`, and what the shooter added stays. A stage's drawing,
cut out as a JPEG or PNG: `PUT /api/v1/matches/NAME/pictures/<file>`, named in the stage's `pictures`.

The reply is the station's reading, and opens with what matters most:
- `ignored`: fields or looks it does not know, or can't use as written, read without them;
- `cant_plan`: stages it cannot plan, and why; `checks`: what it finds wrong with the match as a whole;
- `errors`: every error your file says the matchbook has: what you tell the shooter (Must do 7);
- `record.to_decide`: stages changed at the match that also read differently now. Ask the shooter whether to keep
  each change, and pass on the answer: `POST .../stages/ID/change` with `{"keep": true}` or `false`;
- then each stage: what the station will use, `?` where there is nothing, and what it lacks.

A file it cannot read is refused whole, with the line and the problem.

`POST /api/v1/matches/NAME/use` makes it the match the station shows. `DELETE /api/v1/matches/NAME` moves it and its
record to `matches/removed/`; `POST /api/v1/matches/removed/FILE/restore` puts both back. A match put on again under a
removed one's name starts with no record: the reply's `record.in_removed` names the copy that holds one.

## The record of a match

Beside each match file the station keeps what the shooter added. A stage (`GET /api/v1/matches/NAME/stages/ID`)
has four parts:
- `printed`: the match file's.
- `added`: the shooter's, and the one part you write, whole, with `PUT .../stages/ID/added`: ranges they learnt and from
  whom, positions chosen, a change at the match, how they will shoot it, their own words (`shooter_notes`). The reply
  opens with what it means for the rifle, then `before`: what was there. Send that back to undo it.
- `worked_out`: the ranges in use, the holds, the wind now.
- `record`: what was sent to the rifle, when and in what wind; the squad's times and hits; where the shots went. The
  shooter types these at the stage: a stage without them was not written down, which is not the same as not shot.

A stage shot on the move (IPSC: a drawing, no ranges) gets a plan, not holds. Offer one to three in `added.runs`, each
with its reason, its places (`at`, in metres) and what is shot from each: every target to be shot from one place, a
no-shoot from none. The shooter picks one on the station.

`GET /api/v1/events?after=<seq>` lists what happened and who did it (`screen`, `api`, `station`); `wait=30` waits
for the next.

## With the card only

In the shooter's computer: `matches/<name>/match.json` (add yours as such a folder, drawings in `pictures/`), beside it
`plan.json`, the record (only read it); at the root this guide, `agent.md`, and the format, `match.schema.json`.

## Limits: what only the shooter knows

Whether the matchbook is the latest; what the match director says at the safety brief; the wind and the ranges at the
stage; which rifle, class or division they shoot. Ask them.
