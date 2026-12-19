"""ADR-035's boards: the planning station's screens (M5Stack Tab5, 1280 x 720, landscape), drawn with the user manual's
kit (docs/user_manual/tools) in the unit's parts, sizes and colours.

    python docs/developments_plans/ADR-035-planning_station/boards/station_boards.py [--canvas DIR]

Renders into docs/user_manual/build (not tracked), as the manual's build.py does; --canvas also writes each board's
.dc.html for the boards' canvas, with sizes.json. Python from the venv at the repo root.

The two screens are about as dense (the unit about 326 pixels to the inch, the Tab5 about 294), so the station uses the
unit's sizes in pixels: rows of 96 to 112 px, buttons of 122 px; IBM Plex Sans Condensed 24 to 48.

The match drawn is a rimfire match as a real matchbook lays one out (ten stages of 10 to 12 rounds in 120 s, targets
from 53 to 210 m, plates from 150 down to 50 mm), shot with a .22 rifle; the holds are drawn, not worked out."""
import argparse
import json
import math
import pathlib
import re
import sys

TOOLS = pathlib.Path(__file__).resolve().parents[3] / "user_manual" / "tools"
sys.modules.setdefault("station_boards", sys.modules[__name__])   # run as a script, still one module to import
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
# In the hand, about 40 cm (the owner, 2026-12-17), a critical word needs 16' (FAA displays standard): 31 px in IBM
# Plex Sans Condensed, the station's font (the owner, 2026-12-17). CAP is for what is not critical (10', 19 px).
CAP, BODY, VALUE, HOLD = 24, 32, 36, 48
FONT = "'IBM Plex Sans Condensed'"
PLEX = 0.88     # its letters' width against Montserrat's at the same size (0.80 to 0.85 measured), for wrapping


def plex_len(words, size):
    """A width in Plex, estimated with the Montserrat file the manual's tools measure with: its letters about 0.84 of
    Montserrat's, its figures all one width (0.54 of the size: tabular, so a 1 is as wide as an 8). Chrome checks after."""
    from screens import _font
    figures = sum(ch.isdigit() for ch in words)
    return _font(size).getlength("".join(ch for ch in words if not ch.isdigit())) * 0.84 + figures * 0.54 * size
FONT_LINK = ('<link href="https://fonts.googleapis.com/css2?family=IBM+Plex+Sans+Condensed:wght@500;600'
             '&amp;display=block" rel="stylesheet">')
TAG_BG = "#6b5000"                      # "look here": a filled tag, a shape as well as a colour
CAPTION = "#bdbdbd"
SOFT = "#e0e0e0"
AMBER = "#ffb300"
INFO_RING = "border-radius:22px"       # information: no fill and no outline, so it never looks pressed or picked
FOCUS_VISIBLE = False                   # the ring shows only while keys are pressed; the boards draw the station touched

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
# One look for each state, on every page (ADR-035, "One look for each state"):
#   the ring: the keyboard's place     the pale fill (CURRENT): where you are     a tick: chosen, in use, on
#   solid orange: the one main action   a yellow tag: look here                    red: can't be undone, asks first
CURRENT = "#4a3320"
LIGHT = [("#4a3320", "#fbd9bb"), ("#fffffe", "#ffffff"), ("#e0e0df", "#ffe9d9"), ("#424242", "#e2e2df"), ("#bdbdbd", "#5c5c5c"),
         ("#e0e0e0", "#2e2e2e"), ("#ff9800", "#b34d00"), ("#f57c00", "#d84f00"), ("#ffb300", "#8f5600"),
         ("#303033", "#c4c4c0"), ("#757575", "#9a9a96"), ("#8bc34a", "#2e7d32"), ("#6b5000", "#ffcf4d"),
         ("#121214", "#ffffff"), ("background:#000", "background:#f4f4f1")]


def set_theme(name):
    global THEME
    THEME = name


def themed(html_):
    if THEME != "light":
        return html_
    for dark, light in LIGHT:
        html_ = html_.replace(dark, light)
    return re.sub(r"#fff(?![0-9a-fA-F])", "#161616", html_)


# ---- the skins (ADR-028 on the unit; on the station, ADR-035 "Skins") ------------------------------------------------
# Standard, Claude and DeepSeek, as on the unit: each light colour above, by its role, to hers. The yellow tag (look
# here) and green (messages flowing) mean the same in every skin, so they stay; the keyboard drawn on 35.8 is the Tab5's
# own and keeps its colours. In her skin she says the station's one-line words beside her face (say_line), and her
# picture fills the main action where the page has nothing else to read (no match loaded).
SKIN = "standard"
EDITIONS = pathlib.Path(__file__).resolve().parents[3] / "user_manual" / "editions"
ROLES = ["#e2e2df", "#f4f4f1", "#fbd9bb", "#d84f00", "#c62828", "#161616", "#5c5c5c", "#b34d00", "#2e2e2e",
         "#9a9a96", "#9a9a9e", "#a8a8ad", "#c4c4c0", "#d8d8dc", "#6e6e73", "#55555a", "#3a3a3e", "#ffe9d9", "#ffffff",
         "#f6f6f4", "#c8c8cc"]
#        card       screen     current    main       danger     ink        caption    accent     soft
#        lines...                                                          th         frame      note       on-soft
#        panel      board      frame ring
SKINS = {
    "claude": dict(colours=["#f3e3cb", "#fffaf2", "#ffd2a3", "#c4603f", "#d9465f", "#2a2024", "#6e5a52", "#c8611e",
                            "#3d2f2c", "#a8907e", "#a8907e", "#a8907e", "#e0c9a8", "#ecd5b4", "#b4652c", "#6e5a52",
                            "#4a3a38", "#ffe9d9", "#fffdf8", "#fffaf2", "#f08a3c"],
                   face_field="#f0c27a", load_art="claude_tablet.png"),
    "deepseek": dict(colours=["#e3eaf7", "#f5f9ff", "#c9d8ff", "#4361f0", "#d9435f", "#1b2550", "#4f5d86", "#3651d6",
                              "#24305e", "#8fa2d8", "#8fa2d8", "#8fa2d8", "#b9c8f5", "#d6e0fb", "#3651d6", "#4f5d86",
                              "#2f3a66", "#dfe8ff", "#ffffff", "#f3f8ff", "#4d6bfe"],
                     face_field="#c8ecff", load_art="deepseek_tablet.png"),
}
HEX6 = re.compile(r"#[0-9a-fA-F]{6}(?![0-9a-fA-F])")


def set_skin(name):
    global SKIN
    SKIN = name


def skinned(html_):
    """A whole board in her skin: each role colour to hers, in one pass so no colour is mapped twice."""
    if SKIN == "standard":
        return html_
    table = dict(zip(ROLES, SKINS[SKIN]["colours"]))
    html_ = HEX6.sub(lambda m: table.get(m.group(0).lower(), m.group(0)), html_)
    return html_.replace(f"background:{table['#d84f00']}", f"background:{main_trim()},{table['#d84f00']}")


def main_trim():
    """Her trim on the main action, as on the unit's action buttons (ADR-026): the same drawing, in the corner."""
    sys.path.insert(0, str(EDITIONS))
    import girl_boards as gb                                                    # noqa: E402
    return gb.THEMES[SKIN]["trims"]["action"]


def face(expression, size, field=None):
    """Her face from her expression set (XiaomanHID's, cut round), its white paper her field colour; a data URI."""
    import base64
    import io
    from PIL import Image, ImageChops, ImageDraw
    img = Image.open(EDITIONS / "art" / "faces" / f"{SKIN}_{expression}.png").convert("RGB").resize(
        (2 * size, 2 * size), Image.LANCZOS)
    paper = None
    for ch in img.split():
        cut = ch.point(lambda v: 255 if v > 236 else 0)
        paper = cut if paper is None else ImageChops.multiply(paper, cut)
    img = Image.composite(Image.new("RGB", img.size, field or SKINS[SKIN]["face_field"]), img, paper)
    round_ = Image.new("L", img.size, 0)
    ImageDraw.Draw(round_).ellipse((0, 0, img.width - 1, img.height - 1), fill=255)
    img.putalpha(round_)
    buf = io.BytesIO()
    img.save(buf, "PNG")
    return "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode()


def picture(name, height):
    """Her picture as a sticker (the editions' cut), a data URI."""
    sys.path.insert(0, str(EDITIONS))
    import girl_boards as gb                                                    # noqa: E402
    return gb.sticker(name, height)


SMALL = []                               # words drawn under the floor on the screens of the board being drawn


def screen(inner):
    SMALL.extend(int(n) for n in re.findall(r"font-size:(\d+)px", inner) if int(n) < CAP)
    return themed(f'<div class="scr" style="position:relative;padding:0;width:{W}px;height:{H}px;border-radius:6px;'
                  f'background:#000;color:#fff">{inner}</div>')


def card(x, y, w, h, inner="", bg=GREY, ring=False, style="", focus=False, tap=True):
    """A filled shape: a button unless tap=False (a row read, not pressed). The board check holds a button to 96 px
    on its short side. focus marks the keyboard's place, drawn only while keys are in use (FOCUS_VISIBLE)."""
    r = "box-shadow:inset 0 0 0 3px #fff;" if ring else ""
    r = f"outline:4px solid {ORANGE};outline-offset:4px;" if focus and FOCUS_VISIBLE else r
    return box(x, y, w, h, inner, f"background:{bg};border-radius:22px;box-sizing:border-box;{r}{style}"
                                  f"{'--tap:1;' if tap else ''}")


def centred(label, size=BODY, colour="#fff", sub="", sub_colour="#fff", sub_size=CAP):
    s = (f'<div style="font-size:{sub_size}px;line-height:{round(sub_size * 1.2)}px;color:{sub_colour}">{sub}</div>'
         if sub else "")
    return (f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;justify-content:center;'
            f'text-align:center;gap:4px"><div style="font-size:{size}px;line-height:{round(size * 1.15)}px;'
            f'color:{colour}">{label}</div>{s}</div>')


def action(x, y, w, h, label, sub="", bg=MAIN, size=BODY, sub_colour=ON):
    sub_colour = ON_SOFT if sub_colour == SOFT else sub_colour
    return card(x, y, w, h, centred(label, size, ON, sub, sub_colour), bg)


def stacked(lines, pad=20, align="flex-start", gap=2):
    """Lines top to bottom, centred in the height: each (words, size, colour)."""
    body = "".join(f'<div style="font-size:{s}px;line-height:{round(s * 1.22)}px;color:{c};white-space:nowrap;'
                   f'overflow:hidden;text-overflow:ellipsis;max-width:100%">{t}</div>' for t, s, c in lines)
    return (f'<div style="height:100%;display:flex;flex-direction:column;justify-content:center;align-items:{align};'
            f'padding:0 {pad}px;box-sizing:border-box;gap:{gap}px">{body}</div>')


def tag(words, size=BODY, pad=12):
    """Look here: a filled yellow tag, so a warning is a shape and not only a colour. Critical, so never under BODY."""
    size = max(size, BODY)
    return (f'<span style="display:inline-block;background:{TAG_BG};color:#fff;border-radius:10px;padding:0 {pad}px;'
            f'font-size:{size}px;line-height:{round(size * 1.25)}px;white-space:nowrap">{words}</span>')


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


LIVE = "#8bc34a"                        # messages flowing on a link: the one use of green (light theme: #2e7d32)
OFF = CAPTION                           # a link not connected: the caption grey, dark enough in sun


