"""A case study: the PRS Barricade Skills Stage (2024 rules, Appendix 3, option 2: Near-Far), shot with two units.
The hand unit plans the stage and the gun unit, on the rifle, shows it: the poster is the guide for that split, so
some of its screens (the unit's role, ranges in yards, Send to the rifle, the level with the timer alone) are drawn as the
unit should show them.

    python docs/user_manual/case_studies/skills_stage.py [--canvas DIR]

Drawn with the user manual's kit and the resolver's screens (ADR-027's boards). Renders into docs/user_manual/build
(not tracked); --canvas also writes the canvas's .dc.html, with sizes.json. Python from the venv at the repo root.

The holds are the resolver's, on a unit (`solve 365.76` and `solve 457.2`), for the rifle 6.5cm-140-24 and the
weather and wind below."""
import argparse
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
TOOLS = HERE.parent / "tools"
BOARDS = HERE.parents[1] / "developments_plans" / "ADR-027-resolver_screens" / "boards"
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(BOARDS))

import build                                                                    # noqa: E402
import parts                                                                    # noqa: E402
import resolver_boards as rb                                                    # noqa: E402
import screens as kit                                                           # noqa: E402
from layout import col, head, note, row, table, title                           # noqa: E402
from screens import CHECK, GREY, ORANGE, box, button, text                      # noqa: E402

FILE = "case_skills_stage"
CANVAS_NAME = "CaseSkillsStage"
TITLE = "Case study: the PRS Barricade Skills Stage, with two units"

# The stage, as the brief gives it, and what the hand unit measured
RIFLE = "6.5cm-140-24"
RIFLE_LINE = "863 m/s • zero 97 m"
A = dict(name="A", rng="400 yd", bearing="335°", elev="1.7", wind="L0.2", gust="0.2", clock="11:00",
         mil=(1.676, 0.153), size=0.56)         # the resolver's holds (elevation up, wind left) and 8 in, in mil
B = dict(name="B", rng="500 yd", bearing="337°", elev="2.5", wind="L0.2", gust="0.3", clock="11:00",
         mil=(2.497, 0.203), size=0.44)
WIND = ("1.5 / 2.5", "from 310°")
WEATHER_LINE = "25 °C • 1015 hPa"

INK = "#e0e0e0"
DIM = "#8e8e93"
LINE = "#5a5a5e"


# ---- pictures ---------------------------------------------------------------------------------------------------------

def svg(w, h, body):
    return (f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block;flex:none">'
            f'{body}</svg>')


def arrow_head(mid, colour):
    return (f'<defs><marker id="{mid}" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="7" markerHeight="7" '
            f'orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="{colour}"></path></marker></defs>')


def stage_from_above():
    """The stage from above, not to scale: the start, the barricade, A and B, the wind and north. The line to A runs
    up the picture; north is 25° to its right (A is at 335°)."""
    w, h = 620, 400
    sx, sy = 310, 360                   # the shooter at the start
    ax, ay = 296, 170                   # A, near
    bx, by = 318, 70                    # B, far, a little right of A
    fire = 'stroke="#9e9e9e" stroke-width="2" stroke-dasharray="6 6"'
    target = (lambda x, y, r: f'<circle cx="{x}" cy="{y}" r="{r}" fill="#fff"></circle>'
              f'<circle cx="{x}" cy="{y}" r="{r - 4}" fill="none" stroke="#161618" stroke-width="2"></circle>')
    label = (lambda x, y, s, c="#fff", size=15, anchor="start", weight=400:
             f'<text x="{x}" y="{y}" fill="{c}" font-family="Inter,sans-serif" font-size="{size}" font-weight="{weight}" '
             f'text-anchor="{anchor}">{s}</text>')
    body = arrow_head("windhead", ORANGE) + arrow_head("northhead", INK)
    body += f'<rect x="0" y="0" width="{w}" height="{h}" rx="16" fill="#1f1f22"></rect>'
    # Lines of fire, from the barricade
    body += f'<line x1="{sx}" y1="{sy - 34}" x2="{ax}" y2="{ay + 12}" {fire}></line>'
    body += f'<line x1="{sx}" y1="{sy - 34}" x2="{bx}" y2="{by + 10}" {fire}></line>'
    # The targets
    body += target(ax, ay, 12) + target(bx, by, 10)
    body += label(ax - 24, ay + 5, "A", ORANGE, 22, "end", 600) + label(ax - 24, ay + 24, "8 in at 400 yd", INK, 14,
                                                                      "end")
    body += label(bx + 22, by + 5, "B", ORANGE, 22, "start", 600) + label(bx + 22, by + 24, "8 in at 500 yd", INK, 14)
    # The barricade and the start
    body += f'<rect x="{sx - 50}" y="{sy - 40}" width="100" height="10" rx="2" fill="#bdbdbd"></rect>'
    body += label(sx + 62, sy - 30, "The barricade", INK, 14)
    body += (f'<line x1="{sx - 70}" y1="{sy + 8}" x2="{sx + 70}" y2="{sy + 8}" stroke="{INK}" stroke-width="2" '
             f'stroke-dasharray="3 5"></line>')
    body += f'<circle cx="{sx}" cy="{sy + 8}" r="7" fill="{ORANGE}"></circle>'
    body += label(sx + 82, sy + 13, "The start: 2 yd behind", INK, 14)
    # The wind: from 310°, 25° left of the line to A, blowing towards the shooter's right
    body += (f'<line x1="96" y1="70" x2="177" y2="244" stroke="{ORANGE}" stroke-width="5" stroke-linecap="round" '
             f'marker-end="url(#windhead)"></line>')
    body += label(40, 46, "Wind 1.5 m/s, gusts 2.5", ORANGE, 15, weight=600)
    body += label(40, 280, "from 310°: 11:00 on the line to A", INK, 14)
    # North: 25° right of up
    body += (f'<g transform="translate(550 80) rotate(25)"><line x1="0" y1="26" x2="0" y2="-26" stroke="{INK}" '
             f'stroke-width="3" marker-end="url(#northhead)"></line></g>')
    body += label(574, 52, "N", INK, 16, weight=600)
    body += label(w - 16, h - 14, "Not to scale", DIM, 12, "end")
    return svg(w, h, body)


