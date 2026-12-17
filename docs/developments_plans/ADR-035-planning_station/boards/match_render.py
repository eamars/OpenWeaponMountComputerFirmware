"""The station's screens made from a match file (ADR-035): the rules that decide what a screen shows, run on real
match files so every stage a matchbook can give is seen before any of it is built.

    python docs/developments_plans/ADR-035-planning_station/boards/match_render.py FILE.json [FILE.json ...]

Writes docs/user_manual/build/match_<file>.html and .png (not tracked): the match's first page, then every stage, at
half size. The holds drawn are the boards' .22 (station_boards.py), not worked out.

The rules, in one place (ADR-035, "The screens are made from the match file"):
- A part of a screen is drawn only when the match file holds its data. No empty column, no blank box, no made-up value.
- What is missing and matters is said in amber where it would be, with what it costs ("Range?", "no holds yet").
- The matchbook's own words are always there: the brief, as printed, beside the table.
- The screen's main action is the next thing the stage needs: Send when a target has holds, Find ranges when targets
  have none, Add targets when the matchbook names none. A button that cannot act is not drawn.
- No word under 24 px; the holds 48 (ADR-035: the station is read at 40 to 70 cm). A warning is a tag, a shape.
- Nothing disappears without saying so: past what fits, the table ends in an "N more" row that leads to the rest,
  and a match of more than twenty stages goes in pages, the last card leading on.
- Read leniently (ADR-035, "Extremes, bad input and exceptions"): a file is refused only when it is not a match file
  at all; otherwise every problem is kept, shown where it is, and listed among the checks."""
import html
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import station_boards as kit                                                    # noqa: E402
from screens import text_lines                                                  # noqa: E402
from station_boards import (AMBER, CAP, BODY, CAPTION, EDGE, GAP, INFO_RING, MAIN, ORANGE, SOFT, X0, CW, action,  # noqa: E402
                            back, box, card, centred, para, rail, screen, stacked, text)

PAGE = 20
FORMAT_MAJOR = 1
SCHEMA = json.loads((pathlib.Path(__file__).parents[1] / "match.schema.json").read_text(encoding="utf-8"))


def esc(s):
    return html.escape(str(s), quote=False)


# ---- reading a file leniently ------------------------------------------------------------------------------------------

def _known(def_name):
    """The fields the schema knows: at the top (None), in match, or in one of its $defs."""
    if def_name is None:
        node = SCHEMA
    elif def_name == "match":
        node = SCHEMA["properties"]["match"]
    else:
        node = SCHEMA["$defs"][def_name]
    return set(node.get("properties", {}))