def link_line(name, state):
    """A link's state, a colour and a shape (never colour alone): not connected, grey with a slash; connected and
    quiet, orange; messages flowing, green with two waves, steady."""
    c = {"off": OFF, "quiet": ORANGE, "live": LIVE}[state]
    icon = rail_icon("bluetooth", c)
    if state == "off":
        icon += f'<path d="M3 3 L21 21" stroke="{c}" stroke-width="2.6" stroke-linecap="round"></path>'
    waves = (f'<svg width="14" height="26" viewBox="0 0 14 26" aria-hidden="true" style="display:block">'
             f'<path d="M2 8 Q6 13 2 18 M7 5 Q13 13 7 21" fill="none" stroke="{c}" stroke-width="2.4" '
             f'stroke-linecap="round"></path></svg>' if state == "live" else '<div style="width:14px"></div>')
    words = CAPTION if state == "off" else "#fff"
    return (f'<div style="display:flex;align-items:center;gap:4px;height:36px">{_svg(26, icon)}{waves}'
            f'<div style="font-size:{CAP}px;line-height:28px;color:{words};margin-left:4px">{name}</div></div>')


def rail(current, lost=(), battery=82, live=("Kestrel",), links=("Rifle", "Kestrel")):
    """The station's parts, always on the left; the one you are in filled. Under them, the links and the battery:
    information, not buttons. Each link by its icon's colour and shape; the battery a tag when low."""
    out = []
    for i, (kind, label) in enumerate(RAIL):
        inner = (f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;'
                 f'justify-content:center;gap:10px">{_svg(40, rail_icon(kind))}'
                 f'<div style="font-size:{BODY}px;line-height:36px">{label}</div></div>')
        out.append(card(EDGE, EDGE + i * (122 + GAP), RAIL_W, 122, inner, CURRENT if kind == current else GREY))

    state = lambda n: "off" if n in lost else "live" if n in live else "quiet"
    shown = tag(f"{battery}%", CAP, pad=8) if battery <= 15 else f'<div style="font-size:{CAP}px;line-height:28px">{battery}%</div>'
    lines = ("".join(link_line(n, state(n)) for n in links) +
             f'<div style="display:flex;align-items:center;gap:4px;height:36px">{_svg(26, rail_icon("battery"))}'
             f'<div style="width:14px"></div><div style="margin-left:4px">{shown}</div></div>')
    top = 704 - 36 * (len(links) + 1) if len(links) > 2 else 590      # a third link (the timer) sits higher
    out.append(box(EDGE + 4, top, RAIL_W - 4, 704 - top, lines))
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


def say_line(x, y, w, words, h=48):
    """A line of caption words on a screen: information, so no fill. In a girl's skin she says it: her face beside
    the words, which keep their size and colour."""
    her = ""
    if SKIN != "standard":
        her = (f'<img src="{face("smile", 44)}" width="44" height="44" style="flex:none;margin-right:12px;'
               f'border-radius:50%;box-shadow:0 0 0 2px #b34d00">')
    return box(x, y, w, h, f'<div style="height:100%;display:flex;align-items:center;font-size:{CAP}px;'
                           f'line-height:30px;color:{CAPTION}">{her}<div>{words}</div></div>')


def head2(label):
    """A note's heading after another note: the manual's heading with room above it."""
    return f'<div style="margin-top:22px">{head(label)}</div>'


def match_head(name, stages, rounds, beyond=0, checks=0):
    """The match's page header: its name whole (two lines when long), and under it the stages, the rifle and the wind
    in use; the rifle tagged when it can't reach some stages. Load a match beside, tagged with what the file lacks."""
    from screens import text_lines, _font
    w = CW - 220 - GAP
    if plex_len(name, BODY) <= w * 0.85:
        size, lines = 32, 1
    else:
        size, lines = 28, 2
        if text_lines(name, BODY, w * 0.8 / PLEX) > 2:                   # a margin: Chrome wraps sooner than the estimate
            cut = name.split(" ")
            while cut and text_lines(" ".join(cut) + "…", BODY, w * 0.8 / PLEX) > 2:
                cut.pop()
            name = " ".join(cut) + "…"
    lh = round(size * 1.18) if lines == 1 else 31          # two lines and a tagged line fill the 96 px whole
    rifle = (RIFLE, tag(f"{RIFLE} can't reach {beyond} stage{'s' if beyond > 1 else ''}")) if beyond else (RIFLE, RIFLE)
    parts = [(f"{stages} stages",) * 2, rifle, (f"wind {WIND[0]:.1f} / {WIND[1]:.1f} m/s from {WIND[2]}°",) * 2]
    if rounds:
        parts.append((f"{rounds} rounds",) * 2)
    # the tag is at the body size, the rest at the caption's; what goes first is the last that is not the tag
    wide = lambda ps: sum(plex_len(a + " can't reach 00 stages", BODY) + 24 if a == RIFLE and beyond
                          else plex_len(a, CAP) for a, _ in ps) + plex_len(" • ", CAP) * (len(ps) - 1)
    while len(parts) > 1 and wide(parts) > w:
        parts.pop(max(i for i, (a, _) in enumerate(parts) if not (a == RIFLE and beyond)))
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

# number, name, ranges (m), where it stands ("drops": its drops ready, its targets still to aim at its walk). The rifle holds one stage: exactly one is "on"; the ones before it were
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
        return tag("Ranges?")                  # what the stage lacks, as a target row says "Range?"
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
             f'<div style="flex:none;line-height:40px;white-space:nowrap">{state_words(state, time, ranges)}</div></div>')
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
              note("<b>Enter</b> opens the next stage to shoot, named on the line along the bottom; with keys "
                   "pressed, the ring shows which, and the arrows move it.")),
          col(400, head("WHERE IT STANDS"),
              note("<b>Drops ready</b>: its ranges in and its drops worked out, its targets still to aim at its "
                   "walk, the wind taken on T1's line until then; before the walks, that is most stages, so it is "
                   "words, not a tag. It can be sent as it is. <b>Ready</b>: aimed too. <b>On the rifle</b>: the one stage the rifle holds now. <b>Sent</b> and when, drawn "
                   "quieter: shot and done. A tag says look here: <b>Send again</b> under On the rifle when the wind "
                   "moved its holds since, <b>Ranges?</b> when the matchbook gave none (what it lacks, as a target row says Range?).")),
          col(400, head("WORKED OUT WITH"),
              note("The rifle in use and the wind in use, with where each comes from. A stage not yet sent "
                   "follows them; a stage sent keeps what it was sent with."),
              head2("THE MATCH"),
              note("Comes from a match file (35.6): the matchbook, as a person or an agent copied it.")), gap=40))


# ---- 35.2 a stage: the dope, the matchbook's words, and the step to the rifle -----------------------------------------

PORT = [("T1", 113, 150), ("T2", 113, 125), ("T3", 113, 100), ("T4", 113, 75), ("T5", 113, 50)]
PORT_BRIEF = ("At the start signal, go to the first position and shoot the largest plate twice. At each next "
              "position, shoot the next smaller plate twice, ten rounds in all.")
PORT_T1 = 200                           # Port holes' T1, a bearing: the wind's clock is taken on its line
CARD_ROWS = 12                          # the rifle's dope card: 10, 12 (its default) or 15 rows, named A, B, C...
COLS = [("Rifle", 76), ("Target", 100), ("Range", 128), ("Size", 116), ("Drop", 120), ("Wind", 216)]
TABLE_W = sum(w for _, w in COLS)
ROW0, ROW_STEP, ROW_H = 224, 80, 72


def wind_words(t1=PORT_T1):
    """The stage's wind as the unit's card gives it before targets are aimed: the clock on T1's line."""
    return f"Wind {WIND[0]:.1f} / {WIND[1]:.1f} m/s from {unit_clock(WIND[2] - t1)} at T1"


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


WORKING = (' <span style="letter-spacing:2px">•<span style="opacity:.55">•</span><span style="opacity:.25">•'
           '</span></span>')            # work under way: three dots that run (35.11); never a fill


def send_action(x, y, w, state="send", time="08:42", moved="0.2"):
    """The stage's step to the rifle, in each of its states. A Send lands only when Pull is pressed on the rifle, so
    the waiting is drawn; the rifle's link down is said in the action's place."""
    if state == "wind":
        return card(x, y, w, 96, centred("Wind", BODY, ON, "then Send", ON_SOFT, CAP), MAIN, focus=True)
    if state == "send":
        return card(x, y, w, 96, centred("Send to the rifle", BODY, ON, "then Pull on the rifle", ON_SOFT, CAP),
                    MAIN, focus=True)
    if state == "waiting":
        return card(x, y, w, 96, centred("Waiting for Pull" + WORKING, BODY, "#fff", "press Pull on the rifle", CAPTION,
                                         CAP))
    if state == "on":
        return card(x, y, w, 96, centred(f"{CHECK} On the rifle".replace("<svg", '<svg style="display:inline;'
                                                                         'vertical-align:-3px"'),
                                         28, "#fff", f"since {time}", CAPTION, CAP))
    if state == "again":
        return card(x, y, w, 96, centred("Send again", BODY, ON, f"holds moved {moved}", ON_SOFT, CAP),
                    MAIN, focus=True)
    return card(x, y, w, 96, centred(tag("Rifle not connected", CAP), CAP, sub="Try again", sub_colour="#fff",
                                     sub_size=BODY))


def stage_header(title_, sub, plan_words="no plan yet", state="send"):
    tw = CW - 96 - 220 - 300 - 3 * GAP
    return (back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, title_, sub, w=tw) +
            card(X0 + CW - 300 - GAP - 220, EDGE, 220, 96, centred("How to shoot", BODY, sub=plan_words,
                                                                   sub_colour=CAPTION, sub_size=CAP)) +
            send_action(X0 + CW - 300, EDGE, 300, state))


def wind_line(y, rows_used, now=None):
    """What the dope is worked out from, the shooter's way: the wind from the clock, the rifle, the weather's age;
    on the right, how much of the rifle's card the stage takes. A wind that moved since Send is a tag."""
    left = (f'<span style="font-size:{BODY}px">{wind_words()}</span>'
            f'<span style="font-size:{CAP}px;color:{CAPTION}"> • {RIFLE} • the last 2 min</span>')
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


def table_row(x, y, h, letter, tid, r, size_mm):
    """A target's dope: its row on the rifle, its name, range and plate in mil, then the holds, biggest."""
    e, w_, g = holds_text(r)
    wind = f'{w_}<span style="font-size:{BODY}px;color:{CAPTION}"> /{g}</span>'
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
    return card(x, y, TABLE_W, h, "", tap=False) + "".join(out)


def brief_preview(x, y, w, h, brief, extra=""):
    """The course of fire's first lines, as a button: the whole of it is a page of its own (most briefs are several
    times what fits here)."""
    inner = (f'<div data-clip style="position:absolute;left:20px;top:14px;width:{w - 40}px;'
             f'height:{(h - 72) // 32 * 32}px;'
             f'overflow:hidden;font-size:{CAP}px;line-height:32px;color:{SOFT}">'
             f'<span style="color:{CAPTION}">Course of fire</span><br>{brief}{extra}</div>'
             f'<div style="position:absolute;left:20px;bottom:12px;width:{w - 40}px;font-size:{CAP}px;'
             f'line-height:36px;text-align:right">Read it whole</div>')
    return card(x, y, w, h, inner)


def matchbook_column(x, y, w, h, brief, extra=""):
    """The matchbook's words, and what is done to the matchbook: its Targets (35.3) and Change."""
    bh = h - 96 - GAP
    out = brief_preview(x, y, w, bh, brief, extra)
    bw = (w - GAP) // 2
    out += card(x, y + bh + GAP, bw, 96, centred("Targets", BODY, sub="range, aim", sub_colour=CAPTION))
    out += card(x + bw + GAP, y + bh + GAP, bw, 96, centred("Change", BODY, sub="the stage", sub_colour=CAPTION,
                                                            sub_size=CAP))
    return out


STAGE_KEYS = [("Enter", "send to the rifle"), ("↑ ↓", "targets"), ("Tab", "the next part"), ("Esc", "the match")]