def barricade():
    """The PRS barricade from behind, as the 2024 rules draw it, at 4 px an inch: 66 in wide (60 to 72), its two low
    positions at 29 in (28 to 30), the two high ones at 49 in (48 to 50), each 12 in wide; the top at least 6 in
    above the high ones. Each X is a position."""
    k = 4
    w, h = 604, 300
    gx, gy = 120, 262                   # the ground, at the barricade's left edge
    W, low, high, top, step, mid = 66, 29, 49, 55, 12, 18
    pts = [(0, 0), (0, low), (step, low), (step, high), (2 * step, high), (2 * step, top), (2 * step + mid, top),
           (2 * step + mid, high), (3 * step + mid, high), (3 * step + mid, low), (W, low), (W, 0)]
    poly = " ".join(f"{gx + x * k},{gy - y * k}" for x, y in pts)
    t = (lambda x, y, s, c=INK, anchor="middle", size=13:
         f'<text x="{x}" y="{y}" fill="{c}" font-family="Inter,sans-serif" font-size="{size}" text-anchor="{anchor}">{s}</text>')
    xmark = (lambda x, y: f'<text x="{x}" y="{y - 6}" fill="{ORANGE}" font-family="Inter,sans-serif" font-size="22" '
             f'font-weight="700" text-anchor="middle">X</text>')
    body = f'<line x1="40" y1="{gy}" x2="{w - 40}" y2="{gy}" stroke="{LINE}" stroke-width="2"></line>'
    body += f'<polygon points="{poly}" fill="#3a3a3e" stroke="#bdbdbd" stroke-width="2"></polygon>'
    for x, y in [(step / 2, low), (1.5 * step, high), (2.5 * step + mid, high), (3.5 * step + mid, low)]:
        body += xmark(gx + x * k, gy - y * k)
    dim = f'stroke="{DIM}" stroke-width="1"'
    # Heights, left of the barricade
    for y, s, x in [(low, "28–30 in", gx - 14), (high, "48–50 in", gx - 64)]:
        body += (f'<line x1="{x}" y1="{gy}" x2="{x}" y2="{gy - y * k}" {dim}></line>'
                 f'<line x1="{x - 5}" y1="{gy - y * k}" x2="{gx + (step if y == low else 2 * step) * k}" '
                 f'y2="{gy - y * k}" {dim} stroke-dasharray="2 3"></line>')
        body += (f'<text x="{x - 6}" y="{gy - y * k / 2}" fill="{INK}" font-family="Inter,sans-serif" font-size="13" '
                 f'text-anchor="middle" transform="rotate(-90 {x - 6} {gy - y * k / 2})">{s}</text>')
    body += t(gx + W * k / 2, gy + 26, "60–72 in wide, 3½–5 in thick")
    body += t(gx + 2 * step * k + mid * k / 2, gy - top * k - 10, "6 in or more above", DIM)
    body += t(gx + W * k + 18, gy - low * k + 5, "each position 12 in", DIM, "start")
    body += t(gx + W * k + 18, gy - low * k + 23, "X: a position", ORANGE, "start")
    return svg(w, h, body)


