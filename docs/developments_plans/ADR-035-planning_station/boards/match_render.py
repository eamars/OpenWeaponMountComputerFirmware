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
- Sizes follow the amount: the table's rows and the shot order's chips shrink to fit, up to a limit, then scroll.
- Nothing disappears without saying so: past what fits, a list ends in an "N more" row or card that leads to the rest,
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
from station_boards import (AMBER, CAPTION, EDGE, GAP, INFO_RING, MAIN, ORANGE, SOFT, X0, CW, action, back, box,  # noqa: E402
                            card, centred, para, rail, screen, stacked, text)

MAX_ROWS = 6
MAX_CHIPS = 10
PAGE = 20
CARD_TARGETS = 10            # targets one target card carries on the unit: to settle in step 6; drawn as 10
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


def stage_line(st):
    """Rounds, time, points and placards: each only when the matchbook gives it."""
    parts = []
    if st.get("rounds"):
        parts.append(f"{st['rounds']} round{'s' if st['rounds'] != 1 else ''}")
    if st.get("par_time_s"):
        parts.append(f"{st['par_time_s']} s")
    elif st.get("time_text"):
        parts.append(esc(st["time_text"]))
    if st.get("points") is not None:
        parts.append(f"{st['points']} points")
    if st.get("placards"):
        parts.append(f"placards {esc(st['placards']).lower()}")
    return " • ".join(parts)


def ranged(st):
    return [t for t in st["targets"] if t.get("_m")]


def widths(t):
    return [p["width_mm"] for p in t.get("plates", []) if p.get("width_mm")]


def has_size(t):
    return bool(t.get("plates") or t.get("size_text"))


# ---- the target table ------------------------------------------------------------------------------------------------

def columns(st):
    """Target and Range always; Size only when some target has one; Drop and Wind only when some target has a range."""
    longest = max(max(kit_len(t["id"], 26), kit_len(label_of(t) or "", 18)) for t in st["targets"])
    cols = [("Target", min(200, max(110, longest + 40))), ("Range", 124)]
    if any(has_size(t) for t in st["targets"]):
        cols.append(("Size", 150))
    if ranged(st):
        cols += [("Drop", 90), ("Wind", 186)]
    return cols


def kit_len(words, size):
    from screens import _font
    return _font(size).getlength(words)


def label_of(t):
    """The matchbook's label for a target, when it says more than the target's own number ("1 (Left)", not "1")."""
    label, num = t.get("label"), t["id"].lstrip("T")
    return label if label and label != t["id"] and label != num else None


def size_lines(t, r):
    w = widths(t)
    if w:
        mm = " / ".join(str(x) for x in w)
        lines = [(f"{mm} mm", 22 if len(w) == 1 else 20, "#fff")]
        if r:
            lines.append((f"{min(w) / r:.2f} mil", 18, CAPTION))
        return lines
    named = [p["name"] for p in t.get("plates", []) if p.get("name")]
    if t.get("size_text"):
        return [(esc(t["size_text"]), 22, "#fff")] + ([(", ".join(named), 18, CAPTION)] if named else [])
    if named:
        return [(", ".join(named), 20, "#fff")]
    return [("", 18, CAPTION)]


def target_row(x, y, h, t, cols):
    r = t.get("_m")
    label = label_of(t)
    lead = [(esc(t["id"]), 26 if h >= 64 else 24, ORANGE)]
    if label and h >= 56:
        lead.append((esc(label), 18, CAPTION))
    bad = t.get("_bad")
    cells = {"Target": stacked(lead, pad=16),
             "Range": stacked([(t["_words"], 24, AMBER if bad or t.get("range_approx") else "#fff")]
                              if t.get("_words") else [("Range?", 24, AMBER)], pad=16),
             "Size": stacked(size_lines(t, r), pad=16)}
    holds = kit.holds_text(r) if r and not bad else None
    span = None                                  # words that take the Drop and Wind columns together
    if bad:
        span = stacked([("Range to check", 20, AMBER)], pad=16)
    elif r and holds is None:
        span = stacked([(f"Beyond {kit.RIFLE}", 20, AMBER), ("no dope this far", 18, CAPTION)], pad=16)
    elif r:
        e, w_, g = holds
        cells["Drop"] = stacked([(e, 30, "#fff")], pad=16)
        cells["Wind"] = stacked([(f'{w_}<span style="font-size:18px;color:{SOFT}">/{g}</span>', 26, "#fff")], pad=16)
    else:
        cells["Drop"] = stacked([("no dope yet", 18, CAPTION)], pad=16)
        cells["Wind"] = ""
    out, cx = [], x
    for name, w in cols:
        if span is not None and name == "Drop":
            out.append(box(cx, y, w + dict(cols)["Wind"], h, span))
        elif span is None or name != "Wind":
            out.append(box(cx, y, w, h, cells.get(name, "")))
        cx += w
    return card(x, y, sum(w for _, w in cols), h, "") + "".join(out)