def stage_screen(state="send", now=None, lost=(), battery=82):
    """The dope in the matchbook's columns, with each target's row on the rifle; the course of fire beside it."""
    letters, used = rifle_rows(PORT)
    rows = table_head(X0, 192) + "".join(table_row(X0, ROW0 + i * ROW_STEP, ROW_H, letters[i], *t)
                                         for i, t in enumerate(PORT))
    bx = X0 + TABLE_W + GAP
    return screen(rail("match", lost, battery) + stage_header("Stage 4 • Port holes", "10 rounds • 120 s", state=state) +
                  wind_line(136, used, now) + rows +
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
    """The stage's step to the rifle in each of its states, as drawn in the header's corner."""
    cells = [("wind", "No wind at all yet"), ("send", "Whole, not on the rifle"),
             ("waiting", "Sent: taken on Pull"), ("on", "On the rifle"), ("again", "On the rifle, wind moved"),
             ("nolink", "The rifle's link down")]
    out = ""
    for i, (st, cap) in enumerate(cells):
        x, y = (i % 4) * 320, (i // 4) * 120
        out += (f'<div style="position:absolute;left:{x}px;top:{y}px;width:300px;font:600 14px Inter,sans-serif;'
                f'color:#55555a">{cap}</div>')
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
                   "width in mil. Over them, what they are worked out from, the wind given as the unit gives it: the "
                   "clock at T1. Each target's own clock is on its row in 35.3."),
              note("<b>Rifle</b> is each target's row on the rifle's card, A, B, C, as the shooter will read it "
                   "under the clock. Targets with the same holds share a row: Port holes' five plates at 113 m "
                   "are one row. The line says how many rows of the card's 12 the stage takes. With a plan, the "
                   "rifle carries the plan's holds, and the rows follow them (35.10).")),
          col(400, head("THE STEP TO THE RIFLE"),
              note("A stage goes to the rifle whole or not at all: while it lacks a range or the wind, the corner is "
                   "that step, in orange (<b>Find ranges</b>, <b>Wind</b>), so no \"?\" ever reaches the rifle, "
                   "where a blank would read as no hold. With no Kestrel and nothing typed, <b>Wind</b> opens the "
                   "stage's wind (35.3). Targets not yet aimed are taken on T1's line, as on the unit."),
              note("<b>Send to the rifle</b> readies the stage; the rifle takes it when Pull is pressed on it, "
                   "and the corner says so until then. The rifle holds one stage: the one on it says <b>On the "
                   "rifle</b>, and the others are done or still to send."),
              note("A stage not yet sent follows the wind in use. Once sent, its holds are fixed; when the wind "
                   "moves them by 0.1 mil or more, the corner becomes <b>Send again</b>. With the rifle's link "
                   "down, the corner says so in place of Send, and is <b>Try again</b>: the station reaches for the "
                   "rifle at once, as soon as it is awake.")),
          col(400, head("THE MATCHBOOK'S PART"),
              note("The course of fire as printed, its first lines a button: <b>Read it whole</b> opens it "
                   "across the screen. Of 450 stages in 48 real matchbooks, 47 fit beside the table; all fit the "
                   "page."),
              note("What is done to the matchbook: its <b>Targets</b>, each one's range and direction (35.3), and "
                   "<b>Change</b> the stage when the match director does (35.7). The table is for reading; ranges "
                   "are typed and aimed on 35.3's rows."),
              note("<b>How to shoot</b> is the shooter's plan for the stage, what is dialled and what is held "
                   "(35.10).")), gap=40))


# ---- 35.3 the stage's targets: the unit's resolver, at the station's size ---------------------------------------------

# Stage 9's racks, left to right: (target, range or None where the matchbook gave none, bearing or None, how the
# bearing was found: "aimed" or "typed", inclination when aimed). Bearings are magnetic, as the unit shows them.
KYL = [("T1", 110, 232, "aimed", 2), ("T2", 135, 244, "typed", None), ("T3", 160, None, None, None),
       ("T4", None, None, None, None)]
REF = 232                               # T1, the first aimed: down the range on From above, as on the unit
ROWS3 = 128, 104, 96                    # the rows: top, step, height (a glove's 8 mm and more)
LW3 = 560
KX3, KW3 = X0 + LW3 + GAP, CW - LW3 - GAP
NORTH_WORDS = "rifle • 4 min ago"
CURSOR = f'<span style="color:{ORANGE}">|</span>'


def unit_clock(rel):
    """Where the wind is from against a target's line, as the unit says it: 0:30 steps, 12:00 down the range."""
    h, half = divmod(round((rel % 360) / 15) % 24, 2)
    return f"{12 if h == 0 else h}:{'30' if half else '00'}"


def target_holds(r, brg):
    """The drawn drop, and the wind hold for the wind across this target's line (on T1's line when not aimed)."""
    cross = math.sin(math.radians(WIND[2] - (brg if brg is not None else REF)))
    return f"{elev(r):.1f}", f"{'R' if cross >= 0 else 'L'}{wind_hold(r, WIND[0] * abs(cross)):.1f}"


def target_row(x, y, w, h, t, current=False, typing=None, north=True):
    tid, r, brg, how, _ = t
    rng = f"{typing}{CURSOR} m" if typing is not None else f"{r} m" if r else tag("Range?", CAP)
    if brg is None:
        where, how = "", "not aimed"
    elif north:
        where = f" • {brg}°"
    else:
        d = brg - REF
        where, how = "", ("T1's line" if d == 0 else f"{abs(d)}° {'right' if d > 0 else 'left'} of T1")
    clock_ = unit_clock(WIND[2] - (brg if brg is not None else REF))
    second = f"{how} • Wind {clock_}" if r else how
    holds = ""
    if r:
        e, wh = target_holds(r, brg)
        holds = (f'<div style="font-size:{VALUE}px;line-height:40px;text-align:right;white-space:nowrap">'
                 f'{e}&nbsp;&nbsp;{wh}</div>')
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;gap:16px;box-sizing:border-box">'
             f'<div style="font-size:{VALUE}px;line-height:40px;width:56px">{tid}</div>'
             f'<div style="flex:1;min-width:0">{stacked([(rng + where, BODY, "#fff"), (second, CAP, CAPTION)], pad=0)}'
             f'</div>{holds}</div>')
    return card(x, y, w, h, inner, CURRENT if current else GREY, focus=current)


def field_row(x, y, w, h, caption, value, current=False, typing=False, sub=""):
    shown = f"{value}{CURSOR}" if typing else value
    right = stacked([(shown, VALUE, "#fff")] + ([(sub, CAP, CAPTION)] if sub else []), pad=0, align="flex-end")
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;box-sizing:border-box;'
             f'justify-content:space-between;gap:16px"><div style="font-size:{BODY}px;white-space:nowrap">{caption}'
             f'</div><div style="min-width:0">{right}</div></div>')
    return card(x, y, w, h, inner, CURRENT if current else GREY, focus=current)


def from_above(w, h, targets=KYL, needle=None, north=True):
    """The stage from above, down T1's line, as the unit's From above: each target with a direction, the wind, north.
    A needle is the station's live direction while aiming."""
    cx, cy = w / 2, h - 30
    known = [t for t in targets if t[1] and t[2] is not None]
    far = max([t[1] for t in known] + ([needle[1]] if needle else []))
    s = (h - 84) / far

    def pt(r, brg):
        a = math.radians(brg - REF)
        return cx + r * s * math.sin(a), cy - r * s * math.cos(a)
    out = [f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block">']
    a = math.radians(WIND[2] - REF)                     # the wind, coming in towards the shooter
    x1, y1 = cx + 250 * math.sin(a), cy - 250 * math.cos(a)
    x2, y2 = cx + 150 * math.sin(a), cy - 150 * math.cos(a)
    hx, hy = math.sin(a), -math.cos(a)
    out.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{ORANGE}" stroke-width="5" '
               f'stroke-linecap="round"></line>'
               f'<path d="M{x2:.1f} {y2:.1f} L{x2 + 22 * hx - 11 * hy:.1f} {y2 + 22 * hy + 11 * hx:.1f} '
               f'L{x2 + 22 * hx + 11 * hy:.1f} {y2 + 22 * hy - 11 * hx:.1f} Z" fill="{ORANGE}"></path>')
    for tid, r, brg, _, _ in known:
        x, y = pt(r, brg)
        out.append(f'<line x1="{cx}" y1="{cy}" x2="{x:.1f}" y2="{y:.1f}" stroke="#303033" stroke-width="2"></line>'
                   f'<circle cx="{x:.1f}" cy="{y:.1f}" r="9" fill="#fff"></circle>'
                   f'<text x="{x - 14:.1f}" y="{y - 16:.1f}" fill="#fff" font-size="24" text-anchor="middle">{tid}</text>')
    if needle:
        tid, r, brg = needle
        x, y = pt(r * 1.08, brg)
        out.append(f'<line x1="{cx}" y1="{cy}" x2="{x:.1f}" y2="{y:.1f}" stroke="#fff" stroke-width="4" '
                   f'stroke-dasharray="12 8"></line>'
                   f'<text x="{x + 16:.1f}" y="{y + 4:.1f}" fill="#fff" font-size="24">{tid}</text>')
    out.append(f'<circle cx="{cx}" cy="{cy}" r="12" fill="#fff"></circle>')
    if north:
        n = math.radians(-REF)
        nx, ny, sx, sy = 52 + 26 * math.sin(n), 64 - 26 * math.cos(n), 52 - 26 * math.sin(n), 64 + 26 * math.cos(n)
        out.append(f'<line x1="{sx:.1f}" y1="{sy:.1f}" x2="{nx:.1f}" y2="{ny:.1f}" stroke="{CAPTION}" stroke-width="4" '
                   f'stroke-linecap="round"></line><circle cx="{nx:.1f}" cy="{ny:.1f}" r="6" fill="{CAPTION}"></circle>'
                   f'<text x="{52 + 50 * math.sin(n):.1f}" y="{64 - 50 * math.cos(n) + 8:.1f}" fill="{CAPTION}" '
                   f'font-size="24" text-anchor="middle">N</text>')
    out.append('</svg>')
    return "".join(out)


def panel(x, y, w, h, draw):
    """A picture of the stage (From above, the wind's ring): on its own surface with a thin edge, so it stands out from
    the page and never looks like a button or a choice. draw(w, h) gives the picture for the inside."""
    return box(x, y, w, h, draw(w - 4, h - 4), "background:#121214;border:2px solid #303033;border-radius:22px;"
                                               "box-sizing:border-box;overflow:hidden")


def north_button(x, y, north=True):
    sub = NORTH_WORDS if north else tag("not set", CAP)
    return card(x, y, 248, 96, stacked([("North", BODY, "#fff"), (sub, CAP, CAPTION)]))


def targets_left(open_=1, typing="135", north=True):
    top, step, h = ROWS3
    out = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Targets • Stage 9", "3 plate KYL", w=LW3 - 96 - GAP)
    for i, t in enumerate(KYL):
        out += target_row(X0, top + i * step, LW3, h, t, current=i == open_, typing=typing if i == open_ else None,
                          north=north)
    return out + field_row(X0, top + 4 * step, LW3, h, "Wind", f"{WIND[0]:.1f} / {WIND[1]:.1f} m/s",
                           sub=f"from {WIND[2]}°" if north else f"from {unit_clock(WIND[2] - REF)} at T1")


def typed_field(words, value, button="Keypad"):
    """What is being typed, big, and beside it the button that opens or closes the screen's keypad."""
    return (box(KX3, EDGE, KW3 - 196, 96, stacked([(words, CAP, CAPTION), (value, 40, "#fff")], pad=20), INFO_RING) +
            card(KX3 + KW3 - 180, EDGE, 180, 96, centred(button, BODY)))


TARGET_KEYS = [("Enter", "keep it, next"), ("A", "aim"), ("↑ ↓", "targets"), ("Esc", "back")]


def targets_screen():
    """On the keyboard: a range typed into the open target; its direction, aimed or typed, below; From above."""
    t = KYL[1]
    direction = field_row(KX3, 128, KW3 - 160 - GAP, 96, "Direction", f"{t[2]}°", sub=t[3])
    aim = card(KX3 + KW3 - 160, 128, 160, 96, centred("Aim", BODY))
    pic = panel(KX3, 240, KW3, 288, from_above) + north_button(KX3, 544)
    nxt = action(KX3 + 248 + GAP, 544, KW3 - 248 - GAP, 96, "Next", "then T3", size=30)
    return screen(rail("match") + targets_left() + typed_field("T2 • Range", f"135{CURSOR} m") + direction + aim +
                  pic + nxt + key_strip(X0, 656, CW, TARGET_KEYS))