def icon(kind, size=72):
    """The equipment and the phases, as line pictures on a 72 px square."""
    s = f'fill="none" stroke="{INK}" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"'
    o = f'fill="none" stroke="{ORANGE}" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"'
    unit = (lambda x, y, w=22, h=34: f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="6" {s}></rect>'
            f'<rect x="{x + 6}" y="{y + h / 2 - 2}" width="{w - 12}" height="4" rx="2" fill="{ORANGE}"></rect>')
    body = {
        "gun_unit": f'<rect x="4" y="46" width="64" height="6" rx="2" fill="{INK}"></rect>'
                    f'<path d="M14 52 L14 56 M26 52 L26 56 M38 52 L38 56 M50 52 L50 56 M62 52 L62 56" {s}></path>'
                    + unit(25, 8, 22, 34) + f'<path d="M30 42 L30 46 M42 42 L42 46" {s}></path>',
        "hand_unit": unit(25, 12, 24, 38) + f'<path d="M18 52 Q14 64 26 66 L46 66 Q56 64 52 52" {s}></path>',
        "kestrel": f'<rect x="24" y="22" width="24" height="44" rx="6" {s}></rect>'
                   f'<circle cx="36" cy="14" r="9" {s}></circle><path d="M30 34 L42 34 M30 42 L42 42" {s}></path>'
                   f'<path d="M4 10 L16 10 M2 18 L14 18" {o}></path>',
        "binoculars": f'<circle cx="22" cy="44" r="13" {s}></circle><circle cx="50" cy="44" r="13" {s}></circle>'
                      f'<path d="M14 33 L20 16 L30 16 L32 34 M58 33 L52 16 L42 16 L40 34 M32 30 L40 30" {s}></path>',
        "bags": f'<rect x="8" y="30" width="36" height="22" rx="10" {s}></rect>'
                f'<path d="M48 52 Q46 34 58 34 Q70 34 68 52 Z" {s}></path>',
        "brief": f'<rect x="16" y="10" width="40" height="54" rx="4" {s}></rect>'
                 f'<path d="M26 26 L46 26 M26 36 L46 36 M26 46 L38 46" {s}></path>'
                 f'<circle cx="50" cy="50" r="6" {o}></circle>',
        "sight": unit(10, 40, 34, 18) + f'<path d="M44 46 L70 18" {o} stroke-dasharray="4 5"></path>',
        "pair": unit(4, 20) + unit(46, 20) + f'<path d="M30 37 L42 37" {o} stroke-dasharray="3 4"></path>',
        "send": unit(4, 20) + unit(46, 20) + f'<path d="M30 37 L42 37" {o}></path><path d="M37 31 L43 37 L37 43" {o}></path>',
        "beep": f'<circle cx="36" cy="40" r="22" {s}></circle><path d="M36 26 L36 40 L46 46" {o}></path>'
                f'<path d="M30 12 L42 12" {s}></path>',
    }[kind]
    return (f'<svg width="{size}" height="{size}" viewBox="0 0 72 72" aria-hidden="true" style="display:block;flex:none">'
            f'{body}</svg>')


def rifle(width=170):
    """A PRS competition bolt gun from the side, muzzle right: a chassis with a skeleton stock, an adjustable cheek
    riser and a bag rider; a long flat forend with slots and a barricade stop; a heavy barrel and a ported brake; a
    large scope with a tall turret on its rings; a big bolt knob, a detachable magazine and a tall bipod. Filled, its
    cut-outs left open (even-odd), so it reads on a dark page and a light one."""
    f = f'fill="{INK}" fill-rule="evenodd"'
    line = f'stroke="{INK}" stroke-width="2.2" stroke-linecap="round" fill="none"'
    body = (
        # Stock: butt pad, cheek riser, bag rider, the skeleton's opening
        f'<path {f} d="M2 20 Q2 18 4 18 L7 18 L7 19 L12 19 L12 15 L35 15 L37 19 L41 19 L41 30 L31 35 L27 40 '
        f'L7 40 L7 41 L4 41 Q2 41 2 39 Z M13 23 L29 23 L32 26 L26 33 L13 35 Z"></path>'
        f'<rect x="41" y="19" width="30" height="10" rx="1.5" {f}></rect>'                          # action, chassis
        f'<path {f} d="M45 29 L53 29 L51 44 Q50 45 49 45 L44 45 Q43 44 43.5 43 Z"></path>'           # grip
        f'<rect x="62" y="29" width="8" height="11" rx="1" {f}></rect>'                              # magazine
        # Forend with its slots, and the barricade stop under it
        f'<path {f} d="M71 19 L114 19 L114 28 L71 28 Z M77 22 h5 v2.5 h-5 Z M86 22 h5 v2.5 h-5 Z '
        f'M95 22 h5 v2.5 h-5 Z M104 22 h5 v2.5 h-5 Z"></path>'
        f'<rect x="99" y="28" width="5" height="3" rx="1" {f}></rect>'
        f'<path {f} d="M114 20.5 L141 21.5 L141 25.5 L114 26.5 Z"></path>'                           # heavy barrel
        f'<path {f} d="M141 19.5 h10 v8 h-10 Z M143 21 h1.6 v5 h-1.6 Z M146 21 h1.6 v5 h-1.6 Z '
        f'M149 21 h1 v5 h-1 Z"></path>'                                                               # brake
        # Scope: ocular, tube, objective, the elevation turret and the windage cap, the rings
        f'<path {f} d="M36 6.5 L46 8.5 L46 13.5 L36 15.5 Z"></path>'
        f'<rect x="46" y="8.5" width="51" height="5" {f}></rect>'
        f'<path {f} d="M97 8.5 L110 4.5 L110 17.5 L97 13.5 Z"></path>'
        f'<rect x="65" y="1.5" width="8" height="7.5" rx="1" {f}></rect>'
        f'<rect x="64" y="0.5" width="10" height="2" rx="1" {f}></rect>'
        f'<rect x="55" y="13.5" width="4" height="5.5" {f}></rect><rect x="84" y="13.5" width="4" height="5.5" {f}>'
        f'</rect>'
        # Bolt and its knob
        f'<path d="M53 27 L56.5 33" stroke="{INK}" stroke-width="2.4" stroke-linecap="round"></path>'
        f'<circle cx="57" cy="34" r="2.9" {f}></circle>'
        # Bipod
        f'<path d="M108 28 L100 50 M108 28 L116 50 M98 50 L102 50 M114 50 L118 50" {line}></path>')
    h = round(width * 52 / 160)
    return (f'<svg width="{width}" height="{h}" viewBox="0 0 160 52" aria-hidden="true" style="display:block;flex:none">'
            f'{body}</svg>')


# ---- the screens -------------------------------------------------------------------------------------------------------