def load(path):
    """What the station would make of a file: (match, checks, refusal). Refused only when it is not a match file."""
    try:
        m = json.loads(path.read_text(encoding="utf-8"))
    except UnicodeDecodeError:
        return None, [], "It is not text the station can read."
    except json.JSONDecodeError as e:
        said = {"Expecting ',' delimiter": "a comma is missing", "Expecting value": "a value is missing",
                "Unterminated string starting at": "a text is not closed",
                "Expecting property name enclosed in double quotes": "a name is not in quotes"}
        what = said.get(e.msg, e.msg.lower())
        return None, [], (f"Line {e.lineno}: {what}, so the file can't be read. It may have been cut short. Nothing "
                          f"on the station changed.")
    fmt = m.get("format") if isinstance(m, dict) else None
    if not isinstance(fmt, str) or not fmt.startswith("owmc-match/"):
        return None, [], "It is not a match file: it does not start with the match file's format."
    try:
        major = int(fmt.split("/")[1].split(".")[0])
    except ValueError:
        return None, [], f"Its format, {esc(fmt)}, is not one the station knows."
    if major > FORMAT_MAJOR:
        return None, [], (f"It is written for a later station ({esc(fmt)}); this one reads owmc-match/{FORMAT_MAJOR}. "
                          f"Update the station, or write the file again for this one.")
    checks = []
    match = m.get("match") if isinstance(m.get("match"), dict) else {}
    match.setdefault("name", path.stem)
    unknown = set(m) - _known(None) | {f"match.{k}" for k in set(match) - _known("match")}
    stages = [st for st in m.get("stages", []) if isinstance(st, dict)]
    numbers = {}
    for st in stages:
        st.setdefault("targets", []); st.setdefault("sequence", []); st.setdefault("brief", "")
        st.setdefault("sequence_complete", False)
        unknown |= {f"stage.{k}" for k in set(st) - _known("stage")}
        n = st.get("number")
        if not isinstance(n, int):
            st["number"] = None
            st["_cant"] = "It has no number."
            checks.append((False, "A stage with no number", f'"{esc(st.get("name") or "no name")}": kept last'))
            continue
        numbers.setdefault(n, []).append(st)
        tids = {t.get("id") for t in st["targets"]}
        for i, shot in enumerate(st["sequence"], 1):
            if shot.get("target") not in tids:
                st["_cant"] = (f"Shot {i} names {esc(shot.get('target'))}, which this stage does not have.")
                checks.append((False, f"Stage {n} can't be planned", f"shot {i} names {esc(shot.get('target'))}"))
                break
        for t in st["targets"]:
            unit = "yd" if t.get("range_yd") is not None and t.get("range_m") is None else "m"
            r = t.get("range_m") if unit == "m" else t.get("range_yd")
            t["_words"] = (("≈" if t.get("range_approx") else "") + f"{esc(r)} {unit}") if r is not None else None
            if r is not None and not (isinstance(r, (int, float)) and 1 <= r <= 3000):
                t["_bad"] = True
                checks.append((False, f"Stage {n}: {esc(t.get('id'))} at {esc(r)} {unit}",
                               "kept as written, no holds"))
            elif r is not None:
                t["_m"] = round(r * 0.9144) if unit == "yd" else r
    for n, sts in sorted(numbers.items()):
        if len(sts) > 1:
            checks.append((False, f"{len(sts)} stages numbered {n}", "both kept, in the file's order"))
    have = sorted(numbers)
    gaps = [n for n in range(1, have[-1] + 1) if n not in numbers] if have else []
    if gaps:
        checks.append((False, f"No stage {', '.join(map(str, gaps))}", "the others kept as numbered"))
    if [st["number"] for st in stages if st["number"] is not None] != have and len(have) == len(set(have)):
        checks.append((True, "Stages put in order", "the file lists them out of order"))
    if unknown:
        checks.append((False, "Things this station does not know", ", ".join(sorted(unknown))[:80] +
                       ": shown without them"))
    stages.sort(key=lambda st: (st["number"] is None, st["number"] or 0))
    if not stages:
        checks.append((False, "No stages", "the file names the match and nothing else"))
    return {"format": fmt, "match": match, "stages": stages}, checks, None


# ---- what a stage says about itself ----------------------------------------------------------------------------------

def stage_title(st):
    num = f"Stage {st['number']}" if st["number"] is not None else "A stage with no number"
    return num + (f" • {esc(st['name'])}" if st.get("name") else "")


def clamp(words, size, width, lines=2):
    """The words in at most `lines` lines at `size`, cut at a word with "…" if they do not fit."""
    if text_lines(words, size, width) <= lines:
        return words, False
    cut = words.split(" ")
    while cut and text_lines(" ".join(cut) + "…", size, width) > lines:
        cut.pop()
    return " ".join(cut) + "…", True


def stage_line(st, width=10000):
    """Rounds, time, points and placards: each only when the matchbook gives it, and only what fits; the rest is in
    the brief."""
    parts = []
    if st.get("rounds"):
        parts.append(f"{st['rounds']} round{'s' if st['rounds'] != 1 else ''}")
    if st.get("par_time_s"):
        parts.append(f"{st['par_time_s']} s")
    elif st.get("time_text") and len(st["time_text"]) <= 16:     # longer words are the brief's
        parts.append(esc(st["time_text"]))
    if st.get("points") is not None:
        parts.append(f"{st['points']} points")
    if st.get("placards"):
        parts.append(f"placards {esc(st['placards']).lower()}")
    while len(parts) > 1 and kit_len(" • ".join(parts), CAP) > width:
        parts.pop()
    return " • ".join(parts)