def targets_keypad_screen():
    """The keyboard not answering: the screen's keypad takes the right side, and the line along the bottom says why."""
    warn = box(X0, 656, CW, 48, f'<div style="height:100%;display:flex;align-items:center">'
                                f'{tag("Keyboard not answering: the keypad is on until it answers")}</div>')
    return screen(rail("match") + targets_left() + typed_field("T2 • Range", f"135{CURSOR} m", "Close") +
                  keypad(KX3, 128, KW3, kh=112) + warn)


def aim_screen(north=True):
    """Aiming at a target: the station upright, its back to the target. The live direction and inclination, the
    needle on From above; Set keeps them."""
    lw = 440
    head_ = (back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Aim at T3", "160 m", w=CW - 96 - 300 - 2 * GAP) +
             action(X0 + CW - 300, EDGE, 300, 96, "Set", size=30))
    big = f"256°" if north else "24° right of T1"
    read = (box(X0, 128, lw, 160, stacked([("Direction", CAP, CAPTION), (big, HOLD if north else VALUE, "#fff")]),
                INFO_RING) +
            box(X0, 304, lw, 160, stacked([("Inclination", CAP, CAPTION), ("2° up", VALUE, "#fff")]), INFO_RING))
    px, pw = X0 + lw + GAP, CW - lw - GAP
    shown = KYL if north else [t for t in KYL if t[3] == "aimed"]     # a typed bearing needs north to be placed
    pic = panel(px, 128, pw, 512, lambda w, h: from_above(w, h, shown, needle=("T3", 160, 256), north=north))
    return screen(rail("match") + head_ + read + pic + key_strip(X0, 656, CW, [("Enter", "set"), ("Esc", "cancel")]))


def wind_ring(w, h, picked=2):
    """Where the wind is from, as the clock at T1: a ring round the shooter, T1's line at 12. The ring
    is the control: a tap or a drag at the side the flags blow from; the arrows step 0:30. The wind's arrow, in the
    wind's colour, comes in from the hour picked."""
    cx, cy, ro, band = w / 2, h / 2, min(w, h) / 2 - 20, 96
    ri, rm = ro - band, ro - band / 2
    out = [f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block">',
           f'<path d="M{cx - ro} {cy} A{ro} {ro} 0 1 0 {cx + ro} {cy} A{ro} {ro} 0 1 0 {cx - ro} {cy} Z '
           f'M{cx - ri} {cy} A{ri} {ri} 0 1 1 {cx + ri} {cy} A{ri} {ri} 0 1 1 {cx - ri} {cy} Z" fill="{GREY}" '
           f'fill-rule="evenodd"></path>']
    out.append(f'<line x1="{cx}" y1="{cy}" x2="{cx}" y2="{cy - ri + 14}" stroke="#fff" stroke-width="3" '
               f'stroke-dasharray="10 8"></line><text x="{cx + 14}" y="{cy - ri + 40}" fill="#fff" '
               f'font-size="24">T1</text>')               # T1's line: 12 o'clock
    a = math.radians(picked * 30)
    hx, hy = math.sin(a), -math.cos(a)
    x1, y1, x2, y2 = cx + (ri - 6) * hx, cy + (ri - 6) * hy, cx + 44 * hx, cy + 44 * hy
    out.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{ORANGE}" stroke-width="6" '
               f'stroke-linecap="round"></line>'
               f'<path d="M{x2:.1f} {y2:.1f} L{x2 + 24 * hx - 12 * hy:.1f} {y2 + 24 * hy + 12 * hx:.1f} '
               f'L{x2 + 24 * hx + 12 * hy:.1f} {y2 + 24 * hy - 12 * hx:.1f} Z" fill="{ORANGE}"></path>'
               f'<circle cx="{cx}" cy="{cy}" r="11" fill="#fff"></circle>')
    for hr in range(1, 13):
        a = math.radians(hr * 30)
        x, y = cx + rm * math.sin(a), cy - rm * math.cos(a)
        out.append(f'<text x="{x:.1f}" y="{y + 11:.1f}" fill="#fff" font-size="{VALUE}" text-anchor="middle">{hr}'
                   f'</text>')
    out.append('</svg>')
    return "".join(out)


def wind_page():
    """The unit's wind page: a speed, a gust, and where it is from: typed as a bearing, aimed into, read from the
    Kestrel, or the clock at T1."""
    lw = LW3
    top, step, h = ROWS3
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Wind • Stage 9", w=lw - 96 - GAP)
    rows = (field_row(X0, top, lw, h, "Wind", "2.0 m/s") + field_row(X0, top + step, lw, h, "Gust", "3.5 m/s") +
            field_row(X0, top + 2 * step, lw, h, "From", f"290{CURSOR}°", current=True) +
            card(X0, top + 3 * step, lw, h, centred("Aim into the wind", BODY)) +
            card(X0, top + 4 * step, lw, h, centred("Read the Kestrel", BODY)))
    at = box(KX3, EDGE, KW3, 96, stacked([("at T1", CAP, CAPTION), ("from 2:00", VALUE, "#fff")], pad=20),
             INFO_RING)
    keys = [("0 … 9", "a bearing"), ("← →", "0:30 round the clock"), ("Enter", "keep it"), ("Esc", "back")]
    return screen(rail("match") + head_ + rows + at + panel(KX3, 128, KW3, 512, wind_ring) +
                  key_strip(X0, 656, CW, keys))


def north_page():
    """North, for the station has no compass: lined up with the rifle, or a bearing given to the way it points."""
    top, step, h = ROWS3
    head_ = (back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "North", NORTH_WORDS, w=LW3 - 96 - GAP) +
             action(X0 + CW - 300, EDGE, 300, 96, "Set", size=30))
    line_up = card(X0, top, LW3, h, f'<div style="height:100%;display:flex;align-items:center;justify-content:'
                                    f'space-between;padding:0 20px;box-sizing:border-box"><div style="font-size:'
                                    f'{BODY}px">Line up with the rifle</div>{CHECK}</div>')
    this_way = field_row(X0, top + step, LW3, h, "This way is", f"0{CURSOR}°", current=True)
    pic = panel(KX3, 128, KW3, 512, from_above)
    keys = [("0 … 9", "a bearing"), ("Enter", "set"), ("Esc", "back")]
    return screen(rail("match") + head_ + line_up + this_way + pic + key_strip(X0, 656, CW, keys))


B3_TITLE = "35.3 The stage's targets"
def B3():
    """Board 35.3, drawn in the theme set when it is called."""
    return (title(B3_TITLE, "The unit's resolver at the station's size: each target's range and direction, typed on "
                            "paper or aimed in the field; the wind; north.") +
      row(col(1280, head("THE TARGETS, ON THE KEYBOARD"), targets_screen()), top=28) +
      row(col(1280, head("AIMING"), aim_screen()), top=32) +
      row(col(1280, head("THE WIND"), wind_page()), top=32) +
      row(col(1280, head("NORTH"), north_page()), top=32) +
      row(col(1280, head("BEFORE NORTH IS SET"), aim_screen(north=False)), top=32) +
      row(col(1280, head("THE KEYBOARD NOT ANSWERING: THE SCREEN'S KEYPAD"), targets_keypad_screen()), top=32) +
      row(col(400, head("THE TARGETS"),
              note("The unit's target card: each target's range, direction and the wind on its line, and its holds. "
                   "<b>typed</b> or <b>aimed</b> says how the direction was found; an aim replaces a typed one. "
                   "Not aimed, a target is taken on T1's line, as on the unit."),
              note("Digits type into the open field: the range, then, after <b>Enter</b>, the direction. "
                   "<b>Next</b> keeps it and opens the next target.")),
          col(400, head("FROM ABOVE"),
              note("Down T1's line, as the unit's: each target with a direction, the wind, north. A typed number or "
                   "an aim lands on it at once."),
              head2("AIMING"),
              note("The station upright, its back to the target. <b>Set</b> keeps the direction and the "
                   "inclination. Turns between targets come from the station's gyroscope, as the unit's do.")),
          col(400, head("NORTH"),
              note("Bearings as on the unit: magnetic. The station has no compass, so north is given: "
                   "<b>Line up with the rifle</b>, the station beside it pointing the same way, takes the unit's "
                   "heading; <b>This way is</b> takes a bearing for the way the station points (0 at north, or "
                   "T1's bearing read off the unit). Until then, directions count from T1 and From above has no N."),
              note("The GNSS module's compass, once fitted, is a third way."),
              head2("KEPT APART FROM THE MATCHBOOK"),
              note("Ranges, directions and north found here are kept beside the match file.")),
          gap=40))


def keypad(x, y, w, kh=104, main=True):
    """The screen's number keys; Next is the main action unless the screen has its own (main=False)."""
    kw = (w - 2 * GAP) // 3
    keys = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "Clear", "0", "Next"]
    out = []
    for i, k in enumerate(keys):
        kx, ky = x + (i % 3) * (kw + GAP), y + (i // 3) * (kh + GAP)
        if k == "Next" and main:
            out.append(action(kx, ky, kw, kh, "Next", size=30))
        else:
            out.append(card(kx, ky, kw, kh, centred(k, 40 if k.isdigit() else BODY)))
    return "".join(out)

# ---- 35.4 weather and wind -------------------------------------------------------------------------------------------

def value_row(x, y, w, h, caption, value, source=None):
    """A value of the weather. Its source is said once for the page; a value is marked only where it differs."""
    mark = f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{source}</div>' if source else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;padding:0 20px;'
             f'box-sizing:border-box"><div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{caption}</div>'
             f'<div style="text-align:right"><div style="font-size:32px;line-height:38px">{value}</div>{mark}</div>'
             f'</div>')
    return card(x, y, w, h, inner)


def choice(x, y, w, h, label, picked=False, size=BODY):
    """One of a set: the chosen one has a tick, a shape and not only a colour; the fill stays grey, as the pale fill
    means where you are and orange the main action."""
    tick = f'<div style="flex:none">{CHECK}</div>' if picked else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;justify-content:center;gap:12px;'
             f'font-size:{size}px;white-space:nowrap">{tick}{label}</div>')
    return card(x, y, w, h, inner)


def _wind_record():
    """A wind meter's ten minutes, a reading every second (drawn every 5 s): speed m/s and the bearing it is from."""
    out = []
    for i in range(121):
        s = 2.2 + 0.5 * math.sin(i / 10.0) + 0.3 * math.sin(i / 3.4 + 1) + (1.2 if i in (28, 29, 66, 104, 105) else 0)
        d = 290 + 12 * math.sin(i / 16.0) + 5 * math.sin(i / 4.6)
        out.append((10 - i / 12, s, d))           # minutes ago, speed, bearing
    return out


RECORD = _wind_record()
# A Kestrel's: a reading when one is taken (its wind set, or a Wind Capture), at no fixed pace. None: speed only.
KESTREL_READINGS = [(9.4, 2.4, 282), (7.9, 1.9, None), (6.2, 2.8, 301), (4.8, 2.1, 288), (3.1, 3.4, 296),
                    (1.7, 2.2, 284), (0.9, 3.5, 299), (0.3, 1.8, 287)]


