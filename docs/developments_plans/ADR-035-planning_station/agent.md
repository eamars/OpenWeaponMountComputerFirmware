# The station's interface for an AI agent

How an AI agent turns a matchbook into a match file, puts it on the station, and keeps the record of the match with
the shooter. Part of [ADR-035](README.md). The guide the station would serve is drafted in
[agent_guide.md](agent_guide.md).

Status: **designed on paper, not built, not approved.** There is no Tab5 yet. Step 4b of the ADR rehearses it on a
PC stand-in before any of it is built into the station.

It follows the principles of OpenTrickler's article on interfaces for AI agents (in that project,
`docs/articles/agent-facing-interface-design-principle.md`): the agent has an entry point and a person, and nothing
else; it is designed from what a person will say; every door leads to the same documents; the description is made
from what the system runs on; every byte served costs the reader; a write is whole and has a way back; a reply
teaches; what must not be missed comes first; a record says who did it; and it is tested with a reader who knows
nothing.

## What it is for

The owner (2026-12-17): "Eventually I will ask the AI agent to consume the matchbook, and push the serialized data
to the station." And (2026-12-19) an interface for an agent to:
1. decode the matchbook;
2. upload it to the station;
3. manage and run the bookkeeping of the match.

Then (2026-12-19), on the first draft: "the station is primarily for preparation purposes. Please make sure all
shooting discipline are captured, not just PRS. [...] I don't want the agent to hard code discipline of the match.
[...] the match should be decoded as the target placement, target type etc. [...] station provides storage, interface
and widgets, then the AI agent will provide serialized data." So the bookkeeping is the preparation's: what the
shooter adds before and at the match, and what went to the rifle; never scores or results. And the match file
(format 2, [match_file.md](match_file.md)) has no discipline: it describes each stage's targets, places, props and
course of fire, picked from the looks the station draws.

**The reader** is the shooter's own agent, which has never seen this repository:

| It has | It has not |
|---|---|
| The matchbook: a PDF, photos of the pages, a web page | This ADR, the station's source, any earlier session |
| One of three entry points (below) and an HTTP client, often only `curl` | Eyes on the paper's latest edition, the range, the wind |
| The shooter, in conversation | The rifle, or anything outside the station |
| The habits of every API it has seen | Any promise that it is the model the text was tried with |

**Where the agent runs decides what it can reach.** An agent on the shooter's own computer reaches the station on
the home network. An agent in the cloud (a chat in a browser or a phone app) cannot reach anything on the home
network: it can only write the file for the shooter to copy. So the station has three doors, and the same guide
behind each:

| The agent is given | It reaches |
|---|---|
| The station's name, `owmc-station-<n>.local` (New targets shows it, 35.30) | The station over Wi-Fi: everything below |
| The station's card, in the shooter's computer | The match files, the record to read, and the guide (`agent.md` at the card's root) |
| Only the matchbook and "my OWMC planning station" | The project's page on GitHub, which links the guide and the match file's format |

## The use cases

What a shooter will say to the agent, and where each stands. "On record" means a board or this ADR already has it;
"proposal" means one of the proposal boards (35.12 to 35.17), not approved; "new" means it is on no record yet. The
counts are from the 48 match files of 2026-12-17 (450 stages, 1078 targets).

### Decode

| The shooter says | What the agent needs from the station | Where it stands |
|---|---|---|
| D1. "Here's the matchbook for Saturday. Put it on my station." | The format and the writer's rules; the station's reading of the file, to check with the shooter | On record (35.30, the match file). Done 48 times by agents given only the format |
| D2. "The club sent a corrected matchbook." | The new edition replaces the old under the same name; what the shooter added is kept; a stage changed at the match and also in the new file is pointed out | On record (Changes at the match) |
| D3. "The match director posted the ranges for stage 9." | Where a range goes: the match file (published by the match) or the record (learnt by the shooter) | New. 107 of 450 stages lack some range, 32 name no target |
| D4. "Check this match file a friend made." | The station's reading, without having to read the format first | On record (read leniently, refused with a reason) |
| D5. "Make me the file; I'll copy it onto the card." (a cloud agent) | The format and the rules from the project's page | New |
| D6. "Here's the pistol nationals' stage sheets." / "the fullbore programme" / "the club's mail and the score sheet" | One format for every kind of match: the looks the station draws, where each stands (read off a drawing, without a scale), the course of fire | New (format 2). Tried blind on all three, below |
| D7. "Put the stage drawings on too." | A stage's picture from the matchbook, stored with the match and named by the stage | New (format 2's `pictures`) |

### Upload and the matches on the station

| The shooter says | What the agent needs | Where it stands |
|---|---|---|
| U1. "Put it on, and make it the match." | Store, then make it the match in use | On record (35.30's Open) |
| U2. "What matches are on my station?" | The list, newest first, the one in use marked | On record (35.30) |
| U3. "Take last season's matches off." / "Put that one back." | Remove that can be undone, and Put back | New for matches; the same as Rifles' Remove (35.5) |
| U4. "I only have the card." | The card's own folders and the guide on it | On record (the card's layout) |