def card_solved():
    """The hand unit's target card, scrolled to the stage: the wind, then A and B with their holds."""
    return rb.screen("P", rb.rows_at(8, 8, 264, 133, [
        rb.stage_wind(*WIND),
        rb.target(A["name"], f'{A["rng"]} • {A["bearing"]}', A["elev"], A["wind"], A["gust"], True, clock=A["clock"]),
        rb.target(B["name"], f'{B["rng"]} • {B["bearing"]}', B["elev"], B["wind"], B["gust"], clock=B["clock"])]))


def aim(t):
    """Aim the hand unit at a target: its bearing and inclination, live; Set keeps both."""
    values = (text(132, 44, 136, "Direction", 16, rb.CAPTION) +
              text(132, 62, 136, t["bearing"], 36, "#fff", "left", 40) +
              text(132, 114, 136, "Inclination", 16, rb.CAPTION) +
              text(132, 132, 136, "level", 36, "#fff", "left", 40))
    return rb.screen("P", text(8, 10, 264, f'Aim at {t["name"]}', 22, rb.CAPTION, "center") +
                     box(16, 52, 100, 100, rb.aim_dial(100, int(t["bearing"].rstrip("°")))) + values +
                     rb.at(8, 184, 264, 122, rb.action("Set", rb.BLUE, 32)) +
                     rb.at(8, 326, 122, 122, rb.action("Clear", kit.DANGER, 28)) +
                     rb.at(150, 326, 122, 122, rb.action("Cancel", GREY, 28)))


def wind_aim():
    """Point the hand unit where the wind comes from: its bearing, and the clock that gives on A's line."""
    values = (text(132, 44, 136, "From", 16, rb.CAPTION) + text(132, 62, 136, "310°", 36, "#fff", "left", 40) +
              text(132, 114, 136, "At A", 16, rb.CAPTION) + text(132, 132, 136, "11:00", 36, "#fff", "left", 40))
    return rb.screen("P", text(8, 10, 264, "Aim into the wind", 22, rb.CAPTION, "center") +
                     box(16, 52, 100, 100, rb.aim_dial(100, 310)) + values +
                     rb.at(8, 184, 264, 122, rb.action("Set", rb.BLUE, 32)) +
                     rb.at(8, 326, 122, 122, rb.action("By hand", GREY, 24)) +
                     rb.at(150, 326, 122, 122, rb.action("Cancel", GREY, 28)))


def range_editor():
    return kit.editor(f'<span style="color:{ORANGE}">A</span>&nbsp; Range', "400 yd", "-1 yd", "+1 yd")


def role(picked):
    return rb.choice("This unit is", [("In the hand", "Plans, then sends"),
                                      ("On the rifle", "Level, holds, timer")], picked)


def range_unit():
    return rb.choice("Range in", [("Yards", "As the brief gives it"), ("Metres", "")], 0)


def rifles():
    return rb.rifles_p([rb.in_use(RIFLE, RIFLE_LINE), rb.row_look("TAC22-16", "319 m/s • zero 50 m")],
                       [rb.fetch_button(rb.FETCH)])


def send_row(state):
    def draw(w, h):
        return (f'<div style="width:{w}px;height:{h}px;background:{rb.MAIN};border-radius:22px;display:flex;'
                f'flex-direction:column;align-items:center;justify-content:center;text-align:center;gap:6px">'
                f'<div style="font-size:28px;line-height:32px">Send to<br>the rifle</div>'
                f'<div style="font-size:20px;line-height:24px">{state}</div></div>')
    return draw


def card_end_sent():
    return rb.screen("P", rb.rows_at(8, 8, 264, 133, [rb.row_look("Add target", "C"), send_row("Sent just now"),
                                                      rb.danger("Clear all")]))


def gun_run(timer, bg="level_level", angle="0"):
    """The gun unit on the line: the level's colour and the time left, nothing else: no hold on the rifle can fall
    out of step with the shooter."""
    w, h = 280, 456
    track, _ = kit.timer_bar(12, 260, 256, timer)
    inner = (kit.background(bg, w, h, float(angle)) + track +
             text(12, 300, 256, timer[2], 48, "#fff", "center", 56))
    return kit.screen("P", box(0, 0, w, h, inner) + kit.angle_box(w, angle))


def gun_dope():
    """The gun unit's dope card, as the hand unit sent it: A and B with their holds."""
    return rb.screen("P", kit.dope_target(8, A["name"], A["rng"], A["elev"], A["wind"], A["gust"]) +
                     kit.dope_target(238, B["name"], B["rng"], B["elev"], B["wind"], B["gust"]))


def overview():
    """The hand unit's overview: the stage from above, downrange up, as the card holds it: you, A and B where they
    were aimed, the wind's arrow from where it blows."""
    kept = rb.STAGE, rb.WIND_FROM
    rb.STAGE, rb.WIND_FROM = [("A", 366, 335), ("B", 457, 337)], 310
    try:
        pict = rb.overview_svg(264, 264, 336, True)
    finally:
        rb.STAGE, rb.WIND_FROM = kept
    return rb.screen("P", button(8, 8, 92, 92, kit.CHEVRON) + kit.status(150, 14) +
                     text(20, 52, 240, "Overview", 27, ORANGE, "right", 32) + box(8, 112, 264, 264, pict) +
                     text(8, 384, 264, "Wind 1.5 m/s from 310°", 20, "#fff", "center", 24))