def ranged(st):
    return [t for t in st["targets"] if t.get("_m")]


def widths(t):
    return [p["width_mm"] for p in t.get("plates", []) if p.get("width_mm")]


def has_size(t):
    return bool(t.get("plates") or t.get("size_text"))


# ---- the dope table --------------------------------------------------------------------------------------------------

ROW_H, ROW_STEP = 72, 80


def kit_len(words, size):
    from screens import _font
    return _font(size).getlength(words)


def label_of(t):
    """The matchbook's label for a target, when it says more than the target's own number ("1 (Left)", not "1")."""
    label, num = t.get("label"), t["id"].lstrip("T")
    return label if label and label != t["id"] and label != num else None


def has_dope(t):
    return bool(t.get("_m")) and kit.holds_text(t["_m"]) is not None


def columns(st):
    """Rifle and holds only with dope; Size only when some target has one; the target column as wide as its names."""
    longest = max(kit_len(t["id"], 28) for t in st["targets"])
    dope = any(has_dope(t) for t in st["targets"])
    cols = ([("Rifle", 76)] if dope else []) + [("Target", min(160, max(96, longest + 36))), ("Range", 140)]
    size = [("Size", 124)] if any(widths(t) for t in st["targets"]) else []
    holds = [("Drop", 124), ("Wind", 204)] if ranged(st) else []
    if sum(w for _, w in cols + size + holds) > CW - GAP - 300:   # the matchbook's part keeps 300 px: Size goes first
        size = []
    return cols + size + holds


def rifle_letters(st):
    """Each target's row on the rifle's card: targets with the same holds share one (ADR-035, for the owner)."""
    seen, out = {}, {}
    for t in st["targets"]:
        if has_dope(t):
            key = kit.holds_text(t["_m"])
            seen.setdefault(key, chr(ord("A") + len(seen)))
            out[t["id"]] = seen[key]
    return out, len(seen)


def target_row(x, y, h, t, cols, letter):
    r = t.get("_m")
    label = label_of(t)
    room = dict(cols)["Target"] - 32
    lead = [(esc(t["id"]), 28, "#fff")] + ([(esc(label), CAP, CAPTION)] if label and kit_len(label, CAP) <= room else [])
    rng = (t["_words"] if t.get("_words") else None)
    cells = {"Rifle": stacked([(letter or "", 36, "#fff")], pad=16),
             "Target": stacked(lead, pad=16, gap=0),
             "Range": stacked([(kit.tag(rng, pad=8) if (t.get("_bad") or t.get("range_approx")) else rng, 28, "#fff")]
                              if rng else [(kit.tag("Range?", pad=8), CAP, "#fff")], pad=12),
             "Size": stacked([(f"{min(widths(t)) / r:.2f}" if r and widths(t) else "", 28, CAPTION)], pad=16)}
    holds = kit.holds_text(r) if r and not t.get("_bad") else None
    span = None
    if t.get("_bad"):
        span = stacked([(kit.tag("Range to check"), CAP, "#fff")], pad=16)
    elif r and holds is None:
        span = stacked([(kit.tag(f"Beyond {kit.RIFLE}"), CAP, "#fff")], pad=16)
    elif holds:
        e, w_, g = holds
        cells["Drop"] = stacked([(e, 48, "#fff")], pad=12)
        cells["Wind"] = stacked([(f'<span style="font-size:28px;color:{CAPTION}">?</span>' if LINE is None else
                                  f'{w_}<span style="font-size:28px;color:{CAPTION}"> /{g}</span>', 48, "#fff")],
                                pad=12)
    else:
        span = stacked([("no dope yet", CAP, CAPTION)], pad=16)
    out, cx = [], x
    for name, w in cols:
        if span is not None and name == "Drop":
            out.append(box(cx, y, w + dict(cols)["Wind"], h, span))
        elif span is None or name != "Wind":
            out.append(box(cx, y, w, h, cells.get(name, "")))
        cx += w
    return card(x, y, sum(w for _, w in cols), h, "", tap=False) + "".join(out)


