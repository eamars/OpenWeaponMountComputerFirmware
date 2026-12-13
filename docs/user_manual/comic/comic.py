"""A short comic: Claude-chan and DeepSeek-chan shoot the PRS Barricade Skills Stage (the case study's stage).

    venv/Scripts/python docs/user_manual/comic/comic.py

Each panel is put together here: a scene or a close-up from art/ (comic_art.py), the girls cut out of their pictures,
the unit's real screens in each girl's skin, and the lettering (bubbles, captions, sound effects, speed lines), drawn
as HTML and SVG so it reads cleanly. Renders docs/user_manual/build/comic_p<n>.png, one
per page (give page numbers to render only those; --canvas DIR also writes the design canvas's boards). Reads left
to right."""
import base64
import io
import math
import pathlib
import sys

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "case_studies"))
import skills_stage_girls as sg                                                     # noqa: E402  (the kit's paths)
import build                                                                        # noqa: E402
import girl_boards as gb                                                            # noqa: E402
import layout                                                                       # noqa: E402
import skills_stage as ss                                                           # noqa: E402

ART = HERE / "art"
INK = "#1d1830"
PAGE_W = 1360
GUTTER = 18


# ---- pictures ---------------------------------------------------------------------------------------------------------

def data_uri(img):
    """A picture as a data URI: a JPEG when it is opaque (a scene, a close-up), a PNG when she is cut out of it."""
    buf = io.BytesIO()
    if img.mode == "RGB":
        img.save(buf, "JPEG", quality=88)
        return "data:image/jpeg;base64," + base64.b64encode(buf.getvalue()).decode()
    img.save(buf, "PNG")
    return "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode()


def picture(path, box=None):
    """A picture, or the part of it in box (left, top, right, bottom as fractions), as a data URI."""
    img = Image.open(path).convert("RGB")
    if box:
        w, h = img.size
        img = img.crop((round(box[0] * w), round(box[1] * h), round(box[2] * w), round(box[3] * h)))
    return data_uri(img)


def girl(name, height, keep=1.0, art=None):
    """A girl cut out of her picture (editions/art, or the comic's with art set): the white joined to the edge taken
    away, as the boards do, but with no sticker edge and no fade: in a panel she stands in the scene, and the panel's
    border cuts her. keep: how much of her, from the top."""
    from PIL import ImageDraw, ImageFilter
    path = (gb.ART / name) if art is None else (ART / name)
    img = Image.open(path).convert("RGB")
    w, h = img.size
    flood = Image.new("L", (w + 2, h + 2), 255)
    flood.paste(Image.eval(img.convert("L"), lambda v: 255 if v > 232 else 0), (1, 1))
    ImageDraw.floodfill(flood, (0, 0), 128)
    bg = flood.crop((1, 1, w + 1, h + 1)).point(lambda v: 255 if v == 128 else 0)
    subject = Image.eval(bg, lambda v: 255 - v).filter(ImageFilter.MinFilter(3))
    # The white between strands of hair is joined to the background too: close gaps narrower than about 12 px, so her
    # hair stays whole and only the open background goes
    subject = subject.filter(ImageFilter.MaxFilter(13)).filter(ImageFilter.MinFilter(13)).filter(
        ImageFilter.GaussianBlur(0.8))
    out = img.convert("RGBA")
    out.putalpha(subject)
    box = out.getbbox()
    out = out.crop((box[0], box[1], box[2], box[1] + round((box[3] - box[1]) * keep)))
    out = out.resize((round(out.width * height / out.height), height), Image.LANCZOS)
    return data_uri(out)


# ---- lettering --------------------------------------------------------------------------------------------------------