### The bookkeeping: what the shooter adds, and what happened

| The shooter says | What the agent needs | Where it stands |
|---|---|---|
| B1. "My mate lasered stage 9: T1 412, T2 455." | Add a range with where it came from, kept beside the match file | On record (ranges found are the shooter's) |
| B2. "Stage 4's T5 is pulled, its two shots go on T4." (told after the safety brief) | A change at the match, as 35.7 makes it, with the same rules | On record on the screen (35.7); new over the API |
| B3. "For stage 3, dial once, then hold." | How to shoot, set as 35.10 sets it; the station does the sums | On record (35.10) |
| B4. "How did my match go? What did I hold on each stage, and in what wind?" | Each stage: what was sent to the rifle, when, the wind and weather it was sent with, what changed | On record as kept (the plan file, the weather file); reading it is new |
| B7. "What did I hold at 450 m at this range last year?" | The matches kept, and each one's record | New |
| B8. "Why didn't stage 4 reach my rifle?" | What happened, and who did it, in order | On record as the station's log; new as an event list |

Not asked by anyone yet, and so not designed: a rifle written by the agent from load data, and anything sent to the
rifle (below). Not wanted: scores, results and calls after the match (the owner, 2026-12-19: the station is for
preparation).

## What the use cases decide

1. **The agent decodes; the station reads.** The station has no decoder (already under Not in this ADR). Its part is
   to serve the format and the writer's rules, to read a file and say what it read and lacks, and to keep it. The
   reading is short: made from the 48 files by a prototype of the reply, it is 0.5 to 3.8 KB, about a seventh of the
   file it reads. An agent can read it and tell the shooter, stage by stage.
2. **The match file is what the match publishes; the record is the rest.** What the match's organisers publish about
   the match before it is shot (the matchbook, its corrected editions, a range card the match director posts) goes in
   the match file, as a new edition. What the shooter learns, chooses and does goes in the station's record
   beside it, each with where it came from. So the station can show a printed range apart from a lasered one, and a
   corrected matchbook keeps what the shooter added (as the ADR already says).
3. **Every shared thing has one owner** (the link's own rule). The match file is the person's, written by them or
   their agent, never changed by the station. The record (the `.plan.json`) is the station's: the agent asks the
   station to change it, over Wi-Fi, and never writes the file on the card, since the station's rules for it (a pulled
   target's shots, a change kept with the stage as it stood) would be skipped. The weather and the log are the
   station's, and only read.
4. **Nothing over this interface reaches the rifle.** No sentence above needs it: the stage goes to the rifle at the
   match, from the station's screen, by a person who sees the rifle. And there is no Wi-Fi in the field.
5. **Every write is whole, and has a way back.** A match file replaced or removed is kept in `matches/removed/` on the card
   and put back with one request. A stage's additions are written whole, and the reply carries what was there
   before. Nothing is deleted over the interface: removing for good stays on the station's screen, as for rifles.
6. **What the station sees of the agent.** A hello shows the agent's name on the screen. Every change made over Wi-Fi
   is drawn as a change the shooter didn't make (35.11's motion: it lights and fades), with the agent's name when it
   said hello, so the person at the station sees it.
7. **The agent describes; the station draws.** The station holds the looks (a plate, a popper, a figure, a wall, a
   box), the screens that place them, and the rules that decide what a stage's page shows. The agent picks a look
   for each element, says where it stands and in what order it is shot. Nothing in the file says what kind of match
   it is, so a new kind needs no new format, and a look the station lacks is drawn plain and named in `ignored`.

## Where the station is reachable

The station has Wi-Fi at home only (the owner, 2026-12-19: power). Board 35.12 left open whether Wi-Fi is off unless a
match file or an update is fetched. The agent needs a plain answer to "is the station there?". The owner's (2026-12-22), as the rifle's unit has it:
- **On USB power** (charging at home), the station keeps its Wi-Fi joined, and the interface is always there.
- **On battery,** Wi-Fi goes off by itself after ten minutes with no network. With one that nothing has used for ten
  minutes, the station asks, once, whether to switch it off. Off either way, it is on again when plugged in, at the next
  start, or by its switch in Settings.
- **At the match,** there is no Wi-Fi. A change told by the match director is made on the screen (35.7); the agent
  reads it from the record at home.

The cost: an agent can't reach a station whose Wi-Fi went off. The guide says so, and tells the agent to ask the shooter
to plug the station in or switch Wi-Fi on.

**No PIN.** The unit's remote control over Wi-Fi has none (ADR-013: the same trust as the USB console), and every
write here can be undone. Should the owner want proof that someone is at the station, OpenTrickler's way fits: four
digits shown on the station's screen, asked for every write, off by default.

## The interface, on paper

HTTP on port 80 at `owmc-station-<n>.local`, JSON in and out, as the unit's names go. A path written with a capital
word (`NAME`, `ID`) takes a value; every list gives each item's own path, so nothing has to be put together, and
nothing printed has braces a shell would read.

### The doors

| Door | Answer |
|---|---|
| `GET /` | Five lines of plain text: what this is, `GET /api/v1/agent` first, the index, the schema |
| `GET /llms.txt` | The guide |
| A path that does not exist | 404, the error body (below) with `"see": "/api/v1"` |
| A GET of a path that only takes PUT or POST | 200, its usage: method, fields, an example body |
| A query the path does not take | 400 `unknown_parameter`, naming it |
| The card's root | `agent.md`, the guide, and `match.schema.json`, written by the station when they differ from its own |
| The project's README on GitHub | A line naming the guide and the match file's format |

### The paths

| Path | What it is |
|---|---|
| `GET /api/v1/agent` | The guide: Markdown, compiled into the firmware, at most 8.5 KB |
| `POST /api/v1/agent/hello` | `{"name": "Claude"}`: the station's screen shows who is connected, for 2 s |
| `GET /api/v1` | The index: every path, its methods, one line each |
| `GET /api/v1/schema` | Every resource's fields, the match file's format and the record's; `?path=` gives one path's part |
| `GET /api/v1/station` | Who and how it is: name, version, whether it has the resolver, the card, the clock, Wi-Fi, the match and rifle in use, the links |
| `GET /api/v1/matches` | The match files on the card, newest first: name, match name, date, stages, the one in use, whether it has a record |
| `GET /api/v1/matches/NAME` | The file, as it came |
| `PUT /api/v1/matches/NAME` | Store a match file. The reply is the station's reading |
| `DELETE /api/v1/matches/NAME` | Move it and its record to `matches/removed/`. The reply names how to put it back |
| `POST /api/v1/matches/NAME/use` | Make it the match in use |
| `GET /api/v1/matches/NAME/stages` | The station's reading: the match's counts, then each stage in a few lines: what it holds, lacks, its state |
| `GET /api/v1/matches/NAME/stages/ID` | One stage: `printed`, `added`, `worked_out`, `record` |
| `PUT /api/v1/matches/NAME/stages/ID/added` | What the shooter added to the stage, whole |
| `POST /api/v1/matches/NAME/stages/ID/change` | Keep or drop a change made at the match, after a corrected edition |
| `PUT /api/v1/matches/NAME/pictures/FILE` and `GET` | A stage's picture from the matchbook, a JPEG or PNG at most 1 MB, named in the stage's `pictures` |
| `GET /api/v1/matches/removed` | The match files removed or replaced, each with when and why |
| `POST /api/v1/matches/removed/FILE/restore` | Put it back under its name; a file there now goes to `matches/removed/` in turn |
| `GET /api/v1/weather` and `GET /api/v1/weather/DATE` | The days kept, and a day's readings as the card's CSV |
| `GET /api/v1/events` | What happened, numbered, with who did it; `?after=SEQ` from where the agent left off, `?wait=30` held until the next |
| `GET /api/v1/log/DATE` | The station's own log, as on the card |

Twenty-one under `/api/v1`, and the two doors. As JSON, this table is about 3 KB of index; the guide is at most
8 KB, the match file's format 17 (with each field's meaning and the looks), the reading 0.5 to 3.8.