def table(st, x, y, h_avail):
    """The dope, the holds biggest; past what fits, the last row says how many more."""
    cols = columns(st)
    width = sum(w for _, w in cols)
    letters, _ = rifle_letters(st)
    out, cx = [], x
    for name, w in cols:
        if name == "Drop":
            out.append(text(cx + 16, y, w + dict(cols)["Wind"] - 16, "Drop and wind, mil", CAP, CAPTION, "left", 30))
        elif name != "Wind":
            out.append(text(cx + 16, y, w - 16, "Size, mil" if name == "Size" else name, CAP, CAPTION, "left", 30))
        cx += w
    targets = st["targets"]
    room = h_avail - 32
    fit = (room + 8) // ROW_STEP
    if len(targets) > fit:
        fit = (room + 8 - 104) // ROW_STEP           # room for the 96 px "N more" row
    shown = targets[:fit]
    for i, t in enumerate(shown):
        out.append(target_row(x, y + 32 + i * ROW_STEP, ROW_H, t, cols, letters.get(t["id"])))
    left = len(targets) - len(shown)
    if left:
        out.append(card(x, y + 32 + len(shown) * ROW_STEP, width, 96,
                        stacked([(f"{left} more targets", CAP, "#fff")], pad=16)))
    return "".join(out), width


def no_targets(x, y, w, h):
    return box(x, y, w, h, stacked([(kit.tag("No targets"), CAP, "#fff"),
                                    ("the matchbook names none", CAP, SOFT)], pad=24, gap=10),
               INFO_RING)


# ---- the matchbook's part --------------------------------------------------------------------------------------------

def matchbook_column(st, x, y, w, h, can_range=True):
    """The course of fire as printed; under it the writer's notes behind a row; then Ranges and Change."""
    notes = st.get("notes", [])
    bh = h - 96 - GAP - (96 + GAP if notes else 0)
    brief = esc(st["brief"])
    if st.get("positions_text"):
        brief += f'<br><span style="color:{CAPTION}">Positions</span><br>{esc(st["positions_text"])}'
    out = kit.brief_preview(x, y, w, bh, brief)
    yy = y + bh + GAP
    if notes:
        n = len(notes)
        out += card(x, yy, w, 96, f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;'
                                  f'padding:0 20px;font-size:{CAP}px"><div>{n} reading note{"s" if n > 1 else ""}</div>'
                                  f'<div style="font-size:{BODY}px;color:{CAPTION}">›</div></div>')
        yy += 96 + GAP
    bw = (w - GAP) // 2
    if can_range:
        out += card(x, yy, bw, 96, centred("Ranges", BODY, sub="line of fire", sub_colour=CAPTION))
    out += card(x + (bw + GAP if can_range else 0), yy, bw if can_range else w, 96,
                centred("Change", BODY, sub="the stage", sub_colour=CAPTION))
    return out


# ---- the stage's page ------------------------------------------------------------------------------------------------

LINE = None              # a match file gives no line of fire: it is found at the stage (35.3)


def main_action(x, y, w, label, sub):
    """The stage's next step: orange, and what Enter does."""
    return card(x, y, w, 96, centred(label, 28, kit.ON, sub, kit.ON_SOFT), MAIN, focus=True)


def next_step(st):
    """What the stage needs next, or None when it can go to the rifle."""
    if st.get("_cant"):
        return "Change the stage", "to put it right"
    if not st["targets"]:
        return "Add targets", "from the brief"
    if len(ranged(st)) < len(st["targets"]):
        return "Find ranges", "then the dope follows"
    if not any(has_dope(t) for t in st["targets"]):
        return None
    if LINE is None:
        return "fire"
    return "send"


def stage_keys(st):
    step = next_step(st)
    words = {"send": "send to the rifle", "fire": "the line of fire"}
    enter = [("Enter", words[step] if step in words else step[0].lower())] if step else []
    move = [("↑ ↓", "targets")] if st["targets"] else []
    return enter + move + [("Tab", "the next part"), ("Esc", "the match")]