def wind_dial(size, readings, window=2.0):
    """Where the wind came from, north up: each reading a dot at its bearing, as far out as it was strong; the ones
    in the window in use solid, older ones faint. Readings with no bearing are not on it. Sparse or dense, it never
    joins readings, so it draws only what was read."""
    c, r = size / 2, size / 2 - 30
    top = 2 * math.ceil(max(sp for _, sp, _ in readings) / 2)       # the outer ring: the strongest read, in 2 m/s
    out = [f'<svg width="{size}" height="{size}" viewBox="0 0 {size} {size}" aria-hidden="true" style="display:block">']
    for v in range(2, top + 1, 2):
        out.append(f'<circle cx="{c}" cy="{c}" r="{r * v / top:.1f}" fill="none" stroke="#303033" stroke-width="2"></circle>')
    out.append(f'<text x="{c + 6}" y="{c - r + 26:.1f}" fill="{CAPTION}" font-size="24">{top}</text>')
    for lab, ang in (("N", 0), ("E", 90), ("S", 180), ("W", 270)):
        x, y = c + (r + 16) * math.sin(math.radians(ang)), c - (r + 16) * math.cos(math.radians(ang))
        out.append(f'<text x="{x:.1f}" y="{y + 8:.1f}" fill="{CAPTION}" font-size="24" text-anchor="middle">{lab}</text>')
    m = math.radians(WIND[2])                  # the average, under the readings so none is hidden
    out.append(f'<line x1="{c}" y1="{c}" x2="{c + r * 0.95 * math.sin(m):.1f}" y2="{c - r * 0.95 * math.cos(m):.1f}" '
               f'stroke="{ORANGE}" stroke-width="5" stroke-linecap="round"></line>')
    dense = len(readings) > 30
    for ago, sp, brg in readings:
        if brg is None:
            continue
        x, y = c + r * sp / top * math.sin(math.radians(brg)), c - r * sp / top * math.cos(math.radians(brg))
        inside = ago <= window
        out.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{3 if dense else 8}" fill="#fff" '
                   f'fill-opacity="{(0.9 if inside else 0.25) if dense else (1 if inside else 0.3)}"></circle>')
    out.append('</svg>')
    return "".join(out)


def speed_strip(w, h, readings, window=2.0, joined=False):
    """Speed over the last ten minutes: a meter's every second as a line; a Kestrel's readings as dots, never joined,
    so the gaps between them show. The window in use is shaded."""
    pl, pr, pt, pb = 52, 12, 12, 40
    gw, gh, smax = w - pl - pr, h - pt - pb, 6.0
    X = lambda ago: pl + gw * (10 - ago) / 10
    Y = lambda sp: pt + gh - sp / smax * gh
    out = [f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block">',
           f'<rect x="{X(window):.1f}" y="{pt}" width="{X(0) - X(window):.1f}" height="{gh}" fill="#ff9800" '
           f'fill-opacity="0.14"></rect>']
    for v in (0, 3, 6):
        out.append(f'<line x1="{pl}" y1="{Y(v):.1f}" x2="{pl + gw}" y2="{Y(v):.1f}" stroke="#303033" stroke-width="1">'
                   f'</line><text x="{pl - 10}" y="{Y(v) + 8:.1f}" fill="{CAPTION}" font-size="24" '
                   f'text-anchor="end">{v}</text>')
    if joined:
        pts = " ".join(f"{X(a):.1f},{Y(sp):.1f}" for a, sp, _ in readings)
        out.append(f'<polyline points="{pts}" fill="none" stroke="#fff" stroke-width="3" stroke-linejoin="round">'
                   f'</polyline>')
    else:
        for a, sp, brg in readings:
            out.append(f'<circle cx="{X(a):.1f}" cy="{Y(sp):.1f}" r="8" fill="{"#fff" if brg is not None else "none"}" '
                       f'stroke="#fff" stroke-width="3"></circle>')
    out.append(f'<text x="{pl}" y="{h - 8}" fill="{CAPTION}" font-size="24">10 min ago</text>'
               f'<text x="{pl + gw}" y="{h - 8}" fill="{CAPTION}" font-size="24" text-anchor="end">now</text></svg>')
    return "".join(out)


def weather_screen(meter=False):
    sub = "Wind: a meter, each second • the rest: Kestrel" if meter else "From the Kestrel 5700 • 2 s ago"
    head_ = page_title(X0, EDGE, "Weather", sub, w=560)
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
    readings = RECORD if meter else KESTREL_READINGS
    dial_s = 288
    dial = panel(X0, 352, dial_s, dial_s, lambda w, h: wind_dial(w, readings))
    sw = CW - dial_s - 344 - 2 * GAP
    strip = box(X0 + dial_s + GAP, 352, sw, dial_s,
                f'<div style="position:absolute;left:16px;top:10px;font-size:{CAP}px;color:{CAPTION}">'
                f'{"m/s, every second" if meter else "m/s, each reading"}</div>'
                f'<div style="position:absolute;left:0;top:44px">{speed_strip(sw, dial_s - 44, readings, joined=meter)}</div>',
                INFO_RING)
    sx = X0 + CW - 344
    count = "120 readings" if meter else "3 readings"
    in_use = box(sx, 352, 344, 176, stacked([("Wind in use", CAP, CAPTION),
                                             (f"{WIND[0]:.1f} / {WIND[1]:.1f} m/s", VALUE, "#fff"),
                                             (f"from {WIND[2]}°", BODY, "#fff"),
                                             (f"average of {count}", CAP, CAPTION)], pad=20, gap=4), INFO_RING)
    spans = "".join(choice(sx + i * (104 + 16), 544, 104, 96, f"{m} min", m == 2, CAP) for i, m in enumerate((2, 5, 10)))
    keys = [("← →", "2, 5 or 10 min"), ("Tab", "the next part"), ("M", "the match")]
    return screen(rail("weather") + head_ + src + grid + dial + strip + in_use + spans + key_strip(X0, 656, CW, keys))


B4_TITLE = "35.4 Weather and wind"
def B4():
    """Board 35.4, drawn in the theme set when it is called."""
    return (title(B4_TITLE, "Where the weather comes from, its values, and the wind of the last ten minutes, from "
                            "which the wind in use is taken.") +
      row(col(1280, head("FROM A KESTREL: A READING NOW AND THEN"), weather_screen()), top=28) +
      row(col(1280, head("FROM A WIND METER: EVERY SECOND"), weather_screen(meter=True)), top=32) +
      row(col(400, head("THE SOURCE"),
              note("<b>Kestrel</b>: a Kestrel 5700 set up as a weather station; its readings arrive by themselves, "
                   "and the page says so once. <b>By hand</b>: tap a value to type it, as a Kestrel's Lock. A value "
                   "typed by hand while the Kestrel feeds the rest says <b>by hand</b> under it, in words: a source, "
                   "not a warning."),
              note("<b>Density altitude</b> is worked out from the others: information, as the Kestrel shows it.")),
          col(400, head("THE WIND"),
              note("Drawn as it was read, never joined between readings. The dial: where each reading came from, "
                   "north up, as far out as it was strong; those in the window in use solid, older ones faint, the "
                   "average the orange line. Beside it, speed over ten minutes, the window shaded."),
              note("A Kestrel sends the wind set on it, or caught by its Wind Capture, when that is done: dots at "
                   "no fixed pace, a hollow one with no bearing. A wind meter on a tripod (an ultrasonic one, 1 Hz) "
                   "fills the same dial with a cloud and the strip with a line. The wind in use says how many "
                   "readings it is from: three readings are not two minutes of wind."),
              note("The whole day's record is kept on the card.")),
          col(400, head("ONE WIND IN USE"),
              note("Every stage not yet sent follows the wind in use: its dope moves as the wind does. A stage sent "
                   "keeps the wind it was sent with; when the wind in use would move its holds by 0.1 mil or more, it "
                   "says <b>Send again</b>."),
              note("Each stage gives the wind as the unit does, the clock at T1 (35.3).")),
          gap=40))


# ---- 35.5 rifles -----------------------------------------------------------------------------------------------------

# Any number of rifles, kept on the card. In use first, then the most recently used.
RIFLES = [(RIFLE, ".22 LR • used today"), ("6.5cm-140-24", "6.5 Creedmoor • 2 Dec"),
          ("6.5cm-147-24", "6.5 Creedmoor • 14 Nov"), ("6br-108-hnd", "6 BR • 9 Nov"),
          ("308-175-20", ".308 Win • 3 Oct")]
REMOVED = [("6.5cm-140-26 old barrel", "6.5 Creedmoor • removed 30 Nov"), ("22-ctx-std", ".22 LR • removed 2 Sep")]


def rifle_row(x, y, w, h, name, line, in_use=False, here=False, focus=False):
    """A rifle in the list: the one in use ticked (chosen); the one whose page is open filled (where you are)."""
    tick = f'<div style="flex:none;width:28px">{CHECK if in_use else ""}</div>'
    inner = (f'<div style="height:100%;display:flex;align-items:center;gap:12px;padding:0 16px;box-sizing:border-box">'
             f'{tick}<div style="flex:1;min-width:0">{stacked([(name, BODY, "#fff"), (line, CAP, CAPTION)], pad=0)}'
             f'</div></div>')
    return card(x, y, w, h, inner, CURRENT if here else GREY, focus=focus)


def find_box(x, y, w, typed, count):
    words = (f'{typed}<span style="color:{ORANGE}">|</span>' if typed else
             f'<span style="color:{CAPTION}">Type to find a rifle</span>')
    return card(x, y, w, 96, f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;'
                             f'padding:0 20px;font-size:{BODY}px"><div>{words}</div><div style="font-size:{CAP}px;'
                             f'color:{CAPTION}">{count}</div></div>')


def edit_value(x, y, w, h, caption, value):
    """A rifle's value: the whole row is the button that edits it."""
    inner = (f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;padding:0 20px;'
             f'box-sizing:border-box">{stacked([(caption, CAP, CAPTION), (value, BODY, "#fff")], pad=0, gap=0)}'
             f'</div>')
    return card(x, y, w, h, inner)


RIFLE_LW = 440