def bubble(x, y, w, h, words, tail, size=22, shout=False):
    """A speech bubble centred at (x, y), w by h, its tail to the point tail (in the panel's pixels)."""
    tx, ty = tail
    ang = math.atan2(ty - y, tx - x)
    spread = 0.28
    p1 = (x + w / 2 * 0.8 * math.cos(ang - spread), y + h / 2 * 0.8 * math.sin(ang - spread))
    p2 = (x + w / 2 * 0.8 * math.cos(ang + spread), y + h / 2 * 0.8 * math.sin(ang + spread))
    left, top = min(x - w / 2, tx) - 8, min(y - h / 2, ty) - 8
    vw, vh = max(x + w / 2, tx) - left + 8, max(y + h / 2, ty) - top + 8
    tail_d = f"M{p1[0] - left:.1f} {p1[1] - top:.1f} L{tx - left:.1f} {ty - top:.1f} L{p2[0] - left:.1f} {p2[1] - top:.1f} Z"
    ell = f'cx="{x - left:.1f}" cy="{y - top:.1f}" rx="{w / 2:.1f}" ry="{h / 2:.1f}"'
    svg = (f'<svg style="position:absolute;left:{left:.0f}px;top:{top:.0f}px;overflow:visible" width="{vw:.0f}" '
           f'height="{vh:.0f}" aria-hidden="true">'
           f'<path d="{tail_d}" fill="#fff" stroke="{INK}" stroke-width="6" stroke-linejoin="round"></path>'
           f'<ellipse {ell} fill="#fff" stroke="{INK}" stroke-width="6"></ellipse>'
           f'<path d="{tail_d}" fill="#fff"></path><ellipse {ell} fill="#fff"></ellipse></svg>')
    weight = 800 if shout else 700
    text = (f'<div style="position:absolute;left:{x - w / 2 + w * 0.14:.0f}px;top:{y - h / 2:.0f}px;'
            f'width:{w * 0.72:.0f}px;height:{h:.0f}px;display:flex;align-items:center;justify-content:center;'
            f'text-align:center;font-family:\'Zen Maru Gothic\',sans-serif;font-weight:{weight};font-size:{size}px;'
            f'line-height:1.25;color:{INK}">{words}</div>')
    return svg + text


def thought(x, y, w, h, words, towards, size=22):
    """A thought: a cloud-edged bubble, its tail a trail of small bubbles towards her."""
    tx, ty = towards
    bumps = 14
    scallops = "".join(
        f'<circle cx="{x + w / 2 * 0.92 * math.cos(i / bumps * 2 * math.pi):.1f}" '
        f'cy="{y + h / 2 * 0.9 * math.sin(i / bumps * 2 * math.pi):.1f}" r="{min(w, h) * 0.17:.1f}"></circle>'
        for i in range(bumps))
    trail = "".join(f'<circle cx="{x + (tx - x) * f:.1f}" cy="{y + (ty - y) * f:.1f}" r="{r}"></circle>'
                    for f, r in ((0.62, 13), (0.8, 9), (0.95, 6)))
    body = f'<ellipse cx="{x}" cy="{y}" rx="{w / 2}" ry="{h / 2}"></ellipse>{scallops}{trail}'
    svg = (f'<svg style="position:absolute;left:0;top:0;overflow:visible" width="1" height="1" aria-hidden="true">'
           f'<g fill="#fff" stroke="{INK}" stroke-width="7">{body}</g><g fill="#fff">{body}</g></svg>')
    text = (f'<div style="position:absolute;left:{x - w * 0.36:.0f}px;top:{y - h / 2:.0f}px;width:{w * 0.72:.0f}px;'
            f'height:{h:.0f}px;display:flex;align-items:center;justify-content:center;text-align:center;'
            f'font-family:\'Zen Maru Gothic\',sans-serif;font-weight:700;font-size:{size}px;line-height:1.25;'
            f'color:{INK}">{words}</div>')
    return svg + text


def caption(x, y, w, words, size=18):
    """A narration box, square, as a manga's caption."""
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;max-width:{w}px;background:#fffdf6;border:3px solid {INK};'
            f'padding:8px 12px;font-family:\'Zen Maru Gothic\',sans-serif;font-weight:700;font-size:{size}px;'
            f'line-height:1.3;color:{INK};box-sizing:border-box">{words}</div>')


def sfx(x, y, words, size=90, colour="#ffd23f", rotate=-8):
    """A sound effect: big letters, a dark outline and a white halo."""
    style = (f"position:absolute;left:{x}px;top:{y}px;transform:rotate({rotate}deg);transform-origin:left top;"
             f"font-family:'Mochiy Pop One',sans-serif;font-size:{size}px;line-height:1;white-space:nowrap;"
             f"color:{colour};paint-order:stroke fill;")
    return (f'<div style="{style}-webkit-text-stroke:{size // 5}px #fff">{words}</div>'
            f'<div style="{style}-webkit-text-stroke:{size // 12}px {INK}">{words}</div>')


