"""ADR-035's boards: the planning station's screens (M5Stack Tab5, 1280 x 720, landscape), drawn with the user manual's
kit (docs/user_manual/tools) in the unit's parts, sizes and colours.

    python docs/developments_plans/ADR-035-planning_station/boards/station_boards.py [--canvas DIR]

Renders into docs/user_manual/build (not tracked), as the manual's build.py does; --canvas also writes each board's
.dc.html for the boards' canvas, with sizes.json. Python from the venv at the repo root.

The two screens are about as dense (the unit about 326 pixels to the inch, the Tab5 about 294), so the station uses the
unit's sizes in pixels: rows of 96 to 112 px, buttons of 122 px, Montserrat 18 to 48.

The match drawn is a rimfire match as a real matchbook lays one out (ten stages of 10 to 12 rounds in 120 s, targets
from 53 to 210 m, plates from 150 down to 50 mm), shot with a .22 rifle; the holds are drawn, not worked out."""
import argparse
import json
import math
import pathlib
import re
import sys

TOOLS = pathlib.Path(__file__).resolve().parents[3] / "user_manual" / "tools"
sys.path.insert(0, str(TOOLS))

import build                                                                    # noqa: E402
from layout import col, head, note, row, title                                  # noqa: E402
from screens import CHECK, CHEVRON, DANGER, GREY, ORANGE, box, text             # noqa: E402

W, H = 1280, 720
EDGE, GAP = 16, 16
RAIL_W = 168
X0 = EDGE + RAIL_W + GAP                # the content's left edge
CW = W - X0 - EDGE                      # the content's width
MAIN = "#f57c00"                        # the main action (board 00)
# Type (ADR-035): the station is read at 40 to 70 cm, outdoors, through shooting glasses, so sizes are set for the eye
# at that distance, not only the finger: no word under 24 px; values 32 to 40; the holds 48.
CAP, BODY, VALUE, HOLD = 24, 28, 36, 48
TAG_BG = "#6b5000"                      # "look here": a filled tag, a shape as well as a colour
CAPTION = "#bdbdbd"
SOFT = "#e0e0e0"
AMBER = "#ffb300"
INFO_RING = "border-radius:22px;box-shadow:inset 0 0 0 2px #303033"     # information, not a button

RIFLE = "TAC22-16"
RIFLE_LINE = "319 m/s • zero 50 m"
WIND = (2.0, 3.5, 290)                  # m/s, gust m/s, from


# ---- the drawn holds: a .22 zeroed at 50 m, the wind at full value --------------------------------------------------

_ELEV = [(50, 0.0), (75, 0.4), (100, 0.95), (125, 1.55), (150, 2.2), (175, 3.0), (200, 3.85), (225, 4.8)]


RIFLE_REACH = 300                       # m: past it the boards' .22 has no holds the resolver would stand behind
SIGHT_MM, ZERO_M, MV = 50, 50, 319


def elev(r):
    """The drawn .22's drop in mil, or None past its reach. Nearer than the zero, from the line of sight and the fall
    of a bullet at its velocity: a hold down is negative."""
    if r > RIFLE_REACH:
        return None
    if r < ZERO_M:
        fall = lambda d: 0.5 * 9.81 * (d / MV) ** 2 * 1000          # mm
        above = -SIGHT_MM + r * (SIGHT_MM + fall(ZERO_M)) / ZERO_M - fall(r)
        return -above / r
    for (r0, e0), (r1, e1) in zip(_ELEV, _ELEV[1:]):
        if r <= r1:
            return e0 + (e1 - e0) * (r - r0) / (r1 - r0)
    (r0, e0), (r1, e1) = _ELEV[-2], _ELEV[-1]
    return e1 + (e1 - e0) * (r - r1) / (r1 - r0)


def wind_hold(r, speed):
    return 0.25 * (r / 100) ** 1.2 * speed


def mil(size_mm, r):
    return size_mm / r


def holds_text(r):
    """Drop, wind and gust holds as shown, or None where there are none to show (past the rifle's reach)."""
    e = elev(r)
    if e is None:
        return None
    return f"{e:.1f}", f"R{wind_hold(r, WIND[0]):.1f}", f"{wind_hold(r, WIND[1]):.1f}"


def gust_fits(r, size_mm):
    """Held for the average wind, does the gust still keep the hit on the plate? The gust moves it by the difference of
    the two holds; the plate gives half its width each side."""
    return wind_hold(r, WIND[1]) - wind_hold(r, WIND[0]) <= mil(size_mm, r) / 2


# ---- the screen and its parts ----------------------------------------------------------------------------------------

# The station's colours (ADR-035): the screen is an IPS panel, lit whatever it shows, and read outdoors, so the
# station is light by default; dark keeps the unit's look. A screen is drawn in the dark colours and turned light by
# meaning: each dark colour below stands for one role (ON is the words on a coloured button, ON_SOFT their second line)
THEME = "light"
ON, ON_SOFT = "#fffffe", "#e0e0df"
CURRENT = "#4a3320"                      # the part of the station you are in: a fill, not a ring (the ring is focus)
LIGHT = [("#4a3320", "#fbd9bb"), ("#fffffe", "#ffffff"), ("#e0e0df", "#ffe9d9"), ("#424242", "#e2e2df"), ("#bdbdbd", "#5c5c5c"),
         ("#e0e0e0", "#2e2e2e"), ("#ff9800", "#b34d00"), ("#f57c00", "#d84f00"), ("#ffb300", "#8f5600"),
         ("#303033", "#c4c4c0"), ("#757575", "#9a9a96"), ("#8bc34a", "#2e7d32"), ("#6b5000", "#ffcf4d"),
         ("background:#000", "background:#f4f4f1")]


def set_theme(name):
    global THEME
    THEME = name


def themed(html_):
    if THEME != "light":
        return html_
    for dark, light in LIGHT:
        html_ = html_.replace(dark, light)
    return re.sub(r"#fff(?![0-9a-fA-F])", "#161616", html_)


SMALL = []                               # words drawn under the floor on the screens of the board being drawn


def screen(inner):
    SMALL.extend(int(n) for n in re.findall(r"font-size:(\d+)px", inner) if int(n) < CAP)
    return themed(f'<div class="scr" style="position:relative;padding:0;width:{W}px;height:{H}px;border-radius:6px;'
                  f'background:#000;color:#fff">{inner}</div>')


def card(x, y, w, h, inner="", bg=GREY, ring=False, style="", focus=False):
    r = "box-shadow:inset 0 0 0 3px #fff;" if ring else ""
    r = f"outline:4px solid {ORANGE};outline-offset:4px;" if focus else r
    return box(x, y, w, h, inner, f"background:{bg};border-radius:22px;box-sizing:border-box;{r}{style}")


def centred(label, size=28, colour="#fff", sub="", sub_colour="#fff", sub_size=CAP):
    s = (f'<div style="font-size:{sub_size}px;line-height:{round(sub_size * 1.2)}px;color:{sub_colour}">{sub}</div>'
         if sub else "")
    return (f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;justify-content:center;'
            f'text-align:center;gap:4px"><div style="font-size:{size}px;line-height:{round(size * 1.15)}px;'
            f'color:{colour}">{label}</div>{s}</div>')


def action(x, y, w, h, label, sub="", bg=MAIN, size=28, sub_colour=ON):
    sub_colour = ON_SOFT if sub_colour == SOFT else sub_colour
    return card(x, y, w, h, centred(label, size, ON, sub, sub_colour), bg)


def stacked(lines, pad=20, align="flex-start", gap=2):
    """Lines top to bottom, centred in the height: each (words, size, colour)."""
    body = "".join(f'<div style="font-size:{s}px;line-height:{round(s * 1.22)}px;color:{c};white-space:nowrap;'
                   f'overflow:hidden;text-overflow:ellipsis;max-width:100%">{t}</div>' for t, s, c in lines)
    return (f'<div style="height:100%;display:flex;flex-direction:column;justify-content:center;align-items:{align};'
            f'padding:0 {pad}px;box-sizing:border-box;gap:{gap}px">{body}</div>')


def tag(words, size=CAP, pad=12):
    """Look here: a filled yellow tag, so a warning is a shape and not only a colour."""
    return (f'<span style="display:inline-block;background:{TAG_BG};color:#fff;border-radius:10px;padding:0 {pad}px;'
            f'font-size:{size}px;line-height:{round(size * 1.4)}px;white-space:nowrap">{words}</span>')


def para(x, y, w, h, words, size=20, colour=SOFT, style=""):
    return box(x, y, w, h, f'<div style="font-size:{size}px;line-height:{round(size * 1.35)}px;color:{colour}">'
                           f'{words}</div>', style)


def key_strip(x, y, w, items, colour=CAPTION):
    """The line along the screen's bottom edge, just above the keys: what each key does on this screen."""
    caps = "".join(f'<span style="display:inline-flex;align-items:center;gap:8px;margin-right:24px">'
                   f'<span style="border:2px solid {colour};border-radius:8px;padding:0 8px;font-size:{CAP}px;'
                   f'line-height:32px;color:#fff">{k}</span><span style="font-size:{CAP}px;color:{SOFT}">{w_}</span>'
                   f'</span>' for k, w_ in items)
    return box(x, y, w, 48, f'<div style="height:100%;display:flex;align-items:center;white-space:nowrap">{caps}</div>')


def _svg(size, body, vb=24):
    return (f'<svg width="{size}" height="{size}" viewBox="0 0 {vb} {vb}" aria-hidden="true" style="display:block">'
            f'{body}</svg>')


def rail_icon(kind, c=ORANGE):
    return {
        "match": f'<circle cx="12" cy="12" r="8.5" fill="none" stroke="{c}" stroke-width="2.4"></circle>'
                 f'<circle cx="12" cy="12" r="3" fill="{c}"></circle>'
                 f'<path d="M12 1 L12 6 M12 18 L12 23 M1 12 L6 12 M18 12 L23 12" stroke="{c}" stroke-width="2.4" '
                 f'stroke-linecap="round"></path>',
        "weather": f'<path d="M3 8 L14 8 Q18 8 18 5 Q18 2.5 15.5 2.5 M3 13 L19 13 Q22.5 13 22.5 16.5 Q22.5 19.5 19.5 '
                   f'19.5 M3 18 L11 18" fill="none" stroke="{c}" stroke-width="2.4" stroke-linecap="round"></path>',
        "rifles": f'<path d="M4 19 L4 9 Q4 3 8 1.5 Q12 3 12 9 L12 19 Z" fill="none" stroke="{c}" stroke-width="2.4" '
                  f'stroke-linejoin="round"></path><path d="M3 19 L13 19 L13 22.5 L3 22.5 Z" fill="{c}"></path>'
                  f'<path d="M15 19 L15 13 Q15 9 17.5 8 Q20 9 20 13 L20 19 Z" fill="{c}"></path>',
        "settings": f'<circle cx="12" cy="12" r="7" fill="none" stroke="{c}" stroke-width="5" '
                    f'stroke-dasharray="3.4 2"></circle><circle cx="12" cy="12" r="5" fill="none" stroke="{c}" '
                    f'stroke-width="2.6"></circle>',
        "bluetooth": f'<path d="M7 7 L17 16 L12 21 L12 3 L17 8 L7 17" fill="none" stroke="{c}" stroke-width="2.4" '
                     f'stroke-linejoin="round"></path>',
        "battery": '<rect x="2" y="7" width="18" height="10" rx="2" fill="none" stroke="#fff" stroke-width="2">'
                   '</rect><rect x="4.5" y="9.5" width="11" height="5" fill="#fff"></rect>'
                   '<rect x="21" y="10" width="2" height="4" fill="#fff"></rect>',
    }[kind]


