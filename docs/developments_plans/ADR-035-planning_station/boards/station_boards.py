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
         ("#303033", "#c4c4c0"), ("#757575", "#9a9a96"), ("#8bc34a", "#2e7d32"), ("background:#000", "background:#f4f4f1")]


def set_theme(name):
    global THEME
    THEME = name


def themed(html_):
    if THEME != "light":
        return html_
    for dark, light in LIGHT:
        html_ = html_.replace(dark, light)
    return re.sub(r"#fff(?![0-9a-fA-F])", "#161616", html_)


def screen(inner):
    return themed(f'<div class="scr" style="position:relative;padding:0;width:{W}px;height:{H}px;border-radius:6px;'
                  f'background:#000;color:#fff">{inner}</div>')


def card(x, y, w, h, inner="", bg=GREY, ring=False, style="", focus=False):
    r = "box-shadow:inset 0 0 0 3px #fff;" if ring else ""
    r = f"outline:4px solid {ORANGE};outline-offset:4px;" if focus else r
    return box(x, y, w, h, inner, f"background:{bg};border-radius:22px;box-sizing:border-box;{r}{style}")


def centred(label, size=28, colour="#fff", sub="", sub_colour="#fff", sub_size=20):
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


def para(x, y, w, h, words, size=20, colour=SOFT, style=""):
    return box(x, y, w, h, f'<div style="font-size:{size}px;line-height:{round(size * 1.35)}px;color:{colour}">'
                           f'{words}</div>', style)