def speed_lines(w, h, cx, cy, clear=0.32, n=90, colour=INK, alpha=0.85):
    """Focus lines from the edges towards (cx, cy), leaving an oval clear around it."""
    import random
    rnd = random.Random(7)
    out = []
    for i in range(n):
        a = i / n * 2 * math.pi + rnd.uniform(-0.02, 0.02)
        far = max(w, h)
        r0 = (clear + rnd.uniform(0, 0.12)) * min(w, h)
        x0, y0 = cx + math.cos(a) * r0, cy + math.sin(a) * r0
        width = rnd.uniform(0.004, 0.012)
        xa, ya = cx + math.cos(a - width) * far, cy + math.sin(a - width) * far
        xb, yb = cx + math.cos(a + width) * far, cy + math.sin(a + width) * far
        out.append(f'<path d="M{x0:.1f} {y0:.1f} L{xa:.1f} {ya:.1f} L{xb:.1f} {yb:.1f} Z"></path>')
    return (f'<svg style="position:absolute;left:0;top:0" width="{w}" height="{h}" aria-hidden="true">'
            f'<g fill="{colour}" fill-opacity="{alpha}">{"".join(out)}</g></svg>')


def wind_lines(w, h, n=26, colour="#ffffff", alpha=0.8, angle=-12):
    """Streaks of wind across the panel."""
    import random
    rnd = random.Random(11)
    out = []
    for _ in range(n):
        x, y = rnd.uniform(-0.2, 1) * w, rnd.uniform(0, 1) * h
        length = rnd.uniform(0.15, 0.45) * w
        out.append(f'<path d="M{x:.0f} {y:.0f} q{length / 2:.0f} -14 {length:.0f} 0" stroke-width="{rnd.uniform(2, 5):.1f}">'
                   f'</path>')
    return (f'<svg style="position:absolute;left:0;top:0" width="{w}" height="{h}" aria-hidden="true">'
            f'<g stroke="{colour}" stroke-opacity="{alpha}" fill="none" stroke-linecap="round" '
            f'transform="rotate({angle} {w / 2} {h / 2})">{"".join(out)}</g></svg>')


def screen(html, scale, x, y, skin):
    """The unit's real screen in a girl's skin, scaled, as an inset."""
    wrapped = sg.hand(html) if skin == "claude" else sg.gun(html)
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;transform:scale({scale});transform-origin:left top">'
            f'{wrapped}</div>')


# ---- panels -----------------------------------------------------------------------------------------------------------

_PANELS = 0


def panel(x, y, w, h, inner, bg="#fff", border=True, shape=None, spill=""):
    """A panel at (x, y) on the page; its inner content is placed in the panel's own pixels and clipped to it.
    shape: its corners as fractions of w and h, for a slanted panel (a box when None). spill: drawn over the panel and
    not clipped, for what breaks out of its border."""
    pts = shape or [(0, 0), (1, 0), (1, 1), (0, 1)]
    poly = " ".join(f"{fx * w:.1f},{fy * h:.1f}" for fx, fy in pts)
    clip = "clip-path:polygon(" + ",".join(f"{fx * 100:.2f}% {fy * 100:.2f}%" for fx, fy in pts) + ");"
    global _PANELS
    _PANELS += 1
    cid = f"panel{_PANELS}"     # the border kept inside its own shape: the same width on a slanted edge as a straight one
    edge = (f'<svg style="position:absolute;left:0;top:0" width="{w}" height="{h}" aria-hidden="true">'
            f'<defs><clipPath id="{cid}"><polygon points="{poly}"></polygon></clipPath></defs>'
            f'<polygon points="{poly}" fill="none" stroke="{INK}" stroke-width="10" clip-path="url(#{cid})"></polygon>'
            f'</svg>' if border else "")
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px">'
            f'<div style="position:absolute;inset:0;overflow:hidden;{clip}background:{bg}">{inner}</div>'
            f'{edge}<div style="position:absolute;inset:0">{spill}</div></div>')


def fill(uri, pos="center"):
    return (f'<div style="position:absolute;inset:0;background:url({uri}) {pos}/cover no-repeat"></div>')


def place(uri, x, y, height=None):
    size = f"height:{height}px" if height else ""
    return f'<img src="{uri}" style="position:absolute;left:{x}px;top:{y}px;{size}" alt="">'