CHECK_INLINE = CHECK.replace("<svg", '<svg style="display:inline;vertical-align:-3px"')
RAIL = [("match", "Match"), ("weather", "Weather"), ("rifles", "Rifles"), ("settings", "Settings")]


def rail(current):
    """The station's parts, always on the left; the one you are in filled. Under them, the links and the battery:
    information, not buttons."""
    out = []
    for i, (kind, label) in enumerate(RAIL):
        inner = (f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;'
                 f'justify-content:center;gap:10px">{_svg(40, rail_icon(kind))}'
                 f'<div style="font-size:24px;line-height:28px">{label}</div></div>')
        out.append(card(EDGE, EDGE + i * (122 + GAP), RAIL_W, 122, inner, CURRENT if kind == current else GREY))

    def line(icon, words, on=True):
        mark = (CHECK.replace('width="26"', 'width="20"').replace('height="22"', 'height="17"') if on else "")
        return (f'<div style="display:flex;align-items:center;gap:8px;height:36px">{_svg(26, icon)}'
                f'<div style="font-size:{CAP}px;line-height:28px">{words}</div>{mark}</div>')
    links = (line(rail_icon("bluetooth"), "Rifle") + line(rail_icon("bluetooth"), "Kestrel") +
             line(rail_icon("battery"), "82%", False))
    out.append(box(EDGE + 12, 590, RAIL_W - 12, 114, links))
    return "".join(out)


def back(x, y):
    return card(x, y, 96, 96, f'<div style="height:100%;display:flex;align-items:center;justify-content:center">'
                              f'{CHEVRON}</div>')


def page_title(x, y, words, sub="", w=720, size=32):
    s = (f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION};white-space:nowrap;overflow:hidden;'
         f'text-overflow:ellipsis">{sub}</div>' if sub else "")
    return box(x, y, w, 96, f'<div style="height:100%;display:flex;flex-direction:column;justify-content:center">'
                            f'<div style="font-size:{size}px;line-height:{round(size * 1.18)}px;white-space:nowrap;'
                            f'overflow:hidden;text-overflow:ellipsis">{words}</div>{s}</div>')


def head2(label):
    """A note's heading after another note: the manual's heading with room above it."""
    return f'<div style="margin-top:22px">{head(label)}</div>'


def match_head(name, stages, rounds, beyond=0, checks=0):
    """The match's page header: its name whole (two lines when long), and under it the stages, the rifle and the wind
    in use; the rifle tagged when it can't reach some stages. Load a match beside, tagged with what the file lacks."""
    from screens import text_lines, _font
    w = CW - 220 - GAP
    if _font(32).getlength(name) <= w * 0.85:
        size, lines = 32, 1
    else:
        size, lines = 28, 2
        if text_lines(name, 28, w * 0.8) > 2:                   # a margin: Chrome wraps sooner than the estimate
            cut = name.split(" ")
            while cut and text_lines(" ".join(cut) + "…", 28, w * 0.8) > 2:
                cut.pop()
            name = " ".join(cut) + "…"
    lh = round(size * 1.18) if lines == 1 else 31          # two lines and a tagged line fill the 96 px whole
    rifle = (RIFLE, tag(f"{RIFLE} can't reach {beyond} stage{'s' if beyond > 1 else ''}")) if beyond else (RIFLE, RIFLE)
    parts = [(f"{stages} stages",) * 2, rifle, (f"wind {WIND[0]:.1f} / {WIND[1]:.1f} m/s from {WIND[2]}°",) * 2]
    if rounds:
        parts.append((f"{rounds} rounds",) * 2)
    plain = lambda ps: " • ".join(a if a != RIFLE or not beyond else a + " can't reach 00 stages" for a, _ in ps)
    while len(parts) > 2 and _font(CAP).getlength(plain(parts)) + 24 > w:
        parts.pop()
    sub = " • ".join(b for _, b in parts)
    title_ = (f'<div style="flex:none;font-size:{size}px;line-height:{lh}px;max-height:{lh * lines}px;'
              f'overflow:hidden">{name}</div><div style="flex:none;font-size:{CAP}px;line-height:30px;'
              f'color:{CAPTION};white-space:nowrap">'
              f'{sub}</div>')
    head_ = box(X0, EDGE, w, 96, f'<div style="height:100%;display:flex;flex-direction:column;'
                                 f'justify-content:center">{title_}</div>')
    return head_ + card(X0 + CW - 220, EDGE, 220, 96, centred("Load a match", BODY,
                                                              sub=tag(f"{checks} to check") if checks else ""))


# ---- the match ---------------------------------------------------------------------------------------------------------

# number, name, ranges (m), where it stands ("drops": its drops ready, its line of fire still to find at its walk). The rifle holds one stage: exactly one is "on"; the ones before it were
# sent and are done ("sent"); "again" is the one on the rifle when the wind moved its holds since.
STAGES = [(1, "Log", [78, 118], "sent", "08:12"),
          (2, "Rungs", [91, 111, 111, 91], "sent", "08:31"),
          (3, "Prone", [89, 114, 143, 170, 202], "again", "08:52"),
          (4, "Port holes", [113] * 5, "ready", ""),
          (5, "A frame", [89, 119, 148], "drops", ""),
          (6, "Ramp over pond", [53, 75, 135], "drops", ""),
          (7, "Picnic table", [68, 113, 121, 71, 162], "drops", ""),
          (8, "Skills", [67], "drops", ""),
          (9, "Prone", [None, None, None, None], "find", ""),
          (10, "Posts", [75, 142, 89, 162, 210], "drops", "")]