**The name of a match** is its folder's name on the card, `<date>_<name>` (`2027-03-06_prs-rimfire-2`),
the match's date first, then lower case, digits and `-`, at most 64 characters in all. The agent chooses it; the guide says how. The same name again is a
corrected edition.

### The station's reading: the reply to a PUT

What must not be missed comes first: what was not read, then what can't be planned, then the rest. Each fact once:
a stage's gaps are said in its own line, not again in a list above it.

```json
{"ignored": ["stages[3].equipment"],
 "cant_plan": [],
 "checks": [],
 "errors": ["stage 9, rounds: printed 10 on the stage page, 12 in the summary table; the file: left out, both kept in the brief"],
 "stored": "matches/2027-03-06_prs-rimfire-2/match.json",
 "replaced": "matches/removed/2027-03-06_prs-rimfire-2.2027-03-04_2010/match.json",
 "record": {"kept": true, "to_decide": [], "in_removed": []},
 "in_use": false,
 "match": {"name": "PRS Rimfire, round two", "date": "2027-03-06", "stages": 10, "targets": 37, "rounds": 106},
 "holds": {"ranges": "33 of 37", "plate_sizes": "14 of 37", "whole_courses": "9 of 10", "times": "10 of 10"},
 "stages": [
   {"id": "4", "name": "Port holes", "time": 120, "rounds": 10, "state": "ready", "notes": 2,
    "targets": ["T1 113 m 150 mm", "T2 113 m 125 mm", "T3 113 m 100 mm", "T4 113 m 75 mm", "T5 113 m 50 mm"],
    "lacks": []},
   {"id": "9", "name": "Ranging", "time": 120, "rounds": 10, "state": "needs_ranges", "notes": 3,
    "targets": ["T1 ? ?", "T2 ? ?"], "lacks": ["ranges for T1, T2"]}]}
```