def rifles_screen():
    lw = RIFLE_LW
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = page_title(X0, EDGE, "Rifles", f"{len(RIFLES) + 9} kept • {RIFLE} in use", w=lw)
    add = (card(X0 + CW - 220, EDGE, 220, 96, centred("Add a rifle", BODY)) +
           action(X0 + CW - 220 - GAP - 280, EDGE, 280, 96, "Use this rifle", size=BODY))
    lst = find_box(X0, 128, lw, "6.5", "2 of 14")
    shown = [r for r in RIFLES if "6.5" in r[0]]
    lst += "".join(rifle_row(X0, 240 + i * 104, lw, 96, n, l, here=(i == 0), focus=(i == 0))
                   for i, (n, l) in enumerate(shown))
    name = "6.5cm-140-24"
    page = box(rx, 128, rw, 64, stacked([(name, 32, "#fff"), ("from the Kestrel 5700 • 2 Dec", CAP, CAPTION)],
                                         pad=0, gap=0))
    vals = [("Velocity", "863 m/s"), ("Zero", "97 m"), ("Sight height", "48 mm"), ("Twist", "1:8 in, right"),
            ("Drag", "G7 0.311"), ("Bullet", "140 gr • 0.264 in")]
    vw = (rw - GAP) // 2
    page += "".join(edit_value(rx + (i % 2) * (vw + GAP), 208 + (i // 2) * 104, vw, 96, *v) for i, v in enumerate(vals))
    bw = (rw - 2 * GAP) // 3
    page += (card(rx, 544, bw, 96, centred("Duplicate", BODY, sub="for a new load", sub_colour=CAPTION)) +
             card(rx + bw + GAP, 544, bw, 96, centred("Rename", BODY)) +
             card(rx + 2 * (bw + GAP), 544, bw, 96, centred("Remove", BODY)))
    keys = [("a … z", "find"), ("↑ ↓", "rifles"), ("Enter", "use this rifle"), ("Tab", "its values")]
    return screen(rail("rifles") + head_ + add + lst + page + key_strip(X0, 656, CW, keys))


def removed_screen():
    """The rifles removed: kept until removed for good, so a slip of the finger costs nothing."""
    lw = RIFLE_LW
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Removed rifles", "kept on the card until removed for good",
                                       w=CW - 96 - GAP)
    rows = ""
    for i, (n, l) in enumerate(REMOVED):
        y = 128 + i * 104
        rows += (card(X0, y, CW - 220 - GAP, 96, stacked([(n, BODY, "#fff"), (l, CAP, CAPTION)], pad=20),
                      focus=(i == 0)) +
                 card(X0 + CW - 220, y, 220, 96, centred("Put back", BODY)))
    forget = card(X0, 544, 360, 96, centred("Remove for good…", BODY, ON, "asks first", ON_SOFT), DANGER)
    keys = [("↑ ↓", "rifles"), ("Enter", "put the first one back"), ("Esc", "back")]
    return screen(rail("rifles") + head_ + rows + forget + key_strip(X0, 656, CW, keys))


B5_TITLE = "35.5 Rifles"
def B5():
    """Board 35.5, drawn in the theme set when it is called."""
    return (title(B5_TITLE, "Any number of rifles, kept on the card: found by typing, sorted by use, each with a page "
                            "whose values are edited in place. Removing one can be undone.") +
      row(rifles_screen(), top=28) +
      row(col(1280, head("REMOVED RIFLES"), removed_screen()), top=32) +
      row(col(400, head("THE LIST"),
              note("In use first, ticked; then by when each was last used. Typing finds a rifle by any part of its "
                   "name or calibre, and says how many of all match. The rifle whose page is open has the pale fill; "
                   "the ring is the keyboard's place."),
              note("<b>Add a rifle</b>: from a Kestrel 5700 (its guns, any number), from the Kestrel LiNK app, typed, "
                   "or a rifle file on the card. Kept as one file each, so there is no limit but the card.")),
          col(400, head("A RIFLE'S PAGE"),
              note("Its values as rows: a tap opens the number editor. Where it came from and when. <b>Use this "
                   "rifle</b>, in the header, is the page's one main action; for the rifle in use it is not drawn, "
                   "the tick says it."),
              note("<b>Duplicate</b> makes a copy for a new load or barrel, to change only what differs. "
                   "<b>Rename</b> on the keyboard.")),
          col(400, head("REMOVE, AND PUT BACK"),
              note("<b>Remove</b> asks nothing: it can be undone. The rifle moves to <b>Removed rifles</b> (the "
                   "list's last row while any is there), from which <b>Put back</b> restores it whole."),
              note("<b>Remove for good</b> is only there, red, and asks first: the one step that loses a rifle, "
                   "away from the buttons used every day. The rifle in use can't be removed.")), gap=40))


# ---- 35.6 loading a match --------------------------------------------------------------------------------------------

def file_row(x, y, w, h, name, line, in_use=False, focus=False):
    """A match file: the one in use ticked; the one whose summary is beside the list filled (where you are)."""
    tick = f'<div style="flex:none">{CHECK}</div>' if in_use else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 20px;box-sizing:border-box">'
             f'{tick}<div style="flex:1;min-width:0">{stacked([(name, BODY, "#fff"), (line, CAP, CAPTION)], pad=0)}</div>'
             f'</div>')
    return card(x, y, w, h, inner, CURRENT if focus else GREY, focus=focus)


def check_line(ok, words, detail):
    """What the file holds in plain words; what it lacks, a tag (look here). No mark for passed."""
    head_ = (f'<div style="font-size:{BODY}px;line-height:34px">{words}</div>' if ok else
             f'<div style="line-height:34px">{tag(words, CAP)}</div>')
    return (f'<div style="margin-bottom:18px">{head_}'
            f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{detail}</div></div>')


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
    keys = [("↑ ↓", "matches"), ("Enter", "use this match"), ("Esc", "back")]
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
    return card(x, y, w, h, stacked([cap, (f"{tid} ×{rounds}", BODY, "#fff")], pad=16), CURRENT if picked else GREY,
                focus=picked)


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
                   "type. While that line is open, letters type into it."),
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


def keys_in_use(make):
    """A screen as it is while keys are pressed: the ring shown."""
    global FOCUS_VISIBLE
    FOCUS_VISIBLE = True
    try:
        return make()
    finally:
        FOCUS_VISIBLE = False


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
    ("", "The match", "A stage", "Its targets", "Changing a stage"),
    ("Arrows", "move between stages", "move between targets", "move between targets; on the wind, ← → 0:30",
     "move between targets and shots"),
    ("Enter", "open the stage the arrows reach", "the orange step: what the stage lacks, else Send",
     "keep it, next; aiming, Set",
     "Done"),
    ("Esc", "-", "back to the match", "back, all kept", "Cancel"),
    ("Digits", "a stage's number, then Enter", "-", "type the range, then the direction", "pick a target by its number"),
    ("A", "-", "-", "aim the open target", "-"),
    ("+  -", "-", "-", "-", "the rounds of the picked shot"),
    ("⌫", "-", "-", "take off a digit", "-"),
    ("Tab", "the next part of the screen", "the next part of the screen", "the next part of the screen",
     "the next part of the screen"),
]


def key_table():
    rows = []
    for i, cells in enumerate(KEY_TABLE):
        tds = "".join(
            f'<td style="padding:8px 12px;border-bottom:1px solid #d8d8dc;'
            f'{"color:#6e6e73;font-size:13px;font-weight:600;letter-spacing:.04em;text-transform:uppercase" if i == 0 else "font-size:15px;color:" + ("#161616" if j else MAIN) + (";font-weight:600" if j == 0 else "")}">'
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
      row(col(1280, head("WHILE KEYS ARE PRESSED: THE RING ON THE NEXT STEP"), keys_in_use(stage_screen)), top=32) +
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
              note("Where the keys go, shown only while keys are pressed: the first key brings it, on the screen's "
                   "next step, and a touch puts it away, so on a touched screen it never stands beside a picked "
                   "or open thing. Outside the edge, so it shows on an orange button too. <b>Enter</b> does what is "
                   "ringed; the arrows move it. The line along the bottom names what Enter does either way.")),
          col(400, head("READ AS PRESSES AND RELEASES"),
              note("The station reads each key's press and release, so a held arrow or <b>+</b> repeats and a key "
                   "that does not let go is noticed.")), gap=40))


# ---- 35.9 extremes, bad input and exceptions ------------------------------------------------------------------------

def _half(title_text, scr):
    return (f'<div style="width:620px;height:374px;overflow:hidden"><div style="font:600 14px Inter,sans-serif;'
            f'color:#55555a;height:24px">{title_text}</div><div style="transform:scale(0.48);transform-origin:0 0;'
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
             ("A file cut short: refused, nothing changed", mr.checks_screen(None, [], refused, "not_json.json")),
             ("The rifle's link down, the battery low: said where they are", stage_screen("nolink", lost=("Rifle",),
                                                                                       battery=12))]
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
              note("A name too long for the title is cut with … and given whole at the top of the brief."),
              head2("A LINK LOST, THE BATTERY LOW"),
              note("Said where it is: the rifle's icon grey and slashed on the rail, <b>Rifle not connected</b> "
                   "with <b>Try again</b> in the corner where Send would be, and the battery a tag. Nothing else on "
                   "the page changes.")), gap=40))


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




def plan_screen(way="once", ring=None):
    """How to shoot a stage: the three ways most shooters use down the left, what to dial before the start under them;
    each shot on the right, its row on the rifle, its dial or its hold. The shooter chooses; the station does the
    sums. Every row a finger switches is 96 px."""
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "How to shoot stage 3", "Prone • 10 rounds • 120 s",
                                       w=CW - 96 - 240 - 3 * GAP)
    done = action(X0 + CW - 240, EDGE, 240, 96, "Done", size=30)
    ww = 360
    ways = ""
    for i, (label, key) in enumerate(WAYS):
        picked = key == way
        tick = f'<div style="flex:none;width:28px">{CHECK if picked else ""}</div>'
        inner = (f'<div style="display:flex;align-items:center;gap:8px;height:100%;padding:0 14px;'
                 f'box-sizing:border-box">{tick}<div style="min-width:0"><div style="font-size:{BODY}px;'
                 f'line-height:34px;white-space:nowrap">{label}</div><div style="font-size:{CAP}px;line-height:30px;'
                 f'color:{CAPTION};white-space:nowrap">{way_facts(key)}</div></div></div>')
        ways += card(X0, 128 + i * (96 + GAP), ww, 96, inner, focus=picked and ring is None)
    steps = plan_steps(way)
    first = next((d for _, _, d, _ in steps if d is not None), None)
    before = box(X0, 464, ww, 176, stacked([("Before the start", CAP, CAPTION),
                                            (f"Dial {first:.1f}" if first is not None else "Turret at zero", VALUE,
                                             "#fff"),
                                            ("the rifle can't show it", CAP, CAPTION)], pad=20, gap=4), INFO_RING)
    rx, rw = X0 + ww + GAP, CW - ww - GAP
    cols = [64, 224, 144, rw - 64 - 224 - 144]
    out = []
    rows_on_rifle = {}                  # what the rifle carries: the plan's holds, equal ones sharing a row
    for i, (tid, r, dial, hold) in enumerate(steps):
        y = 128 + i * 104
        e, w_, g = holds_text(r)
        letter = rows_on_rifle.setdefault((hold, w_), chr(ord("A") + len(rows_on_rifle)))
        turret = f'<b>Dial {dial:.1f}</b>' if dial is not None else f'<span style="color:{CAPTION}">stays</span>'
        cells = [stacked([(letter, VALUE, "#fff")], pad=16),
                 stacked([(f"{tid} ×2 • {r} m", BODY, "#fff"),
                          (f'dope {e} • {w_}', CAP, CAPTION)], pad=12, gap=0),
                 stacked([(turret, BODY, "#fff")], pad=12),
                 stacked([(f"{hold_words(hold)} • {w_}", VALUE, "#fff" if hold else CAPTION)], pad=12)]
        xs = [rx + sum(cols[:k]) for k in range(4)]
        out.append(card(rx, y, rw, 96, "", focus=i == ring) +
                   "".join(box(xs[k], y, cols[k], 96, c) for k, c in enumerate(cells)))
    keys = [("↑ ↓", "the ways, then the shots"), ("Enter", "pick the way, or dial or hold the shot"), ("Esc", "back")]
    return screen(rail("match") + head_ + done + ways + before + "".join(out) + key_strip(X0, 656, CW, keys))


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

# ---- 35.11 states and motion ------------------------------------------------------------------------------------------

def _mini(inner, w=316, h=112):
    """A piece of a screen at 0.8 of its size, for the board."""
    return (f'<div style="width:{round(w * 0.8)}px;height:{round(h * 0.8)}px;overflow:hidden">'
            f'<div style="transform:scale(0.8);transform-origin:0 0">' +
            themed(f'<div style="position:relative;width:{w}px;height:{h}px;background:#000;color:#fff;'
                   f'font-family:{FONT},sans-serif;font-weight:500;border-radius:6px">'
                   f'{inner}</div>') + '</div></div>')


def _swatch(label, meaning, inner):
    return (f'<div style="width:250px"><div style="font:600 15px Inter,sans-serif;color:#161616;margin-bottom:2px">'
            f'{label}</div><div style="font:14px Inter,sans-serif;color:#6e6e73;height:40px">{meaning}</div>'
            f'{_mini(inner)}</div>')


def states_row():
    looks = [("The ring", "the keys' place, only while keys are pressed",
              keys_in_use(lambda: card(8, 8, 300, 96, centred("Targets", BODY), focus=True))),
             ("The pale fill", "where you are: the part, the open row", card(8, 8, 300, 96, centred("Match", BODY), CURRENT)),
             ("A tick", "chosen, in use, on: a shape, not a colour", choice(8, 8, 300, 96, "2 min", True)),
             ("Solid orange", "the one main action of the screen", action(8, 8, 300, 96, "Send to the rifle", size=BODY)),
             ("A yellow tag", "look here: something is missing or moved",
              box(8, 8, 300, 96, centred(tag("Range?", BODY), BODY))),
             ("Red", "can't be undone, and asks first", card(8, 8, 300, 96, centred("Remove for good…", BODY, ON), DANGER)),
             ("Running dots", "work under way, never a fill", card(8, 8, 300, 96, centred("Waiting for Pull" + WORKING, BODY))),
             ("A link's icon", "grey, slashed: off; orange: on; green, waves: messages flowing",
              box(20, 2, 280, 108, link_line("Rifle", "off") + link_line("Rifle", "quiet") + link_line("Kestrel", "live")))]
    return '<div style="display:flex;flex-wrap:wrap;gap:20px 18px">' + "".join(_swatch(*l) for l in looks) + "</div>"