def scale_end(far):
    """The range line's end: the match's farthest target, rounded up to a tick."""
    step = 100 if far <= 500 else 250 if far <= 1500 else 500
    return max(step * 2, -(-far // step) * step), step


def range_strip(w, ranges, far, step, labels=True):
    """A stage's targets on the match's own scale, its ticks labelled: how far, and how spread, at a glance."""
    sh = 52 if labels else 28
    out = [f'<svg width="{w}" height="{sh}" viewBox="0 0 {w} {sh}" aria-hidden="true" style="display:block">'
           f'<line x1="4" y1="14" x2="{w - 4}" y2="14" stroke="#757575" stroke-width="2"></line>']
    every = max(1, math.ceil(64 / ((w - 8) * step / far)))      # a label needs about 64 px
    for k, m in enumerate(range(0, far + 1, step)):
        x = 4 + (w - 8) * m / far
        out.append(f'<line x1="{x:.1f}" y1="7" x2="{x:.1f}" y2="21" stroke="#757575" stroke-width="2"></line>')
        if labels and 0 < m < far and k % every == 0:
            out.append(f'<text x="{x:.1f}" y="48" font-size="{CAP}" fill="{CAPTION}" text-anchor="middle">{m}</text>')
    for r in ranges:
        if r is not None:
            out.append(f'<circle cx="{4 + (w - 8) * r / far:.1f}" cy="14" r="8" fill="#fff"></circle>')
    out.append('</svg>')
    return "".join(out)


def state_words(state, time, ranges):
    """Where a stage stands, the strongest words on its card after its name."""
    if state == "on":
        return f'<span style="font-size:{BODY}px">On the rifle</span>'
    if state == "again":
        return f'<div style="font-size:{BODY}px">On the rifle</div>' + tag("Send again", CAP)
    if state == "sent":
        return f'<span style="font-size:{CAP}px;color:{CAPTION}">Sent {time}</span>'
    if state == "find":
        return tag("Find ranges", CAP)
    if state == "drops":
        return f'<span style="font-size:{BODY}px">Drops ready</span>'
    return f'<span style="font-size:{BODY}px">Ready</span>'


def stage_card(x, y, w, h, s, far, step, current=False):
    n, name, ranges, state, time = s
    quiet = state == "sent"
    inner = (f'<div style="height:100%;display:flex;flex-direction:column;padding:14px 14px 14px 18px;'
             f'box-sizing:border-box;{"opacity:0.62;" if quiet else ""}">'
             f'<div style="font-size:{BODY}px;line-height:34px;max-height:68px;overflow:hidden">'
             f'<span style="color:{CAPTION}">{n}</span>&nbsp; {name}</div>'
             f'<div style="flex:1;display:flex;align-items:center">{range_strip(w - 32, ranges, far, step)}</div>'
             f'<div style="line-height:36px;white-space:nowrap">{state_words(state, time, ranges)}</div></div>')
    return card(x, y, w, h, inner, focus=current)


MATCH_KEYS = [("Enter", "open stage 4"), ("← → ↑ ↓", "stages"), ("W R S", "the other parts")]


def match_screen():
    head_ = match_head("Rimfire PRS, round two", 10, 106)
    info = ""
    far, step = scale_end(max(r for s in STAGES for r in s[2] if r))
    cw, ch = (CW - 4 * GAP) // 5, 248
    grid = "".join(stage_card(X0 + (i % 5) * (cw + GAP), 128 + (i // 5) * (ch + GAP), cw, ch, s, far, step,
                              current=(i == 3)) for i, s in enumerate(STAGES))
    return screen(rail("match") + head_ + info + grid + key_strip(X0, 656, CW, MATCH_KEYS))


B1_TITLE = "35.1 The match"
def B1():
    """Board 35.1, drawn in the theme set when it is called."""
    return (title(B1_TITLE, "The station's first page: the whole match from its matchbook, a card a stage, each saying how "
                      "far its targets are and where it stands with the rifle.") +
      row(match_screen(), top=28) +
      row(col(400, head("A STAGE'S CARD"),
              note("Its number and name, its targets on a line, and where it stands: no more, so it reads at arm's "
                   "length. Rounds, time and targets are on the stage's page. The line runs to the match's farthest "
                   "target, its ticks labelled: a near stage, a far one and a spread one tell apart at a glance."),
              note("The next stage to shoot has the ring: <b>Enter</b> opens it, the arrows move the ring.")),
          col(400, head("WHERE IT STANDS"),
              note("<b>Drops ready</b>: its ranges in and its drops worked out, its line of fire still to find at "
                   "its walk; before the walks, that is most stages, so it is words, not a tag. <b>Ready</b>: it can "
                   "be sent. <b>On the rifle</b>: the one stage the rifle holds now. <b>Sent</b> and when, drawn "
                   "quieter: shot and done. A tag says look here: <b>Send again</b> under On the rifle when the wind "
                   "moved its holds since, <b>Find ranges</b> when the matchbook gave none.")),
          col(400, head("WORKED OUT WITH"),
              note("The rifle in use and the wind in use, with where each comes from. A stage not yet sent "
                   "follows them; a stage sent keeps what it was sent with."),
              head2("THE MATCH"),
              note("Comes from a match file (35.6): the matchbook, as a person or an agent copied it.")), gap=40))


# ---- 35.2 a stage: the dope, the matchbook's words, and the step to the rifle -----------------------------------------

PORT = [("T1", 113, 150), ("T2", 113, 125), ("T3", 113, 100), ("T4", 113, 75), ("T5", 113, 50)]
PORT_BRIEF = ("At the start signal, go to the first position and shoot the largest plate twice. At each next "
              "position, shoot the next smaller plate twice, ten rounds in all.")
LINE_OF_FIRE = 200                      # the stage's line of fire, a bearing: the boards' stages face 200°
CARD_ROWS = 12                          # the rifle's dope card: 10, 12 (its default) or 15 rows, named A, B, C...
COLS = [("Rifle", 76), ("Target", 100), ("Range", 128), ("Size", 116), ("Drop", 120), ("Wind", 216)]
TABLE_W = sum(w for _, w in COLS)
ROW0, ROW_STEP, ROW_H = 224, 80, 72


def clock(deg):
    """A bearing against the line of fire, as the unit says it: 12 o'clock is down the range."""
    h = round(((deg % 360) / 30)) % 12
    return f"{12 if h == 0 else h} o'clock"


def wind_words(line_of_fire=LINE_OF_FIRE):
    if line_of_fire is None:
        return f"Wind {WIND[0]:.1f} / {WIND[1]:.1f} m/s from {WIND[2]}°"
    return f"Wind {WIND[0]:.1f} / {WIND[1]:.1f} m/s from {clock(WIND[2] - line_of_fire)}"


def rifle_rows(targets):
    """The letter each target has on the rifle's card. Targets with the same holds share a row: the card shows each
    hold once (a decision for the owner, ADR-035)."""
    letters, seen = [], {}
    for _, r, *_ in targets:
        key = holds_text(r)
        if key not in seen:
            seen[key] = chr(ord("A") + len(seen))
        letters.append(seen[key])
    return letters, len(seen)


def send_action(x, y, w, state="send", time="08:42", moved="0.2"):
    """The stage's step to the rifle, in each of its states. A Send lands only when Pull is pressed on the rifle, so
    the waiting is drawn; the rifle's link down is said in the action's place."""
    if state == "wind":
        return card(x, y, w, 96, centred("Wind", 28, ON, "then Send", ON_SOFT, CAP), MAIN, focus=True)
    if state == "fire":
        return card(x, y, w, 96, centred("Line of fire", 28, ON, "then Send", ON_SOFT, CAP), MAIN, focus=True)
    if state == "send":
        return card(x, y, w, 96, centred("Send to the rifle", 28, ON, "then Pull on the rifle", ON_SOFT, CAP),
                    MAIN, focus=True)
    if state == "waiting":
        return card(x, y, w, 96, centred("Waiting for Pull", 28, "#fff", "press Pull on the rifle", CAPTION, CAP),
                    CURRENT, focus=True)
    if state == "on":
        return card(x, y, w, 96, centred(f"{CHECK} On the rifle".replace("<svg", '<svg style="display:inline;'
                                                                         'vertical-align:-3px"'),
                                         28, "#fff", f"since {time}", CAPTION, CAP))
    if state == "again":
        return card(x, y, w, 96, centred("Send again", 28, ON, f"holds moved {moved}", ON_SOFT, CAP),
                    MAIN, focus=True)
    return card(x, y, w, 96, centred("Rifle not connected", 28, "#fff", "wake it or switch it on",
                                     "#fff", CAP), TAG_BG)


def stage_header(title_, sub, plan_words="no plan yet", state="send"):
    tw = CW - 96 - 220 - 300 - 3 * GAP
    return (back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, title_, sub, w=tw) +
            card(X0 + CW - 300 - GAP - 220, EDGE, 220, 96, centred("How to shoot", 28, sub=plan_words,
                                                                   sub_colour=CAPTION, sub_size=CAP)) +
            send_action(X0 + CW - 300, EDGE, 300, state))


def wind_line(y, rows_used, line_of_fire=LINE_OF_FIRE, now=None):
    """What the dope is worked out from, the shooter's way: the wind from the clock, the rifle, the weather's age;
    on the right, how much of the rifle's card the stage takes. A wind that moved since Send is a tag."""
    left = (f'<span style="font-size:{BODY}px">{wind_words(line_of_fire)}</span>'
            f'<span style="font-size:{CAP}px;color:{CAPTION}"> • {RIFLE} • the last 2 min</span>')
    if line_of_fire is None:
        left += " " + tag("Line of fire?")
    if now:
        left += " " + tag(now)
    over = rows_used > CARD_ROWS
    right = ("" if not rows_used else tag(f"{rows_used} rows: the rifle's card takes {CARD_ROWS}") if over else
             f'<span style="font-size:{CAP}px;color:{CAPTION}">{rows_used} of {CARD_ROWS} rows</span>')
    return box(X0, y, CW, 44, f'<div style="height:100%;display:flex;align-items:center;justify-content:'
                              f'space-between;white-space:nowrap;gap:16px"><div>{left}</div><div>{right}</div></div>')


def table_head(x, y):
    """The columns' names; Drop and Wind share one, with their unit."""
    out, cx = [], x
    for label, w in COLS:
        if label == "Drop":
            out.append(text(cx + 16, y, w + dict(COLS)["Wind"] - 16, "Drop and wind, mil", CAP, CAPTION, "left", 30))
        elif label != "Wind":
            out.append(text(cx + 16, y, w - 16, "Size, mil" if label == "Size" else label, CAP, CAPTION, "left", 30))
        cx += w
    return "".join(out)


def table_row(x, y, h, letter, tid, r, size_mm, line_of_fire=LINE_OF_FIRE):
    """A target's dope: its row on the rifle, its name, range and plate in mil, then the holds, biggest."""
    e, w_, g = holds_text(r)
    wind = (f'{w_}<span style="font-size:{BODY}px;color:{CAPTION}"> /{g}</span>' if line_of_fire is not None else
            f'<span style="font-size:{BODY}px;color:{CAPTION}">?</span>')
    cells = [stacked([(letter, VALUE, "#fff")], pad=16),
             stacked([(tid, VALUE, "#fff")], pad=16),
             stacked([(f"{r} m", 32, "#fff")], pad=16),
             stacked([(f"{mil(size_mm, r):.2f}", BODY, CAPTION)], pad=16),
             stacked([(e, HOLD, "#fff")], pad=16),
             stacked([(wind, HOLD, "#fff")], pad=16)]
    out, cx = [], x
    for (label, w), c in zip(COLS, cells):
        out.append(box(cx, y, w, h, c))
        cx += w
    return card(x, y, TABLE_W, h, "") + "".join(out)


def brief_preview(x, y, w, h, brief, extra=""):
    """The course of fire's first lines, as a button: the whole of it is a page of its own (most briefs are several
    times what fits here)."""
    inner = (f'<div data-clip style="position:absolute;left:20px;top:14px;width:{w - 40}px;'
             f'height:{(h - 72) // 32 * 32}px;'
             f'overflow:hidden;font-size:{CAP}px;line-height:32px;color:{SOFT}">'
             f'<span style="color:{CAPTION}">Course of fire</span><br>{brief}{extra}</div>'
             f'<div style="position:absolute;left:20px;bottom:12px;width:{w - 40}px;font-size:{CAP}px;'
             f'line-height:36px;text-align:right">Read it whole ›</div>')
    return card(x, y, w, h, inner)


def matchbook_column(x, y, w, h, brief, extra=""):
    """The matchbook's words, and what is done to the matchbook: Ranges (and the line of fire) and Change."""
    bh = h - 96 - GAP
    out = brief_preview(x, y, w, bh, brief, extra)
    bw = (w - GAP) // 2
    out += card(x, y + bh + GAP, bw, 96, centred("Ranges", 28, sub="line of fire", sub_colour=CAPTION))
    out += card(x + bw + GAP, y + bh + GAP, bw, 96, centred("Change", 28, sub="the stage", sub_colour=CAPTION,
                                                            sub_size=CAP))
    return out


STAGE_KEYS = [("Enter", "send to the rifle"), ("↑ ↓", "targets"), ("Tab", "the next part"), ("Esc", "the match")]


def stage_screen(state="send", line_of_fire=LINE_OF_FIRE, now=None):
    """The dope in the matchbook's columns, with each target's row on the rifle; the course of fire beside it."""
    letters, used = rifle_rows(PORT)
    rows = table_head(X0, 192) + "".join(table_row(X0, ROW0 + i * ROW_STEP, ROW_H, letters[i], *t, line_of_fire)
                                         for i, t in enumerate(PORT))
    bx = X0 + TABLE_W + GAP
    return screen(rail("match") + stage_header("Stage 4 • Port holes", "10 rounds • 120 s", state=state) +
                  wind_line(136, used, line_of_fire, now) + rows +
                  matchbook_column(bx, 192, X0 + CW - bx, 640 - 192, PORT_BRIEF) +
                  key_strip(X0, 656, CW, STAGE_KEYS))


PORT_WHOLE = ("At the start signal, go to the first position and shoot the largest plate twice. At each next "
              "position shoot the next plate down twice, five positions in all, port holes in the barricade "
              "from the left. Rounds left over at a position may be fired at the smallest plate. The rifle starts "
              "unloaded, the action open, at the first position. Time stops on the last shot. Positions: five "
              "port holes, numbered from the left; any support on the barricade, nothing on the ground. A shot "
              "from the wrong port hole is a miss. Ten rounds, 120 seconds.")


def brief_screen():
    """The course of fire as printed, a page for reading: the whole content's width, the station's body size."""
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Stage 4 • Port holes", "the course of fire, as printed",
                                       w=CW - 96 - GAP)
    words = box(X0, 128, CW, 512, para(28, 20, CW - 56, 472, PORT_WHOLE, BODY, "#fff"), INFO_RING)
    keys = [("↑ ↓", "scroll"), ("Esc", "back to the stage")]
    return screen(rail("match") + head_ + words + key_strip(X0, 656, CW, keys))


def states_strip():
    """The stage's step to the rifle in its five states, as drawn in the header's corner."""
    cells = [("wind", "No wind at all yet"), ("fire", "No line of fire yet"), ("send", "Whole, not on the rifle"),
             ("waiting", "Sent: taken on Pull"), ("on", "On the rifle"), ("again", "On the rifle, wind moved"),
             ("nolink", "The rifle's link down")]
    out = ""
    for i, (st, cap) in enumerate(cells):
        x, y = (i % 4) * 320, (i // 4) * 120
        out += (f'<div style="position:absolute;left:{x}px;top:{y}px;width:300px;font:600 14px Inter,sans-serif;'
                f'color:#d0d0d4">{cap}</div>')
        out += (f'<div style="position:absolute;left:{x}px;top:{y + 24}px;transform:scale(0.8);transform-origin:0 0">' +
                themed(f'<div style="position:relative;width:316px;height:112px;background:#000;border-radius:6px">'
                       f'{send_action(8, 8, 300, st)}</div>') + '</div>')
    return f'<div style="position:relative;width:1280px;height:236px">{out}</div>'


B2_TITLE = "35.2 A stage"
def B2():
    """Board 35.2, drawn in the theme set when it is called."""
    return (title(B2_TITLE, "The dope for each target, the course of fire as printed, and the step to the rifle. The "
                            "holds are the biggest thing on the screen: it is read at arm's length.") +
      row(stage_screen(), top=28) +
      row(states_strip(), top=28) +
      row(col(1280, head("THE COURSE OF FIRE, WHOLE"), brief_screen()), top=32) +
      row(col(400, head("THE DOPE"),
              note("The resolver's numbers for each target in the matchbook's columns, the holds biggest: "
                   "<b>Drop</b> and <b>Wind</b> in mil, the gust after the slash, then the range, then the plate's "
                   "width in mil. Over them, what they are worked out from, the wind given the shooter's way: from "
                   "a clock on the stage's line of fire."),
              note("<b>Rifle</b> is each target's row on the rifle's card, A, B, C, as the shooter will read it "
                   "under the clock. Targets with the same holds share a row: Port holes' five plates at 113 m "
                   "are one row. The line says how many rows of the card's 12 the stage takes. With a plan, the "
                   "rifle carries the plan's holds, and the rows follow them (35.10).")),
          col(400, head("THE STEP TO THE RIFLE"),
              note("A stage goes to the rifle whole or not at all: while it lacks a range or its line of fire, the "
                   "corner is that, ringed (<b>Wind</b>, <b>Line of fire</b>, <b>Find ranges</b>), so no \"?\" "
                   "ever reaches the rifle, where a blank would read as no hold. With no Kestrel and nothing typed, "
                   "<b>Wind</b> opens the wind by hand (35.3)."),
              note("<b>Send to the rifle</b> readies the stage; the rifle takes it when Pull is pressed on it, "
                   "and the corner says so until then. The rifle holds one stage: the one on it says <b>On the "
                   "rifle</b>, and the others are done or still to send."),
              note("A stage not yet sent follows the wind in use. Once sent, its holds are fixed; when the wind "
                   "moves them by 0.1 mil or more, the corner becomes <b>Send again</b>. With the rifle's link "
                   "down, the corner says so in place of Send.")),
          col(400, head("THE MATCHBOOK'S PART"),
              note("The course of fire as printed, its first lines a button: <b>Read it whole</b> opens it "
                   "across the screen. Of 450 stages in 48 real matchbooks, 47 fit beside the table; all fit the "
                   "page."),
              note("What is done to the matchbook: <b>Ranges</b> and the line of fire (35.3) and "
                   "<b>Change</b> the stage when the match director does (35.7). The table is for reading; ranges "
                   "are typed on 35.3's large rows."),
              note("<b>How to shoot</b> is the shooter's plan for the stage, what is dialled and what is held "
                   "(35.10).")), gap=40))


# ---- 35.3 ranges at the stage, and its line of fire -------------------------------------------------------------------

KYL = [("T1", "1 (Left)", 110), ("T2", "2", None), ("T3", "3", None), ("T4", "4 (Right)", None)]
ROWS3 = 128, 104, 96                    # the stage walk's rows: top, step, height (a glove's 8 mm and more)


def range_row(x, y, w, h, tid, label, r, current=False, typing=None):
    if typing is not None:
        val, colour, dope = f'{typing}<span style="color:{ORANGE}">|</span> m', "#fff", "typing"
    elif r is None:
        val, colour, dope = tag("Range?", BODY), "#fff", "no dope yet"
    else:
        e, w_, g = holds_text(r)
        val, colour, dope = f"{r} m", "#fff", f"{e} • {w_} /{g} mil"
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;gap:18px;box-sizing:border-box">'
             f'<div style="font-size:{VALUE}px;line-height:40px;width:64px">{tid}</div>'
             f'<div style="flex:1;min-width:0">{stacked([(label + (" • 3 plate KYL" if w >= 560 else ""), CAP, "#fff"), (dope, CAP, CAPTION)], pad=0)}'
             f'</div><div style="font-size:{VALUE}px;line-height:40px;color:{colour};text-align:right;width:150px">{val}'
             f'</div></div>')
    return card(x, y, w, h, inner, focus=current)


def fire_row(x, y, w, h, bearing=None, current=False):
    """The stage's line of fire: which way it is shot. Without it the station can't say where the wind is from."""
    val = f"{bearing}°" if bearing is not None else tag("Line of fire?", BODY)
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;gap:18px;box-sizing:border-box">'
             f'<div style="flex:1;min-width:0">{stacked([("Line of fire", BODY, "#fff"), ("the way the stage is shot", CAP, CAPTION)], pad=0)}'
             f'</div><div style="font-size:{VALUE}px;line-height:40px;text-align:right">{val}</div></div>')
    return card(x, y, w, h, inner, focus=current)