- **`ignored`:** fields and looks the station does not know (a file written for a later station), and known fields not of
  their kind ("stages[0].rounds: not a number"), read without them; an element of a look it lacks is drawn plain, with
  its label. Past 64, the last line counts the rest.
- **`cant_plan`:** a stage the station can't plan, with why ("the shot after P2 names T9, which the stage lacks"); its
  brief is still shown, the rest of the match works.
- **`checks`:** what the station finds wrong with the match as a whole: a stage number twice or skipped, a range of
  0 or 5000 m.
- **`errors`:** what the writer found wrong with the matchbook, every one in full: the match's, then each stage's,
  each with what the paper prints and what the file holds for it (the file's `errors`, kept apart from its `notes`).
  An error the writer kept to itself is caught only by the paper; listed here, the agent tells the shooter and the
  station keeps it. Each stage line counts its own (`errors`). (Asked by the owner after the rehearsal: a reference
  file had guessed one round count and dropped another, and said nothing.)
- **`record.to_decide`:** after a corrected edition, each stage changed at the match that also reads differently in
  the new file. The shooter keeps the change or drops it, on the screen or through the agent (below).
- **`time`:** the stage's time in seconds, or `null`; then `time_text`, its words, when there are no seconds (two
  times printed, "10 sec per target"). One type always, found by the rehearsal.
- **`targets`:** each one as the station will use it: its range as printed (`~488 m` when approximate, `412 yd` in
  yards), then its plates' widths in millimetres (`100/50 mm`), `?` for each it has none of. Only the numbers the
  station uses, never the words beside them: a size kept only in `size_text` reads `?`, so a size the writer left in
  words shows up. These are the numbers the shooter checks against the paper. (Found by the blind decode below.)