def key_strip(x, y, w, items, colour=CAPTION):
    """The line along the screen's bottom edge, just above the keys: what each key does on this screen."""
    caps = "".join(f'<span style="display:inline-flex;align-items:center;gap:8px;margin-right:28px">'
                   f'<span style="border:2px solid {colour};border-radius:8px;padding:0 8px;font-size:18px;'
                   f'line-height:26px;color:#fff">{k}</span><span style="font-size:20px;color:{SOFT}">{w_}</span>'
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

    def line(icon, words, state):
        return (f'<div style="display:flex;align-items:center;gap:10px;height:36px">{_svg(26, icon)}'
                f'<div style="font-size:20px;line-height:24px">{words}'
                f'<span style="font-size:18px;color:{CAPTION}"> {state}</span></div></div>')
    links = (line(rail_icon("bluetooth"), "Rifle", "on") + line(rail_icon("bluetooth"), "Kestrel", "live") +
             line(rail_icon("battery"), "82%", ""))
    out.append(box(EDGE + 12, 590, RAIL_W - 12, 114, links))
    return "".join(out)


def back(x, y):
    return card(x, y, 96, 96, f'<div style="height:100%;display:flex;align-items:center;justify-content:center">'
                              f'{CHEVRON}</div>')


def page_title(x, y, words, sub="", w=720, size=32):
    s = f'<div style="font-size:20px;line-height:24px;color:{CAPTION}">{sub}</div>' if sub else ""
    return box(x, y, w, 96, f'<div style="height:100%;display:flex;flex-direction:column;justify-content:center">'
                            f'<div style="font-size:{size}px;line-height:{round(size * 1.18)}px;color:{ORANGE}">'
                            f'{words}</div>{s}</div>')


def head2(label):
    """A note's heading after another note: the manual's heading with room above it."""
    return f'<div style="margin-top:22px">{head(label)}</div>'


def worked_out_with(x, y, w):
    """What every hold is worked out with: information, not buttons."""
    cells = [("Rifle", RIFLE, RIFLE_LINE),
             ("Wind", f"{WIND[0]:.1f} / {WIND[1]:.1f} m/s", f"from {WIND[2]}° • Kestrel, 2 min")]
    cw = (w - GAP) // 2
    return "".join(box(x + i * (cw + GAP), y, cw, 96, stacked([(c, 18, CAPTION), (v, 24, "#fff"), (s, 18, SOFT)],
                                                                pad=4))
                   for i, (c, v, s) in enumerate(cells))


# ---- the match ---------------------------------------------------------------------------------------------------------

# number, name, rounds, seconds, ranges (m), where it stands, its colour
STAGES = [(1, "Log", 10, 120, [78, 118], "On the rifle 08:12", "#fff"),
          (2, "Rungs", 12, 120, [91, 111, 111, 91], "On the rifle 08:31", "#fff"),
          (3, "Prone", 10, 120, [89, 114, 143, 170, 202], "Changed since sent", AMBER),
          (4, "Port holes", 10, 120, [113] * 5, "Ready to send", SOFT),
          (5, "A frame", 10, 120, [89, 119, 148], "Ready to send", SOFT),
          (6, "Ramp over pond", 12, 120, [53, 75, 135], "Ready to send", SOFT),
          (7, "Picnic table", 10, 120, [68, 113, 121, 71, 162], "Ready to send", SOFT),
          (8, "Skills", 10, 120, [67], "Ready to send", SOFT),
          (9, "Prone", 12, 120, [None, None, None, None], "4 ranges to find", AMBER),
          (10, "Posts", 10, 120, [75, 142, 89, 162, 210], "Ready to send", SOFT)]


def range_strip(w, ranges, far=250):
    """The stage's targets on a line from 0 to 250 m: how far, and how spread, at a glance."""
    out = [f'<svg width="{w}" height="34" viewBox="0 0 {w} 34" aria-hidden="true" style="display:block">'
           f'<line x1="2" y1="17" x2="{w - 2}" y2="17" stroke="#757575" stroke-width="2"></line>']
    for m in (100, 200):
        x = 2 + (w - 4) * m / far
        out.append(f'<line x1="{x:.1f}" y1="11" x2="{x:.1f}" y2="23" stroke="#757575" stroke-width="2"></line>')
    for r in ranges:
        if r is not None:
            out.append(f'<circle cx="{2 + (w - 4) * r / far:.1f}" cy="17" r="7" fill="{ORANGE}"></circle>')
    out.append('</svg>')
    return "".join(out)


def stage_card(x, y, w, h, s, current=False):
    n, name, rounds, secs, ranges, state, colour = s
    known = [r for r in ranges if r is not None]
    span = (f"{min(known)} to {max(known)} m" if len(set(known)) > 1 else f"all at {known[0]} m") if known else "no ranges yet"
    count = f"{len(ranges)} target" + ("s" if len(ranges) > 1 else "")
    inner = (f'<div style="height:100%;display:flex;flex-direction:column;padding:16px 12px 16px 16px;box-sizing:border-box">'
             f'<div style="font-size:40px;line-height:44px;color:{ORANGE}">{n}</div>'
             f'<div style="font-size:24px;line-height:28px">{name}</div>'
             f'<div style="font-size:18px;line-height:24px;color:{CAPTION}">{rounds} rounds • {secs} s</div>'
             f'<div style="font-size:18px;line-height:24px;color:{CAPTION}">{count}</div>'
             f'<div style="font-size:18px;line-height:24px;color:{CAPTION}">{span}</div>'
             f'<div style="flex:1;display:flex;align-items:center">{range_strip(w - 28, ranges)}</div>'
             f'<div style="font-size:18px;line-height:22px;color:{colour}">{state}</div></div>')
    return card(x, y, w, h, inner, focus=current)


MATCH_KEYS = [("Enter", "open stage 4"), ("← → ↑ ↓", "stages"), ("1 … 9", "a stage's number"),
              ("W R S", "Weather, Rifles, Settings")]


def match_screen():
    head_ = page_title(X0, EDGE, "PRS Rimfire, round two", "10 stages • 106 rounds", w=500)
    info = worked_out_with(X0 + 516, EDGE, CW - 516)
    cw, ch = (CW - 4 * GAP) // 5, 248
    grid = "".join(stage_card(X0 + (i % 5) * (cw + GAP), 128 + (i // 5) * (ch + GAP), cw, ch, s, current=(i == 3))
                   for i, s in enumerate(STAGES))
    return screen(rail("match") + head_ + info + grid + key_strip(X0, 656, CW, MATCH_KEYS))


B1_TITLE = "35.1 The match"
def B1():
    """Board 35.1, drawn in the theme set when it is called."""
    return (title(B1_TITLE, "The station's first page: the whole match from its matchbook, a card a stage, each saying how "
                      "far its targets are and where it stands with the rifle.") +
      row(match_screen(), top=28) +
      row(col(400, head("A STAGE'S CARD"),
              note("Its number and name, its rounds and time, its targets and their ranges. The line is 0 to 250 m: "
                   "each dot a target, so a near stage, a far one and a spread one tell apart at a glance."),
              note("Tap a card to open the stage (35.2). The next stage to shoot has the orange ring: <b>Enter</b> opens "
                   "it, the arrows move the ring.")),
          col(400, head("WHERE IT STANDS"),
              note("<b>Ready to send</b>: every hold worked out. <b>On the rifle</b> and when: the rifle took it. "
                   "<b>Changed since sent</b>, in amber: the wind, the weather, the rifle or a range changed after."),
              note("<b>Ranges to find</b>, in amber: the matchbook did not give them. Find them at the stage (35.3); "
                   "until then those targets have no holds.")),
          col(400, head("WORKED OUT WITH"),
              note("The rifle in use and the wind, with where each comes from. Every hold on the station uses them: "
                   "change them in Rifles or Weather."),
              head2("THE MATCH"),
              note("Comes from a match file (35.6): the matchbook, as a person or an agent copied it.")), gap=40))


# ---- 35.2 a stage: the matchbook's page, filled in -------------------------------------------------------------------

PORT = [("T1", 113, 150), ("T2", 113, 125), ("T3", 113, 100), ("T4", 113, 75), ("T5", 113, 50)]
PORT_BRIEF = ("At the start signal, go to the first position and shoot the largest plate twice. At each next "
              "position, shoot the next smaller plate twice, ten rounds in all.")
COLS = [("Target", 96), ("Range", 116), ("Size", 146), ("Drop", 100), ("Wind", 182)]


DOPE_FROM = (f"Dope: {RIFLE} • wind {WIND[0]:.1f} / {WIND[1]:.1f} m/s from {WIND[2]}° • weather 2 min old")
ROW0, ROW_STEP, ROW_H = 180, 62, 56        # the dope table's rows: under its sources line and its column names


def table_head(x, y):
    """The dope's sources, then the matchbook's columns. The dope is the resolver's: the same for anyone with this
    rifle in this weather; how to shoot it is the shooter's (35.10)."""
    out, cx = [text(x, y, sum(w for _, w in COLS), DOPE_FROM, 18, SOFT, "left", 22)], x
    y += 26
    for label, w in COLS:
        out.append(text(cx + 16, y, w - 16, label, 18, CAPTION, "left", 22))
        cx += w
    return "".join(out)


STAGE_KEYS = [("Enter", "send to the rifle"), ("↑ ↓", "targets and shots"), ("Tab", "the next part"),
              ("Esc", "back to the match")]


def table_row(x, y, h, tid, r, size_mm):
    e, w_, g = holds_text(r)
    cells = [stacked([(tid, 28, ORANGE)], pad=16),
             stacked([(f"{r} m", 24, "#fff")], pad=16),
             stacked([(f"{size_mm} mm", 22, "#fff"), (f"{mil(size_mm, r):.2f} mil", 18, CAPTION)], pad=16),
             stacked([(e, 30, "#fff")], pad=16),
             stacked([(f'{w_}<span style="font-size:20px;color:{SOFT}">/{g}</span>', 26, "#fff")], pad=16)]
    out, cx = [], x
    for (label, w), c in zip(COLS, cells):
        out.append(box(cx, y, w, h, c))
        cx += w
    return card(x, y, sum(w for _, w in COLS), h, "") + "".join(out)


def shot_chip(x, y, w, h, pos, tid, rounds, plan=None, cap=None):
    """One step of the course of fire. With a plan, how it is shot: the dial, or the hold from the turret as set."""
    lines = [cap or (pos, 18, CAPTION), (f"{tid} ×{rounds}", 26, ORANGE)]
    if plan:
        lines.append(plan)
    return card(x, y, w, h, stacked(lines, pad=16, gap=0))


def how_to_shoot(y, chips, plan_words=None):
    """The part of a stage that is the shooter's: the course of fire, step by step, with the plan on it when one is
    made, and the button to make or change it (35.10)."""
    bw = 168
    cw = (CW - bw - 5 * GAP) // 5
    head_ = ("How to shoot • " + plan_words if plan_words else
             "How to shoot • the course of fire, step by step; no plan yet")
    out = text(X0, y, CW - bw, head_, 18, CAPTION, "left", 22)
    for i, c in enumerate(chips):
        out += shot_chip(X0 + i * (cw + GAP), y + 28, cw, 108, *c)
    sub = "the plan" if plan_words else "dial or hold"
    out += card(X0 + CW - bw, y + 28, bw, 108, centred("Change" if plan_words else "Plan", 26, sub=sub,
                                                       sub_colour=CAPTION, sub_size=18))
    return out


def stage_screen():
    """The matchbook's table with DROP and WIND filled, the course of fire beside it, the shot order under it."""
    tw = sum(w for _, w in COLS)
    bx, bw = X0 + tw + GAP, CW - tw - GAP
    head_ = (back(X0, EDGE) +
             page_title(X0 + 116, EDGE, "Stage 4 • Port holes", "10 rounds • 120 s • placards green", w=380))
    send = card(X0 + CW - 360, EDGE, 360, 96, centred("Send to the rifle", 26, ON, "Pull on the rifle to take it",
                                                       ON_SOFT), MAIN, focus=True)
    ranges = card(X0 + CW - 360 - GAP - 200, EDGE, 200, 96, centred("Change", 26, sub="the stage",
                                                                   sub_colour=CAPTION, sub_size=18))
    rows = table_head(X0, 128) + "".join(table_row(X0, ROW0 + i * ROW_STEP, ROW_H, *t) for i, t in enumerate(PORT))
    brief = box(bx, 128, bw, 360, para(20, 14, bw - 40, 332,
                                       f'<span style="color:{CAPTION};font-size:18px">Course of fire</span><br>'
                                       f'{PORT_BRIEF}<br><br><span style="color:{CAPTION};font-size:18px">'
                                       f'Positions</span><br>5 on port holes: 2 prone, 2 middle, one across the top.',
                                       20), INFO_RING)
    seq = how_to_shoot(504, [(f"Position {i + 1}", t[0], 2) for i, t in enumerate(PORT)])
    return screen(rail("match") + head_ + ranges + send + rows + brief + seq +
                  key_strip(X0, 656, CW, STAGE_KEYS))


B2_TITLE = "35.2 A stage"
def B2():
    """Board 35.2, drawn in the theme set when it is called."""
    return (title(B2_TITLE, "The matchbook's page, filled in: its target table with DROP and WIND worked out, each plate's "
                      "size in mil, the course of fire as printed, and the shots in the order they are fired.") +
      row(stage_screen(), top=28) +
      row(col(400, head("THE DOPE"),
              note("The resolver's numbers for each target, in the matchbook's own columns: <b>Target</b>, "
                   "<b>Range</b>, <b>Size</b> and under it the plate's width in mil, then <b>Drop</b>, and <b>Wind</b> "
                   "for the average wind with the gust after the slash. The line above says what they are worked "
                   "out from: the rifle, the wind, the weather's age."),
              note("Tap a range, or <b>Enter</b> on a ringed target, to change it (35.3). <b>Change the stage</b> "
                   "is for what the match director changes on the day (35.7).")),
          col(400, head("THREE PARTS, THREE SOURCES"),
              note("The <b>dope</b> is the resolver's: the same for anyone with this rifle in this weather. The "
                   "<b>course of fire</b> is the matchbook's, as printed. <b>How to shoot</b> is the shooter's: what "
                   "is on the turret at each step and what is held. None of them is mixed into another.")),
          col(400, head("HOW TO SHOOT"),
              note("The course of fire spelled out, step by step: each position, the target and how many rounds. "
                   "<b>Plan</b> is where the shooter says what is dialled and what is held (35.10); with a plan, "
                   "each step shows it."),
              head2("SEND TO THE RIFLE"),
              note("The stage's targets go to the rifle as a Kestrel's target card. The unit takes them when Pull is "
                   "pressed on it, and the line then says when.")), gap=40))


# ---- 35.3 ranges at the stage ----------------------------------------------------------------------------------------

KYL = [("T1", "1 (Left)", 110), ("T2", "2", None), ("T3", "3", None), ("T4", "4 (Right)", None)]


def range_row(x, y, w, h, tid, label, r, current=False, typing=None):
    if typing is not None:
        val, colour = f'{typing}<span style="color:{ORANGE}">|</span> m', "#fff"
        hold = "type the range"
    elif r is None:
        val, colour, hold = "Range?", AMBER, "no holds yet"
    else:
        e, w_, g = holds_text(r)
        val, colour, hold = f"{r} m", "#fff", f"Drop {e} • Wind {w_}/{g}"
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;gap:20px;box-sizing:border-box">'
             f'<div style="font-size:32px;line-height:36px;color:{ORANGE};width:56px">{tid}</div>'
             f'<div style="flex:1;min-width:0">{stacked([(label + " • 3 plate KYL", 20, "#fff"), (hold, 18, CAPTION)], pad=0)}'
             f'</div><div style="font-size:32px;line-height:36px;color:{colour};text-align:right;width:150px">{val}'
             f'</div></div>')
    return card(x, y, w, h, inner, focus=current)


def keypad(x, y, w, kh=104):
    kw = (w - 2 * GAP) // 3
    keys = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "Clear", "0", "Next"]
    out = []
    for i, k in enumerate(keys):
        kx, ky = x + (i % 3) * (kw + GAP), y + (i // 3) * (kh + GAP)
        if k == "Next":
            out.append(action(kx, ky, kw, kh, "Next", size=28))
        else:
            out.append(card(kx, ky, kw, kh, centred(k, 40 if k.isdigit() else 26)))
    return "".join(out)


KYL_BRIEF = ("At the start signal, get into position and shoot the racks from left to right, the biggest plate "
             "first, one round each.")
RANGE_KEYS = [("Enter", "keep it, next target"), ("⌫", "take off a digit"), ("↑ ↓", "targets"), ("Esc", "back")]


def _ranges_left():
    lw = 560
    head_ = back(X0, EDGE) + page_title(X0 + 116, EDGE, "Ranges • Stage 9", "Not in the matchbook: found here",
                                        w=440)
    rows = "".join(range_row(X0, 128 + i * 128, lw, 112, *KYL[i], current=i == 1, typing="11" if i == 1 else None)
                   for i in range(4))
    return lw, head_ + rows


def _typed(kx, kw, button):
    """The range being typed, big, and beside it the button that opens or closes the screen's keypad."""
    shown = box(kx, EDGE, kw - 196, 96, stacked([("Target T2", 18, CAPTION),
                                                 (f'11<span style="color:{ORANGE}">|</span> m', 44, "#fff")], pad=20),
                INFO_RING)
    return shown + card(kx + kw - 180, EDGE, 180, 96, centred(button, 24))


def ranges_screen():
    """The keyboard on: the range is typed on it, so the right side gives the stage's course of fire."""
    lw, left = _ranges_left()
    kx, kw = X0 + lw + GAP, CW - lw - GAP
    brief = box(kx, 128, kw, 368,
                para(20, 16, kw - 40, 336, f'<span style="color:{CAPTION};font-size:18px">Course of fire</span><br>'
                                           f'{KYL_BRIEF}<br><br><span style="color:{CAPTION};font-size:18px">'
                                           f'Positions</span><br>Prone. Placards red.', 20), INFO_RING)
    nxt = action(kx, 512, kw, 112, "Next", "keeps T2 at 110 m", size=28, sub_colour=SOFT)
    return screen(rail("match") + left + _typed(kx, kw, "Keypad") + brief + nxt +
                  key_strip(X0, 656, CW, RANGE_KEYS))


def ranges_screen_keypad():
    """The keyboard not answering: the screen's keypad opens by itself, and the line along the bottom says why."""
    lw, left = _ranges_left()
    kx, kw = X0 + lw + GAP, CW - lw - GAP
    pad = keypad(kx, 128, kw, kh=112)
    warn = box(X0, 656, CW, 48, stacked([("Keyboard not answering: the screen's keypad is on until it answers again.", 20, AMBER)], pad=0))
    return screen(rail("match") + left + box(kx, EDGE, kw, 96, stacked(
        [("Target T2", 18, CAPTION), (f'11<span style="color:{ORANGE}">|</span> m', 44, "#fff")], pad=20),
        INFO_RING) + pad + warn)


B3_TITLE = "35.3 Ranges at the stage"
def B3():
    """Board 35.3, drawn in the theme set when it is called."""
    return (title(B3_TITLE, "Where the matchbook gives no range, the targets are identified and ranged at the stage walk: "
                      "one range after another, the holds following as each is given. Typed on the keyboard; on the "
                      "screen's keypad when the keyboard fails or a glove is too thick for its keys.") +
      row(col(1280, head("ON THE KEYBOARD"), ranges_screen()), top=28) +
      row(col(1280, head("THE KEYBOARD NOT ANSWERING: THE SCREEN'S KEYPAD"), ranges_screen_keypad()), top=32) +
      row(col(400, head("THE TARGETS"),
              note("As the matchbook names them, with its words beside: <b>1 (Left)</b>, <b>3 plate KYL</b>. A target "
                   "with no range reads <b>Range?</b> in amber and has no holds."),
              note("The one being typed has the orange ring. The arrows, or a tap, move it.")),
          col(400, head("ON THE KEYBOARD"),
              note("The digits along its top go into the ringed target. <b>Enter</b> keeps the range and moves on, "
                   "<b>⌫</b> takes off a digit. The line along the bottom says so, just above the keys."),
              note("Nothing is kept until <b>Enter</b> or <b>Next</b>: a stray key or a drop of rain loses nothing. "
                   "The right side gives the stage's course of fire.")),
          col(400, head("THE SCREEN'S KEYPAD"),
              note("Opens by itself when the keyboard does not answer, or holds a key down as water across its keys "
                   "would, and says so in amber. <b>Keypad</b> opens it at any time, for a key that has died or a "
                   "glove too thick for the keyboard's 9 mm keys; then it reads <b>Hide keypad</b>."),
              note("Its keys are 157 by 112 px, as big as the field needs with gloves on."),
              head2("KEPT APART FROM THE MATCHBOOK"),
              note("Ranges found here are kept beside the match file, not written into it: loading a corrected "
                   "matchbook keeps them.")), gap=40))


# ---- 35.4 weather and wind -------------------------------------------------------------------------------------------

def value_row(x, y, w, h, caption, value, source="Kestrel"):
    inner = (f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;padding:0 20px;'
             f'box-sizing:border-box"><div style="font-size:24px;line-height:28px">{caption}</div>'
             f'<div style="text-align:right"><div style="font-size:28px;line-height:32px;color:{ORANGE}">{value}</div>'
             f'<div style="font-size:18px;line-height:22px;color:{CAPTION}">{source}</div></div></div>')
    return card(x, y, w, h, inner)


def choice(x, y, w, h, label, picked=False, size=24):
    bg = MAIN if picked else GREY
    tick = f'<div style="flex:none">{CHECK.replace("#fff", ON)}</div>' if picked else ""
    colour = f"color:{ON};" if picked else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;justify-content:center;gap:12px;'
             f'font-size:{size}px;white-space:nowrap;{colour}">{tick}{label}</div>')
    return card(x, y, w, h, inner, bg)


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
    pl, pr, pt = 64, 16, 46
    room = h - pt - 16 - 36                   # the two graphs share what the title and the time labels leave
    sh, dh = round(room * 0.58), room - round(room * 0.58)
    gw = w - pl - pr
    smax = 6.0
    out = [f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block">',
           f'<text x="16" y="24" fill="{CAPTION}" font-size="18">Wind in m/s, and where it comes from: the last '
           f'10 minutes</text>']
    x2 = pl + gw * (48 / 60)
    out.append(f'<rect x="{x2:.1f}" y="{pt}" width="{pl + gw - x2:.1f}" height="{sh + 16 + dh}" fill="#ff9800" '
               f'fill-opacity="0.14"></rect>'
               f'<text x="{pl + gw - 6:.1f}" y="{pt + 20}" fill="{ORANGE}" font-size="18" text-anchor="end">2 min</text>')
    for v in (0, 3, 6):
        y = pt + sh - v / smax * sh
        out.append(f'<line x1="{pl}" y1="{y:.1f}" x2="{pl + gw}" y2="{y:.1f}" stroke="#303033" stroke-width="1">'
                   f'</line><text x="{pl - 10}" y="{y + 6:.1f}" fill="{CAPTION}" font-size="18" '
                   f'text-anchor="end">{v}</text>')
    pts = " ".join(f"{pl + gw * i / 60:.1f},{pt + sh - s / smax * sh:.1f}" for i, (s, _) in enumerate(RECORD))
    out.append(f'<polyline points="{pts}" fill="none" stroke="#fff" stroke-width="3" stroke-linejoin="round">'
               f'</polyline>')
    dt = pt + sh + 16
    for v in (270, 290, 310):
        y = dt + dh - (v - 260) / 60 * dh
        out.append(f'<text x="{pl - 10}" y="{y + 6:.1f}" fill="{CAPTION}" font-size="18" text-anchor="end">{v}°'
                   f'</text>')
    dpts = " ".join(f"{pl + gw * i / 60:.1f},{dt + dh - (d - 260) / 60 * dh:.1f}" for i, (_, d) in enumerate(RECORD))
    out.append(f'<polyline points="{dpts}" fill="none" stroke="{ORANGE}" stroke-width="3" stroke-linejoin="round">'
               f'</polyline>')
    out.append(f'<text x="{pl}" y="{h - 8}" fill="{CAPTION}" font-size="18">10 min ago</text>'
               f'<text x="{pl + gw}" y="{h - 8}" fill="{CAPTION}" font-size="18" text-anchor="end">now</text></svg>')
    return "".join(out)


def weather_screen():
    head_ = page_title(X0, EDGE, "Weather", "Every hold on the station is worked out with it", w=500)
    cw = 236
    src = (choice(X0 + CW - 2 * cw - GAP, EDGE, cw, 96, "Kestrel", True) +
           choice(X0 + CW - cw, EDGE, cw, 96, "By hand"))
    vw = (CW - 2 * GAP) // 3
    vals = [("Temperature", "9.0 °C"), ("Pressure", "1004.6 hPa"), ("Humidity", "78 %"), ("Latitude", "45.0° S")]
    grid = "".join(value_row(X0 + (i % 3) * (vw + GAP), 128 + (i // 3) * (96 + GAP), vw, 96, *v)
                   for i, v in enumerate(vals))
    grid += box(X0 + vw + GAP, 240, vw, 96, stacked([("Density altitude", 18, CAPTION), ("-120 m", 28, "#fff"),
                                                       ("worked out from the others", 18, SOFT)]), INFO_RING)
    grid += box(X0 + 2 * (vw + GAP), 240, vw, 96, stacked([("Last reading", 18, CAPTION), ("2 s ago", 28, "#fff"),
                                                             ("Kestrel 5700, live", 18, SOFT)]), INFO_RING)
    chart_w = CW - 344 - GAP
    chart = box(X0, 352, chart_w, 288, wind_chart(chart_w, 288), INFO_RING)
    sx = X0 + chart_w + GAP
    stage_wind = box(sx, 352, 344, 80, stacked([("The last 2 minutes", 18, CAPTION),
                                                (f'{WIND[0]:.1f} / {WIND[1]:.1f} m/s <span style="font-size:20px;'
                                                 f'color:{ORANGE}">from {WIND[2]}°</span>', 30, "#fff")], pad=8))
    spans = "".join(choice(sx + i * (104 + 16), 440, 104, 96, f"{m} min", m == 2, 20) for i, m in enumerate((2, 5, 10)))
    use = card(sx, 544, 344, 96, centred("Use for stage 4", 26, ON, "Port holes", ON_SOFT), MAIN, focus=True)
    keys = [("Enter", "use for stage 4"), ("← →", "2, 5 or 10 min"), ("Tab", "the next part"), ("M", "the match")]
    return screen(rail("weather") + head_ + src + grid + chart + stage_wind + spans + use +
                  key_strip(X0, 656, CW, keys))


B4_TITLE = "35.4 Weather and wind"
def B4():
    """Board 35.4, drawn in the theme set when it is called."""
    return (title(B4_TITLE, "Where the weather comes from, every value with its source, and the wind of the last ten "
                      "minutes, from which a stage's wind and gust are taken.") +
      row(weather_screen(), top=28) +
      row(col(400, head("THE SOURCE"),
              note("<b>Kestrel</b>: a Kestrel 5700 set up as a weather station; its readings arrive by themselves "
                   "and every value says so. <b>By hand</b>: tap a value to type it, as a Kestrel's Lock. The same two "
                   "the unit has."),
              note("<b>Density altitude</b> is worked out from the others: information, as the Kestrel shows it.")),
          col(400, head("THE WIND"),
              note("White: its speed in m/s; orange: the bearing it comes from. The shaded part is what the stage's "
                   "wind is taken from: <b>2</b>, <b>5</b> or <b>10 min</b>."),
              note("Beside it, that record's wind and gust (the strongest reading in it), and where it comes from. "
                   "The whole day's record is kept on the card.")),
          col(400, head("USE FOR THE STAGE"),
              note("Gives the next stage that wind and gust. Its holds change, and it reads <b>Changed since "
                   "sent</b> if it was sent."),
              note("Nothing changes a stage's wind by itself: a stage's wind is the one you gave it.")), gap=40))


# ---- 35.5 rifles -----------------------------------------------------------------------------------------------------

RIFLES = [(RIFLE, RIFLE_LINE), ("6.5cm-140-24", "863 m/s • zero 97 m"), ("6br-108-hnd", "861 m/s • zero 97 m")]


def rifle_row(x, y, w, h, name, line, in_use=False, focus=False):
    tick = f'<div style="flex:none">{CHECK}</div>' if in_use else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 20px;box-sizing:border-box">'
             f'{tick}<div style="flex:1;min-width:0">{stacked([(name, 24, "#fff"), (line, 18, ORANGE)], pad=0)}</div>'
             f'</div>')
    return card(x, y, w, h, inner, focus=focus)


def info(x, y, w, pairs, step=48):
    out = "".join(f'<div style="display:flex;justify-content:space-between;align-items:baseline;height:{step}px">'
                  f'<span style="font-size:20px;color:{CAPTION}">{k}</span>'
                  f'<span style="font-size:24px">{v}</span></div>' for k, v in pairs)
    return box(x, y, w, step * len(pairs), out)


def rifles_screen():
    lw = 480
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = page_title(X0, EDGE, "Rifles", "6 at most; the one in use has the tick", w=lw)
    rows = "".join(rifle_row(X0, 128 + i * 116, lw, 104, n, l, in_use=(i == 0), focus=(i == 0)) for i, (n, l) in enumerate(RIFLES))
    fetch = action(X0, 128 + 3 * 116, lw, 104, "Fetch gun data")
    page = (text(rx + 20, EDGE + 26, rw - 40, RIFLE, 32, "#fff", "left", 38) +
            box(rx + 20, 112, rw - 40, 48, f'<div style="display:flex;align-items:center;gap:12px;font-size:24px">'
                                           f'{CHECK}In use</div>') +
            info(rx + 20, 176, rw - 40, [("Velocity", "319 m/s"), ("Zero", "50 m"), ("Sight height", "50 mm"),
                                         ("Twist", "1:16 in, right"), ("Drag", "G1 0.138"),
                                         ("Bullet", "2.59 g • 5.66 mm"), ("From", "Kestrel 5700")]))
    delete = card(rx, 544, 344, 96, centred("Delete this rifle", 24, ON), DANGER)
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
              note("Every hold on the station is worked out with its rifle in use; the rifle's dope card takes them "
                   "as they are.")), gap=40))