def keypad(x, y, w, kh=104):
    kw = (w - 2 * GAP) // 3
    keys = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "Clear", "0", "Next"]
    out = []
    for i, k in enumerate(keys):
        kx, ky = x + (i % 3) * (kw + GAP), y + (i // 3) * (kh + GAP)
        if k == "Next":
            out.append(action(kx, ky, kw, kh, "Next", size=30))
        else:
            out.append(card(kx, ky, kw, kh, centred(k, 40 if k.isdigit() else BODY)))
    return "".join(out)


KYL_BRIEF = ("At the start signal, get into position and shoot the racks from left to right, the biggest plate "
             "first, one round each.")
RANGE_KEYS = [("Enter", "keep it, next"), ("⌫", "a digit"), ("↑ ↓", "targets"), ("Esc", "back")]


def _ranges_left(ring=1, typing="135", bearing=None, ranges=None, lw=560):
    top, step, h = ROWS3
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Ranges • Stage 9", "found at the stage", w=440)
    kyl = [(t, l, ranges[i]) for i, (t, l, _) in enumerate(KYL)] if ranges else KYL
    rows = "".join(range_row(X0, top + i * step, lw, h, *kyl[i], current=i == ring,
                             typing=typing if i == ring else None) for i in range(4))
    rows += fire_row(X0, top + 4 * step, lw, h, bearing, current=ring == 4)
    return lw, head_ + rows


def _typed(kx, kw, words, value, button):
    """What is being typed, big, and beside it the button that opens or closes the screen's keypad."""
    shown = box(kx, EDGE, kw - 196, 96, stacked([(words, CAP, CAPTION),
                                                 (f'{value}<span style="color:{ORANGE}">|</span>', 40, "#fff")],
                                                pad=20), INFO_RING)
    return shown + card(kx + kw - 180, EDGE, 180, 96, centred(button, BODY))


def ranges_screen():
    """The keyboard on: the range is typed on it, so the right side gives the stage's course of fire."""
    lw, left = _ranges_left()
    kx, kw = X0 + lw + GAP, CW - lw - GAP
    brief = box(kx, 128, kw, 368,
                para(20, 16, kw - 40, 336, f'<span style="color:{CAPTION}">Course of fire</span><br>{KYL_BRIEF}',
                     CAP), INFO_RING)
    nxt = action(kx, 512, kw, 128, "Next", "T2 at 135 m, then T3", size=30, sub_colour=ON)
    return screen(rail("match") + left + _typed(kx, kw, "T2", "135 m", "Keypad") + brief + nxt +
                  key_strip(X0, 656, CW, RANGE_KEYS))


def ranges_screen_keypad():
    """The keyboard not answering: the screen's keypad opens by itself, and the line along the bottom says why."""
    lw, left = _ranges_left()
    kx, kw = X0 + lw + GAP, CW - lw - GAP
    pad = keypad(kx, 128, kw, kh=112)
    warn = box(X0, 656, CW, 48, f'<div style="height:100%;display:flex;align-items:center">'
                                f'{tag("Keyboard not answering: the keypad is on until it answers")}</div>')
    return screen(rail("match") + left + box(kx, EDGE, kw, 96, stacked(
        [("T2", CAP, CAPTION), (f'135<span style="color:{ORANGE}">|</span> m', 40, "#fff")], pad=20),
        INFO_RING) + pad + warn)


CLOCK_W = 2 * 224 + 96                  # the clock: 96 px keys on a radius of 224, 20 px apart


def wind_clock(cx, cy, middle, rad=224, key=96, picked=3):
    """Twelve keys round the line of fire, 12 o'clock down the range: where the wind is from, as the shooter sees the
    flags. In the middle, what the tap gives."""
    out = (f'<div style="position:absolute;left:{cx - 150}px;top:{cy - 70}px;width:300px;text-align:center">'
           f'{middle}</div>')
    for h in range(1, 13):
        ang = math.radians(h * 30)
        x, y = cx + rad * math.sin(ang) - key / 2, cy - rad * math.cos(ang) - key / 2
        sel = h == picked
        out += card(round(x), round(y), key, key, centred(str(h), VALUE), CURRENT if sel else GREY,
                    focus=sel, style="border-radius:50%")
    return out


def clock_middle(top, big, under):
    return (f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{top}</div>'
            f'<div style="font-size:{VALUE}px;line-height:46px">{big}</div>'
            f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{under}</div>')


def fire_screen():
    """The line of fire, at the stage walk: a bearing typed (from the Kestrel's compass), or the wind's clock tapped."""
    lw = CW - CLOCK_W - GAP
    _, left = _ranges_left(ring=4, typing=None, bearing=200, ranges=[110, 135, 160, 185], lw=lw)
    kx = X0 + lw + GAP
    keys = [("1 … 9", "a bearing"), ("← →", "the clock"), ("Enter", "keep it"), ("Esc", "back")]
    return screen(rail("match") + left +
                  wind_clock(kx + CLOCK_W // 2, 360, clock_middle("down the range ↑", "from 3 o'clock",
                                                                  "line of fire 200°")) +
                  key_strip(X0, 656, CW, keys))


def wind_row(x, y, w, h, caption, value, current=False, typing=False):
    shown = f'{value}<span style="color:{ORANGE}">|</span>' if typing else value
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;box-sizing:border-box;'
             f'justify-content:space-between"><div style="font-size:{BODY}px">{caption}</div>'
             f'<div style="font-size:{VALUE}px;line-height:40px">{shown}</div></div>')
    return card(x, y, w, h, inner, focus=current)


def hand_wind_screen():
    """The wind by hand, for a stage: a speed, a gust and the clock. No bearing and no line of fire: the clock is
    already the shooter's way."""
    lw = CW - CLOCK_W - GAP
    top, step, h = ROWS3
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Wind • Stage 9", "by hand, at the stage",
                                       w=lw - 96 - GAP)
    rows = (wind_row(X0, top, lw, h, "Speed", "2.0 m/s") +
            wind_row(X0, top + step, lw, h, "Gust", "3.5", current=True, typing=True) +
            wind_row(X0, top + 2 * step, lw, h, "From", "3 o'clock"))
    kx = X0 + lw + GAP
    keys = [("1 … 9", "a speed"), ("← →", "the clock"), ("Enter", "keep it, next"), ("Esc", "back")]
    return screen(rail("match") + head_ + rows +
                  wind_clock(kx + CLOCK_W // 2, 360, clock_middle("down the range ↑", "from 3 o'clock", "the wind")) +
                  key_strip(X0, 656, CW, keys))


B3_TITLE = "35.3 Ranges and the line of fire, at the stage"
def B3():
    """Board 35.3, drawn in the theme set when it is called."""
    return (title(B3_TITLE, "Where the matchbook gives no range, the targets are ranged at the stage walk, one after "
                            "another, the dope following. Then the stage's line of fire, so its wind can be given the "
                            "shooter's way.") +
      row(col(1280, head("ON THE KEYBOARD"), ranges_screen()), top=28) +
      row(col(1280, head("THE KEYBOARD NOT ANSWERING: THE SCREEN'S KEYPAD"), ranges_screen_keypad()), top=32) +
      row(col(1280, head("THE LINE OF FIRE"), fire_screen()), top=32) +
      row(col(1280, head("THE WIND BY HAND: NO LINE OF FIRE NEEDED"), hand_wind_screen()), top=32) +
      row(col(400, head("THE TARGETS"),
              note("As the matchbook names them, with its words beside. A target with no range has the tag "
                   "<b>Range?</b> and no dope. The one being typed has the ring; the arrows, or a tap, move it."),
              note("<b>Next</b> says what it keeps and where it goes: <b>T2 at 135 m, then T3</b>. After the last "
                   "target it goes to the line of fire, then back to the stage, its dope ready.")),
          col(400, head("THE LINE OF FIRE"),
              note("Which way the stage is shot. The station has no compass, and the Kestrel gives the wind as a "
                   "bearing: without the line of fire, 290° could be a wind from the left, the right or ahead. Until "
                   "it is given, the stage's wind reads <b>Line of fire?</b>, as a range reads <b>Range?</b>."),
              note("Typed as a bearing from the Kestrel's compass, or one tap on the clock: where the wind is from, "
                   "looking down the range. The tap is taken against the wind in use (the last 2 minutes), not "
                   "the reading of that second, and gives the line of fire; the wind then follows as it shifts."),
              note("With the wind given by hand there is no bearing: the stage takes a speed, a gust and the "
                   "clock, the shooter's own words, and needs no line of fire. A shooter who calls their own wind "
                   "gives 0 m/s: the rifle then carries the drops, its wind 0 by the shooter's choice.")),
          col(400, head("THE SCREEN'S KEYPAD"),
              note("Opens by itself when the keyboard does not answer, or holds a key down as water across its keys "
                   "would, and says so with a tag. <b>Keypad</b> opens it at any time, for a key that has died or a "
                   "glove too thick for the keyboard's 9 mm keys."),
              note("Its keys, and the clock's, are as big as the field needs with gloves on."),
              head2("KEPT APART FROM THE MATCHBOOK"),
              note("Ranges and lines of fire found here are kept beside the match file, not written into it.")),
          gap=40))


# ---- 35.4 weather and wind -------------------------------------------------------------------------------------------

def value_row(x, y, w, h, caption, value, source=None):
    """A value of the weather. Its source is said once for the page; a value is marked only where it differs."""
    mark = f'<div style="margin-top:4px">{tag(source)}</div>' if source else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;padding:0 20px;'
             f'box-sizing:border-box"><div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{caption}</div>'
             f'<div style="text-align:right"><div style="font-size:32px;line-height:38px">{value}</div>{mark}</div>'
             f'</div>')
    return card(x, y, w, h, inner)