def table(st, x, y, h_avail):
    cols = columns(st)
    width = sum(w for _, w in cols)
    out, cx = [], x
    if ranged(st):                                          # the dope's sources, over the columns that hold it
        words = kit.DOPE_FROM
        for short in (f"Dope: {kit.RIFLE} • wind {kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s • 2 min old",
                      f"Dope: {kit.RIFLE} • 2 min old"):
            if kit_len(words, 18) <= width:
                break
            words = short
        out.append(text(x, y, width, words, 18, SOFT, "left", 22))
        y += 26
        h_avail -= 26
    for name, w in cols:
        out.append(text(cx + 16, y, w - 16, name, 18, CAPTION, "left", 22))
        cx += w
    targets = st["targets"]
    fit = (h_avail - 28) // (56 + 8)                       # rows no lower than 56 px
    if len(targets) > fit:
        fit = (h_avail - 28 - 52 - 8) // (56 + 8)           # room for the "N more" row
    shown = targets[:min(fit, len(targets))]
    left = len(targets) - len(shown)
    row_h = min(68, (h_avail - 28 - (60 if left else 0)) // max(len(shown), 1) - 8)
    for i, t in enumerate(shown):
        out.append(target_row(x, y + 28 + i * (row_h + 8), row_h, t, cols))
    if left:
        out.append(card(x, y + 28 + len(shown) * (row_h + 8), width, 52,
                        stacked([(f"{left} more targets", 20, ORANGE)], pad=16)))
    return "".join(out), width


def no_targets(x, y, w, h):
    words = (f'<span style="color:{AMBER};font-size:24px">The matchbook names no targets</span><br>'
             f'Add them at the stage, from what the brief says.')
    return box(x, y, w, h, para(24, 24, w - 48, h - 48, words, 20), INFO_RING)


# ---- the shot order --------------------------------------------------------------------------------------------------

def token(shot):
    s = esc(shot["target"])
    if shot.get("plate"):
        s += f" {esc(shot['plate'])}"
    if shot.get("until_hit"):
        s += " to a hit"
    elif shot["rounds"] > 1:
        s += f" ×{shot['rounds']}"
    return s


def compress(tokens):
    """A run that repeats as a whole is said once with its count: T2, T1 five times reads (T2, T1) ×5."""
    n = len(tokens)
    for p in range(1, n // 2 + 1):
        if n % p == 0 and tokens[:p] * (n // p) == tokens:
            body = ", ".join(tokens[:p])
            return f"({body}) ×{n // p}" if p > 1 else f"{body} ×{n // p}"
    return ", ".join(tokens)


def groups(seq):
    out = []
    for shot in seq:
        if out and out[-1][0] == shot.get("position"):
            out[-1][1].append(shot)
        else:
            out.append((shot.get("position"), [shot]))
    return out


def picked(st, pid):
    text_ = next((p.get("text") for p in st.get("positions", []) if p["id"] == pid), None)
    return bool(text_ and "choice" in text_.lower())


def position_label(st, pid, all_picked):
    if pid is None:
        return ("Your choice", AMBER) if st.get("positions") else ("Shots", CAPTION)
    num = pid[1:] if pid.startswith("P") and pid[1:].isdigit() else pid
    return f"Position {num}", CAPTION


def shot_order(st, x, y, w, h):
    """How to shoot: the course of fire step by step, and Plan where the stage has dope to plan on (35.10). No dope
    in the steps: that is the table's."""
    plan = bool([t for t in ranged(st) if kit.holds_text(t["_m"])])
    bw = 168 if plan else 0
    full_w, w = w, w - (bw + GAP if plan else 0)
    gs = groups(st["sequence"])
    complete = st["sequence_complete"]
    pids = [pid for pid, _ in gs if pid is not None]
    all_picked = len(pids) > 1 and all(picked(st, pid) for pid in pids)
    chips = [(position_label(st, pid, all_picked), compress([token(s) for s in shots]),
              shots[0].get("target") if len({s["target"] for s in shots}) == 1 else None) for pid, shots in gs]
    if not complete:
        chips.append(((("Then", AMBER)), "as the brief says", None))
    if len(chips) > MAX_CHIPS:
        rest = sum(len(shots) for _, shots in gs[MAX_CHIPS - 1:])
        chips = chips[:MAX_CHIPS - 1] + [((f"{len(chips) - MAX_CHIPS + 1} more positions", ORANGE),
                                          f"{rest} more shots: the whole order", None)]
    n = len(chips)
    per_row = n if n <= 5 else (n + 1) // 2
    rows = 1 if n <= 5 else 2
    cw = (w - (per_row - 1) * GAP) // per_row
    ch = (h - 28 - (rows - 1) * GAP) // rows
    some = [pid[1:] if pid.startswith("P") else pid for pid in dict.fromkeys(pids) if picked(st, pid)]
    pick = (" • you pick each position" if all_picked else
            f" • you pick position{'s' if len(some) > 1 else ''} {', '.join(some)}" if some else "")
    out = [text(x, y, 800, "How to shoot" + (pick or " • the course of fire, step by step; no plan yet"), 18, CAPTION,
                "left", 22)]
    if plan:
        out.append(card(x + full_w - bw, y + 28, bw, h - 28, centred("Plan", 26, sub="dial or hold",
                                                                     sub_colour=CAPTION, sub_size=18)))
    for i, ((cap, cap_colour), body, single) in enumerate(chips):
        cx = x + (i % per_row) * (cw + GAP)
        cy = y + 28 + (i // per_row) * (ch + GAP)
        lines = [(cap, 18, cap_colour), (body, 24 if len(body) <= 14 else 20, ORANGE if cap != "Then" else SOFT)]
        style = "white-space:normal" if rows == 1 else ""
        body_html = stacked(lines, pad=14)
        if rows == 1:
            body_html = body_html.replace("white-space:nowrap;", "")
        out.append(card(cx, cy, cw, ch, body_html, style=style))
    return "".join(out)


# ---- the brief and the notes -----------------------------------------------------------------------------------------

def brief_box(st, x, y, w, h):
    """The course of fire as printed, and the positions line under it. The match file's notes are behind a row of
    their own that says how many: they are the writer's, not the matchbook's. Too long to fit, the box scrolls."""
    notes = st.get("notes", [])
    box_h = h - (72 if notes else 0)
    inner_w = w - 40
    brief = esc(st["brief"])
    pos = esc(st["positions_text"]) if st.get("positions_text") else ""

    def height(size):
        lh = round(size * 1.35)
        used = 24 + text_lines(brief, size, inner_w) * lh
        if pos:
            used += 24 + 24 + text_lines(pos, size, inner_w) * lh
        return used

    size = 20 if height(20) <= box_h - 28 else 18
    scrolls = height(size) > box_h - 28
    body = f'<span style="color:{CAPTION};font-size:18px">Course of fire</span><br>{brief}'
    if pos:
        body += f'<br><span style="display:block;height:12px"></span><span style="color:{CAPTION};font-size:18px">' \
                f'Positions</span><br>{pos}'
    out = box(x, y, w, box_h, para(20, 14, inner_w, box_h - 28, body, size, style="overflow:hidden"), INFO_RING)
    if scrolls:
        out += text(x + w - 120, y + box_h - 30, 100, "more ↓", 18, CAPTION, "right", 22)
    if notes:
        n = len(notes)
        out += card(x, y + h - 64, w, 64, stacked([(f"{n} note{'s' if n > 1 else ''} on how it was read", 20,
                                                    AMBER)]))
    return out


# ---- the stage's page ------------------------------------------------------------------------------------------------

def main_action(x, y, w, label, sub):
    """The stage's next step: orange, and ringed, so Enter does it."""
    return card(x, y, w, 96, centred(label, 26, kit.ON, sub, kit.ON_SOFT), MAIN, focus=True)


def stage_keys(st):
    step = ("change the stage" if st.get("_cant") else "add targets" if not st["targets"] else
            "find ranges" if not ranged(st) else "send to the rifle")
    move = [("↑ ↓", "targets and shots")] if st["targets"] else []
    return [("Enter", step)] + move + [("Tab", "the next part"), ("Esc", "back to the match")]


def actions(st, x_right, y):
    """The main action is the next thing the stage needs; the others only when they can act."""
    w_main, w_side = 340, 190
    if st.get("_cant"):
        return main_action(x_right - w_main, y, w_main, "Change the stage", "to put it right")
    if not st["targets"]:
        return main_action(x_right - w_main, y, w_main, "Add targets", "from the brief")
    if not ranged(st):
        return main_action(x_right - w_main, y, w_main, "Find ranges", "then the holds follow")
    missing = len(st["targets"]) - len(ranged(st))
    rough = sum(1 for t in st["targets"] if t.get("range_approx"))
    side = card(x_right - w_main - GAP - w_side, y, w_side, 96,
                centred("Ranges", 26, "#fff", f"{missing} to find", AMBER, 18) if missing else
                centred("Ranges", 26, "#fff", f"{rough} to confirm", AMBER, 18) if rough else
                centred("Change", 26, "#fff", "the stage", CAPTION, 18))
    n = len(st["targets"])
    if n > CARD_TARGETS:
        return side + main_action(x_right - w_main, y, w_main, f"Send targets 1 to {CARD_TARGETS}",
                                  f"of {n}: the rest after the Pull")
    return side + main_action(x_right - w_main, y, w_main, "Send to the rifle", "Not sent yet")


def stage_screen(st):
    room = CW - 116 - GAP - (340 if not ranged(st) or st.get("_cant") else 340 + GAP + 190)
    title_ = stage_title(st)
    size = 32 if kit_len(title_, 32) <= room else 28
    if size == 28:
        title_, cut = clamp(title_, 28, room, lines=1 if stage_line(st) else 2)
        if cut:
            st["brief"] = f"{stage_title(st)}. " + st["brief"]
    head_ = back(X0, EDGE) + kit.page_title(X0 + 116, EDGE, title_, stage_line(st), w=room, size=size)
    top, bottom = 128, 640
    has_seq = bool(st["sequence"])
    body_bottom = 472 if has_seq else bottom
    if st["targets"]:
        left, width = table(st, X0, top, body_bottom - top)
    else:
        width = 420
        left = no_targets(X0, top, width, 200)
    bx = X0 + width + GAP
    brief = brief_box(st, bx, top, X0 + CW - bx, body_bottom - top)
    seq = shot_order(st, X0, 488, CW, bottom - 488) if has_seq else ""
    if st.get("_cant"):
        seq = box(X0, 488, CW, bottom - 488, stacked([("Can't be planned", 24, AMBER), (st["_cant"], 20, SOFT),
                                                       ("Change the stage to put it right, or load the match file "
                                                        "again once it is corrected.", 18, CAPTION)], pad=24, gap=6),
                  INFO_RING)
    return screen(rail("match") + head_ + actions(st, X0 + CW, EDGE) + left + brief + seq +
                  kit.key_strip(X0, 656, CW, stage_keys(st)))


# ---- the match's first page ------------------------------------------------------------------------------------------

def stage_state(st):
    if st.get("_cant"):
        return "Can't be planned", AMBER
    if any(t.get("_bad") for t in st["targets"]):
        return "A range to check", AMBER
    if not st["targets"]:
        return "No targets yet", AMBER
    missing = len(st["targets"]) - len(ranged(st))
    if missing:
        return f"{missing} range{'s' if missing > 1 else ''} to find", AMBER
    rough = sum(1 for t in st["targets"] if t.get("range_approx"))
    if rough:
        return f"{rough} range{'s' if rough > 1 else ''} to confirm", AMBER
    return "Ready to send", SOFT


def stage_card(x, y, w, h, st, compact, focus=False, tiny=False):
    """A stage on the match's first page. Four rows of cards (16 to 20 stages): its number and name side by side,
    the name in two lines, and its state; the rest is on the stage's own page."""
    state, colour = stage_state(st)
    rng = [t.get("_m") for t in st["targets"]]
    known = [r for r in rng if r]
    num = st["number"] if st["number"] is not None else "?"
    name = esc(st.get("name") or "")
    if tiny:
        top = (f'<div style="flex-shrink:0;font-size:18px;line-height:26px;max-height:52px;overflow:hidden;'
               f'display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical">'
               f'<span style="font-size:28px;color:{ORANGE};margin-right:8px">{num}</span>{name}</div>')
        inner = (f'<div style="height:100%;display:flex;flex-direction:column;padding:10px 12px 10px 16px;'
                 f'box-sizing:border-box">{top}<div style="flex:1"></div><div style="flex-shrink:0;font-size:18px;'
                 f'line-height:22px;color:{colour}">{state}</div></div>')
        return card(x, y, w, h, inner, focus=focus)
    lines = [f'<div style="flex-shrink:0;font-size:{32 if compact else 40}px;line-height:{36 if compact else 44}px;color:{ORANGE}">'
             f'{num}</div>']
    if name:
        lines.append(f'<div style="flex-shrink:0;font-size:{20 if compact else 24}px;line-height:{24 if compact else 28}px;'
                     f'max-height:{48 if compact else 56}px;overflow:hidden">{name}</div>')
    line = stage_line({k: st.get(k) for k in ("rounds", "par_time_s")})
    if not st.get("par_time_s") and st.get("time_text"):
        line += f'{" • " if line else ""}time varies'
    if line:
        lines.append(f'<div style="flex-shrink:0;font-size:18px;line-height:22px;color:{CAPTION}">{line}</div>')
    if not compact and st["targets"]:
        yd = any(t.get("range_yd") and not t.get("range_m") for t in st["targets"])
        shown = sorted({t.get("range_yd") if yd else t.get("_m") for t in st["targets"] if t.get("_m")})
        u = "yd" if yd else "m"
        span = (f"{shown[0]} to {shown[-1]} {u}" if len(shown) > 1 else f"all at {shown[0]} {u}") if shown else ""
        n = len(st["targets"])
        lines.append(f'<div style="flex-shrink:0;font-size:18px;line-height:22px;color:{CAPTION}">{n} target{"s" if n > 1 else ""}'
                     f'{" • " + span if span else ""}</div>')
    strip = (f'<div style="flex:1;display:flex;align-items:center">{kit.range_strip(w - 28, known)}</div>' if known
             else '<div style="flex:1"></div>')
    middle = (f'<div style="flex:1;min-height:0;overflow:hidden;display:flex;flex-direction:column">'
              f'{"".join(lines[1:])}{strip}</div>')
    inner = (f'<div style="height:100%;display:flex;flex-direction:column;padding:{12 if compact else 16}px 12px '
             f'{12 if compact else 16}px 16px;box-sizing:border-box">{lines[0]}{middle}'
             f'<div style="flex-shrink:0;font-size:18px;line-height:22px;color:{colour}">{state}</div></div>')
    return card(x, y, w, h, inner, focus=focus)


def pages(stages):
    """Fifteen cards a page. When the match needs more than one page, a page's first card leads back and its last
    card leads on, so each page shows thirteen or fourteen stages."""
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
    return card(x, y, w, h, centred(words, 24, ORANGE, f"stages {first} to {last} of {total}", CAPTION, 18))


def match_screen(m, checks, page=0):
    """Up to ten stages: two rows of five. Fifteen: three rows. Twenty: four. More: pages of twenty cards."""
    stages = m["stages"]
    rounds = sum(s.get("rounds") or 0 for s in stages if isinstance(s.get("rounds"), int))
    sub = [m["match"].get("date") or "", f"{len(stages)} stages", f"{rounds} rounds" if rounds else ""]
    side_w = 236 + (GAP + 236 if checks else 0)
    name, _ = clamp(esc(m["match"]["name"]), 28, CW - side_w - GAP, lines=1)
    head_ = kit.page_title(X0, EDGE, name, " • ".join(p for p in sub if p), w=CW - side_w - GAP, size=28)
    pg = pages(stages)
    back_to, these, on_to = pg[page]
    rows = 2 if len(stages) <= 10 else 3 if len(stages) <= 15 else 4
    cw = (CW - 4 * GAP) // 5
    ch = (512 - (rows - 1) * GAP) // rows
    slots = []
    if back_to is not None:
        slots.append(("back", back_to))
    slots += [("stage", s) for s in these]
    if on_to is not None:
        slots.append(("on", on_to))
    cards = []
    for i, (kind, v) in enumerate(slots):
        x, y = X0 + (i % 5) * (cw + GAP), 128 + (i // 5) * (ch + GAP)
        if kind == "stage":
            cards.append(stage_card(x, y, cw, ch, v, rows >= 3, focus=(page == 0 and i == 0), tiny=rows == 4))
        elif kind == "on":
            nxt = pg[page + 1][1]
            cards.append(lead_card(x, y, cw, ch, "Later", nxt[0]["number"], nxt[-1]["number"], len(stages)))
        else:
            prv = pg[page - 1][1]
            cards.append(lead_card(x, y, cw, ch, "Earlier", prv[0]["number"], prv[-1]["number"], len(stages)))
    if not stages:
        cards.append(box(X0, 128, CW, 200, stacked([("No stages", 28, AMBER),
                                                    ("The file names the match and nothing else.", 20, SOFT)],
                                                   pad=24), INFO_RING))
    load = card(X0 + CW - 236, EDGE, 236, 96, centred("Load a match", 24))
    if checks:
        n = len(checks)
        load += card(X0 + CW - 236 - GAP - 236, EDGE, 236, 96,
                     centred(f"{n} thing{'s' if n > 1 else ''} to check", 24, AMBER))
    keys = [("Enter", "open the ringed stage"), ("← → ↑ ↓", "stages" + (", page to page" if len(pg) > 1 else "")),
            ("W R S", "the other parts")]
    return screen(rail("match") + head_ + load + "".join(cards) + kit.key_strip(X0, 656, CW, keys))


def checks_screen(m, checks, refusal, name):
    """Load a match with this file chosen: what it holds and lacks, or why it can't be used."""
    lw = 480
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + kit.page_title(X0 + 116, EDGE, "Load a match", "On the card, or sent over Wi-Fi", w=360)
    files = card(X0, 128, lw, 104, stacked([(esc(name), 22, "#fff"),
                                            ("can't be used" if refusal else f"{len(m['stages'])} stages", 18,
                                             AMBER if refusal else ORANGE)], pad=20), focus=True)
    if refusal:
        body = (f'<div style="padding:22px 24px"><div style="font-size:28px;line-height:34px;color:{AMBER}">'
                f"Can't use this file</div><div style=\"font-size:22px;line-height:30px;margin-top:12px\">"
                f"{refusal}</div></div>")
        summary = box(rx, EDGE, rw, 624, body, INFO_RING)
        keys = [("↑ ↓", "matches"), ("Esc", "back")]
        return screen(rail("match") + head_ + files + summary + kit.key_strip(X0, 656, CW, keys))
    lines = "".join(kit.check_line(ok, w, d) for ok, w, d in checks[:5])
    more = (f'<div style="font-size:20px;color:{ORANGE}">{len(checks) - 5} more to check</div>' if len(checks) > 5
            else "")
    title, _ = clamp(esc(m["match"]["name"]), 28, rw - 48, lines=1)
    summary = box(rx, EDGE, rw, 512, f'<div style="padding:22px 24px"><div style="font-size:28px;line-height:34px;'
                                     f'margin-bottom:20px">{title}</div>{lines}{more}</div>', INFO_RING)
    use = action(rx, 544, rw, 96, "Use this match", "what can't be planned is marked", size=26, sub_colour=SOFT)
    keys = [("↑ ↓", "matches"), ("Enter", "use the ringed match"), ("Esc", "back")]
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
                    f'sans-serif;color:#d0d0d4;height:24px">{t}</div><div style="transform:scale(0.48);'
                    f'transform-origin:0 0;width:1280px;height:720px">{s}</div></div>' for t, s in shots)
    inner = (f'<h1 style="margin:0 0 6px;font-size:24px">{esc(title)}</h1>'
             f'<p style="margin:0 0 20px;color:#a8a8ad;font-size:14px">Every screen of this match as the rules make '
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
        kit.build.shoot(chrome, out, png, 8000)
        h = kit.build.measure(png)
        out.write_text(kit.build.page_html(title, kit.page(f"{h}px", inner)), encoding="utf-8")
        kit.build.shoot(chrome, out, png, h)
        print(png, h)


if __name__ == "__main__":
    main()