# ---- 35.6 loading a match --------------------------------------------------------------------------------------------

def file_row(x, y, w, h, name, line, in_use=False, focus=False):
    tick = f'<div style="flex:none">{CHECK}</div>' if in_use else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 20px;box-sizing:border-box">'
             f'{tick}<div style="flex:1;min-width:0">{stacked([(name, 24, "#fff"), (line, 18, ORANGE)], pad=0)}</div>'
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
            f'padding-top:4px">{mark}</div><div><div style="font-size:24px;line-height:29px">{words}</div>'
            f'<div style="font-size:18px;line-height:22px;color:{CAPTION}">{detail}</div></div></div>')


def load_screen():
    lw = 480
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + page_title(X0 + 116, EDGE, "Load a match", "On the card, or sent over Wi-Fi", w=360)
    files = (file_row(X0, 128, lw, 104, "PRS Rimfire, round two", "10 stages", in_use=True, focus=True) +
             file_row(X0, 248, lw, 104, "Centre-fire match", "15 stages • no ranges yet") +
             file_row(X0, 368, lw, 104, "Club day", "4 stages"))
    waiting = box(X0, 488, lw, 152, stacked([("Waiting for a match over Wi-Fi", 18, CAPTION),
                                             ("owmc-station-1234567.local", 24, "#fff"),
                                             ("A match sent there lands at the top of this list.", 18, SOFT)], pad=20,
                                            gap=6), INFO_RING)
    summary = box(rx, EDGE, rw, 512,
                  f'<div style="padding:22px 24px">'
                  f'<div style="font-size:32px;line-height:38px">PRS Rimfire, round two</div>'
                  f'<div style="font-size:20px;line-height:26px;color:{CAPTION};margin-bottom:26px">'
                  f'10 stages • 106 rounds • 37 targets</div>'
                  + check_line(False, "Ranges for 33 of 37 targets", "stage 9 gives none: find them at the stage")
                  + check_line(True, "Every course of fire spelled out", "but stage 8: its last position is the "
                                                                         "shooter's choice")
                  + check_line(False, "Plate sizes for 14 of 37 targets", "the others have no size in mil")
                  + check_line(True, "Times and round counts", "120 s each, 106 rounds in all")
                  + '</div>', INFO_RING)
    use = action(rx, 544, rw, 96, "Use this match", "Ranges found at the stage are kept", size=26, sub_colour=SOFT)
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