# ---- the pages -------------------------------------------------------------------------------------------------------
# Left to right, top to bottom. M is the page's margin; a row's panels share its height.

M = 40
FULL = PAGE_W - 2 * M
RANGE, BEHIND, BARRICADE, STEEL = (ART / n for n in ("range_wide.jpg", "behind_line.jpg", "barricade_close.jpg",
                                                     "steel_plate.jpg"))
A, B = ss.A, ss.B


def title_lettering(x, y):
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;font-family:\'Mochiy Pop One\',sans-serif;'
            f'font-size:64px;line-height:1;color:#fff;-webkit-text-stroke:12px {INK};paint-order:stroke fill">'
            f'One Hold to Remember</div>'
            f'<div style="position:absolute;left:{x + 4}px;top:{y + 78}px;font-family:\'Zen Maru Gothic\',sans-serif;'
            f'font-weight:700;font-size:22px;color:#fff;-webkit-text-stroke:5px {INK};paint-order:stroke fill">'
            f'Claude-chan and DeepSeek-chan shoot the Skills Stage</div>')


def page1():
    y1, h1 = M, 560
    y2, h2 = y1 + h1 + GUTTER, 620
    y3, h3 = y2 + h2 + GUTTER, 600
    half = (FULL - GUTTER) // 2
    out = panel(M, y1, FULL, h1,
                fill(picture(ART / "stage.jpg"), "center 40%") +
                title_lettering(40, 40) +
                caption(FULL - 420, h1 - 80, 390, "Stage 4: the Barricade Skills Stage. Near, then far."))
    out += panel(M, y2, half, h2,
                 fill(picture(BEHIND, (0, 0, 0.6, 1))) +
                 place(girl("claude_brief.png", 600, art=True), 60, 60) +
                 bubble(half - 180, 120, 280, 170, "400, then 500.<br>Near, far.<br>One forty-five!", (half - 300, 190)))
    out += panel(M + half + GUTTER, y2, FULL - half - GUTTER, h2,
                 fill(picture(BEHIND, (0.4, 0, 1, 1))) +
                 place(girl("deepseek_worried.png", 600), 100, 60) +
                 bubble(170, 110, 260, 150, "Ten shots…<br>five positions…", (260, 210), 21))
    out += panel(M, y3, FULL, h3,
                 fill(picture(RANGE, (0, 0.2, 1, 0.9)), "center") +
                 place(girl("claude_wink_0.png", 640), 120, 30) +
                 bubble(600, 110, 280, 150, "Leave the<br>planning to me ♪", (470, 190)))
    return out, y3 + h3 + M


def page2():
    half = (FULL - GUTTER) // 2
    y1, h1 = M, 560
    y2, h2 = y1 + h1 + GUTTER, 600
    y3, h3 = y2 + h2 + GUTTER, 620
    out = panel(M, y1, half, h1,
                fill(picture(RANGE, (0.1, 0.1, 0.7, 0.8))) +
                place(girl("claude_binoculars.png", 560), 40, 40) +
                bubble(half - 150, 90, 240, 130, "There's B,<br>past A.", (half - 260, 170)))
    out += panel(M + half + GUTTER, y1, FULL - half - GUTTER, h1,
                 fill(picture(RANGE, (0.3, 0.1, 0.9, 0.8))) +
                 place(girl("claude_sight.png", 560), 10, 40) +
                 screen(ss.aim(A), 0.46, FULL - half - GUTTER - 150, 20, "claude") +
                 screen(ss.aim(B), 0.46, FULL - half - GUTTER - 150, 250, "claude") +
                 caption(20, h1 - 70, 300, "Sight along the top edge. Set, and set."))
    w3 = 760
    out += panel(M, y2, w3, h2,
                 fill(picture(RANGE, (0, 0, 1, 0.62)), "center top") + wind_lines(w3, h2, alpha=0.9) +
                 place(girl("claude_kestrel.png", 620), 20, 30) +
                 screen(ss.wind_aim(), 0.6, 520, 250, "claude") +
                 bubble(560, 110, 290, 150, "1.5, gusting 2.5…<br>from 310!", (420, 170)))
    w4 = FULL - w3 - GUTTER
    out += panel(M + w3 + GUTTER, y2, w4, h2,
                 '<div style="position:absolute;inset:0;background:radial-gradient(circle at 50% 45%,#fff3e6,#ffd9b8)">'
                 '</div>' + speed_lines(w4, h2, w4 / 2, h2 * 0.45, clear=0.42, n=70, colour="#e8702a", alpha=0.35) +
                 screen(ss.card_solved(), 1.05, (w4 - 280 * 1.05) / 2, 70, "claude") +
                 caption(20, 14, w4 - 40, "Both holds, worked out."))
    w5 = 500
    out += panel(M, y3, w5, h3,
                 fill(picture(BEHIND, (0.1, 0, 0.8, 1))) +
                 place(girl("claude_tap.png", 600), 0, 40) +
                 bubble(w5 - 130, 110, 200, 120, "Send!", (w5 - 240, 200), 30, True))
    w6 = FULL - w5 - GUTTER
    out += panel(M + w5 + GUTTER, y3, w6, h3,
                 fill(picture(ART / "deepseek_dial.jpg"), "center 40%") +
                 sfx(30, 30, "pi-pi", 44, "#9fb4ff", -4) +
                 screen(ss.gun_dope(), 0.6, w6 - 200, 30, "deepseek") +
                 sfx(60, h3 - 230, "click click", 40, "#ffd23f", -8) +
                 bubble(w6 - 250, h3 - 130, 400, 170, "A dialled: 1.7 up, 0.2 left.<br>B: 0.8 up.<br>"
                        "One hold to remember ♡", (w6 - 380, h3 - 250), 20))
    return out, y3 + h3 + M