DIAL = 1.7, 0.2     # A's holds, elevation and wind, dialled on the turrets on deck; B is held from there


def reticle():
    """A first focal plane mil reticle as the shooter sees this stage with A's holds dialled: A in the centre, B
    held 0.8 above it on the stem (it needs A's wind); each at the card's holds and at its true size in mil
    (1 mil = 100 px). Holding up puts the target below the centre. The reticle is in front of the targets, as in the
    scope."""
    k = 100
    w, h = 400, 300
    cx, cy = 150, 70
    line = 'stroke="#d0d0d4" stroke-width="2"'
    marks, words = "", ""
    for t in (A, B):
        up = round(float(t["elev"]) - DIAL[0], 1)     # at the holds the shooter uses, rounded as the card shows them
        left = round(float(t["wind"][1:]) - DIAL[1], 1)
        x, y, r = cx + left * k, cy + up * k, t["size"] * k / 2
        hold = "dialled" if t is A else f"hold {up:.1f} up" + (f", {left:.1f} left" if left else "")
        ty = y + (30 if t is A else 6)          # A's words below the crosshair, not on it
        marks += f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r:.1f}" fill="#77777d"></circle>'
        words += (f'<text x="{x + r + 10:.1f}" y="{ty:.1f}" fill="{ORANGE}" font-family="Inter,sans-serif" '
                  f'font-size="20" font-weight="600">{t["name"]}</text>'
                  f'<text x="{x + r + 30:.1f}" y="{ty:.1f}" fill="{INK}" font-family="Inter,sans-serif" font-size="14">'
                  f'{hold}</text>')
    body = f'<rect width="{w}" height="{h}" rx="30" fill="#0e0e10"></rect>' + marks
    body += f'<line x1="{cx}" y1="8" x2="{cx}" y2="{h - 16}" {line}></line>'
    body += f'<line x1="16" y1="{cy}" x2="{w - 16}" y2="{cy}" {line}></line>'
    for i in range(1, 20):                      # every 0.2 mil down the stem, a number at each mil
        y = cy + i * 0.2 * k
        if y > h - 20:
            break
        long_ = i % 5 == 0
        half = 14 if long_ else 7
        body += f'<line x1="{cx - half}" y1="{y}" x2="{cx + half}" y2="{y}" {line}></line>'
        if long_:
            body += (f'<text x="{cx - 22}" y="{y + 5}" fill="#d0d0d4" font-family="Inter,sans-serif" font-size="14" '
                     f'text-anchor="end">{i // 5}</text>')
    for i in range(-6, 12):                     # every 0.2 mil across
        if i == 0:
            continue
        x = cx + i * 0.2 * k
        half = 10 if i % 5 == 0 else 5
        body += f'<line x1="{x}" y1="{cy - half}" x2="{x}" y2="{cy + half}" {line}></line>'
    body += words
    return svg(w, h, body)


def set_zero():
    """The gun unit on the rifle before the match: no holds yet; hold the angle box to set the level's zero."""
    base = kit.level("P", "level_right", None, "2")
    hint = box(40, 208, 200, 44, "Hold to set zero", "background:rgba(0,0,0,.8);border-radius:8px;display:flex;"
                                                     "align-items:center;justify-content:center;font-size:22px")
    return base[:-len("</div>")] + hint + "</div>"


def timer_tile(presets, armed=None):
    """The gun unit's timer, above the level: three presets; the one armed orange with a tick (board 3.5)."""
    out = ""
    for i, t in enumerate(presets):
        out += button(8, 8 + i * 152, 264, 136, (f'<span style="margin-right:12px">{CHECK}</span>{t}' if t == armed
                                                 else t), "#f57c00" if t == armed else GREY, 42)
    return kit.screen("P", out)


# ---- the board -----------------------------------------------------------------------------------------------------

def shot(html, caption=None):
    cap = f'<div class="cap2" style="width:280px">{caption}</div>' if caption else ""
    return f'<div>{html}{cap}</div>'


def kit_item(kind, name, line, width=165):
    pict = rifle(width) if kind == "rifle" else icon(kind)
    return (f'<div style="width:{width}px;display:flex;flex-direction:column;gap:8px">'
            f'<div style="height:72px;display:flex;align-items:center">{pict}</div>'
            f'<div style="font-size:15px;font-weight:600;color:#f0f0f0">{name}</div>'
            f'<div style="font-size:13px;line-height:19px;color:#b8b8bc">{line}</div></div>')