def stage_screen(st):
    step = next_step(st)
    plan = step in ("send", "fire")
    side = (220 + GAP if plan else 0) + (300 + GAP if step else 0)
    room = CW - 96 - GAP - side
    title_ = stage_title(st)
    size = 32 if kit_len(title_, 32) <= room else 28
    if size == 28:
        title_, cut = clamp(title_, 28, room, lines=1)
        if cut:
            st["brief"] = f"{stage_title(st)}. " + st["brief"]
    head_ = back(X0, EDGE) + kit.page_title(X0 + 96 + GAP, EDGE, title_, stage_line(st, room - 8), w=room, size=size)
    if plan:
        head_ += card(X0 + CW - 300 - GAP - 220, EDGE, 220, 96, centred("How to shoot", 28, sub="no plan yet",
                                                                        sub_colour=CAPTION))
        _, used = rifle_letters(st)
        head_ += (kit.send_action(X0 + CW - 300, EDGE, 300, step) if used <= kit.CARD_ROWS else
                  box(X0 + CW - 300, EDGE, 300, 96, centred(kit.tag(f"{used} rows", BODY), BODY,
                                                            sub=f"the rifle's card takes {kit.CARD_ROWS}",
                                                            sub_colour=CAPTION)))
    elif step:
        head_ += main_action(X0 + CW - 300, EDGE, 300, *step)
    elif st["targets"]:
        head_ += box(X0 + CW - 300, EDGE, 300, 96, centred(kit.tag(f"Beyond {kit.RIFLE}"), CAP, sub="no dope to send",
                                                           sub_colour=CAPTION))
    letters, used = rifle_letters(st)
    line = kit.wind_line(136, used, LINE) if ranged(st) else ""
    top = 192 if line else 136
    if st["targets"]:
        left, width = table(st, X0, top, 640 - top)
    else:
        width = 440
        left = no_targets(X0, top, width, 240)
    if st.get("_cant"):
        left += box(X0, 640 - 168, width, 168, stacked([(kit.tag("Can't be planned"), CAP, "#fff"),
                                                         (esc(st["_cant"]), CAP, SOFT)], pad=20, gap=8), INFO_RING)
    bx = X0 + width + GAP
    right = matchbook_column(st, bx, top, X0 + CW - bx, 640 - top, can_range=bool(st["targets"]))
    return screen(rail("match") + head_ + line + left + right + kit.key_strip(X0, 656, CW, stage_keys(st)))


# ---- the match's first page ------------------------------------------------------------------------------------------

def stage_state(st):
    """Where a stage stands, in words short enough for the smallest card, and whether they are a tag (look here)."""
    if st.get("_cant"):
        return "Can't plan", True
    if any(t.get("_bad") for t in st["targets"]):
        return "Check range", True
    if not st["targets"]:
        return "Add targets", True
    missing = len(st["targets"]) - len(ranged(st))
    if missing:
        return "Find ranges", True
    if not any(has_dope(t) for t in st["targets"]):
        return "Beyond reach", False            # the header says it once, by the rifle
    if any(t.get("range_approx") for t in st["targets"]):
        return "Check ranges", True
    if LINE is None:
        return "Drops ready", False          # the line of fire is found at the stage's walk
    return "Ready", False


def stage_card(x, y, w, h, st, rows, far, step, focus=False):
    """A stage: its number and name, its targets on the match's scale (when there is room), and where it stands."""
    words, is_tag = stage_state(st)
    num = st["number"] if st["number"] is not None else "?"
    fs, lh = (BODY, 34) if rows < 4 else (CAP, 30)
    name = (f'<div data-clip style="font-size:{fs}px;line-height:{lh}px;max-height:{2 * lh}px;overflow:hidden">'
            f'<span style="color:{CAPTION}">{num}</span>&nbsp; {esc(st.get("name") or "")}</div>')
    known = [t["_m"] for t in st["targets"] if t.get("_m")]
    strip = (f'<div style="flex:1;display:flex;align-items:center">'
             f'{kit.range_strip(w - 32, known, far, step, labels=rows == 2)}</div>'
             if rows <= 3 else '<div style="flex:1"></div>')
    quiet = not is_tag and words not in ("Ready", "Drops ready")
    state = (kit.tag(words, pad=6) if is_tag else
             f'<span style="font-size:{CAP if quiet else BODY}px;color:{CAPTION if quiet else "#fff"}">{words}</span>')
    pad = 12 if rows < 4 else 8
    inner = (f'<div style="height:100%;display:flex;flex-direction:column;padding:{pad}px 10px {pad}px 12px;'
             f'box-sizing:border-box">{name}{strip}<div style="line-height:36px;white-space:nowrap;overflow:hidden">'
             f'{state}</div></div>')
    return card(x, y, w, h, inner, focus=focus)