def choice(x, y, w, h, label, picked=False, size=BODY):
    """A choice: the picked one has the pale fill of where you are, and a tick. Solid orange is only the main action."""
    tick = f'<div style="flex:none">{CHECK}</div>' if picked else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;justify-content:center;gap:12px;'
             f'font-size:{size}px;white-space:nowrap">{tick}{label}</div>')
    return card(x, y, w, h, inner, CURRENT if picked else GREY)


def _wind_record():
    """Ten minutes of the Kestrel's wind, one reading every 10 s: speed m/s and the bearing it comes from."""
    out = []
    for i in range(61):
        s = 2.2 + 0.5 * math.sin(i / 5.0) + 0.3 * math.sin(i / 1.7 + 1) + (1.2 if i in (14, 33, 52) else 0)
        d = 290 + 12 * math.sin(i / 8.0) + 5 * math.sin(i / 2.3)
        out.append((s, d))
    return out


RECORD = _wind_record()


def wind_chart(w, h):
    """Speed over the last ten minutes, the record the stage's wind is taken from shaded; under it where it came from."""
    pl, pr, pt = 76, 16, 16
    room = h - pt - 16 - 36                   # the two graphs share what the title and the time labels leave
    sh, dh = round(room * 0.58), room - round(room * 0.58)
    gw = w - pl - pr
    smax = 6.0
    out = [f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block">',
]
    x2 = pl + gw * (48 / 60)
    out.append(f'<rect x="{x2:.1f}" y="{pt}" width="{pl + gw - x2:.1f}" height="{sh + 16 + dh}" fill="#ff9800" '
               f'fill-opacity="0.14"></rect>'
               f'<text x="{pl + gw - 6:.1f}" y="{pt + 26}" fill="{CAPTION}" font-size="24" text-anchor="end">in use</text>')
    for v in (0, 3, 6):
        y = pt + sh - v / smax * sh
        out.append(f'<line x1="{pl}" y1="{y:.1f}" x2="{pl + gw}" y2="{y:.1f}" stroke="#303033" stroke-width="1">'
                   f'</line><text x="{pl - 10}" y="{y + 6:.1f}" fill="{CAPTION}" font-size="24" '
                   f'text-anchor="end">{v}</text>')
    pts = " ".join(f"{pl + gw * i / 60:.1f},{pt + sh - s / smax * sh:.1f}" for i, (s, _) in enumerate(RECORD))
    out.append(f'<polyline points="{pts}" fill="none" stroke="#fff" stroke-width="3" stroke-linejoin="round">'
               f'</polyline>')
    dt = pt + sh + 16
    for v in (270, 310):
        y = dt + dh - (v - 260) / 60 * dh
        out.append(f'<text x="{pl - 10}" y="{y + 6:.1f}" fill="{CAPTION}" font-size="24" text-anchor="end">{v}°'
                   f'</text>')
    dpts = " ".join(f"{pl + gw * i / 60:.1f},{dt + dh - (d - 260) / 60 * dh:.1f}" for i, (_, d) in enumerate(RECORD))
    out.append(f'<polyline points="{dpts}" fill="none" stroke="{ORANGE}" stroke-width="3" stroke-linejoin="round">'
               f'</polyline>')
    out.append(f'<text x="{pl}" y="{h - 8}" fill="{CAPTION}" font-size="24">10 min ago</text>'
               f'<text x="{pl + gw}" y="{h - 8}" fill="{CAPTION}" font-size="24" text-anchor="end">now</text></svg>')
    return "".join(out)


def weather_screen():
    head_ = page_title(X0, EDGE, "Weather", "From the Kestrel 5700 • 2 s ago", w=500)
    cw = 236
    src = (choice(X0 + CW - 2 * cw - GAP, EDGE, cw, 96, "Kestrel", True) +
           choice(X0 + CW - cw, EDGE, cw, 96, "By hand"))
    vw = (CW - 2 * GAP) // 3
    vals = [("Temperature", "9.0 °C"), ("Pressure", "1004.6 hPa"), ("Humidity", "78 %"),
            ("Latitude", "45.0° S", "by hand")]
    grid = "".join(value_row(X0 + (i % 3) * (vw + GAP), 128 + (i // 3) * (96 + GAP), vw, 96, *v)
                   for i, v in enumerate(vals))
    grid += box(X0 + vw + GAP, 240, 2 * vw + GAP, 96, stacked([("Density altitude", CAP, CAPTION),
                                                                 ("-120 m", 32, "#fff")]), INFO_RING)
    chart_w = CW - 344 - GAP
    chart = (text(X0, 352, chart_w, "Wind m/s, and the bearing it is from: the last 10 minutes", CAP, CAPTION,
                  "left", 30) +
             box(X0, 388, chart_w, 252, wind_chart(chart_w, 252), INFO_RING))
    sx = X0 + chart_w + GAP
    in_use = box(sx, 352, 344, 176, stacked([("Wind in use", CAP, CAPTION),
                                             (f"{WIND[0]:.1f} / {WIND[1]:.1f} m/s", VALUE, "#fff"),
                                             (f"from {WIND[2]}°", BODY, "#fff"),
                                             ("the last 2 minutes", CAP, CAPTION)], pad=20, gap=4), INFO_RING)
    spans = "".join(choice(sx + i * (104 + 16), 544, 104, 96, f"{m} min", m == 2, CAP) for i, m in enumerate((2, 5, 10)))
    keys = [("← →", "2, 5 or 10 min"), ("Tab", "the next part"), ("M", "the match")]
    return screen(rail("weather") + head_ + src + grid + chart + in_use + spans + key_strip(X0, 656, CW, keys))


B4_TITLE = "35.4 Weather and wind"
def B4():
    """Board 35.4, drawn in the theme set when it is called."""
    return (title(B4_TITLE, "Where the weather comes from, its values, and the wind of the last ten minutes, from "
                            "which the wind in use is taken.") +
      row(weather_screen(), top=28) +
      row(col(400, head("THE SOURCE"),
              note("<b>Kestrel</b>: a Kestrel 5700 set up as a weather station; its readings arrive by themselves, "
                   "and the page says so once. <b>By hand</b>: tap a value to type it, as a Kestrel's Lock. A value "
                   "typed by hand while the Kestrel feeds the rest has the tag <b>by hand</b>."),
              note("<b>Density altitude</b> is worked out from the others: information, as the Kestrel shows it.")),
          col(400, head("THE WIND"),
              note("Its speed in m/s and the bearing it comes from, ten minutes of it. The shaded part is the wind "
                   "in use: the last <b>2</b>, <b>5</b> or <b>10 min</b>, its average and its gust (the strongest "
                   "reading in it)."),
              note("The whole day's record is kept on the card.")),
          col(400, head("ONE WIND IN USE"),
              note("Every stage not yet sent follows the wind in use: its dope moves as the wind does. A stage sent "
                   "keeps the wind it was sent with; when the wind in use would move its holds by 0.1 mil or more, it "
                   "says <b>Send again</b>."),
              note("Each stage gives the wind the shooter's way, from the clock on its line of fire (35.3).")),
          gap=40))


# ---- 35.5 rifles -----------------------------------------------------------------------------------------------------

RIFLES = [(RIFLE, RIFLE_LINE), ("6.5cm-140-24", "863 m/s • zero 97 m"), ("6br-108-hnd", "861 m/s • zero 97 m")]


def rifle_row(x, y, w, h, name, line, in_use=False, focus=False):
    tick = f'<div style="flex:none">{CHECK}</div>' if in_use else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 20px;box-sizing:border-box">'
             f'{tick}<div style="flex:1;min-width:0">{stacked([(name, BODY, "#fff"), (line, CAP, CAPTION)], pad=0)}</div>'
             f'</div>')
    return card(x, y, w, h, inner, focus=focus)


def info(x, y, w, pairs, step=48):
    out = "".join(f'<div style="display:flex;justify-content:space-between;align-items:baseline;height:{step}px">'
                  f'<span style="font-size:{CAP}px;color:{CAPTION}">{k}</span>'
                  f'<span style="font-size:{BODY}px">{v}</span></div>' for k, v in pairs)
    return box(x, y, w, step * len(pairs), out)


def rifles_screen():
    lw = 480
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = page_title(X0, EDGE, "Rifles", "3 kept", w=lw)
    rows = "".join(rifle_row(X0, 128 + i * 116, lw, 104, n, l, in_use=(i == 0), focus=(i == 0)) for i, (n, l) in enumerate(RIFLES))
    fetch = action(X0, 128 + 3 * 116, lw, 104, "Fetch gun data")
    page = (text(rx + 20, EDGE + 26, rw - 40, RIFLE, 32, "#fff", "left", 38) +
            box(rx + 20, 104, rw - 40, 48, f'<div style="display:flex;align-items:center;gap:12px;font-size:{BODY}px">'
                                           f'{CHECK}In use</div>') +
            info(rx + 20, 160, rw - 40, [("Velocity", "319 m/s"), ("Zero", "50 m"), ("Sight height", "50 mm"),
                                         ("Twist", "1:16 in, right"), ("Drag", "G1 0.138"),
                                         ("Bullet", "40 gr • 0.223 in"), ("From", "Kestrel 5700")], step=50))
    delete = card(rx, 544, 344, 96, centred("Delete this rifle", BODY, ON), DANGER)
    frame = box(rx, EDGE, rw, 512, "", INFO_RING)
    keys = [("↑ ↓", "rifles"), ("Enter", "use the ringed rifle"), ("Tab", "the buttons"), ("M", "the match")]
    return screen(rail("rifles") + head_ + rows + fetch + frame + page + delete + key_strip(X0, 656, CW, keys))


B5_TITLE = "35.5 Rifles"
def B5():
    """Board 35.5, drawn in the theme set when it is called."""
    return (title(B5_TITLE, "The rifles kept on the station, the one in use ticked, and a rifle's page beside the list. "
                      "Fetch gun data reads them from a Kestrel 5700 or receives them from the Kestrel LiNK app.") +
      row(rifles_screen(), top=28) +
      row(col(400, head("THE LIST"),
              note("Each rifle with its velocity and zero. The one in use has the tick, as on the unit. The ringed "
                   "one's page is beside the list: the arrows or a tap move the ring, <b>Enter</b> or <b>Use this "
                   "rifle</b> on its page puts it in use."),
              note("<b>Fetch gun data</b> ends the list and opens the ways to add one, as on the unit: the Kestrel "
                   "5700, picking up to six of its guns, or Kestrel LiNK, sent from the phone.")),
          col(400, head("A RIFLE'S PAGE"),
              note("Its numbers as the Kestrel sent them, and where it came from. <b>Delete this rifle</b> asks "
                   "first.")),
          col(400, head("THE STATION AND THE RIFLE"),
              note("The dope on the station is worked out with the rifle in use; the rifle's dope card takes it "
                   "as it is. The bullet in grains, as shooters and the Kestrel give it.")), gap=40))


# ---- 35.6 loading a match --------------------------------------------------------------------------------------------

def file_row(x, y, w, h, name, line, in_use=False, focus=False):
    tick = f'<div style="flex:none">{CHECK}</div>' if in_use else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 20px;box-sizing:border-box">'
             f'{tick}<div style="flex:1;min-width:0">{stacked([(name, BODY, "#fff"), (line, CAP, CAPTION)], pad=0)}</div>'
             f'</div>')
    return card(x, y, w, h, inner, focus=focus)


