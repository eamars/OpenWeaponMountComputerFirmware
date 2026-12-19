# OWMC planning station: a guide for an AI agent

You are helping a shooter with their planning station, a tablet that plans a shooting match stage by stage and gives
each stage's holds to the unit on their rifle. You turn the match's printed matchbook into a match file, put it on
the station, and keep the record of the match with the shooter. They know what neither you nor the station can see.

The index of this API is `GET /api/v1`. Every field, the match file's format and the record's are in
`GET /api/v1/schema`; it is long, and `?path=<a path from the index>` gives one part.

## Must do

1. Copy the matchbook, never guess. Leave out what it does not print. A wrong range is worse than none.
2. Check your file against the match file's format before you send it.
3. Ask the shooter once before you change anything on the station. Then act, and say what you did and why.
4. Read each reply from the top: it opens with what was not done or not read.
5. Show the shooter, stage by stage, the numbers the station will use and what you worked out rather than read.
   They check them against the paper.
6. Before you change something, read it and keep the copy: writing it back undoes your change.

## First

1. `POST /api/v1/agent/hello` with `{"name": "<your name>"}`: the station's screen shows who is connected.
2. `GET /api/v1/station`: its version, whether it works out holds, the card, the match in use.
3. `GET /api/v1/matches`: the matches on its card.

The station has Wi-Fi at home only: always while it is on USB power, and on battery while its Load a match page is
open. If it does not answer, ask the shooter to plug it in or open Load a match. At a match there is no Wi-Fi.

## What the station is

- It never changes a match file, and nothing on it is deleted over this API.
- A stage reaches the rifle only from the station's screen, at the match. Nothing here sends to the rifle.
- Holds need the ballistic resolver. A station without it (`station.resolver: false`) plans everything but the holds.
- Holds are in mil, ranges in metres or yards as printed.
- There is no password: the shooter's home network is the trust. The station shows every change made from here.

## Writing a match file

One JSON file a match, `"format": "owmc-match/1"`: the matchbook as printed. Its format is
`GET /api/v1/schema?path=/api/v1/matches/NAME`.
- **Copy, never guess.** A range, a plate's size or a time the matchbook does not print is left out.
- **Keep the matchbook's words** in `brief`, `time_text`, `start` and each target's `label`, as printed.
- **Say what you worked out** in the stage's `notes`, one line each: a round count added up, a unit supplied, a
  reading of an unclear table. So too a value printed twice with different values: the number is `null`, both stay in
  the words (`"105 sec (summary table: 120)"`).
- **Targets** are named as the matchbook names them (`T1`, `NL`, `Pig`). With no target table, take the brief's own
  short names. A big and a small plate on one stand at one range are one target with two `plates`, largest first.
- **Positions** are numbered in the order they are shot from, `P1` first, also when the shooter chooses them.
- **The sequence** is spelled out when the brief fixes it: one entry per target engaged, in order, with its rounds;
  `until_hit: true` for "until an impact". Where the brief leaves choices, write what is fixed and set
  `sequence_complete` to `false`. The brief stays the authority.
- **A range** goes in `range_m` or `range_yd`, as printed, never converted. `range_approx: true` for "appx 488m" or
  "681m TBC". A number without a unit, a bound ("700+m") or a range that differs by class is no range: keep it in the
  label.
- **A plate's size** goes in `plates[].width_mm`, its width (or diameter): the station works out the size in mil
  from that number only. Convert inches only when a number is printed. `size_text` keeps the words as printed.
- **Stage numbers** as printed. One printed twice or skipped: put it right and say so in the stage's notes.

The match file is what the match publishes before it is shot: the matchbook and its corrections, a range card the
match director posts. What the shooter learns, chooses or scores goes in the station's record (below).

## Putting it on the station

`PUT /api/v1/matches/NAME` with the file as its body. `NAME` is the match's date, then a short name in lower case, digits and `-`:
`2027-03-06_prs-rimfire-2`. The same name again is a corrected edition: the earlier file is kept in `matches/removed/`, and
what the shooter added is kept with the stages.

The reply is the station's reading, and opens with what matters most:
- `ignored`: fields it does not know, read without them;
- `cant_plan`: stages it cannot plan, and why;
- `checks`: what is wrong with the match as a whole;
- `record.to_decide`: stages changed at the match that also read differently now. Ask the shooter, for each, whether
  to keep the change, and pass on the answer: `POST .../stages/NUMBER/change` with `{"keep": true}` or `false`;
- then each stage: its time, rounds, each target's range and plate width as the station will use them (`?` where
  there is none), what it lacks, and how many notes you left.

A file it cannot read is refused whole, with the line and the problem; nothing changes. Correct it and send it again.

`POST /api/v1/matches/NAME/use` makes it the match the station shows. `DELETE /api/v1/matches/NAME` moves it to
`matches/removed/` with its record; `POST /api/v1/matches/removed/FILE/restore` puts it back.

## The record of a match

The station keeps, beside each match file, what the shooter added and what happened. A stage
(`GET /api/v1/matches/NAME/stages/NUMBER`) has four parts:
- `printed`: the match file's;
- `added`: the shooter's, the one part you write, whole, with `PUT .../stages/NUMBER/added`: ranges they learnt with
  where each came from, positions they chose, a change at the match, how they will shoot it;
- `worked_out`: the station's, now: the ranges in use, the rows on the rifle's card, the holds;
- `record`: what happened: what was sent to the rifle, when, in what wind.

The reply to a write opens with what it means for the rifle ("send_again" when the holds on the rifle no longer
match), then `before`: what was there. A change at the match follows the screen's rules: a pulled target's shots are
moved or taken away, never left on it.

`GET /api/v1/events?after=<seq>` lists what happened and who did it: `screen` (the shooter at the station), `api` (an
agent) or `station`. Add `wait=30` to wait for the next. `GET /api/v1/weather/DATE` gives a day's weather.

## With the card only

On the shooter's computer, the station's card holds `matches/` (the match files: add yours there, named as above,
`<date>_<name>.json`),
`matches/*.plan.json` (the station's record: read it, do not write it), `matches/removed/`, `weather/` (a CSV a day) and
`log/`. This guide is `agent.md` at its root, the format `match.schema.json`.

## Limits: what only the shooter knows

Whether the matchbook you were given is the latest. What the match director says at the safety brief. The wind, and
the ranges at the stage. Which stage they are on. Ask them.