CHANGE_NOTE = "T5 damaged: pulled, its two rounds on T4. Match director, 10:40."


def change_target(x, y, w, h, tid, r, size_mm, pulled=False):
    """A target while the stage is changed: what it is, and Pull (Put back once pulled)."""
    if pulled:
        top = stacked([(f"<s>{tid}</s>", 28, CAPTION), ("Pulled", 20, AMBER)], pad=16)
    else:
        top = stacked([(tid, 28, ORANGE), (f"{size_mm} mm • {r} m", 18, CAPTION)], pad=16)
    return (box(x, y, w, h, "", INFO_RING) + box(x, y, w, 72, top) +
            card(x + 12, y + h - 88, w - 24, 76, centred("Put back" if pulled else "Pull", 24)))


def change_chip(x, y, w, h, pos, tid, rounds, was=None, picked=False):
    cap = (f"{pos} • was {was}", 18, AMBER) if was else (pos, 18, CAPTION)
    return card(x, y, w, h, stacked([cap, (f"{tid} ×{rounds}", 28, ORANGE)], pad=16), focus=picked)


def change_screen():
    """The stage being changed: the targets, each with Pull; the shot order, one shot picked; under it, the picked
    shot's target and rounds, and Add a shot. The note says why, for the record."""
    head_ = page_title(X0, EDGE, "Changing stage 4", "10 rounds, as printed • the matchbook stays as it is", w=380)
    printed = card(X0 + CW - 240 - 2 * GAP - 400, EDGE, 200, 96, centred("As printed", 26, sub="drops the change",
                                                                         sub_colour=CAPTION, sub_size=18))
    cancel = card(X0 + CW - 240 - GAP - 200, EDGE, 200, 96, centred("Cancel", 26))
    done = action(X0 + CW - 240, EDGE, 240, 96, "Done", size=28)
    tw = (CW - 4 * GAP) // 5
    targets = (text(X0, 128, 300, "Targets", 18, CAPTION, "left", 22) +
               "".join(change_target(X0 + i * (tw + GAP), 156, tw, 156, t[0], t[1], t[2], pulled=t[0] == "T5")
                       for i, t in enumerate(PORT)))
    chips = [("Position 1", "T1", 2, None), ("Position 2", "T2", 2, None), ("Position 3", "T3", 2, None),
             ("Position 4", "T4", 2, None), ("Position 5", "T4", 2, "T5")]
    seq = (text(X0, 324, 600, "Shot order: tap one to change it", 18, CAPTION, "left", 22) +
           "".join(change_chip(X0 + i * (tw + GAP), 352, tw, 96, *c, picked=i == 4) for i, c in enumerate(chips)))
    by = 488
    bar = text(X0, by - 28 + 4, 600, "Position 5: its target and rounds", 18, CAPTION, "left", 22)
    bar += "".join(choice(X0 + i * 112, by, 96, 96, t, picked=t == "T4", size=24) for i, t in
                   enumerate(["T1", "T2", "T3", "T4"]))
    sx = X0 + 4 * 112 + 32
    bar += (card(sx, by, 96, 96, centred("−", 40)) + box(sx + 96, by, 88, 96, centred("2", 40)) +
            card(sx + 184, by, 96, 96, centred("+", 40)))
    bar += card(X0 + CW - 280, by, 280, 96, centred("Add a shot", 26, sub="after this one", sub_colour=CAPTION,
                                                    sub_size=18))
    note_ = box(X0, 592, CW, 48, para(20, 10, CW - 40, 28,
                                      f'<span style="color:{CAPTION};font-size:18px">Why, for the record: </span>'
                                      f'<span style="color:#fff">{CHANGE_NOTE}</span>'
                                      f'<span style="color:{ORANGE}">|</span>', 20), INFO_RING)
    keys = [("← →", "shots"), ("1 … 4", "its target"), ("+ -", "rounds"), ("Enter", "done"), ("Esc", "cancel")]
    return screen(rail("match") + head_ + printed + cancel + done + targets + seq + bar + note_ +
                  key_strip(X0, 656, CW, keys))