def check_line(ok, words, detail):
    mark = (f'<svg width="26" height="22" viewBox="0 0 26 22" aria-hidden="true"><path d="M3 11 L10 18 L23 4" '
            f'fill="none" stroke="#8bc34a" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"></path>'
            f'</svg>' if ok else
            f'<svg width="26" height="22" viewBox="0 0 26 22" aria-hidden="true"><circle cx="13" cy="11" r="8" '
            f'fill="none" stroke="{AMBER}" stroke-width="3"></circle><path d="M13 6 L13 12" stroke="{AMBER}" '
            f'stroke-width="3" stroke-linecap="round"></path><circle cx="13" cy="15.5" r="1.6" fill="{AMBER}"></circle>'
            f'</svg>')
    return (f'<div style="display:flex;gap:14px;align-items:flex-start;margin-bottom:18px"><div style="flex:none;'
            f'padding-top:4px">{mark}</div><div><div style="font-size:{BODY}px;line-height:34px">{words}</div>'
            f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{detail}</div></div></div>')


def load_screen():
    lw = 480
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Load a match", "on the card, or sent over Wi-Fi",
                                        w=lw - 96 - GAP)
    files = (file_row(X0, 128, lw, 104, "Rimfire PRS, round two", "10 stages", in_use=True, focus=True) +
             file_row(X0, 248, lw, 104, "Centre-fire match", "15 stages • no ranges yet") +
             file_row(X0, 368, lw, 104, "Club day", "4 stages"))
    waiting = box(X0, 488, lw, 152, stacked([("Waiting over Wi-Fi at", CAP, CAPTION),
                                             ("owmc-station-1234567.local", BODY, "#fff")], pad=20, gap=6), INFO_RING)
    summary = box(rx, EDGE, rw, 512,
                  f'<div style="padding:22px 24px">'
                  f'<div style="font-size:32px;line-height:38px">Rimfire PRS, round two</div>'
                  f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION};margin-bottom:22px">'
                  f'10 stages • 106 rounds • 37 targets</div>'
                  + check_line(False, "Ranges for 33 of 37 targets", "stage 9 gives none: find them at the stage")
                  + check_line(True, "Every course of fire spelled out", "but stage 8: its last position is the "
                                                                         "shooter's choice")
                  + check_line(False, "Plate sizes for 14 of 37 targets", "the others have no size in mil")
                  + check_line(True, "Times and round counts", "120 s each, 106 rounds in all")
                  + '</div>', INFO_RING)
    use = action(rx, 544, rw, 96, "Use this match", size=30)
    keys = [("↑ ↓", "matches"), ("Enter", "use the ringed match"), ("Esc", "back")]
    return screen(rail("match") + head_ + files + waiting + summary + use + key_strip(X0, 656, CW, keys))


B6_TITLE = "35.6 Loading a match"
def B6():
    """Board 35.6, drawn in the theme set when it is called."""
    return (title(B6_TITLE, "Where a match comes from: a match file, the matchbook as a person or an agent copied it, put on "
                      "the station's card or sent to it over Wi-Fi. Before it is used, the station says what it holds "
                      "and what it lacks.") +
      row(load_screen(), top=28) +
      row(col(400, head("THE MATCHES ON THE CARD"),
              note("Every match file on the station's card, the newest first; the one in use has the tick. Tap one to "
                   "see what it holds."),
              note("Over Wi-Fi, the station waits at its own name on the network. A match sent there is saved on the "
                   "card and listed at the top.")),
          col(400, head("WHAT IT HOLDS, WHAT IT LACKS"),
              note("Read before it is used: whether every range, every course of fire and every plate size is there. "
                   "What is missing is said plainly, and what it costs: a target with no range has no dope; a plate "
                   "with no size has no width in mil.")),
          col(400, head("USE THIS MATCH"),
              note("Makes it the match on the first page. The ranges and winds already found for it are kept, also "
                   "after a corrected file replaces it.")), gap=40))


# ---- 35.7 changing a stage at the match ------------------------------------------------------------------------------

CHANGE_NOTE = "T5 damaged: pulled, its two rounds on T4."
REASONS = ["Target damaged", "Shortened for time", "Match director's call", "Other: type it"]


def change_target(x, y, w, h, tid, r, size_mm, pulled=False):
    """A target while the stage is changed: what it is, and Pull (Put back once pulled), glove-sized."""
    if pulled:
        words = stacked([(f"<s>{tid}</s>", VALUE, CAPTION), ("pulled", CAP, CAPTION)], pad=12)
    else:
        words = stacked([(tid, VALUE, "#fff"), (f"{r} m", CAP, CAPTION)], pad=12)
    return (box(x, y, w, h, "", INFO_RING) + box(x, y, w - 96, h, words) +
            card(x + w - 96, y, 96, h, centred("Put back" if pulled else "Pull", CAP)))


def change_chip(x, y, w, h, pos, tid, rounds, was=None, picked=False):
    cap = (tag(f"was {was}"), CAP, "#fff") if was else (pos, CAP, CAPTION)
    return card(x, y, w, h, stacked([cap, (f"{tid} ×{rounds}", BODY, "#fff")], pad=16), focus=picked)


def change_screen():
    """The stage being changed: the targets, each with Pull; the shot order, one shot picked; its target and rounds,
    and Add a shot; and why, picked from four."""
    head_ = page_title(X0, EDGE, "Changing stage 4", "10 rounds as printed", w=CW - 240 - 2 * 200 - 4 * GAP)
    printed = card(X0 + CW - 240 - 2 * GAP - 400, EDGE, 200, 96, centred("As printed", BODY))
    cancel = card(X0 + CW - 240 - GAP - 200, EDGE, 200, 96, centred("Cancel", BODY))
    done = action(X0 + CW - 240, EDGE, 240, 96, "Done", size=30)
    tw = (CW - 4 * GAP) // 5
    targets = "".join(change_target(X0 + i * (tw + GAP), 128, tw, 96, t[0], t[1], t[2], pulled=t[0] == "T5")
                      for i, t in enumerate(PORT))
    chips = [("Position 1", "T1", 2, None), ("Position 2", "T2", 2, None), ("Position 3", "T3", 2, None),
             ("Position 4", "T4", 2, None), ("Position 5", "T4", 2, "T5")]
    seq = (text(X0, 236, 600, "Shot order", CAP, CAPTION, "left", 30) +
           "".join(change_chip(X0 + i * (tw + GAP), 268, tw, 96, *c, picked=i == 4) for i, c in enumerate(chips)))
    by = 408
    bar = text(X0, by - 32, 600, "Position 5", CAP, CAPTION, "left", 30)
    bar += "".join(choice(X0 + i * 112, by, 96, 96, t, picked=t == "T4", size=BODY) for i, t in
                   enumerate(["T1", "T2", "T3", "T4"]))
    sx = X0 + 4 * 112 + 32
    bar += (card(sx, by, 96, 96, centred("−", 40)) + box(sx + 96, by, 88, 96, centred("2", 40)) +
            card(sx + 184, by, 96, 96, centred("+", 40)))
    bar += card(X0 + CW - 280, by, 280, 96, centred("Add a shot", BODY, sub="after this one", sub_colour=CAPTION))
    rw = (CW - 3 * GAP) // 4
    why = text(X0, 516, 600, "Why", CAP, CAPTION, "left", 30)
    why += "".join(choice(X0 + i * (rw + GAP), 548, rw, 96, r, picked=i == 0, size=CAP) for i, r in enumerate(REASONS))
    keys = [("← →", "shots"), ("1 … 4", "its target"), ("+ -", "rounds"), ("Enter", "done"), ("Esc", "cancel")]
    return screen(rail("match") + head_ + printed + cancel + done + targets + seq + bar + why +
                  key_strip(X0, 656, CW, keys))


def pulled_row(x, y, h, tid, r, size_mm):
    """A target pulled at the match: kept in the table, struck through, with no row on the rifle."""
    cells = [stacked([("–", VALUE, CAPTION)], pad=16),
             stacked([(f"<s>{tid}</s>", VALUE, CAPTION)], pad=16),
             stacked([(f"<s>{r} m</s>", 32, CAPTION)], pad=16),
             stacked([(tag("Pulled at the match"), CAP, "#fff")], pad=16)]
    widths = [w for _, w in COLS[:3]] + [sum(w for _, w in COLS[3:])]
    out, cx = [], x
    for w, c in zip(widths, cells):
        out.append(box(cx, y, w, h, c))
        cx += w
    return box(x, y, TABLE_W, h, "", INFO_RING) + "".join(out)


def changed_stage_screen():
    """The stage after the change: the pulled target struck through, the matchbook's words as printed with the
    change under them, and Send again."""
    live = [t for t in PORT if t[0] != "T5"]
    letters, used = rifle_rows(live)
    rows = table_head(X0, 192)
    for i, t in enumerate(PORT):
        y = ROW0 + i * ROW_STEP
        rows += pulled_row(X0, y, ROW_H, *t) if t[0] == "T5" else table_row(X0, y, ROW_H, letters[i], *t)
    bx = X0 + TABLE_W + GAP
    extra = (f'<span style="display:block;height:10px"></span>{tag("Changed 10:40")}<br>'
             f'<span style="color:#fff">{CHANGE_NOTE}</span>')
    head_ = stage_header("Stage 4 • Port holes", "10 rounds • 120 s", state="send")
    head_ = head_.replace("then Pull on the rifle", "the change, then Pull").replace("Send to the rifle", "Send again")
    return screen(rail("match") + head_ + wind_line(136, used) + rows +
                  matchbook_column(bx, 192, X0 + CW - bx, 640 - 192, "At the start signal, go to the first "
                                   "position and shoot the largest plate twice...", extra) +
                  key_strip(X0, 656, CW, STAGE_KEYS))