def radio(kind, width, waves_x=None, what_x=None):
    """A radio link at a gadget's height: one-way arrow, the waves on the sender's side, and under the arrow what
    travels: the wind and the weather ("weather") or the two holds on a small dope card ("holds")."""
    waves_x = width / 2 if waves_x is None else waves_x
    what_x = width / 2 if what_x is None else what_x
    y = 38
    body = (f'<path d="M3 {y} H{width - 9}" stroke="{ORANGE}" stroke-width="2.5" stroke-linecap="round"></path>'
            f'<path d="M{width - 12} {y - 6} L{width - 2} {y} L{width - 12} {y + 6} Z" fill="{ORANGE}"></path>')
    for r in (6, 12):
        body += (f'<path d="M{waves_x - r} {y - 8 - r * 0.4} Q{waves_x} {y - 8 - r * 1.3} {waves_x + r} '
                 f'{y - 8 - r * 0.4}" stroke="{ORANGE}" stroke-width="2" fill="none" stroke-linecap="round"></path>')
    if kind == "weather":                       # a wind arrow and a thermometer
        x = what_x - 16
        body += (f'<path d="M{x} 50 L{x + 14} 64" stroke="{INK}" stroke-width="2" stroke-linecap="round"></path>'
                 f'<path d="M{x + 15} 58 L{x + 15} 65 L{x + 8} 65" stroke="{INK}" stroke-width="2" fill="none" '
                 f'stroke-linecap="round" stroke-linejoin="round"></path>'
                 f'<rect x="{x + 24}" y="49" width="5" height="12" rx="2.5" stroke="{INK}" stroke-width="1.6" '
                 f'fill="none"></rect><circle cx="{x + 26.5}" cy="64" r="3.6" fill="{INK}"></circle>')
    else:                                       # the dope card's two holds
        body += (f'<rect x="{what_x - 25}" y="48" width="50" height="22" rx="5" fill="#1f1f22" stroke="{LINE}" '
                 f'stroke-width="1.2"></rect><text x="{what_x}" y="63.5" text-anchor="middle" font-family="Inter,sans-serif" '
                 f'font-size="12" font-weight="600" fill="{INK}">1.7 · 2.5</text>')
    return (f'<svg width="{width}" height="72" viewBox="0 0 {width} 72" aria-hidden="true" '
            f'style="display:block;flex:none">{body}</svg>')


# What you carry, in the order the radio runs: the Kestrel to the hand unit, the hand unit to the gun unit. The
# spotter's things left of the dashed line, the shooter's right of it, as in the lanes below.
_HOLDS_W = 120
_PULL = 165 - 72            # a column's width less its picture's
EQUIPMENT = ('<div style="display:flex;align-items:flex-start;margin-top:4px">' +
             kit_item("binoculars", "Binoculars", "To find the targets and read the wind on the range.") +
             '<div style="width:24px"></div>' +
             kit_item("kestrel", "Kestrel 5700", "The wind's speed and gust, and the weather, read by the hand unit "
                                                 "in HUD Connect.") +
             # Each arrow starts at its sender's picture, in the room its column leaves beside it
             f'<div style="width:{78 + _PULL}px;margin-left:-{_PULL}px;flex:none">' + radio("weather", 78 + _PULL) +
             '</div>' +
             kit_item("hand_unit", "The hand unit", "An OWMC in the spotter's hand: the target card, the wind and "
                                                    "the holds. It points; the rifle never does.") +
             f'<div style="position:relative;align-self:stretch;width:{_HOLDS_W}px;flex:none">'
             f'<div style="position:absolute;left:{_HOLDS_W // 2 - 1}px;top:-6px;bottom:-6px;'
             f'border-left:2px dashed {DIM}"></div>'
             f'<div style="position:relative;margin-left:-{_PULL}px">'
             f'{radio("holds", _HOLDS_W + _PULL, _PULL + 30, _PULL + 93)}</div></div>' +
             kit_item("gun_unit", "The gun unit", "An OWMC on the rifle: the level, the dope card, the timer. It "
                                                  "needs no compass.") +
             '<div style="width:24px"></div>' +
             kit_item("rifle", "The rifle", "6.5 Creedmoor, 140 gr, 863 m/s, zero 97 m; a first focal plane "
                                            "scope in mil.") +
             '<div style="width:24px"></div>' +
             kit_item("bags", "Bags", "A bag on the barricade, a rear bag under the stock.") + '</div>')

# The line between the hand unit's lane and the gun unit's, in the gap between them
LANE_LINE = (f'<div style="position:absolute;left:{250 + 40 + 600 + 19}px;top:0;bottom:0;'
             f'border-left:2px dashed #8e8e93"></div>')


def lane_head():
    return ('<div style="position:relative;display:flex;gap:40px;margin-top:40px;padding-bottom:10px;'
            'border-bottom:1px solid #2e2e32">' + LANE_LINE +
            '<div style="width:250px" class="h">WHEN, AND WHAT YOU DO</div>'
            f'<div style="width:600px;display:flex;align-items:center;gap:10px">{icon("hand_unit", 36)}'
            '<div><div style="font-size:16px;font-weight:600">The hand unit</div>'
            f'<div style="font-size:13px;color:{DIM}">In the spotter\'s hand: plans the stage</div></div></div>'
            f'<div style="width:334px;display:flex;align-items:center;gap:10px">{icon("gun_unit", 36)}'
            '<div><div style="font-size:16px;font-weight:600">The gun unit</div>'
            f'<div style="font-size:13px;color:{DIM}">On the rifle: shows the stage</div></div></div></div>')


def step_head(n, name, when, pict):
    """A step's number on an orange disc beside its name; under them, its picture and when it happens. Opens the left
    column, which the caller closes after its words."""
    return (f'<div style="width:250px;display:flex;flex-direction:column;gap:10px">'
            f'<div style="display:flex;align-items:center;gap:12px">'
            f'<div style="flex:none;width:34px;height:34px;border-radius:17px;background:{ORANGE};color:#161618;'
            f'display:flex;align-items:center;justify-content:center;font-size:20px;font-weight:700">{n}</div>'
            f'<div style="font-size:22px;line-height:26px;font-weight:600">{name}</div></div>'
            f'<div style="display:flex;align-items:center;gap:12px">{icon(pict, 44)}'
            f'<div style="font-size:13px;color:{DIM}">{when}</div></div>')