def pulled_row(x, y, h, tid, r, size_mm):
    cells = [stacked([(f"<s>{tid}</s>", 28, CAPTION)], pad=16),
             stacked([(f"<s>{r} m</s>", 24, CAPTION)], pad=16),
             stacked([(f"<s>{size_mm} mm</s>", 22, CAPTION)], pad=16),
             stacked([("Pulled at the match", 20, AMBER)], pad=16)]
    widths = [w for _, w in COLS[:3]] + [COLS[3][1] + COLS[4][1]]
    out, cx = [], x
    for w, c in zip(widths, cells):
        out.append(box(cx, y, w, h, c))
        cx += w
    return box(x, y, sum(widths), h, "", INFO_RING) + "".join(out)


def changed_stage_screen():
    """The stage after the change: the pulled target struck through, the changed shot marked, the matchbook's words
    as printed with the change and its note under them, and Send again."""
    tw = sum(w for _, w in COLS)
    bx, bw = X0 + tw + GAP, CW - tw - GAP
    head_ = (back(X0, EDGE) +
             page_title(X0 + 116, EDGE, "Stage 4 • Port holes",
                        f'10 rounds • 120 s • <span style="color:{AMBER}">changed 10:40</span>', w=380))
    send = card(X0 + CW - 360, EDGE, 360, 96, centred("Send to the rifle", 26, ON, "Sent 08:42: send it again",
                                                       ON_SOFT), MAIN, focus=True)
    ranges = card(X0 + CW - 360 - GAP - 200, EDGE, 200, 96, centred("Change", 26, sub="the stage",
                                                                   sub_colour=CAPTION, sub_size=18))
    rows = table_head(X0, 128) + "".join(
        (pulled_row if t[0] == "T5" else table_row)(X0, ROW0 + i * ROW_STEP, ROW_H, *t) for i, t in enumerate(PORT))
    brief = box(bx, 128, bw, 360, para(20, 14, bw - 40, 332,
                                       f'<span style="color:{CAPTION};font-size:18px">Course of fire</span><br>'
                                       f'{PORT_BRIEF}<br><span style="display:block;height:12px"></span>'
                                       f'<span style="color:{AMBER};font-size:18px">Changed at the match, 10:40'
                                       f'</span><br>{CHANGE_NOTE}', 20), INFO_RING)
    chips = [("Position 1", "T1", 2), ("Position 2", "T2", 2), ("Position 3", "T3", 2), ("Position 4", "T4", 2),
             ("Position 5", "T4", 2, None, ("Position 5 • was T5", 18, AMBER))]
    seq = how_to_shoot(504, chips)
    return screen(rail("match") + head_ + ranges + send + rows + brief + seq +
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
                   "goes to the rifle. Its shots stay where they were, in amber, until they are given another target "
                   "or taken away: the station never guesses where the match director moved them."),
              note("<b>Put back</b> undoes it.")),
          col(400, head("MOVE OR ADD SHOTS"),
              note("Tap a shot to pick it, then its target and its rounds under it. <b>Add a shot</b> puts one after "
                   "it; rounds down to none takes it away. The line under the title counts the rounds against the "
                   "matchbook's."),
              note("With the keyboard: the arrows move between shots, a target's number picks it, + and − the "
                   "rounds, Enter is <b>Done</b>, Esc is <b>Cancel</b>.")),
          col(400, head("THE MATCHBOOK STAYS"),
              note("The match file is never changed. The stage's page draws the change over it: the course of fire as "
                   "printed, then the change and why. Every changed shot says what it was."),
              note("<b>As printed</b> drops the change, after asking: the note goes with it. <b>Cancel</b> leaves "
                   "the stage as it was before this change was opened."),
              head2("SEND IT AGAIN"),
              note("A stage already on the rifle reads <b>Changed since sent</b> on the match's first page until it is "
                   "sent again.")), gap=40))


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
    ("Arrows", "move between stages", "move between targets and shots", "move between targets",
     "move between targets and shots"),
    ("Enter", "open the ringed stage", "what is ringed: Send at first", "keep the range, next target",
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
              note("A stage with more targets than the unit's card carries is sent in parts, in shot order.")),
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
    moves_w = "no turret moves" if not moves else f"{moves} turret move{'s' if moves > 1 else ''}"
    return moves_w + (f" • holds to {most:.1f}" if most else " • no holds")


