# The match file

A match, as its matchbook gives it, in one JSON file the station loads: format 2, `"format": "owmc-match/2"`. A
person or an agent writes it from the matchbook. The station fills in what the matchbook leaves blank (ranges found
at the stage, each target's holds) and keeps that apart (see "What the station adds"). The format is checked by
[match.schema.json](match.schema.json); format 1 ([match_v1.schema.json](match_v1.schema.json)) is what the boards
were drawn from, and `boards/match_v1_to_v2.py` turns a file of format 1 into format 2.

## The idea: the station draws, the writer places

The owner (2026-12-19): no discipline in the file. A match is not decoded as "a PRS match" or "a service rifle
shoot" but as what is on each stage and how it is shot, so a kind of match nobody planned for still fits. The
station holds a catalogue of looks (a plate, a popper, a figure, a wall, a box) and the screens that draw them; the
writer picks a look for each element and says where it stands and in what order it is shot. Like a drawing program
whose shapes are fixed and whose drawings are not.

So the file has four kinds of element in each stage, and the course of fire that ties them together:

| Element | What it is | Looks the station draws |
|---|---|---|
| `targets` | What is shot at | `plate`, `rack` (several plates on one stand), `spinner`, `star`, `popper`, `rings` (a target with scoring rings), `figure` (a shape: a torso, an animal, a service figure), `clay`, `other` |
| `places` | Where the shooter shoots from | `area` (a box or a shooting area), `point` (a port, a mark, a firing point), `other` |
| `props` | What stands on the stage and is not shot at | `wall`, `fault_line`, `barricade`, `port`, `barrel`, `tyre`, `table`, `vehicle`, `start`, `other` |
| `steps` | The course of fire, in order | Each: from which place, which targets with rounds or hits, and how (order, time, exposures, strings, sighters, who of a team, which firearm) |

A target used in several stages (one face at every distance, one rack moved about) is written once in the match's
`defs` and named by `use`. What differs for a class, a division or a team goes in the stage's `variants`.

**The catalogue grows; the files do not break.** A look the station does not know (a file written for a later
station) is drawn plain, as a labelled box, and the station's reading names it under `ignored`. A field it does not
know is read without. A new look is a new drawing in the station, not a new format.

## Every discipline, from the owner's matchbooks

Each kind of match among the owner's matchbooks, and how it is written. None is a field; each is only how its parts
are filled.

| Kind | How its stages are written |
|---|---|
| PRS, rimfire PRS, NRL22 | Plates and racks with ranges and sizes; places by the barricade or the prop they are on; steps per position, `until_hit` for "hit to move on" |
| Long range, ELR | Plates at far ranges, often `approx`; one or two places; steps by target |
| Field and hunter matches | `figure` (animals) with their zones, ranges often not printed; places by position (`text`: "kneeling", "sitting") |
| Fullbore, F-class, target rifle | A stage per distance (or per day, as the programme divides it), `group` for the day; one `rings` target in `defs`, used at each distance; one place, the firing point, with its `range`; sighters as a step with `counts: false` |
| Service rifle | A stage per serial (`match.word`: "Serial"); `figure` targets (Fig 11, Fig 12); positions as places' `text`; `exposures` for snaps; the mad minute as one step and its time |
| Smallbore, air, ISSF, WA1500 | `rings` targets with their `zones`; places with a `range` each (the WA1500's 7, 15, 25, 50 m lines); strings as `repeat` |
| IPSC, USPSA, practical pistol, PCC, mini-rifle | The stage's drawing: `figure` targets and their no-shoots, `popper`s, `plate`s, walls and fault lines as `props` with `line`, the shooting areas as `places` with `outline`, `frame.unit: drawing`; "engage the targets" as one step with `order: any` |
| Steel challenge, action pistol | `plate`s placed from the drawing, the `stop` plate as `role: stop`, strings as `repeat` |
| Shotgun, practical shotgun | `clay`, `popper`, `plate`; the station asks for no range (there is no rifle) |

With no rifle for the match, the station works out no holds and asks for no range: the rifle the shooter picks
(Rifles) decides it, never the file.

## Where things stand

An element's `at` (a point), `line` (a wall, a fault line) or `outline` (an area) are in the stage's `frame.unit`:
- `m` or `yd`: measured, y downrange from the shooter's end, x to the right. The station draws it to scale.
- `drawing`: read off the matchbook's drawing, x from 0 to 100 across, y from 0 at the shooter's end. The station
  draws it to the drawing's proportions, without a scale. **A drawing gives no range:** a range is only what is
  printed, in the target's (or the place's) `range`.

A stage with no positions and its ranges is drawn as a line from 0 to the farthest target. A stage with neither is
its words.

## Rules for whoever writes one

- **Describe, never classify.** What is on the stage and how it is shot; never what kind of match it is.
- **Copy, never guess.** A value the matchbook does not print is left out: a range, a size, a time. The station
  shows what is missing, and with a rifle asks for it. A wrong range is worse than none.
- **Keep the matchbook's own words** in `brief` (whole), `time.text`, `start`, `ready`, `equipment` and each `label`,
  as printed, so the shooter can check the file against the paper.
- **Say what you worked out** in the stage's `notes`, one line each: a count added up, a unit supplied.
- **Say what is wrong with the paper** in `errors`, the stage's or the match's, one each: what it is about, what the
  paper prints (each place it prints it), and what the file holds for it. A value printed twice with different
  values, on one page or two, a count that does not add up, a number printed twice or skipped, a line that cannot be
  read; and what only may be wrong, said as a doubt. A value printed twice is left out, both kept in the words. The
  station lists every error before the stages, and the writer tells the shooter each: they are what the shooter checks
  on the paper.
- **Count against the matchbook.** Where it lists the targets ("11 targets, 2 no-shoots, 2 plates"), the stage holds
  that many of each. A no-shoot is a target of its own (`role: no_shoot`).
- **Names as printed:** `T1`, `NL`, `Pig`, `PL1`, `Box A`. With none printed, the brief's own short words, else the
  look and a number (`NS1`, `W1`). Places in the order first used, `P1` first, where the matchbook names none.
- **A range as printed:** `range.m` or `range.yd`, never both and never converted; `approx: true` for "appx 488m" or
  "681m TBC". A number without a unit, a bound ("700+m"), or a range that differs by class is no range: keep it in
  the label. A firing point's distance goes on the place, and then counts for every target shot from it.
- **A size in millimetres** is a width (a diameter, if round). Convert inches only when a number is printed; keep
  the words in `size_text`. Several plates on one stand: `parts`, largest first.
- **The course of fire** is spelled out where the brief fixes it. Where it leaves choices, write what is fixed and
  set `steps_complete` to `false`. The brief stays the authority.
- **Stage ids as printed** (`4`, `A`, `MM`). One printed twice or skipped: put it right and say so in `errors`.

## A stage, in short

```json
{
  "format": "owmc-match/2",
  "match": {"name": "PRS Rimfire, round two", "date": "2027-03-06"},
  "stages": [{
    "id": "4", "name": "Port holes", "time": {"s": 120, "text": "120sec"}, "rounds": 10,
    "places_text": "Five ports in the wall",
    "places": [{"id": "P1", "look": "point", "label": "low left port"}],
    "targets": [
      {"id": "T1", "look": "plate", "shape": "round", "w_mm": 150, "range": {"m": 113}},
      {"id": "T2", "look": "rack", "range": {"m": 113}, "parts": [{"name": "1", "w_mm": 100}, {"name": "2", "w_mm": 50}]}
    ],
    "steps": [{"place": "P1", "engage": [{"target": "T1", "rounds": 2}, {"target": "T2", "part": "2", "until_hit": true}]}],
    "steps_complete": false,
    "brief": "At the start signal, go to the first port and shoot the largest plate twice...",
    "notes": ["The brief leaves the order of P2 to P5 to the shooter."],
    "errors": [{"what": "the ports", "printed": "five in the brief, four on the drawing",
                "did": "five places, as the brief says: the brief is the authority"}]
  }]
}
```

Every field, with its meaning, is in [match.schema.json](match.schema.json): the station serves that file as it is
(`GET /api/v1/schema`), so its descriptions are the reference, not this page.

## How a file reaches the station

- **Over Wi-Fi:** `PUT http://owmc-station-<n>.local/api/v1/matches/<date>_<name>` with the file as its body, and
  each picture with `PUT …/pictures/<file>`. The station answers with what it read, or the first problem. The rest of
  the agent's interface is in [agent.md](agent.md).
- **On the microSD card:** a folder in `matches/`, named as above, holding `match.json` and its pictures in
  `pictures/`; the station lists it under Targets.

## What the station adds

Beside each match file, in the same folder, `plan.json` holds what the shooter adds: ranges found at the stage,
places chosen, each stage's wind, how each stage is to be shot (each step dialled or held), when each stage went
to the rifle, and which of the matchbook's mistakes (`errors`) are settled. A corrected match file, loaded again under the
same name, keeps them: they are matched by stage id and target id, a mistake by its stage and its words.

## How the station draws it

The screens are made from the file by the station's firmware (`devices/station/main/ui`, reading it with
`devices/station/components/match`), the same code on the station and on a PC, where `tools/sim` shows them in a window or
draws them to pictures:
- **A part is shown only when the stage holds its data:** no empty column, no blank box, no made-up value.
- **The stage's page** puts first what it is planned from: the dope table when its targets have ranges or sizes,
  else its picture, else its course of fire. Then the picture, the course and the brief, as room allows; what does
  not fit becomes a button to its own page.
- **The main action** is the next thing the stage needs, and only with a rifle: Add targets, then Find ranges, then
  Send to the rifle (with the resolver).
- **Size in mil** is worked out from `w_mm` and the range (mm / m), never from words.