def phase(n, name, when, pict, does, hand, gun, send=False):
    """One phase of the stage: when it is and what you do; the hand unit's screens; the gun unit's."""
    left = step_head(n, name, when, pict) + (
            f'<div style="font-size:14px;line-height:21px;color:#c8c8cc">{does}</div></div>')
    hand_ = '<div style="width:600px;display:flex;gap:40px">' + "".join(hand) + '</div>'
    arrow = ""
    if send:
        arrow = (f'<div style="position:absolute;left:{250 + 40 + 600 - 8}px;top:236px;width:56px;height:40px">'
                 f'<svg width="56" height="40" viewBox="0 0 56 40" aria-hidden="true">'
                 f'<path d="M2 20 L46 20" stroke="{ORANGE}" stroke-width="5" stroke-linecap="round"></path>'
                 f'<path d="M36 8 L50 20 L36 32" fill="none" stroke="{ORANGE}" stroke-width="5" '
                 f'stroke-linecap="round" stroke-linejoin="round"></path></svg></div>')
    gun_ = '<div style="width:334px">' + gun + '</div>'
    return (f'<div style="position:relative;display:flex;gap:40px;padding:28px 0;border-bottom:1px solid #2e2e32">'
            f'{LANE_LINE}{left}{hand_}{gun_}{arrow}</div>')


def gun_phase(n, name, when, pict, does, screens_):
    """A phase where only the gun unit works (the hand unit is in the spotter's pocket): its screens across both
    lanes, under its name."""
    left = step_head(n, name, when, pict) + (
            f'<div style="font-size:14px;line-height:21px;color:#c8c8cc">{does}</div></div>')
    label = (f'<div style="display:flex;align-items:center;gap:10px;margin-bottom:14px">{icon("gun_unit", 28)}'
             f'<div style="font-size:14px;font-weight:600">The gun unit</div></div>')
    strip = '<div style="display:flex;gap:40px">' + "".join(screens_) + '</div>'
    return (f'<div style="display:flex;gap:40px;padding:28px 0;border-bottom:1px solid #2e2e32">{left}'
            f'<div style="width:974px">{label}{strip}</div></div>')


PHASES = (
    phase("1", "Before the match", "At home, or at the car",
          "pair",
          "<b>Fetch the rifle</b> from the Kestrel into the hand unit. <b>Calibrate its compass</b> away from the "
          "rifle and the car (board 2.1). Set each unit's role once, and pair them. On the rifle, <b>set the "
          "level's zero</b> (board 2.5).",
          [shot(role(0), "The hand unit: Settings › Unit › This unit is"),
           shot(rifles(), "Its rifle, read from the Kestrel")],
          shot(set_zero(), "The gun unit, This unit is: On the rifle. Hold the angle to set the zero")),
    phase("2", "The stage brief", "At the stage, before the squad starts",
          "brief",
          "The brief gives everything the card needs: <b>A, 8 in at 400 yd; B, 8 in at 500 yd</b>; near then far; "
          "1:45. <b>Add target</b> twice and type each range as the brief gives it, in yards.",
          [shot(range_editor(), "Range: 1 yd a press, 10 yd held"),
           shot(range_unit(), "Settings › Stage › Range in")],
          ""),
    phase("3", "The walk-through", "Behind the line, while others shoot",
          "sight",
          "Find A and B with the binoculars. Then <b>hold the hand unit flat at chest height, screen up, and sight "
          "along its top edge</b> at each target, as with a compass; <b>Set</b>. That gives each target its "
          "direction and inclination. Nobody points a rifle.",
          [shot(aim(A), "Aim at A: 335°, level"), shot(aim(B), "Aim at B: 337°, 2° right of A")],
          ""),
    phase("4", "In the hole", "Two shooters before you",
          "kestrel",
          "Hold the Kestrel up into the wind: the hand unit reads its <b>speed, gust and the weather</b> "
          "(25 °C, 1015 hPa). Then <b>point the hand unit where the wind comes from</b> and Set: the same compass "
          "measured the targets, so its error cancels. <b>Overview</b> shows the stage from above as the unit now "
          "holds it: check it against what you see downrange.",
          [shot(wind_aim(), "From 310°: 11:00 on A's line"),
           shot(overview(), "Overview: A, B and the wind, downrange up")],
          ""),
    phase("5", "On deck", "Next to shoot",
          "send",
          "The card has both holds. One last look at the flags; if the wind changed, change it on the wind's page. "
          "Then <b>Send to the rifle</b>. The gun unit beeps twice: its dope card holds A and B. <b>Read the two "
          "holds and keep them in mind</b>: on the line the gun unit shows the level and the time only.",
          [shot(card_solved(), "The card: both holds, worked out"),
           shot(card_end_sent(), "Send: the holds of A and B, to the rifle")],
          shot(gun_dope(), "Received: its dope card holds A and B"), send=True),
    gun_phase("6", "The timer", "On deck, rifle in hand",
              "beep",
              "The match gives this stage <b>1:45</b>. On the gun unit, <b>swipe down</b> from the level to the timer. "
              "<b>Hold a preset</b> to change its time, here 1:30 to 1:45 by +5 s three times, then <b>Done</b>. "
              "<b>Tap 1:45</b>: the timer is armed, and the level comes back with the full bar. Then <b>dial A's "
              "holds on the turrets</b>: 1.7 up, 0.2 left.",
              [shot(timer_tile(["1:30", "2:00", "1:00"]), "Swipe down from the level: the three presets"),
               shot(kit.editor(None, "1:45", "-5 s", "+5 s"), "Hold 1:30: +5 s three times, Done"),
               shot(gun_run(("armed", 1.0, "1:45")), "Tap 1:45: armed, back on the level")]),
    gun_phase("7", "Shooter up", "Your run",
              "beep",
              "Rifle at port arms, 2 yd behind the barricade, magazine in, bolt back. <b>At the beep, press the gun "
              "unit's button</b>: two short beeps, and the time runs. At each position the level's colour shows the "
              "cant. A is dialled: aim at its centre. At B hold 0.8 up, on the stem; in a gust, 0.1 left as well (below). Three beeps at 30 s left, two at 20, one at 10; in the last 10 s "
              "the bar turns red, a short beep at 5, 4, 3 and 2 s and a long one at 1. If the officer stops you, a tap on the bar pauses it. <b>After the run</b>, "
              "a tap arms it again for the next stage, the turrets go back to zero, and the spotter clears the hand "
              "unit's card.",
              [shot(gun_run(("running", 0.5, "0:52"), "level_right", "2"), "Running: canted 2° right"),
               shot(gun_run(("last", 0.07, "0:07"), "level_level", "0"), "The last 10 s: the bar red"),
               shot(gun_run(("end", 0.0, "0:00"), "level_level", "0"), "The end: a tap arms it again")]),
)