def pages(stages):
    """Twenty cards a page. When the match needs more than one page, a page's first card leads back and its last
    card leads on."""
    if len(stages) <= PAGE:
        return [(None, stages, None)]
    out, i = [], 0
    while i < len(stages):
        room = PAGE - (1 if i else 0)
        last = i + room >= len(stages)
        take = room if last else room - 1
        out.append((i if i else None, stages[i:i + take], None if last else i + take))
        i += take
    return out


def lead_card(x, y, w, h, words, first, last, total):
    return card(x, y, w, h, centred(words, BODY, "#fff", f"stages {first} to {last}", CAPTION))


def match_screen(m, checks, page=0):
    """Up to ten stages: two rows of five. Fifteen: three rows. Twenty: four. More: pages of twenty cards."""
    stages = m["stages"]
    rounds = sum(s.get("rounds") or 0 for s in stages if isinstance(s.get("rounds"), int))
    beyond = sum(1 for s in stages if s["targets"] and ranged(s) and not any(has_dope(t) for t in s["targets"]))
    head_ = kit.match_head(esc(m["match"]["name"]), len(stages), rounds, beyond, len(checks))
    pg = pages(stages)
    back_to, these, on_to = pg[page]
    rows = 2 if len(stages) <= 10 else 3 if len(stages) <= 15 else 4
    cw = (CW - 4 * GAP) // 5
    ch = (512 - (rows - 1) * GAP) // rows
    known = [t["_m"] for s in stages for t in s["targets"] if t.get("_m")]
    far, step = kit.scale_end(max(known)) if known else (200, 100)
    slots = ([("back", back_to)] if back_to is not None else []) + [("stage", s) for s in these] + \
        ([("on", on_to)] if on_to is not None else [])
    cards = []
    for i, (kind, v) in enumerate(slots):
        x, y = X0 + (i % 5) * (cw + GAP), 128 + (i // 5) * (ch + GAP)
        if kind == "stage":
            cards.append(stage_card(x, y, cw, ch, v, rows, far, step, focus=(page == 0 and i == 0)))
        elif kind == "on":
            nxt = pg[page + 1][1]
            cards.append(lead_card(x, y, cw, ch, "Later", nxt[0]["number"], nxt[-1]["number"], len(stages)))
        else:
            prv = pg[page - 1][1]
            cards.append(lead_card(x, y, cw, ch, "Earlier", prv[0]["number"], prv[-1]["number"], len(stages)))
    if not stages:
        cards.append(box(X0, 128, CW, 200, stacked([(kit.tag("No stages"), CAP, "#fff"),
                                                    ("The file names the match and nothing else.", BODY, SOFT)],
                                                   pad=24, gap=10), INFO_RING))
    load = ""
    keys = [("Enter", "open stage " + str(these[0]["number"] if these and these[0]["number"] is not None else 1)),
            ("← → ↑ ↓", "stages"), ("W R S", "the other parts")]
    return screen(rail("match") + head_ + load + "".join(cards) + kit.key_strip(X0, 656, CW, keys))


def checks_screen(m, checks, refusal, name):
    """Load a match with this file chosen: what it holds and lacks, or why it can't be used."""
    lw = 480
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + kit.page_title(X0 + 96 + GAP, EDGE, "Load a match", "on the card, or sent over Wi-Fi",
                                            w=lw - 96 - GAP)
    files = card(X0, 128, lw, 104, stacked([(f'<span style="font-size:{CAP}px;white-space:normal;word-break:break-all;'
                                             f'line-height:30px">{esc(name)}</span>', CAP, "#fff"),
                                            ("can't be used" if refusal else f"{len(m['stages'])} stages", CAP,
                                             CAPTION)], pad=20), kit.CURRENT, focus=True)
    if refusal:
        body = (f'<div style="padding:22px 24px">{kit.tag("Can not use this file", BODY)}'
                f'<div style="font-size:{BODY}px;line-height:38px;margin-top:16px">{refusal}</div></div>')
        summary = box(rx, EDGE, rw, 624, body, INFO_RING)
        keys = [("↑ ↓", "matches"), ("Esc", "back")]
        return screen(rail("match") + head_ + files + summary + kit.key_strip(X0, 656, CW, keys))
    lines = "".join(kit.check_line(ok, w, d) for ok, w, d in checks[:4])
    more = (f'<div style="font-size:{BODY}px">{len(checks) - 4} more to check</div>' if len(checks) > 4 else "")
    title, _ = clamp(esc(m["match"]["name"]), 32, rw - 48, lines=1)
    summary = box(rx, EDGE, rw, 512, f'<div style="padding:22px 24px"><div style="font-size:32px;line-height:38px;'
                                     f'margin-bottom:16px">{title}</div>{lines}{more}</div>', INFO_RING)
    use = action(rx, 544, rw, 96, "Use this match", size=30)
    keys = [("↑ ↓", "matches"), ("Enter", "use this match"), ("Esc", "back")]
    return screen(rail("match") + head_ + files + summary + use + kit.key_strip(X0, 656, CW, keys))


# ---- the sheet -------------------------------------------------------------------------------------------------------

def sheet(m, checks, refusal, name):
    if refusal:
        shots = [("Load a match: refused", checks_screen(None, [], refusal, name))]
        title = name
    else:
        pg = pages(m["stages"])
        shots = [(f"The match{f', page {i + 1} of {len(pg)}' if len(pg) > 1 else ''}", match_screen(m, checks, i))
                 for i in range(len(pg))]
        if checks:
            shots.append(("Load a match: the checks", checks_screen(m, checks, None, name)))
        shots += [(stage_title(s), stage_screen(s)) for s in m["stages"]]
        title = m["match"]["name"]
    cells = "".join(f'<div style="width:620px;height:374px;overflow:hidden"><div style="font:600 14px Inter,'
                    f'sans-serif;color:#55555a;height:24px">{t}</div><div style="transform:scale(0.48);'
                    f'transform-origin:0 0;width:1280px;height:720px">{s}</div></div>' for t, s in shots)
    inner = (f'<h1 style="margin:0 0 6px;font-size:24px">{esc(title)}</h1>'
             f'<p style="margin:0 0 20px;color:#6e6e73;font-size:14px">Every screen of this match as the rules make '
             f'it from its match file ({esc(name)}), at about half size.</p>'
             f'<div style="display:flex;flex-wrap:wrap;gap:16px 24px">{cells}</div>')
    return inner


def main():
    chrome = kit.build.find_chrome()
    kit.build.OUT.mkdir(exist_ok=True)
    for f in sys.argv[1:]:
        p = pathlib.Path(f)
        m, checks, refusal = load(p)
        inner = sheet(m, checks, refusal, p.name)
        title = p.stem if refusal else m["match"]["name"]
        out = kit.build.OUT / f"match_{p.stem}.html"
        png = out.with_suffix(".png")
        out.write_text(kit.build.page_html(title, kit.page("auto", inner)), encoding="utf-8")
        h = kit.measured(chrome, out, png)
        out.write_text(kit.build.page_html(title, kit.page(f"{h}px", inner)), encoding="utf-8")
        kit.build.shoot(chrome, out, png, h)
        over = kit.overflows(chrome, out)
        print(p.name, h, f"overflowing: {len(over)} {over[:4]}" if over else "")


if __name__ == "__main__":
    main()