def _frames(title_text, frames):
    cells = "".join(f'<div><div style="font:600 14px Inter,sans-serif;color:#6e6e73;margin-bottom:4px">{t}</div>'
                    f'{_mini(inner)}</div>' for t, inner in frames)
    return (f'<div style="margin-bottom:22px"><div style="font:600 15px Inter,sans-serif;color:#161616;'
            f'margin-bottom:8px">{title_text}</div><div style="display:flex;gap:14px">{cells}</div></div>')


def motion_rows():
    dots = lambda k: (' <span style="letter-spacing:2px">' + "".join(
        f'<span style="opacity:{1 if i == k else 0.25}">•</span>' for i in range(3)) + "</span>")
    wait = [(f"{t} ms", card(8, 8, 300, 96, centred("Waiting for Pull" + dots(k), BODY, "#fff", "press Pull on the rifle",
                                                     CAPTION, CAP))) for k, t in enumerate((0, 400, 800))]
    tick = lambda o: CHECK.replace("<svg", f'<svg style="display:inline;vertical-align:-3px;opacity:{o}"')
    landed = [("Pull: 0 ms", card(8, 8, 300, 96, centred(f"{tick(0)} On the rifle", BODY, "#fff", "since 08:42", CAPTION, CAP))),
              ("120 ms", card(8, 8, 300, 96, centred(f"{tick(0.6)} On the rifle", BODY, "#fff", "since 08:42", CAPTION, CAP))),
              ("200 ms", card(8, 8, 300, 96, centred(f"{tick(1)} On the rifle", BODY, "#fff", "since 08:42", CAPTION, CAP)))]
    cell = lambda a: (card(8, 8, 300, 96, "", tap=False) +
                      box(8, 8, 300, 96, f'<div style="position:absolute;inset:0;border-radius:22px;background:{CURRENT};'
                                        f'opacity:{a}"></div><div style="position:relative;height:100%">' +
                      stacked([("1.4 • R0.7", HOLD, "#fff")], pad=20) + "</div>"))
    moved = [(f"{t} ms", cell(a)) for t, a in ((0, 1), (200, 0.5), (400, 0))]
    grow = lambda w, h: card(8 + (300 - w) // 2, 8 + (96 - h) // 2, w, h, centred("4  Port holes", BODY), CURRENT,
                             tap=False)
    opened = [("0 ms", grow(180, 64)), ("100 ms", grow(240, 80)), ("200 ms", grow(300, 96))]
    return (_frames("Waiting for Pull: the dots run, so the wait reads as work, not as stuck", wait) +
            _frames("Pull pressed: the tick draws in, once", landed) +
            _frames("A hold the wind moved, unasked: the cell lights and fades, so the change is seen", moved) +
            _frames("A stage opened from its card: the card grows into the page; Back shrinks it home", opened))


B11_TITLE = "35.11 States and motion"
def B11():
    """Board 35.11: one look for each state, on every page; and where motion carries something, and where it may not."""
    return (title(B11_TITLE, "Every page uses one look for each state, and motion only where it tells something "
                             "that would otherwise be missed. Drawn from Apple's and Samsung's guidance and the unit's "
                             "own design rules.") +
      row(states_row(), top=28) +
      row(motion_rows(), top=32) +
      row(col(400, head("ONE LOOK FOR EACH STATE"),
              note("Apple keeps apart a row that shows where you are (a lasting highlight), an option chosen (a "
                   "checkmark) and a toggle, and asks that a state never rest on colour alone. The station: the "
                   "pale fill is only where you are; a tick only chosen or in use; the ring only the keyboard's "
                   "place; orange only the main action; a yellow tag only look here; red only what can't be "
                   "undone."),
              note("The rail's links are status, not a choice, so no tick: each by its icon, a colour and a shape. "
                   "Grey with a slash, not connected; orange, connected and quiet; green with two waves, messages "
                   "flowing (the rifle reading the station, the Kestrel being read), steady, never blinking. Green "
                   "is used for nothing else. The battery is plain, and a tag when low."),
              note("In a picture, orange draws the wind in use: a line, never a fill. No row carries a <b>›</b>: a "
                   "grey card is already a button.")),
          col(400, head("WHEN THINGS MOVE"),
              note("Only for work under way, a change the shooter didn't make, and where a page came from. 100 to "
                   "300 ms (Samsung: 100 to 500), eased, never in the way: a tap during it acts at once."),
              note("Never the only sign: the words change too. Nothing loops but work under way. Nothing moves "
                   "while typing.")),
          col(400, head("WHAT MAY NOT MOVE"),
              note("Readings: a new wind reading appears, it is never slid between readings, which would draw wind "
                   "nobody read. The dope's numbers change in place."),
              note("Whole-screen slides at 1280 × 720 are measured on the Tab5 (step 5) before any is used; a fade "
                   "is the fallback.")), gap=40))


# ---- 35.0 the menu tree: every page and row, as the unit's (manual board 3.6) ------------------------------------------

TREE_CSS = """<style>
.tr{font-family:Inter,sans-serif}
.tr .top{display:inline-block;padding:6px 16px;border-radius:999px;background:#e2e2df;color:#161616;font-size:17px;
  font-weight:600}
.tr ul{list-style:none;margin:0;padding:0 0 0 22px}
.tr>ul{padding-left:18px}
.tr li{position:relative;padding:4px 0 4px 22px;font-size:15px;line-height:20px;color:#161616}
.tr li::before{content:"";position:absolute;left:0;top:0;bottom:0;border-left:2px solid #c4c4c0}
.tr li:last-child::before{bottom:auto;height:14px}
.tr li::after{content:"";position:absolute;left:0;top:14px;width:16px;border-top:2px solid #c4c4c0}
.tr li.if::after{border-top:2px dashed #9a9a96}
.tr .c{color:#6e6e73;font-size:13px;margin-left:8px}
.tr .c b{color:#b34d00;font-weight:600}
.tr .root{font-size:18px;font-weight:600;color:#b34d00}
.tr .page{color:#b34d00;font-weight:600}
.tr .info{color:#6e6e73;font-style:italic}
.tr .reset{color:#c62828}
.tr .found{color:#b34d00;border:1px dashed #b34d00;border-radius:6px;padding:0 6px}
.tr .todo{border:1.5px dashed #6e6e73;border-radius:6px;padding:0 6px}
.tr .later{color:#9a9a96}
.tr .board{display:inline-block;margin-left:8px;font-size:12px;color:#55555a;border:1px solid #c4c4c0;border-radius:6px;
  padding:0 5px;line-height:17px}
.legend{display:flex;gap:26px;flex-wrap:wrap;font-family:Inter,sans-serif;font-size:13px;color:#55555a;margin-top:10px}
.legend span b{color:#161616;font-weight:600}
</style>"""


def tch(*options, d=None, note=None):
    """A row's choices, its default in orange (d), or a note."""
    out = " · ".join(f"<b>{o}</b>" if o == d else o for o in options)
    return f'<span class="c">{out}{"; " + note if note and out else note or ""}</span>'


def tn(label, choices="", *kids, k="", cond=False, board=""):
    """One node: a row (k: root, page, info, reset, found, todo, later), its choices, the board that draws it, the
    page it opens (kids)."""
    lab = f'<span class="{k}">{label}</span>' if k else label
    b = f'<span class="board">{board}</span>' if board else ""
    sub = f'<ul>{"".join(kids)}</ul>' if kids else ""
    return f'<li{" class=\"if\"" if cond else ""}>{lab}{b}{choices}{sub}</li>'


def ttree(top, *nodes, board=""):
    b = f'<span class="board">{board}</span>' if board else ""
    return f'<div class="tr"><span class="top">{top}</span>{b}<ul>{"".join(nodes)}</ul></div>'


MATCH_TREE = ttree(
    "Match",
    tn("The match", tch(note="its stages, a card each; Enter opens the next to shoot"),
       tn("Load a match", "",
          tn("The matches on the card", tch(note="newest first; the one in use ticked"), k="info"),
          tn("What the file holds, what it lacks", k="info"),
          tn("Use this match"),
          tn("Waiting over Wi-Fi, at the station's name", k="info"), k="page", board="35.6"),
       tn("Earlier · Later", tch(note="past twenty stages"), cond=True),
       tn("A stage", tch(note="the dope, the course of fire"),
          tn("Send to the rifle", tch(note="or what the stage lacks first, Find ranges or Wind; then Waiting for "
                                          "Pull, On the rifle, Send again; Rifle not connected: Try again")),
          tn("How to shoot", tch("Dial each target", "Dial once, then hold", "Hold everything"), k="page",
             board="35.10"),
          tn("Read it whole", tch(note="the course of fire as printed"), k="page"),
          tn("Reading notes", tch(note="when the file has them"), k="page", cond=True),
          tn("Targets", tch(note="the unit's resolver"),
             tn("A target", tch(note="Range typed; Direction typed or aimed"),
                tn("Aim", tch("Set", "Clear", "Cancel"), k="page"), k="page"),
             tn("Add target"),
             tn("Wind", tch(note="Wind, Gust, From"),
                tn("From", tch("a bearing typed", "Aim into the wind", "Read the Kestrel", "the clock at T1")),
                k="page"),
             tn("North", tch(note="how it was set, and when"),
                tn("Line up with the rifle", tch(note="the unit's heading: the next ADR")),
                tn("This way is ___°"), k="page"),
             tn("Keypad", tch(note="opens by itself when the keyboard stops answering")),
             k="page", board="35.3"),
          tn("Change the stage", tch(note="pull a target, move shots"),
             tn("Why", tch("Target damaged", "Shortened for time", "Match director's call", "Other: type it")),
             k="page", board="35.7"),
          tn("Time the squad", tch(note="the timer paired"),
             tn("Next: a name", tch(note="sent to the timer; the start is on the timer")),
             tn("A run", tch(note="the shots as the timer hears them"), k="info"),
             tn("Its hits", tch(note="PRS: by target"), k="page"),
             tn("Its score", tch(note="IPSC: A · C · D · Miss · No-shoot · Procedural; the hit factor"),
                k="page", cond=True),
             tn("Time again", tch(note="asks first"), k="reset"),
             k="todo", cond=True, board="35.15 proposal"),
          tn("The calls", tch("Hit", "Low", "High", note="by how much, as the spotter said"),
             k="todo", board="35.16 proposal"),
          k="page", board="35.2"),
       tn("An IPSC stage", tch(note="the match's discipline: a plan, no dope"),
          tn("Walk it", tch(note="a place at a time: Next · Back"), k="page"),
          tn("Plans", tch(note="the agent's, from the match file"),
             tn("Use this plan"), tn("Make my own", tch(note="from a plan, a target moved by touch")), k="page"),
          tn("The brief", tch(note="as printed"), k="page"),
          k="todo", cond=True, board="35.14 proposal"),
       tn("The match, as shot", tch(note="each stage's time, wind, hits; Save"), k="todo", board="35.17 proposal"),
       k="root", board="35.1"),
    tn("No match loaded", "",
       tn("Load a match", tch(note="the main action")),
       tn("Practice", tch(note="a stage made by hand on 35.3's screens; Send to the rifle"), k="page"),
       tn("Dope card", tch(note="From · To · Step · Wind; Send to the rifle; Save, to print"), k="page"),
       k="todo", cond=True, board="35.13 proposal"))