COURSE = table(["", "Near-Far: the stage as the 2024 PRS rules give it"], [
    ["Targets", "A: an 8 in circle at 400 yd. B: an 8 in circle at 500 yd, less than 100 yd left or right of A"],
    ["Start", "2 yd behind the barricade, at port arms, magazine in, bolt back"],
    ["Fire", "At the beep, one round at A, then B, from each of the four positions, then one of the first three "
             "again: 5 positions, 10 rounds"],
    ["Time", "Set by the match; 90, 105 or 120 s are common. Here, 1:45"]], width=604, widths=[80, None])

INNER = (title(TITLE, "One shooter's stage from the brief to the last shot. The hand unit plans it: the ranges from the "
                      "brief, the directions by pointing the hand unit, the wind from the Kestrel, the holds worked out. "
                      "The gun unit, on the rifle, takes the holds and shows the level and the time. The rifle is never "
                      "pointed at a target before the beep.") +
         row(col(620, head("THE STAGE FROM ABOVE"), stage_from_above()),
             col(604, head("THE BARRICADE, FROM BEHIND"), barricade(), COURSE), gap=40) +
         row(col(1264, head("WHAT YOU CARRY"), EQUIPMENT), top=40) +
         lane_head() + "".join(PHASES) +
         row(col(400, head("THE HOLDS IN THE SCOPE"), reticle()),
             col(824, head("&nbsp;"),
                 note("<b>Dial the near one, hold the far one.</b> On deck, dial A's holds on the turrets, 1.7 up "
                      "and 0.2 left: A then sits in the centre. B is 0.8 higher (2.5 less 1.7) and needs the same "
                      "wind, so it goes on the 0.8 mark, on the stem. One hold to remember. With a first focal plane scope the "
                      "marks are in mil at every magnification; each circle is drawn at its true size: 8 in is 0.56 "
                      "mil at 400 yd and 0.44 mil at 500.", 0),
                 note("<b>Hold the gust.</b> B is 0.44 mil wide. The gust, 1 m/s more than the wind, moves the hold "
                      "by about 0.06 mil at A and 0.08 at B: rounded, A stays 0.2 and B goes from 0.2 to 0.3. In a gust, "
                      "A is unchanged and B takes 0.1 left as well."),
                 note(f"<b>The holds</b> are the resolver's, worked out on a unit for the rifle {RIFLE} "
                      f"({RIFLE_LINE}), 25 °C, a station pressure of 1015 hPa and 36 % humidity, the wind 1.5 m/s "
                      "gusting 2.5 from 310°: A 1.7 mil up, 0.2 left; B 2.5 up, 0.2 left (0.3 in a gust). The stage "
                      "is the 2024 PRS rules' skills stage, option 2 (Near-Far).")),
             gap=40, top=40))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--canvas", type=pathlib.Path, help="also write the canvas's .dc.html here")
    args = ap.parse_args()
    chrome = build.find_chrome()
    build.OUT.mkdir(exist_ok=True)
    html = build.OUT / f"{FILE}.html"
    png = build.OUT / f"{FILE}.png"
    html.write_text(build.page_html(TITLE, parts.page(TITLE, "auto", INNER)), encoding="utf-8")
    build.shoot(chrome, html, png, 6000)
    height = build.measure(png)
    root = parts.page(TITLE, f"{height}px", INNER)
    html.write_text(build.page_html(TITLE, root), encoding="utf-8")
    build.shoot(chrome, html, png, height)
    if args.canvas:
        args.canvas.mkdir(parents=True, exist_ok=True)
        (args.canvas / f"{CANVAS_NAME}.dc.html").write_text(build.canvas_html(TITLE, root, height), encoding="utf-8")
        (args.canvas / "sizes.json").write_text(json.dumps({FILE: height}, indent=1))
    print(FILE, height, png)


if __name__ == "__main__":
    main()