def tally(x, y, shots):
    """The run's ten shots as dots, in course-of-fire order (A, B at each position): h a hit, m a miss, . to come."""
    out = []
    for i, c in enumerate(shots.ljust(10, ".")):
        cx = x + i * 26 + (8 if i % 2 else 0) + (i // 2) * 8
        if c == "h":
            out.append(f'<circle cx="{cx}" cy="{y}" r="9" fill="#e8702a" stroke="{INK}" stroke-width="3"></circle>')
        elif c == "m":
            out.append(f'<circle cx="{cx}" cy="{y}" r="9" fill="#fff" stroke="{INK}" stroke-width="3"></circle>'
                       f'<path d="M{cx - 5} {y - 5} L{cx + 5} {y + 5} M{cx + 5} {y - 5} L{cx - 5} {y + 5}" '
                       f'stroke="#d33" stroke-width="3" stroke-linecap="round"></path>')
        else:
            out.append(f'<circle cx="{cx}" cy="{y}" r="8" fill="#fff" fill-opacity=".85" stroke="{INK}" '
                       f'stroke-width="2" stroke-dasharray="3 3"></circle>')
    return (f'<svg style="position:absolute;left:0;top:0;overflow:visible" width="1" height="1" aria-hidden="true">'
            f'{"".join(out)}</svg>')


# The barricade's positions in the order she takes them; each drawn from behind her (props.py, comic_art.py behind)
ORDER = {1: "low_left", 2: "low_right", 3: "high_left", 4: "high_right"}


FOCUS = {"low_left": "30% center", "low_right": "72% center", "high_left": "38% center", "high_right": "62% center"}


def position(w, h, n, shots, extra=""):
    """One position of the run, from behind her at the barricade: its number, and the tally after it."""
    return (fill(picture(ART / f"behind_{ORDER[n]}.jpg"), FOCUS[ORDER[n]]) +
            caption(46, 14, 220, f"Position {n}") + tally(30, h - 34, shots) + extra)


def page3():
    wl = 460
    wr = FULL - wl - GUTTER
    y1, h1 = M, 900
    out = panel(M, y1, wl, h1,
                fill(picture(BARRICADE, (0, 0, 0.55, 1))) +
                place(girl("deepseek_rifle_up.png", 820), -60, 120) +
                screen(ss.gun_run(("armed", 1.0, "1:45")), 0.5, wl - 190, 30, "deepseek") +
                caption(20, 20, 240, "Shooter up. Port arms, 2 yd behind."),
                shape=[(0, 0), (1, 0), (0.9, 1), (0, 1)])
    xr = M + wl + GUTTER - 46
    wr += 46
    hb = 330
    out += panel(xr, y1, wr, hb,
                 '<div style="position:absolute;inset:0;background:#eef2ff"></div>' +
                 speed_lines(wr, hb, wr / 2, hb / 2, clear=0.3, n=120) +
                 sfx(wr / 2 - 210, hb / 2 - 75, "BEEP!", 140, "#ffd23f", -6),
                 shape=[(0.06, 0), (1, 0), (1, 1), (0.03, 1)])
    yp, hp = y1 + hb + GUTTER, h1 - hb - GUTTER
    wp = (wr - GUTTER) // 2
    out += panel(xr, yp, wp, hp,
                 position(wp, hp, 1, "hh",
                          sfx(wp - 230, 70, "KANG", 46, "#ffd23f", -10) + sfx(wp - 200, 150, "KANG", 40, "#ffd23f", -6)),
                 shape=[(0.05, 0), (1, 0), (0.94, 1), (0, 1)])
    out += panel(xr + wp + GUTTER - 30, yp, wr - wp - GUTTER + 30, hp,
                 position(wr - wp - GUTTER + 30, hp, 2, "mh",
                          screen(ss.gun_run(("running", 0.7, "1:11"), "level_right", "4"), 0.42, 40, 150, "deepseek") +
                          sfx(30, 360, "puff…", 38, "#c9c3b5", -4) + sfx(120, 430, "KANG", 40, "#ffd23f", -8) +
                          caption(46, 70, 260, "The level says canted. A, rushed.", 15)),
                 shape=[(0.1, 0), (1, 0), (1, 1), (0.04, 1)])
    y2, h2 = y1 + h1 + GUTTER, 560
    w4 = 780
    out += panel(M, y2, w4, h2,
                 fill(picture(ART / "deepseek_gust.jpg"), "40% center") +
                 wind_lines(w4, h2, n=40, colour="#7d93d6", alpha=0.55, angle=-8) +
                 caption(20, 20, 260, "Position 3. A: a hit.") + tally(40, h2 - 40, "hhmhh") +
                 sfx(300, 30, "fwoosh", 52, "#9fb4ff", -6) +
                 thought(w4 - 200, h2 - 130, 250, 160, "Gust…<br>B takes<br>0.1 left.", (w4 - 330, h2 - 300), 22),
                 shape=[(0, 0), (1, 0), (0.93, 1), (0, 1)])
    w5 = FULL - w4 - GUTTER + 50
    out += panel(M + w4 + GUTTER - 50, y2, w5, h2,
                 fill(picture(BEHIND, (0.5, 0, 1, 1))) +
                 place(girl("claude_watch.png", 580, art=True), 0, 40) +
                 thought(w5 - 120, 110, 190, 120, "Go…!", (w5 - 210, 210), 28),
                 shape=[(0.09, 0), (1, 0), (1, 1), (0.02, 1)])
    y3, h3 = y2 + h2 + GUTTER, 300
    w6 = (FULL - GUTTER) // 2
    out += panel(M, y3, w6, h3,
                 fill(picture(STEEL), "center 40%") +
                 speed_lines(w6, h3, w6 * 0.55, h3 / 2, clear=0.3, n=80, alpha=0.55) +
                 sfx(w6 * 0.55 - 120, 70, "KANG!", 100, "#ffd23f", -8) +
                 caption(20, 20, 300, "B, 0.1 left: a hit.") + tally(30, h3 - 36, "hhmhhh"))
    out += panel(M + w6 + GUTTER, y3, FULL - w6 - GUTTER, h3,
                 position(FULL - w6 - GUTTER, h3, 4, "hhmhhhhh",
                          sfx(60, 90, "KANG", 54, "#ffd23f", -10) + sfx(110, 170, "KANG", 48, "#ffd23f", -6)),
                 shape=[(0.03, 0), (1, 0), (1, 1), (0, 1)])
    return out, y3 + h3 + M


def page4():
    y1, h1 = M, 260
    out = panel(M, y1, FULL, h1,
                '<div style="position:absolute;inset:0;background:#1d1830"></div>' +
                screen(ss.gun_run(("last", 0.086, "0:09"), "level_level", "0"), 0.5, 120, 14, "deepseek") +
                sfx(380, 60, "pi…  pi…  pi…", 70, "#ff6b6b", -3) +
                caption(FULL - 420, h1 - 70, 390, "The repeat position. A: a hit. 0:09.") + tally(420, h1 - 40, "hhmhhhhhh"))
    y2, h2 = y1 + h1 + GUTTER, 360
    out += panel(M, y2, FULL, h2, fill(picture(ART / "deepseek_breath.jpg", (0, 0.18, 1, 0.62)), "center"))
    y3, h3 = y2 + h2 + GUTTER, 680
    out += panel(0, y3, PAGE_W, h3,
                 fill(picture(RANGE, (0, 0.05, 1, 0.75)), "center") +
                 speed_lines(PAGE_W, h3, 470, 330, clear=0.36, n=110) +
                 place(girl("deepseek_aim.png", 700), 40, 110) +
                 sfx(790, 150, "KANG!", 130, "#ffd23f", -10) +
                 screen(ss.gun_run(("last", 0.03, "0:03"), "level_level", "0"), 0.6, 1120, 360, "deepseek") +
                 caption(860, h3 - 90, 240, "B. 0:03 left.", 22) + tally(500, h3 - 40, "hhmhhhhhhh"),
                 border=False)
    y4, h4 = y3 + h3 + GUTTER, 520
    half = (FULL - GUTTER) // 2
    out += panel(M, y4, half, h4,
                 fill(picture(BEHIND, (0, 0, 0.6, 1))) +
                 place(girl("deepseek_pout.png", 560, art=True), 90, 40) +
                 bubble(150, 80, 260, 120, "Nine for ten!", (-20, 40), 24) +
                 bubble(half - 170, h4 - 120, 290, 150, "I rushed A<br>on position two…", (half - 300, h4 - 220), 20))
    out += panel(M + half + GUTTER, y4, FULL - half - GUTTER, h4,
                 fill(picture(BEHIND, (0.4, 0, 1, 1))) +
                 place(girl("claude_kind.png", 560, art=True), 40, 40) +
                 bubble(half - 190, 120, 300, 170, "Your level saw it,<br>didn't it?<br>Next time ♪", (half - 330, 200), 20) +
                 caption(20, h4 - 70, 360, "Turrets to zero, card cleared. Next stage!"))
    return out, y4 + h4 + M


PAGES = (page1, page2, page3, page4)


def canvas_page(n, root, height, css):
    """Page n as the design canvas's board."""
    import json
    props = json.dumps({"$preview": {"width": PAGE_W, "height": height}})
    return ("<!doctype html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
            f"<title>One Hold to Remember, page {n}</title>\n<script src=\"./support.js\"></script>\n</head>\n<body>\n"
            f"<x-dc>\n<helmet>\n{gb.FONTS}\n<style>\n{css}\n</style>\n</helmet>\n{root}\n</x-dc>\n"
            f"<script type=\"text/x-dc\" data-dc-script data-props='{props}'>\n"
            "class Component extends DCLogic {\n  renderVals() {\n    return {};\n  }\n}\n</script>\n</body>\n</html>\n")


def render(n, chrome, css, canvas=None):
    """Page n, to build/comic_p<n>.png, and with canvas as the design canvas's board too."""
    global _PANELS
    _PANELS = 0
    inner, height = PAGES[n - 1]()
    root = f'<div style="position:relative;width:{PAGE_W}px;height:{height}px;background:#fff">{inner}</div>'
    html = (f'<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><title>One Hold to Remember, page {n}'
            f'</title>{gb.FONTS}<style>{css}body{{margin:0;background:#fff}}</style></head><body>{root}</body>'
            f'</html>\n')
    path = build.OUT / f"comic_p{n}.html"
    path.write_text(html, encoding="utf-8")
    png = build.OUT / f"comic_p{n}.png"
    build.shoot(chrome, path, png, height)
    if canvas:
        canvas.mkdir(parents=True, exist_ok=True)
        (canvas / f"ComicPage{n}.dc.html").write_text(canvas_page(n, root, height, css), encoding="utf-8")
    print(png, height)


def main():
    """comic.py [page ...] [--canvas DIR]: --canvas also writes each page as the design canvas's board."""
    args = sys.argv[1:]
    canvas = None
    if "--canvas" in args:
        i = args.index("--canvas")
        canvas = pathlib.Path(args[i + 1])
        del args[i:i + 2]
    pages = [int(a) for a in args] or range(1, len(PAGES) + 1)
    css = layout.CSS + gb.css(sg.DUO) + sg.CSS
    chrome = build.find_chrome()
    build.OUT.mkdir(exist_ok=True)
    for n in pages:
        render(n, chrome, css, canvas)

if __name__ == "__main__":
    main()