B7_TITLE = "35.7 Changing a stage at the match"
def B7():
    """Board 35.7, drawn in the theme set when it is called."""
    return (title(B7_TITLE, "When the match director changes a stage on the day, a target pulled, its shots moved or "
                            "more added, the stage is changed on the station as they say. The matchbook stays as "
                            "printed; the change is kept beside it, with why.") +
      row(col(1280, head("CHANGING IT")), top=28) +
      row(change_screen(), top=8) +
      row(col(1280, head("AFTER THE CHANGE")), top=28) +
      row(changed_stage_screen(), top=8) +
      row(col(400, head("PULL A TARGET"),
              note("<b>Pull</b> takes a target out of the stage: struck through on the stage's page, left off what "
                   "goes to the rifle. Its shots stay where they were, tagged, until they are given another target "
                   "or taken away: the station never guesses where the match director moved them."),
              note("<b>Put back</b> undoes it.")),
          col(400, head("MOVE OR ADD SHOTS"),
              note("Tap a shot to pick it, then its target and its rounds under it. <b>Add a shot</b> puts one after "
                   "it; rounds down to none takes it away."),
              note("<b>Why</b> is picked, not typed: four reasons cover the day, and <b>Other</b> opens a line to "
                   "type. While that line has the ring, letters type into it."),
              note("With the keyboard: the arrows move between shots, a target's number picks it, + and − the "
                   "rounds, Enter is <b>Done</b>, Esc is <b>Cancel</b>.")),
          col(400, head("THE MATCHBOOK STAYS"),
              note("The match file is never changed. The stage's page draws the change over it: the course of fire as "
                   "printed, then the change and why. Every changed shot says what it was."),
              note("<b>As printed</b> drops the change, after asking. <b>Cancel</b> leaves the stage as it was. A "
                   "jump away (M, W, R, S) keeps an unfinished change to come back to."),
              head2("SEND IT AGAIN"),
              note("A changed stage that is on the rifle says <b>Send again</b> in its corner and on the match's "
                   "first page until it is sent.")), gap=40))


# ---- 35.8 the keys ---------------------------------------------------------------------------------------------------

# The keyboard's 5 rows of 14 as its firmware maps them (M5Tab5-Keyboard-Internal-FW, user_keyboard_handle.c); a key
# with two signs gives the second with Sym held.
KEY_ROWS = [["Esc", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "+", "Del"],
            ["` ~", "! ?", "@", "#", "$", "%", "^", "&", "* /", "( <", ") >", "[ {", "] }", "\\ |"],
            ["Tab", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "; :", "' \"", "⌫"],
            ["Sym", "Aa", "a", "s", "d", "f", "g", "h", "j", "k", "l", "↑", "_ =", "Enter"],
            ["Ctrl", "Alt", "z", "x", "c", "v", "b", "n", "m", ". ,", "←", "↓", "→", "Space"]]
FIELD_KEYS = {"Esc", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "+", "⌫", "↑", "↓", "←", "→", "Enter",
              ". ,", "Tab"}
JUMP_KEYS = {"m": "Match", "w": "Weather", "r": "Rifles", "s": "Settings"}


def keyboard_drawing(kw=82, kh=76, g=6):
    """The keyboard at about 1.6 times its real size: orange the keys the field uses (one key each, a gloved thumb's),
    outlined the letters that jump, grey the rest, used only for words."""
    out = []
    for r, keys in enumerate(KEY_ROWS):
        for c, k in enumerate(keys):
            x, y = c * (kw + g), r * (kh + g)
            if k in FIELD_KEYS:
                style = f"background:{MAIN};color:{ON}"
                sub = ""
            elif k in JUMP_KEYS:
                style = f"background:#2a2a2d;color:#fff;box-shadow:inset 0 0 0 2px {MAIN}"
                sub = JUMP_KEYS[k]
            else:
                style = "background:#2a2a2d;color:#9a9a9e"
                sub = ""
            size = 22 if len(k) <= 3 else 17
            label = (f'<div style="font-size:{size}px;line-height:{size + 4}px">{k}</div>' +
                     (f'<div style="font-size:12px;line-height:14px;color:{CAPTION}">{sub}</div>' if sub else ""))
            out.append(f'<div style="position:absolute;left:{x}px;top:{y}px;width:{kw}px;height:{kh}px;'
                       f'border-radius:10px;{style};display:flex;flex-direction:column;align-items:center;'
                       f'justify-content:center;font-family:Inter,sans-serif">{label}</div>')
    w, h = 14 * kw + 13 * g, 5 * kh + 4 * g
    return (f'<div style="width:{w}px;padding:18px;background:#141416;border-radius:18px;'
            f'box-shadow:inset 0 0 0 2px #3a3a3e"><div style="position:relative;width:{w}px;height:{h}px">'
            f'{"".join(out)}</div></div>')


KEY_TABLE = [
    ("", "The match", "A stage", "Ranges", "Changing a stage"),
    ("Arrows", "move between stages", "move between targets", "targets, then the line of fire; ← → the clock",
     "move between targets and shots"),
    ("Enter", "open the ringed stage", "what is ringed: what the stage lacks, else Send",
     "keep the range or the line, next",
     "Done"),
    ("Esc", "-", "back to the match", "back; ranges kept", "Cancel"),
    ("Digits", "a stage's number, then Enter", "-", "type the range", "pick a target by its number"),
    ("+  -", "-", "-", "-", "the rounds of the picked shot"),
    ("⌫", "-", "-", "take off a digit", "-"),
    ("Tab", "the next part of the screen", "the next part of the screen", "the next part of the screen",
     "the next part of the screen"),
]


def key_table():
    rows = []
    for i, cells in enumerate(KEY_TABLE):
        tds = "".join(
            f'<td style="padding:8px 12px;border-bottom:1px solid #2e2e32;'
            f'{"color:#a8a8ad;font-size:13px;font-weight:600;letter-spacing:.04em;text-transform:uppercase" if i == 0 else "font-size:15px;color:" + ("#f0f0f0" if j else MAIN) + (";font-weight:600" if j == 0 else "")}">'
            f'{c}</td>' for j, c in enumerate(cells))
        rows.append(f"<tr>{tds}</tr>")
    return (f'<table style="border-collapse:collapse;width:1280px;font-family:Inter,sans-serif;'
            f'line-height:20px">{"".join(rows)}</table>')


B8_TITLE = "35.8 The keys"
def B8():
    """Board 35.8, drawn in the theme set when it is called."""
    return (title(B8_TITLE, "The keyboard stays on the station. What each key does, and which ones the field needs: "
                            "one key each, along the edges, where a gloved thumb finds them by feel.") +
      row(col(1290, keyboard_drawing()), top=28) +
      row(col(400, head("ORANGE: THE FIELD'S KEYS"),
              note("The digits with <b>-</b>, <b>+</b> and the point, <b>Enter</b>, <b>⌫</b>, <b>Esc</b>, <b>Tab</b> "
                   "and the arrows. Each one key, no <b>Sym</b> held: a range, a pressure or a wind is typed as it "
                   "reads. A stage is ranged, changed and sent with these alone.")),
          col(400, head("OUTLINED: LETTERS THAT JUMP"),
              note("<b>M</b>, <b>W</b>, <b>R</b> and <b>S</b> go to Match, Weather, Rifles and Settings, as the rail "
                   "does. A letter never sends, pulls or deletes: a gloved thumb can hit its neighbour, and a jump "
                   "loses nothing.")),
          col(400, head("GREY: WORDS"),
              note("The other letters and signs only type: a note, a rifle's name. <b>Sym</b> gives a key's second "
                   "sign, <b>Aa</b> a capital."),
              note("The keys have no light: at night the line along the screen's bottom names them.")), gap=40) +
      row(col(1280, head("ON EACH SCREEN"), key_table()), top=36) +
      row(col(400, head("WHEN THE KEYBOARD FAILS"),
              note("Not answering, taken off, or a key held for 10 s as water across its keys would do: the station "
                   "stops reading it, says so, and opens the screen's keypad (35.3). It reads it again once every "
                   "key is let go.")),
          col(400, head("THE ORANGE RING"),
              note("Where the keys go, always shown, outside the edge so it shows on an orange button too. "
                   "<b>Enter</b> does what is ringed; each screen opens with its next step ringed. The arrows move "
                   "it, and so does a touch.")),
          col(400, head("READ AS PRESSES AND RELEASES"),
              note("The station reads each key's press and release, so a held arrow or <b>+</b> repeats and a key "
                   "that does not let go is noticed.")), gap=40))


# ---- 35.9 extremes, bad input and exceptions ------------------------------------------------------------------------

def _half(title_text, scr):
    return (f'<div style="width:620px;height:374px;overflow:hidden"><div style="font:600 14px Inter,sans-serif;'
            f'color:#d0d0d4;height:24px">{title_text}</div><div style="transform:scale(0.48);transform-origin:0 0;'
            f'width:1280px;height:720px">{scr}</div></div>')


B9_TITLE = "35.9 Extremes, bad input and exceptions"
def B9():
    """Board 35.9: the screens the rules make from match files written to break them (boards/extremes/)."""
    import match_render as mr
    ext = pathlib.Path(__file__).parent / "extremes"
    forty, c40, _ = mr.load(ext / "forty_stages.json")
    huge, _, _ = mr.load(ext / "huge_stage.json")
    bad, cbad, _ = mr.load(ext / "badly_written.json")
    _, _, refused = mr.load(ext / "not_json.json")
    cant = next(st for st in bad["stages"] if st.get("_cant") and st["number"] is not None)
    cells = [("Forty stages: page 2 of 3, Earlier and Later as cards", mr.match_screen(forty, c40, 1)),
             ("A stage of 20 targets and 30 shots", mr.stage_screen(huge["stages"][0])),
             ("A file written badly: the match, its checks in one row", mr.match_screen(bad, cbad, 0)),
             ("Its checks, on Load a match", mr.checks_screen(bad, cbad, None, "badly_written.json")),
             ("One stage it can't plan; the rest still works", mr.stage_screen(cant)),
             ("A file cut short: refused, nothing changed", mr.checks_screen(None, [], refused, "not_json.json"))]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:16px 40px;width:1280px">'
            f'{"".join(_half(t, scr) for t, scr in cells)}</div>')
    return (title(B9_TITLE, "No limit is taken from the matchbooks. The screens follow a few rules, drawn here from "
                            "match files made to break them: more than a page holds, more than a card carries, "
                            "words too long, a file written badly, a file that is not one.") +
      row(col(1280, grid), top=28) +
      row(col(400, head("NOTHING DISAPPEARS"),
              note("Past what fits, a list ends in a row or card that says how many more and leads to them: "
                   "<b>16 more targets</b>, <b>3 more shots</b>. Up to twenty stages on one page; past that, pages, the last card "
                   "leading on and the first leading back; the arrows run across them."),
              note("Targets with the same holds share a row on the rifle's card. A stage that still needs more rows "
                   "than the card takes says so with a tag before the stage; it is never sent in parts, which would "
                   "need both hands on both devices under the clock.")),
          col(400, head("READ WHAT CAN BE READ"),
              note("A file is refused only when it is not a match file at all, with where and why, and nothing on "
                   "the station changes. Otherwise every problem is kept where it is, marked on its stage, and "
                   "counted in one row on the first page: <b>8 things to check</b>.")),
          col(400, head("NO HOLD IT CAN'T STAND BEHIND"),
              note("Past the rifle's reach a target reads <b>Beyond TAC22-16</b>, the rifle by name; a range nobody can shoot, "
                   "<b>Range to check</b>. Nearer than the zero, the hold is signed: <b>-0.2</b> is a hold down."),
              note("A name too long for the title is cut with … and given whole at the top of the brief.")), gap=40))


# ---- 35.10 how to shoot: the shooter's plan on the dope -------------------------------------------------------------

PRONE = [("T1", 89, 100), ("T2", 114, 75), ("T3", 143, 100), ("T4", 170, 150), ("T5", 202, 150)]
PRONE_BRIEF = ("From the start, go prone at the mat and shoot the plates from near to far, two rounds each, ten rounds "
               "in all.")
WAYS = [("Dial each target", "each"), ("Dial once, then hold", "once"), ("Hold everything", "hold")]