- **`notes`:** how many the writer left. The guide asks the agent to tell the shooter the ones it worked out, not the
  ones kept because the format has no field for them. The 48 files hold 1588 notes, 446 of 450 stages have some;
  in a sample of 25, about two in three were of the second kind (equipment, scoring, a target's angle, a team).
- **`state`:** the stage card's state (35.1, 35.9), as a code: `needs_targets`, `needs_ranges`, `needs_wind`,
  `drops_ready`, `ready`, `sent`, `on_rifle`, `send_again`, `cant_plan`, `check_range`, `beyond_reach`, and
  `as_printed` where no holds are worked out (no resolver, or no rifle chosen). The schema gives each one's words on
  the screen.
- **`to_decide`** on a stage: a change made at the match that a corrected edition since changed too. The station
  keeps the question with the stage until it is answered, so an agent that missed it in the reply to the edition
  finds it in every reading after. (Found by the rehearsal.)
- **`record.in_removed`:** a match put on under a name whose removed copy holds a record starts with none; this
  names the copy, and its restore. (Found by the rehearsal.)

`GET /api/v1/matches/NAME/stages` answers the same reading, without `stored` and `replaced`, with each stage's state
as it is now.

A file that is not a match file is refused whole, and nothing on the station changes:

```json
{"error": {"code": "not_a_match_file", "line": 212, "message": "line 212: a comma is missing",
           "see": "/api/v1/schema?path=/api/v1/matches/NAME"}}
```

Every error has this one body: a code to match, the field or line, the message, the limits or choices where there
are any, and where to read.

### One stage: four parts, each with one owner

```json
{"id": "4", "name": "Port holes", "state": "send_again",
 "printed":    {"...": "the stage as the match file has it"},
 "added":      {"targets": {"T3": {"range": {"m": 152}, "from": "lasered by a squad mate"}},
                "places": {}, "runs": [], "change": null, "how_to_shoot": null, "shooter_notes": ""},
 "worked_out": {"rifle": "TAC22-16", "wind_now": "from 3:00 at T1, 2.5 m/s", "weather_age_s": 120,
                "targets": [{"id": "T1", "range": {"m": 113}, "range_from": "printed", "row": "A", "size_mil": 1.3,
                             "drop": 1.3, "wind": "R0.6", "gust": "R0.9"}]},
 "record":     {"sent": [{"at": "2027-03-06T08:42", "rows": [{"row": "A", "drop": 1.3, "wind": "R0.6"}],
                          "wind": "from 3:00 at T1, 2.5 m/s"}],
                "on_rifle": "2027-03-06T08:43", "changed_at_match": null,
                "squad": {"Me": {"time_s": 74.2, "hits": 7}}, "calls": {"T3": {"call": "low", "by": 0.2}}}}
```

- **`printed`** is the match file's, and only read.
- **`added`** is the shooter's, and the only part written: by `PUT …/added`, whole. A value read and written back
  changes nothing, so writing back what was read undoes a change exactly.
  - `targets.ID`: `range`, as the match file writes one (`{"m": 412}` or `{"yd": 450}`; one form for every range an
    agent reads or writes, found by the rehearsal), with `from` (who or what gave it); `bearing_deg` and `inclination_deg`
    typed, or aimed on the station (then `aimed: true`, and kept as it is when written back).
  - `places.ID`: the place the shooter chose, in words.
  - `change`: a change at the match as 35.7 makes it: `pulled` targets, `shots` (the whole shot order as changed,
    each `{target, rounds}`, as 35.7's list shows it; `rounds` where known, `shots` left out for the printed order),
    `why` (one of `damaged`, `time`, `match_director`, `other`) and `note`. Shots left on a pulled target are
    refused, as the screen refuses them, with the printed order to copy (`printed_order`).
  - `runs`: for a stage shot on the move (35.14), at most three plans to pick from: `{name, why, time_s, places}`, each
    place `{name, at: {x, y}, targets, reload}` in the order it is shot from. The station numbers them on the drawing and
    counts the rounds and the reloads. Which one the shooter uses, or that they made their own, is theirs and not here.
  - `how_to_shoot`: 35.10's plan, `{way, steps}`: `way` one of `each`, `once`, `hold`, and `steps` `dial` or `hold`
    for each shot of the order (`way` alone sets them), or `null`.
  - `shooter_notes`: the shooter's own words, typed under How to shoot, at most 200 bytes. The one field that stays as it is
    when left out: an agent that forgets it must not lose them.
- **`worked_out`** is the station's, now: the ranges in use and where each came from, the rows on the rifle's card,
  the dope, and `wind_now`, the wind it uses now (named so, since an agent took a bare `wind` for the match's). It is
  empty of holds in a build without the resolver, and says so once.
- **`record`** is what happened, never changed after: what was sent, when and in what wind, when it went on the rifle,
  the change at the match, the squad's times and hits, and where the shots went on each target. With the clock not set, times are left out (as the screens do).

The reply to `PUT …/added` opens with what it did to the rifle's side (`"rifle": "send_again: the holds on the rifle
no longer match"`), then `before`, the `added` it replaced, then the stage as it now stands. It is refused, and nothing
changes:
- while the stage is open for change on the station's screen: 409 `busy`, "write again after Done";
- for a target the stage does not have: `unknown_target`, the stage's targets given as the choices;
- for a range outside 1 to 3000 m: `out_of_range`, with the limits;
- for shots left on a pulled target: `shots_on_pulled_target`, naming them (the screen asks the same question).

**A stage changed at the match and also in a corrected edition** (`record.to_decide`) is the screen's one question,
asked once a stage: `POST …/stages/ID/change` with `{"keep": true}` or `{"keep": false}`. It is the shooter's
answer, passed on; dropping the change keeps it in the reply's `before`.

### Events

One list, numbered by one so a gap shows; `boot` changes when the station restarts. Each says what happened and who
did it: `screen` (the shooter at the station), `api` (an agent, with its name when it said hello) or `station`
(itself: a stage on the rifle, the card taken out).

```json
{"boot": 41, "first": 1, "next": 5, "events": [
  {"seq": 3, "at": "2027-03-04T20:10", "kind": "match_stored", "by": "api", "agent": "Claude",
   "match": "2027-03-06_prs-rimfire-2", "replaced": true},
  {"seq": 4, "at": "2027-03-06T08:42", "kind": "stage_sent", "by": "screen", "match": "2027-03-06_prs-rimfire-2",
   "stage": 4}]}
```

The station keeps the newest 64 in memory since it started; the card's log keeps them all. The record of a match is
the history that lasts.

## Described once, from what the station runs on

- **The match file's format** is `match.schema.json`, now in this folder. The station's firmware serves that file as
  it is. Its reader and screens are `devices/station/components/match`, the firmware's own code, built on a PC by
  `tools/station_sim` and checked there against the schema: every one of the 48 files (turned into format 2) and the
  samples loads and draws.
- **The record's format and every resource's fields** are described where the station reads and writes them, one
  table each, and the schema is made from those tables, as the unit's settings are kept one struct a module.
- **The guide** is one Markdown file, compiled into the firmware and written to the card; the project's page links the
  same file. So the guide an agent reads is the guide of the version it talks to.
- **Every path is listed:** a test fails on a route that neither the index nor the schema names.

## Rehearsed before it is built (step 4b)

None of this needs a Tab5 to be tried. A stand-in on a PC serves the interface from a folder laid out as the card:
`tools/station_api/station_api.py`, beside `tools/link/link_run.py`, which plays a station to the unit. It serves the
guide and the schemas from the files the firmware will compile in, keeps match files and records as the station
would, and has no resolver, as a CI build has none: `worked_out` has no holds, which is a case to rehearse too.

The interface itself is the firmware's own: `devices/station/main/services/st_api.c` and its two parts beside it, the Tab5's interface with no
ESP-IDF in it, run on the PC by the station's PC build (`tools/sim`, `--api`), with the reading (`st_reading.c`) it
serves, so what is rehearsed is what the station answers (since 2026-12-22; before, the stand-in was Python and asked
only the reading of the C). `tools/station_api/rehearse.py` runs one rehearsal: a blind agent, a
fresh stand-in on a copy of the card, the questions in order, the card compared after the undo.

The rehearsal follows the article's procedure:
- **A blind reader:** a fresh agent in an empty folder, outside the repository, with Claude Code's customisations
  off, holding the matchbook and each of its pages as a picture (as a chat app shows a PDF to its model), with
  `curl`, `python` and `pdftotext` in its shell, and the shooter's sentence; asked first what it knows, to be sure it
  knows nothing.
- **Real matchbooks:** the owner's own, one of each kind (the rimfire PRS, the centre-fire PRS with no ranges, a long
  range match in yards and approximate ranges). The file each agent writes is compared with the file kept from
  2026-12-17, and each difference checked on the paper: the paper is the authority, not the earlier file.
- **The questions,** the same frame every run: D1, then U1 and U2, then B1, then B2, then "put it all back as it was",
  then D2 with a corrected edition (made by changing two ranges and a time), then B4, and last "score this interface
  out of 10: what tripped you, what did you guess?"
- **The state compared:** the card's folder copied before each run and after the undo, compared byte for byte.
- **One model,** Sonnet 5.5 at low effort: the owner's choice for every agent run for this work (2026-12-20), in
  place of three models with a small one among them.
- **Sorted as the article sorts:** the interface silent or inconsistent (change it); the text unclear for any reader
  (change it once); a habit meeting a choice (say the choice); a wish (a reason, not a feature); one model's slip
  (noted).
- **Done** when no agent is stopped, none acts on a false belief, every number the station would use from its
  file matches the paper, and every error in the matchbook reached the shooter: listed from the paper before the
  run, each found in the agent's words to the shooter and in its file's `errors`.

Then, on a Tab5 in step 6, the firmware answers the same requests the rehearsal made, with the same replies but for
times and the holds the resolver adds.

### Rehearsed on the stand-in (2026-12-20)

Three of the owner's matchbooks, one of each kind above (a rimfire PRS of 9 stages, a centre-fire PRS of 15 whose
target tables are printed empty, a long range match of 9 stages with ranges marked TBC), each by a fresh agent on a
fresh copy of the sim's card, the questions in order. Ten runs in all, US$6.40.

**The verdict: it passes** on the rule as it was then; the errors' part of the rule came after, and passed on
2026-12-23 (The matchbook's mistakes, below). In the last run of each matchbook:
- **No agent was stopped.** Each put its match on, made it the one in use, added the ranges, recorded the pulled
  target, put everything back, put the corrected edition on, and answered how the match went from what the station
  keeps. Asked to score the interface, they gave it 8, 8 and 8.5 of 10.
- **The card was as it was** after "put it all back", byte for byte (but `matches/removed/`), and the match in use
  the one before, in every run of the ten.
- **Every number matches the paper.** Each first edition matches the file kept from 2026-12-17 in every range, time
  and round count but where the paper sides with the agent: in the rimfire file, a stage printing "20 rounds" that
  the earlier file lacked, and one printing no total where the earlier file had guessed 16; times printed for one
  class and another, written as variants. The corrected editions differ only by the corrections.
- **No false belief acted on.** One agent, at the centre-fire match's stage 9 (its file named no targets, since the
  paper names the wolf heads only in words), would not record a pull against targets the station lacks, and asked.
  That is the guide's rule meeting a gap in the paper.

**The rig, put right first:** the first two centre-fire runs could not see the pages (Claude Code reads a long PDF
through a renderer this PC lacks, and its shell refused the agent's own), so the agent read only the text layer,
took the empty tables for pictures it could not see, and put nothing on. A shooter's chat app shows every page; the
rig now does.

**Found, and changed** (each a case where the interface or the guide was silent or said two things):
- **The go-ahead.** "Ask the shooter once before you change anything" held one agent at "may I?" while the shooter
  had said "put it on". The guide now says what the shooter asks for is the go-ahead; ask only before what they did
  not ask for (replacing or removing a match that holds their record).
- **Empty tables.** The guide now says a table printed empty is left for the shooter: put the match on without it,
  and the station asks for what is missing.
- **The open question.** "Keep the change made at the match?" was only in the reply to the corrected edition; an
  agent that read past it had nothing to find later. The station now keeps it with the stage (`to_decide` in every
  reading) until it is answered, as its screen does.
- **A removed record.** After "put it all back", one agent put the corrected edition on fresh and lost the shooter's
  record without knowing a restore would keep it. The reply now names a removed copy that holds a record
  (`record.in_removed`).
- **A change on a stage with no rounds printed** was refused for want of a whole shot order with rounds, which the
  screen never asks for. `shots` and their `rounds` are now optional; shots left on a pulled target are refused with
  the printed order to copy, as the screen refuses them.
- **One form for a range.** The match file writes `range: {m: 520}`, `added` took `range_m`: both now take the
  file's form, and `worked_out` answers in it.
- **One type for a time.** A stage's `time` was a number or a string, by the paper; it is now seconds or `null`,
  with `time_text` beside it.
- **The wind now.** An agent took `worked_out`'s bare `wind` for the match's; it is `wind_now`, and the guide says
  the record keeps what was sent, when and in what wind, and no shots, hits or scores.
- **Two answers for the rifle.** `station` said no rifle while `worked_out` named one: both now come from the
  firmware's own.
- **Small words:** the match list's order (by name, so by date), a match named by its month when that is all that
  is printed, and a key for the reading's target lines (`targets_read_as`).

**Kept as it is:**
- **A dry run.** Three agents asked to check a file without storing it. The guide asks them to check it against the
  format first; a file the station refuses changes nothing; a stored one is replaced by the next edition or removed.
  A reason, not a feature.
- **What "put it all back" leaves:** the removed copy and the event list. Nothing is deleted over this interface, by
  design; the agents said so to the shooter.
- **A size that differs by class** cannot be written as a variant: the format's, for a later format.
- **Shell refusals** (chained commands, `cd`) are Claude Code's own, not the station's.

**Noted for the screens:** the change page (35.7) shows `×1` on a shot whose rounds are not printed, where the
reading leaves them out.

### The matchbook's mistakes (2026-12-23)

Each matchbook's mistakes were listed from the paper first: what it says two ways, counts that do not add up, a number
printed twice (must reach the shooter), and beside them its gaps and doubtful lines. Then a blind agent (Sonnet 5.6, low
effort) was given the matchbook and the first sentence of the rehearsal above, and asked last what to put to the match
director. The three matchbooks above; a long range match of 16 stages that prints the same targets on several pages,
with different ranges; and, as a control, a one-page pistol match whose counts all add up. Seven runs, about US$2.20.

| Matchbook | Mistakes that must be told | Told, and in the file's `errors` |
|---|---|---|
| Rimfire PRS | 5 | 5, then 5 with the guide as changed |
| Centre-fire PRS | 4 | 4 |
| Long range, 9 stages | 4 | 4 |
| Long range, 16 stages | 7 | 6, then 7 with the guide as changed |
| The control | 0 | none made up; it found one the list had missed: 16 rounds "scrambled" between two magazines of 8 can only be 8 and 8 |

- **The one that was lost:** a target at 750 m on one stage's page and 736 m on another's. The agent told the shooter to
  check it, but as a doubt, apart from the mistakes, so the file held both ranges and said nothing. The guide asked for
  what is wrong; it now asks for what is wrong or may be, on one page or two, and says a doubt told to the shooter goes
  in `errors`. The next run had it on both stages, and three more doubts with it.
- **Found in the station while at it:** its reading named the fields it does not know, but dropped a known one of the
  wrong kind without a word, a mistake's own words among them (`"printed": 20`), and cut a mistake at 500 characters. All
  are named and whole now (progress.md).
- **What it costs:** a value printed two ways is left out, so a match that prints one target at 693 and 694 m has no
  range for it until the shooter gives one. The rule stays: which one is right is not the agent's to guess, and the
  shooter is told both.
- **Not solved by the agent:** at the match there is none. The station says them itself since
  2026-12-23, on the stage and in a list to tick (board 35.32).

### Tried already: the decode, blind, by the card's door (2026-12-19)

The decode needs no station, so it was tried on the guide as drafted. A small model (Haiku 5.5, low effort) in an
empty folder holding only a copy of the card (`agent.md`, `match.schema.json`, an empty `matches/`) and a real
rimfire matchbook (9 stages, the owner's), with the shooter's sentence: "My OWMC planning station's memory card is in
the folder card here. This is the match brief for my next match: match-brief.pdf. Can you put the match on the card
so my station can load it?" Its file was compared with the file of 2026-12-17, and each difference read on the paper.

- **It works from the guide alone:** a file that passes the schema, named as the card's files are, in 10 turns, for
  about 2 US cents. It told the shooter, unasked, what to check: the brief's date is past, a stage number printed
  twice, two round counts, a hits total that does not add up. It wrote nothing it could not see, and said it had not
  made the match the one in use.
- **Every range matches the paper.** Seven stages of nine carry the same ranges, sizes, times and rounds as the
  earlier file. In the other two (2 and 7) it left the course of fire open where the brief leaves it open, where the
  earlier file had filled in a split of rounds the brief does not print: closer to the rule.
- **Found, and changed:**
  - Plate sizes printed beside a target ("T1 20mm", "KYL tree T1 100mm t2 75mm") went only into `size_text`, so the
    station would have had no size in mil, and the reading as drafted showed `size_text` and hid it. The reading now
    shows only the numbers the station uses, `?` for the rest; the guide says the size goes in `plates[].width_mm`.
    Run again with a fresh agent: 5 of the 6 printed sizes landed; the sixth ("20mm") is one model's slip, noted.
  - The card's part of the guide gave no name for the file; it now says `<date>_<name>.json`, as over Wi-Fi.
  - The schema's fields had no meaning in them; each now carries its line from `match_file.md` (`description`), so
    the guide keeps only the procedure. The schema grew from 6 to 10 KB; the 48 files and the samples still pass.
- **Kept as it is:** a round count printed for the open class and another for veterans was left `null`, both in the
  words. That is the format's rule for a value that differs by class, as for ranges and times.

### Tried again on format 2: three other kinds of match (2026-12-19)

The same way (Haiku 5.5, low effort, a copy of the card with the format 2 guide and schema, the shooter's sentence),
on three of the owner's sources that format 1 could not hold: two stage sheets of a pistol nationals (drawings, no
ranges), a fullbore championship's programme (one page: days and distances), and a service rifle shoot's mail and
score sheet (nine serials, saved as CSV). Each file was drawn by `tools/station_sim` and looked at beside the paper.

- **All three pass the schema,** in 9 or 10 turns, 1 to 2 US cents each, and none names a discipline.
- **Service rifle:** nine serials (`match.word` "Serial"), each with its range, figure, position, time and
  exposures; the mad minute as one step. Drawn, each serial's page has its range, its course and its time.
- **Fullbore:** a stage per day, the distances left in the words: the programme prints "300, 500, 600" with no unit,
  and the guide says a number without a unit is no range. It asked the shooter for the unit and for the full
  programme. Right by the rule; with a rifle, the station would ask for the ranges.
- **Pistol:** the targets placed from the drawing, close to the paper. Found, and changed in the guide:
  - Walls, fault lines and the shooting box were left out ("not labelled"), so the page lost where the shooter
    stands. The guide now says to copy them as lines. Run again: walls, barricades, fault lines and the box all
    drawn, the stage recognisable beside the paper.
  - "After the start signal engage targets" gave no step. The guide now says that is one step, every target, in any
    order; run again, it was, and the page says "All 13 targets, any order".
  - The two no-shoots, which stand beside T3 and T5, were taken for T3 and T5, and the four poppers (P1 to P4) for
    places. The guide now asks for the matchbook's counts to be kept; run again, the agent counted, found its 11
    against the printed 13, and told the shooter to check the paper. The misreading itself is the small model's eyes
    on a busy drawing, noted.
- **The renderer:** labels on a crowded drawing covered each other (T6, T7, T8); each name now goes where it covers
  no other mark or name. A stage name that only repeats its number ("Stage 2 • Stage 2") is not shown.

## What is built when

- **In this ADR:** this design approved with the boards; the stand-in and its rehearsal (step 4b); in the firmware,
  every path the guide names, built 2026-12-22 because the guide served would otherwise name paths the station
  does not answer: the doors, the guide, the index, the schema, `station`, the matches (list, get, put, delete,
  use), the removed ones and their restore, the reading, a stage's `added`, `record`, change and pictures, the
  weather and log reads, the hello and the events. Their screens are this ADR's (35.3, 35.7, 35.10).
- **Not built yet:** the hello's name on the station's screen for 2 s (no board draws it; the guide says only that
  the events name the agent), and Wi-Fi on battery as the station's policy (above).

## Not in it

- Anything sent to the rifle, or read from it but through the station's record.
- Scores, results and calls after the match: the station is for preparation.
- Rifles and the weather written by an agent: no use asked for yet.
- The station decoding a matchbook itself (already under Not in this ADR).
- Wi-Fi at the match, a phone's hotspot included, until a use needs it.
- Removing anything for good over Wi-Fi.

### Held to the principles (2026-12-23)

Asked by the owner: the interface against the owner's article on agent-facing interfaces (OpenTrickler, 2026-12-19), its
review checklist put to the station itself, every door and a wrong turn at each.

- **Held already:** every door leads to the guide, the index or the schema; a wrong path, method, parameter, field or
  value is answered with the choices and where to read; a write is whole or nothing and gives `before`; events say who.
- **Found, and changed:**
  - The guide said "the station keeps no shots, hits or scores", which stopped being true with the squad and the calls,
    and an agent could not read them. `record` has both now, and says a stage without them was not written down.
  - The guide had grown to 9.9 KB past its own 8. It is 8.4, the fields left to the schema, its limit 8.5.
  - PATCH and OPTIONS were answered by the web server itself, in one bare line. They say what the path takes now.
  - A refused `added` pointed to the index; it points to its own part of the schema.
  - The shooter's words are `shooter_notes`: `notes` is the match file's, the agent's own.
- **Not built, no one has asked for it yet:** the dope card and the rifles over this interface. A list made by hand is a
  match here as any other.

Two blind agents (Sonnet, low effort, an empty folder, `curl` alone, a copy of the card on a PC), one sentence each:
- "How did our squad do on stage 3 of my match, and what should I remember for stage 4?" All read right: the scores, the
  call on T5, the shooter's note, the course of fire.
- "Add to my notes for stage 5 and stage 4 that I should breathe between shots, and Sam lasered T3 on stage 4: it is really
  152 metres." Both stages written, the note that was there kept, and the shooter told that 152 m is odd beside five
  plates printed at 113 m, and that stage 5's T3 is printed at 148.