def hold_words(h):
    return "on the turret" if h == 0 else f"{abs(h):.1f} {'up' if h > 0 else 'down'}"


PLAN_COLS = [("Step", 88), ("Target", 130), ("Range", 112), ("Dope", 220), ("Turret", 200)]


def plan_screen(way="once", ring=None):
    """How to shoot a stage: the three ways most shooters use, then each step with its dial or its hold, worked out
    from the dope. The shooter chooses; the station only does the sums."""
    head_ = back(X0, EDGE) + page_title(X0 + 116, EDGE, "How to shoot stage 3",
                                       "Your plan: the holds follow from the dope", w=520)
    done = action(X0 + CW - 240, EDGE, 240, 96, "Done", size=28)
    ww = (CW - 2 * GAP) // 3
    ways = ""
    for i, (label, key) in enumerate(WAYS):
        picked = key == way
        tick = f'<div style="flex:none">{CHECK}</div>' if picked else ""
        inner = (f'<div style="display:flex;align-items:center;gap:12px;height:100%;padding:0 20px;'
                 f'box-sizing:border-box">{tick}<div><div style="font-size:24px;line-height:30px">{label}</div>'
                 f'<div style="font-size:18px;line-height:22px;color:{CAPTION}">{way_facts(key)}</div></div></div>')
        ways += card(X0 + i * (ww + GAP), 128, ww, 96, inner, bg=CURRENT if picked else GREY,
                     focus=picked and ring is None)
    hold_w = CW - sum(w for _, w in PLAN_COLS)
    cols = PLAN_COLS + [("Hold", hold_w)]
    y0 = 248
    out, cx = [text(X0, y0, CW, "Each step: Enter, or a tap, switches it between dial and hold", 18, CAPTION,
                    "left", 22)], X0
    for label, w in cols:
        out.append(text(cx + 16, y0 + 28, w - 16, label, 18, CAPTION, "left", 22))
        cx += w
    for i, (tid, r, dial, hold) in enumerate(plan_steps(way)):
        y = y0 + 56 + i * 64
        e, w_, g = holds_text(r)
        turret = (f'<span style="color:{ORANGE}">Dial {dial:.1f}</span>' if dial is not None else
                  f'<span style="color:{CAPTION}">stays</span>')
        cells = [stacked([(str(i + 1), 24, CAPTION)], pad=16),
                 stacked([(f"{tid} ×2", 26, ORANGE)], pad=16),
                 stacked([(f"{r} m", 24, "#fff")], pad=16),
                 stacked([(f'{e} • {w_}<span style="font-size:18px;color:{SOFT}">/{g}</span>', 24, "#fff")], pad=16),
                 stacked([(turret, 24, "#fff")], pad=16),
                 stacked([(f"{hold_words(hold)} • {w_}", 24, "#fff" if hold else SOFT)], pad=16)]
        row_ = "".join(box(sum([X0] + [w for _, w in cols[:k]]), y, w, 56, c) for k, ((_, w), c) in
                       enumerate(zip(cols, cells)))
        out.append(card(X0, y, CW, 56, "", focus=i == ring) + row_)
    keys = [("← →", "the three ways"), ("↑ ↓", "steps"), ("Enter", "dial or hold the ringed step"),
            ("Esc", "back, the plan kept")]
    return screen(rail("match") + head_ + done + ways + "".join(out) + key_strip(X0, 656, CW, keys))