SIDE_TREE = ttree(
    "Weather",
    tn("Source", tch("Kestrel", "By hand")),
    tn("Temperature · Pressure · Humidity · Latitude", tch(note="a tap types one; by hand where it differs")),
    tn("Density altitude", k="info"),
    tn("The wind as read", tch(note="the dial, the speed over ten minutes"), k="info"),
    tn("Wind in use", tch("2 min", "5 min", "10 min")), board="35.4")

RIFLE_TREE = ttree(
    "Rifles",
    tn("Find", tch(note="typing, by name or calibre")),
    tn("Add a rifle", tch("from a Kestrel 5700", "from Kestrel LiNK", "typed", "a file on the card")),
    tn("A rifle", "",
       tn("Use this rifle", tch(note="not drawn for the rifle in use, the tick says it")),
       tn("Velocity · Zero · Sight height · Twist · Drag · Bullet", tch(note="a tap opens the number editor")),
       tn("Duplicate", tch(note="for a new load or barrel")),
       tn("Rename"),
       tn("Remove", tch(note="asks nothing: it can be undone")),
       tn("Rounds · Barrel", tch(note="counted from what was sent"), k="todo", board="35.17 proposal"),
       tn("The log", tch(note="matches, practice, truing"), k="todo", board="35.17 proposal"),
       tn("Truing", "",
          tn("From the match's calls", tch("Keep", "Not now")),
          tn("At one range, guided", tch("Keep", "Not now")), k="todo", board="35.16 proposal"), k="page"),
    tn("Removed rifles", tch(note="while any is there"),
       tn("Put back"),
       tn("Remove for good…", tch(note="asks first"), k="reset"), k="page", cond=True), board="35.5")

SETTINGS_TREE = ttree(
    "Settings",
    tn("Links", "",
       tn("Rifle · Kestrel · Timer", tch(note="each its icon as on the rail; Forget · Pair")), k="page"),
    tn("Wi-Fi", tch(note="for match files and updates"), k="page"),
    tn("Screen and keys", "",
       tn("Theme", tch("Light", "Dark", d="Light")),
       tn("Brightness"), tn("Sleep after"),
       tn("Keys", tch("As they come", "Keypad always", d="As they come", note="for gloves")), k="page"),
    tn("The card", tch(note="its space, matches, rifles"), k="page"),
    tn("This station", "",
       tn("Name", tch(note="on Wi-Fi, for match files")), tn("Date and time", tch(note="from the Kestrel")),
       tn("Version", tch(note="Check for an update, from GitHub")),
       tn("The squad's units", tch(note="older ones updated from the station"), k="todo", cond=True,
          board="35.17 proposal"), k="page"),
    board="35.12 proposal")

RAIL_TREE = ttree(
    "Always on the rail",
    tn("Match · Weather · Rifles · Settings", tch(note="the part you are in, filled")),
    tn("Rifle · Kestrel · Timer", tch(note="each link's state: grey and slashed, orange, green with waves; the timer "
                                           "once paired"), k="info"),
    tn("Battery", tch(note="a tag when low"), k="info"))

LATER_TREE = ttree(
    "Not drawn yet",
    tn("Line up with the rifle", tch(note="the unit's heading: the next ADR"), k="later"),
    tn("North from a GNSS module", tch(note="once one is fitted"), k="later"),
    tn("Truing the drag", tch(note="past the guided range: the Kestrel's drop scale"), k="later"),
    tn("On a tripod", tch(note="its own reading distance"), k="later"))

TREE_LEGEND = ('<div class="legend">'
               '<span><b>A line</b>: a tap opens it</span>'
               '<span><b style="color:#b34d00">Orange name</b>: a page</span>'
               '<span><b>a · b · c</b>: its choices, <span style="color:#b34d00">the default</span> in orange</span>'
               '<span><b>Dashed line</b>: shown only when it applies</span>'
               '<span><b style="color:#c62828">Red</b>: asks first, it cannot be undone</span>'
               '<span><i>Grey</i>: information</span>'
               '<span><b style="border:1.5px dashed #6e6e73;border-radius:6px;padding:0 6px">Dashed box</b>: a '
               'proposal, not approved</span>'
               '<span><b style="color:#9a9a96">Pale</b>: not drawn yet</span>'
               '<span><span style="font-size:12px;border:1px solid #c4c4c0;border-radius:6px;padding:0 5px">35.n'
               '</span>: the board that draws it</span></div>')

B0_TITLE = "35.0 The menu tree"
def B0():
    """Board 35.0: every page and row of the station, as the unit's tree (the manual's board 3.6)."""
    settings = SETTINGS_TREE
    return (TREE_CSS + title(B0_TITLE, "Four parts on the rail, each named by what you came to do; under each, every "
                                       "page and row the boards draw. Every change is kept the moment it is made: "
                                       "there is no Save.") +
      row(col(1264, TREE_LEGEND), top=20) +
      row(col(640, MATCH_TREE), col(588, SIDE_TREE, '<div style="height:22px"></div>', RIFLE_TREE,
                                    '<div style="height:22px"></div>', RAIL_TREE), top=24) +
      row(col(640, settings), col(588, LATER_TREE), top=28) +
      row(col(400, head("WHERE THINGS ARE"),
              note("The match first: it is what a station is for. The stage is where everything for a stage is: "
                   "its dope, its targets, its plan, the step to the rifle. Weather and Rifles are the station's, "
                   "not a stage's.")),
          col(400, head("PROPOSALS, NOT APPROVED"),
              note("In dashed boxes, drawn on 35.12 to 35.17 for the owner to judge (2026-12-18): Settings, "
                   "practice and the dope card, an IPSC stage's plan with the agent's help, the timer and the "
                   "squad, truing from hits, and the ideas. Each is built in its own ADR once approved.")),
          col(400, head("AS THE UNIT"),
              note("The unit's tree is the manual's board 3.6, drawn the same way. Where the station does what the "
                   "unit does (a target, the wind, a rifle), its rows have the unit's names."),
              note("Across every page: the keys (35.8), the extremes and exceptions (35.9), one look for each "
                   "state and the motion (35.11).")), gap=40))


BOARDS = [("35.0_station_tree", "StationTree", B0_TITLE, B0),
          ("35.1_station_match", "StationMatch", B1_TITLE, B1),
          ("35.2_station_stage", "StationStage", B2_TITLE, B2),
          ("35.3_station_ranges", "StationRanges", B3_TITLE, B3),
          ("35.4_station_weather", "StationWeather", B4_TITLE, B4),
          ("35.5_station_rifles", "StationRifles", B5_TITLE, B5),
          ("35.6_station_load", "StationLoad", B6_TITLE, B6),
          ("35.7_station_change", "StationChange", B7_TITLE, B7),
          ("35.8_station_keys", "StationKeys", B8_TITLE, B8),
          ("35.9_station_extremes", "StationExtremes", B9_TITLE, B9),
          ("35.10_station_plan", "StationPlan", B10_TITLE, B10),
          ("35.11_station_motion", "StationMotion", B11_TITLE, B11)]


OVERFLOW_JS = """<style>.scr * { text-overflow: clip !important }</style><script>
const settle = () => new Promise(r => setTimeout(r, 1500)).then(() => document.fonts.ready);
window.addEventListener('load', () => document.fonts.ready.then(settle).then(() => {
  const out = [];
  for (const scr of document.querySelectorAll('.scr')) {
    for (const el of scr.querySelectorAll('*')) {
      const cs = getComputedStyle(el);
      if (el.style.getPropertyValue('--tap').trim() === '1' && Math.min(el.offsetWidth, el.offsetHeight) < 96)
        out.push('small target: ' + ((el.innerText || '').trim().slice(0, 30) || el.offsetWidth + 'x' + el.offsetHeight));
      if (el.closest('[data-clip]')) continue;
      const words = (el.innerText || '').trim().slice(0, 40);
      if (!words) continue;
      const clips = cs.overflow === 'hidden' || cs.textOverflow === 'ellipsis';
      // the font's room above and below its letters (Plex: 1.30 of its size) is not ink, and LVGL's line spacing can
      // close it; a wrapped second line is a whole line more, so it is still caught
      const tall = Math.max(2, 0.15 * parseFloat(cs.fontSize));
      const rg = document.createRange(); rg.selectNodeContents(el);
      const wide = rg.getBoundingClientRect().width > el.getBoundingClientRect().width + 0.05;   // whole pixels round a cut away
      if (clips && (wide || el.scrollWidth > el.clientWidth || el.scrollHeight > el.clientHeight + tall)) {
        out.push('clipped: ' + words); continue;
      }
      const own = [...el.childNodes].some(n => n.nodeType === 3 && n.textContent.trim());
      if (!own) continue;
      if (cs.display !== 'inline' && el.clientHeight > 0 &&
          (el.scrollWidth > el.clientWidth + 1 || el.scrollHeight > el.clientHeight + tall)) {
        out.push('spills: ' + words); continue;
      }
      let box = el.parentElement;
      while (box && box !== scr && getComputedStyle(box).position !== 'absolute') box = box.parentElement;
      if (!box) continue;
      const a = el.getBoundingClientRect(), b = box.getBoundingClientRect();
      if (a.right > b.right + 1 || a.left < b.left - 1 || a.bottom > b.bottom + tall) out.push('outside: ' + words);
    }
  }
  const pre = document.createElement('pre'); pre.id = 'overflow'; pre.textContent = JSON.stringify(out);
  document.body.appendChild(pre);
}));
</script>"""


BOARD_BG = (246, 246, 244)              # the bright board, #f6f6f4: its last row ends the board
TALLEST = 12000                         # the measuring window: a board as tall fails, never cut quietly


def measured(chrome, html, png):
    """A board's height, drawn in a window taller than any board; a board that fills it is an error, not a cut."""
    build.shoot(chrome, html, png, TALLEST)
    from PIL import Image
    img = Image.open(png).convert("RGB")
    height = next((y + 1 for y in range(img.height - 1, -1, -1) if img.getpixel((2, y)) == BOARD_BG), None)
    if height is None:
        raise SystemExit(f"{png.name}: no board found")
    if height >= TALLEST - 8:
        raise SystemExit(f"{png.name} fills the {TALLEST} px window: it would be cut")
    return height


def overflows(chrome, html_path):
    """The words on a board's screens that run outside their box or are cut: drawn by Chrome, so measured, not
    guessed. A box meant to clip (a preview that leads to the whole) carries data-clip. The probe turns "…" off:
    Chrome lays out text it ends in "…" at the cut width, so it would measure as fitting. It measures once the
    fonts have loaded, each weight as it is first needed (bold comes late): measured in a fallback font, a word too
    wide for its box fits."""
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
    return (FONT_LINK + BRIGHT_BOARD + f'<div class="sb" style="width:1360px;height:{height};box-sizing:border-box;padding:44px 40px;'
            f'background:#f6f6f4;font-family:Inter,sans-serif;color:#161616">{inner}</div>')


# The station's boards are bright (the owner, 2026-12-17), screens and posters alike; the manual's shared frame classes
# are dark, so they are set again here, for these boards only.
BRIGHT_BOARD = (f"<style>.sb .scr{{font-family:{FONT},sans-serif;font-weight:500}}"
                ".sb h1{color:#161616}.sb>p{color:#55555a!important}.sb .note{color:#3a3a3e}"
                ".sb .note b{color:#161616}.sb .h{color:#55555a}.sb table{color:#2a2a2e}"
                ".sb td,.sb th{border-bottom-color:#d8d8dc}.sb th{color:#6e6e73}"
                ".sb .scr{box-shadow:0 0 0 3px #c8c8cc}</style>")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--canvas", type=pathlib.Path, help="also write the canvas's .dc.html files here")
    ap.add_argument("--theme", choices=("light", "dark"), default="light")
    ap.add_argument("--only", help="draw only the boards whose file name starts with this")
    args = ap.parse_args()
    set_theme(args.theme)
    chrome = build.find_chrome()
    build.OUT.mkdir(exist_ok=True)
    sizes = {}
    import proposal_boards
    for file, canvas_name, title_text, make in BOARDS + proposal_boards.BOARDS:
        if args.only and not file.startswith(args.only + "_"):
            continue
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
