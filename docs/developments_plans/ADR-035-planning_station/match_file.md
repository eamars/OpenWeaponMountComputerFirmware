# The match file

A match, as its matchbook gives it, in one JSON file the station loads. A person or an agent writes it from the
matchbook; the station fills in what the matchbook leaves blank (each target's drop and wind, and ranges found at the
stage) and keeps that apart (see "What the station adds").

The format is checked by [match.schema.json](match.schema.json). A file the station cannot read is refused whole, with
the first problem named; a file it reads is never changed by the station.

## Rules for whoever writes one

- **Copy, never guess.** A value the matchbook does not give is left out (or `null`): a range not printed, a plate
  size not stated, a time per stage not given. The station shows what is missing and asks for it at the stage. A wrong
  range is worse than none.
- **Keep the matchbook's own words** in `brief`, `time_text`, `start` and each target's `label`, as printed, so the
  shooter can check the file against the paper.
- **Say what you inferred.** Anything worked out rather than read (a round count added up from the brief, a unit
  missing from a number, which way "right to left" runs in the table) goes in the stage's `notes`, one line each, and
  so does anything printed twice with different values (the stage page and the summary table). Where two printed
  values disagree, the number is `null` and both stay in the words (`time_text: "105 sec (summary table: 120)"`).
- **Name targets as the matchbook does:** `T1`, `NL`, `FR`, `C`, `Pig`. With no target table, take the brief's own
  short names, else a word of the brief (`Near`, `Far`, `Big`), the same word each time. A target with a big and a
  small plate on one stand at one range is one target with two `plates`.
- **Number the positions in the order they are shot from,** `P1` first, whoever chooses them: a position the shooter
  picks is still a new position, and its `text` says "shooter's choice" where the brief says the shooter chooses
  (a brief that only says "their first position" gives no text). `position: null` is only for a shot whose
  position the brief leaves open (the same one or another).
- **Spell the sequence out** when the brief fixes it, one entry per target engaged, in order. `rounds` is the rounds
  fired there; with `until_hit: true` it is the hits needed (normally 1). Where the brief lists targets without a
  count, write 1 each and say so in `notes`. `plate` is one of that target's `plates` by its `name`; leave it out when
  the plates are not listed. Where the brief leaves choices or is unfinished, write what is fixed and set
  `sequence_complete` to `false`. The brief stays the authority.
- **No cover page:** name the match from what you were given (the file's name), and say so in `match.notes`.
- **Units are in the names:** metres, millimetres, seconds. A plate's size in millimetres is its width (its diameter,
  for a round plate). Convert inches or MOA only when the matchbook gives the number; keep its words in `size_text`.
- **A range as printed:** `range_m` for metres, `range_yd` for yards, never both and never converted; the station
  shows it in the matchbook's unit. A number printed without a unit is no range: keep it in the `label`. A range
  printed as approximate or to be confirmed (`appx 488m`, `681m TBC`) is written with `range_approx: true`; one
  printed as a bound or unknown (`700+m`, `????m`), or different by class (`1000m / 1300m for magnums`), is left out.
- **The time, not the start:** `time_text` is how long the stage runs, as printed (`5 exposures x 3 sec`,
  `A/B class 120sec, C class 130sec`); the start signal or position goes in `start`.

## The shape

```json
{
  "format": "owmc-match/1",
  "match": {"name": "PRS Rimfire, round two", "date": "2027-03-06", "discipline": "PRS Rimfire"},
  "rules": ["Chamber flags must be used at all times."],
  "stages": [
    {
      "number": 4,
      "name": "Port holes",
      "par_time_s": 120,
      "time_text": "120sec",
      "rounds": 10,
      "points": 10,
      "start": null,
      "positions": [{"id": "P1"}, {"id": "P2"}, {"id": "P3"}, {"id": "P4"}, {"id": "P5"}],
      "positions_text": "Five ports in the wall: two low, two in the middle, one at the top.",
      "placards": "Green",
      "targets": [
        {"id": "T1", "label": "1", "range_m": 113, "plates": [{"width_mm": 150}], "size_text": "150mm"},
        {"id": "T5", "label": "5", "range_m": 113, "plates": [{"width_mm": 50}], "size_text": "50mm"}
      ],
      "sequence": [{"position": "P1", "target": "T1", "rounds": 2}],
      "sequence_complete": true,
      "brief": "At the start signal, go to the first position and shoot the largest plate twice..."
    }
  ]
}
```

| Field | Meaning |
|---|---|
| `format` | Always `owmc-match/1` |
| `match.name`, `match.date`, `match.discipline` | As the matchbook's cover gives them; the date as `YYYY-MM-DD` |
| `rules` | The matchbook's general rules, one string each |
| `stages[].number`, `.name` | The stage's number and name as printed |
| `.par_time_s` | The stage's time in seconds when it is one number; `null` when not (a time per target, say) |
| `.time_text` | The time as printed: `105 sec`, `10 sec per target set per shooter` |
| `.rounds`, `.points` | Round count and available points, as printed (points may be a half: `40.5`) |
| `.start` | The start position, as printed |
| `.positions` | The positions in the order they are shot from, `P1` first, each with its words (`text`) when the brief ties words to that position; empty when the brief names none |
| `.positions_text` | The matchbook's POSITIONS line, as printed |
| `.placards` | The target placards' colour, when given |
| `.targets[].id` | The target's name as the brief uses it: `T1`, `NL`, `Pig` |
| `.targets[].label` | Its words in the target table: `1 (Left)` |
| `.targets[].range_m`, `.range_yd` | Its range, in the unit printed; left out when not printed |
| `.targets[].range_approx` | `true` when the matchbook prints the range as approximate or to be confirmed |
| `.targets[].plates` | Its plates, largest first: `name` (`big`, `small`), `width_mm` and `height_mm` when known |
| `.targets[].size_text` | Its size as printed: `125mm`, `KYL Rack`, `3pl KYL`, `100/50mm` |
| `.targets[].side` | `left` or `right` when the table says so |
| `.sequence[]` | In order: `position` (an id, or `null` for the shooter's choice), `target`, `plate` (a name, when the brief says which), `rounds`, and `until_hit: true` for "until an impact is achieved" |
| `.sequence_complete` | `true` when the sequence is the whole course of fire; `false` when the brief leaves choices or is unfinished |
| `.brief` | The course of fire, as printed |
| `.notes`, `match.notes` | What the writer inferred or found printed twice, one line each; the station shows them with the stage |

## How a file reaches the station

- **Over Wi-Fi:** `PUT http://owmc-station-<n>.local/api/v1/matches/<date>_<name>` with the file as its body. The
  station answers with what it read (stages, targets, what is missing) or the first problem. The rest of the agent's
  interface is in [agent.md](agent.md).
- **On the microSD card:** copy it into `matches/` from a PC; the station lists it under Load a match.

## What the station adds

Beside each match file, in `matches/<file>.plan.json`, the station keeps what the shooter adds: ranges found at the
stage, positions chosen, each stage's wind, how each stage is to be shot (each step dialled or held), and when each
stage went to the rifle. A corrected match file, loaded
again under the same name, keeps them: they are matched by stage number and target id.