def plan_steps(way, targets=PRONE):
    """Each step of the course of fire under a way of shooting it: (target, range, dial or None, hold). The turret
    stays where it was last dialled; a hold is the dope less the turret. Holding everything leaves the turret at
    zero."""
    turret, out = 0.0, []
    for i, (tid, r, _) in enumerate(targets):
        d = round(elev(r), 1)
        dial = way == "each" or (way == "once" and i == 0)
        if dial:
            turret = d
        out.append((tid, r, d if dial else None, round(d - turret, 1)))
    return out


def way_facts(way):
    steps = plan_steps(way)
    moves = sum(1 for s in steps if s[2] is not None)
    most = max(abs(s[3]) for s in steps)
    moves_w = "no moves" if not moves else f"{moves} move{'s' if moves > 1 else ''}"
    return moves_w + (f" • holds to {most:.1f}" if most else " • no holds")


def hold_words(h):
    return "dialled" if h == 0 else f"{abs(h):.1f} {'up' if h > 0 else 'down'}"


PLAN_COLS = [("Rifle", 80), ("Target", 108), ("Range", 132), ("Dope", 216), ("Turret", 176)]


def plan_screen(way="once", ring=None):
    """How to shoot a stage: the three ways most shooters use, then each step with its dial or its hold, worked out
    from the dope. The shooter chooses; the station only does the sums."""
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "How to shoot stage 3", "Prone • 10 rounds • 120 s",
                                       w=CW - 96 - 240 - 3 * GAP)
    done = action(X0 + CW - 240, EDGE, 240, 96, "Done", size=30)
    ww = (CW - 2 * GAP) // 3
    ways = ""
    for i, (label, key) in enumerate(WAYS):
        picked = key == way
        tick = f'<div style="flex:none">{CHECK}</div>' if picked else ""
        inner = (f'<div style="display:flex;align-items:center;gap:8px;height:100%;padding:0 14px;'
                 f'box-sizing:border-box">{tick}<div style="min-width:0"><div style="font-size:{BODY}px;'
                 f'line-height:34px;white-space:nowrap">{label}</div><div style="font-size:{CAP}px;line-height:30px;'
                 f'color:{CAPTION};white-space:nowrap">{way_facts(key)}</div></div></div>')
        ways += card(X0 + i * (ww + GAP), 128, ww, 96, inner, bg=CURRENT if picked else GREY,
                     focus=picked and ring is None)
    hold_w = CW - sum(w for _, w in PLAN_COLS)
    cols = PLAN_COLS + [("Hold", hold_w)]
    y0 = 240
    out, cx = [], X0
    for label, w in cols:
        out.append(text(cx + 16, y0, w - 16, label, CAP, CAPTION, "left", 30))
        cx += w
    rows_on_rifle = {}                  # what the rifle carries: the plan's holds, equal ones sharing a row
    for i, (tid, r, dial, hold) in enumerate(plan_steps(way)):
        y = y0 + 32 + i * 76
        e, w_, g = holds_text(r)
        letter = rows_on_rifle.setdefault((hold, w_), chr(ord("A") + len(rows_on_rifle)))
        turret = (f'<span style="background:{CURRENT};border-radius:10px;padding:2px 12px">Dial {dial:.1f}</span>'
                  if dial is not None else f'<span style="color:{CAPTION}">stays</span>')
        cells = [stacked([(letter, VALUE, "#fff")], pad=16),
                 stacked([(f"{tid} ×2", BODY, "#fff")], pad=16),
                 stacked([(f"{r} m", BODY, "#fff")], pad=16),
                 stacked([(f'{e} • {w_}<span style="font-size:{CAP}px;color:{CAPTION}"> /{g}</span>', BODY,
                           CAPTION)], pad=16),
                 stacked([(turret, BODY, "#fff")], pad=16),
                 stacked([(f"{hold_words(hold)} • {w_}", 40, "#fff" if hold else CAPTION)], pad=16)]
        row_ = "".join(box(sum([X0] + [w for _, w in cols[:k]]), y, w, 68, c) for k, ((_, w), c) in
                       enumerate(zip(cols, cells)))
        out.append(card(X0, y, CW, 68, "", focus=i == ring) + row_)
    keys = [("← →", "the ways"), ("↑ ↓", "the shots, in order"), ("Enter", "dial or hold the shot"), ("Esc", "back")]
    return screen(rail("match") + head_ + done + ways + "".join(out) + key_strip(X0, 656, CW, keys))


B10_TITLE = "35.10 How to shoot: the shooter's plan, on the dope"
def B10():
    """Board 35.10: the dope is the resolver's; how to shoot it is the shooter's, case by case."""
    return (title(B10_TITLE, "The dope says where each target is for this rifle in this weather. How to shoot it is "
                             "the shooter's call, stage by stage: dial to the first target and hold for the rest, "
                             "dial every one, or hold them all. The station keeps the plan and does the sums; it "
                             "does not choose.") +
      row(plan_screen(), top=28) +
      row(col(400, head("THE WAYS"),
              note("Three ways most shooters use, each with what it costs: how many times the turret moves, and the "
                   "largest hold. On this stage: dial each, five moves and no hold; dial once on T1, one move and "
                   "holds up to 3.2; hold everything, no move and holds up to 3.9."),
              note("A way only sets each step to dial or hold. Any step can then be switched: dial T1, hold T2 and "
                   "T3, dial again for T4.")),
          col(400, head("THE SUMS, NOT A CHOICE"),
              note("The turret stays where it was last dialled; a step held is the dope less the turret: "
                   "<b>0.6 up</b>, <b>0.2 down</b>, or <b>dialled</b>. The wind is held at each step, the dope's "
                   "own value. The hold is the biggest thing on the page: it is what the rifle shows."),
              note("When the wind or the weather changes, the dope changes and the plan's holds follow: the plan "
                   "keeps only what is dialled and where.")),
          col(400, head("WHERE IT GOES"),
              note("The rifle takes the plan's numbers, so it never disagrees with the station: each row's hold, "
                   "0.0 where the shot is dialled, and the wind. Equal holds share a row; <b>Rifle</b> is its "
                   "letter on the rifle's card. What to dial, and when, is in <b>Turret</b>: the rifle can't say."),
              note("The plan is kept on the station beside the match, with the ranges found at the stage. A stage "
                   "with no plan sends the dope."),
              note("No plan is needed. A stage's <b>How to shoot</b> says whether one is made; a stage with no "
                   "dope has none to make.")),
          gap=40))


# ---- the boards ------------------------------------------------------------------------------------------------------

BOARDS = [("35.1_station_match", "StationMatch", B1_TITLE, B1),
          ("35.2_station_stage", "StationStage", B2_TITLE, B2),
          ("35.3_station_ranges", "StationRanges", B3_TITLE, B3),
          ("35.4_station_weather", "StationWeather", B4_TITLE, B4),
          ("35.5_station_rifles", "StationRifles", B5_TITLE, B5),
          ("35.6_station_load", "StationLoad", B6_TITLE, B6),
          ("35.7_station_change", "StationChange", B7_TITLE, B7),
          ("35.8_station_keys", "StationKeys", B8_TITLE, B8),
          ("35.9_station_extremes", "StationExtremes", B9_TITLE, B9),
          ("35.10_station_plan", "StationPlan", B10_TITLE, B10)]


OVERFLOW_JS = """<script>
window.addEventListener('load', () => {
  const out = [];
  for (const scr of document.querySelectorAll('.scr')) {
    for (const el of scr.querySelectorAll('*')) {
      if (el.closest('[data-clip]')) continue;
      const cs = getComputedStyle(el);
      const words = (el.innerText || '').trim().slice(0, 40);
      if (!words) continue;
      const clips = cs.overflow === 'hidden' || cs.textOverflow === 'ellipsis';
      if (clips && (el.scrollWidth > el.clientWidth + 1 || el.scrollHeight > el.clientHeight + 2)) {
        out.push('clipped: ' + words); continue;
      }
      const own = [...el.childNodes].some(n => n.nodeType === 3 && n.textContent.trim());
      if (!own) continue;
      if (cs.display !== 'inline' && el.clientHeight > 0 &&
          (el.scrollWidth > el.clientWidth + 1 || el.scrollHeight > el.clientHeight + 2)) {
        out.push('spills: ' + words); continue;
      }
      let box = el.parentElement;
      while (box && box !== scr && getComputedStyle(box).position !== 'absolute') box = box.parentElement;
      if (!box) continue;
      const a = el.getBoundingClientRect(), b = box.getBoundingClientRect();
      if (a.right > b.right + 1 || a.left < b.left - 1 || a.bottom > b.bottom + 2) out.push('outside: ' + words);
    }
  }
  const pre = document.createElement('pre'); pre.id = 'overflow'; pre.textContent = JSON.stringify(out);
  document.body.appendChild(pre);
});
</script>"""


TALLEST = 12000                         # the measuring window: a board as tall fails, never cut quietly


def measured(chrome, html, png):
    """A board's height, drawn in a window taller than any board; a board that fills it is an error, not a cut."""
    build.shoot(chrome, html, png, TALLEST)
    height = build.measure(png)
    if height >= TALLEST - 8:
        raise SystemExit(f"{png.name} fills the {TALLEST} px window: it would be cut")
    return height


def overflows(chrome, html_path):
    """The words on a board's screens that run outside their box or are cut: drawn by Chrome, so measured, not
    guessed. A box meant to clip (a preview that leads to the whole) carries data-clip."""
    import subprocess
    probe = html_path.with_name(html_path.stem + ".probe.html")
    probe.write_text(html_path.read_text(encoding="utf-8").replace("</body>", OVERFLOW_JS + "</body>"), encoding="utf-8")
    dom = subprocess.run([chrome, "--headless=new", "--disable-gpu", "--virtual-time-budget=8000",
                          "--allow-file-access-from-files", f"--window-size=1360,{TALLEST}", "--dump-dom", probe.as_uri()],
                         capture_output=True, text=True, encoding="utf-8").stdout
    probe.unlink()
    m = re.search(r'<pre id="overflow">(.*?)</pre>', dom, re.S)
    import html as html_mod
    return json.loads(html_mod.unescape(m.group(1))) if m else ["(not measured)"]


def page(height, inner):
    """The manual's board frame (parts.page), its sides narrower so the Tab5's 1280 px fit at their real size."""
    return (f'<div style="width:1360px;height:{height};box-sizing:border-box;padding:44px 40px;background:#161618;'
            f'font-family:Inter,sans-serif;color:#f0f0f0">{inner}</div>')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--canvas", type=pathlib.Path, help="also write the canvas's .dc.html files here")
    ap.add_argument("--theme", choices=("light", "dark"), default="light")
    args = ap.parse_args()
    set_theme(args.theme)
    chrome = build.find_chrome()
    build.OUT.mkdir(exist_ok=True)
    sizes = {}
    for file, canvas_name, title_text, make in BOARDS:
        SMALL.clear()
        inner = make()
        html = build.OUT / f"{file}.html"
        png = build.OUT / f"{file}.png"
        html.write_text(build.page_html(title_text, page("auto", inner)), encoding="utf-8")
        height = measured(chrome, html, png)
        root = page(f"{height}px", inner)
        html.write_text(build.page_html(title_text, root), encoding="utf-8")
        build.shoot(chrome, html, png, height)
        if args.canvas:
            args.canvas.mkdir(parents=True, exist_ok=True)
            (args.canvas / f"{canvas_name}.dc.html").write_text(build.canvas_html(title_text, root, height),
                                                                encoding="utf-8")
        sizes[file] = height
        over = overflows(chrome, html)
        print(file, height, png, f"under {CAP} px: {len(SMALL)}" if SMALL else "",
              f"overflowing: {len(over)} {over[:6]}" if over else "")
    if args.canvas:
        (args.canvas / "sizes.json").write_text(json.dumps(sizes, indent=1))


if __name__ == "__main__":
    main()