def planned_stage_screen():
    """Stage 3 with a plan: the dope as it always is, the course of fire as printed, and how to shoot it on each
    step."""
    tw = sum(w for _, w in COLS)
    bx, bw = X0 + tw + GAP, CW - tw - GAP
    head_ = (back(X0, EDGE) + page_title(X0 + 116, EDGE, "Stage 3 • Prone", "10 rounds • 120 s", w=380))
    send = card(X0 + CW - 360, EDGE, 360, 96, centred("Send to the rifle", 26, ON, "Pull on the rifle to take it",
                                                       ON_SOFT), MAIN, focus=True)
    change = card(X0 + CW - 360 - GAP - 200, EDGE, 200, 96, centred("Change", 26, sub="the stage",
                                                                   sub_colour=CAPTION, sub_size=18))
    rows = table_head(X0, 128) + "".join(table_row(X0, ROW0 + i * ROW_STEP, ROW_H, *t) for i, t in enumerate(PRONE))
    brief = box(bx, 128, bw, 360, para(20, 14, bw - 40, 332,
                                       f'<span style="color:{CAPTION};font-size:18px">Course of fire</span><br>'
                                       f'{PRONE_BRIEF}', 20), INFO_RING)
    chips = []
    for tid, r, dial, hold in plan_steps("once"):
        _, w_, _ = holds_text(r)
        plan = (f"Dial {dial:.1f} • {w_}", 18, ORANGE) if dial is not None else (f"{hold_words(hold)} • {w_}", 18,
                                                                                  "#fff")
        chips.append(("Position 1", tid, 2, plan))
    seq = how_to_shoot(504, chips, "dial 0.7 before the start, hold the rest")
    return screen(rail("match") + head_ + change + send + rows + brief + seq + key_strip(X0, 656, CW, STAGE_KEYS))


B10_TITLE = "35.10 How to shoot: the shooter's plan, on the dope"
def B10():
    """Board 35.10: the dope is the resolver's; how to shoot it is the shooter's, case by case."""
    return (title(B10_TITLE, "The dope says where each target is for this rifle in this weather. How to shoot it is "
                             "the shooter's call, stage by stage: dial to the first target and hold for the rest, "
                             "dial every one, or hold them all. The station keeps the plan and does the sums; it "
                             "does not choose.") +
      row(plan_screen(), top=28) +
      row(planned_stage_screen(), top=40) +
      row(col(400, head("THE WAYS"),
              note("Three ways most shooters use, each with what it costs: how many times the turret moves, and the "
                   "largest hold. On this stage: dial each, five moves and no hold; dial once on T1, one move and "
                   "holds up to 3.2; hold everything, no move and holds up to 3.9."),
              note("A way only sets each step to dial or hold. Any step can then be switched: dial T1, hold T2 and "
                   "T3, dial again for T4.")),
          col(400, head("THE SUMS, NOT A CHOICE"),
              note("The turret stays where it was last dialled; a step held is the dope less the turret: "
                   "<b>0.6 up</b>, <b>0.2 down</b>, <b>on the turret</b>. The wind is held at each step, the dope's "
                   "own value."),
              note("When the wind or the weather changes, the dope changes and the plan's holds follow: the plan "
                   "keeps only what is dialled and where.")),
          col(400, head("WHERE IT GOES"),
              note("The plan is kept on the station beside the match, with the ranges found at the stage. The rifle "
                   "takes the dope, as before: its dope card shows each target's drop and wind."),
              note("No plan is needed: a stage with none shows its course of fire, step by step, and <b>Plan</b>.")),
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
        inner = make()
        html = build.OUT / f"{file}.html"
        png = build.OUT / f"{file}.png"
        html.write_text(build.page_html(title_text, page("auto", inner)), encoding="utf-8")
        build.shoot(chrome, html, png, 3000)
        height = build.measure(png)
        root = page(f"{height}px", inner)
        html.write_text(build.page_html(title_text, root), encoding="utf-8")
        build.shoot(chrome, html, png, height)
        if args.canvas:
            args.canvas.mkdir(parents=True, exist_ok=True)
            (args.canvas / f"{canvas_name}.dc.html").write_text(build.canvas_html(title_text, root, height),
                                                                encoding="utf-8")
        sizes[file] = height
        print(file, height, png)
    if args.canvas:
        (args.canvas / "sizes.json").write_text(json.dumps(sizes, indent=1))


if __name__ == "__main__":
    main()
