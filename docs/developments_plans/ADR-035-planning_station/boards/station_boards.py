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
import random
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


def up_words(e):
    """An elevation as the rifle writes it: U up, D down, no letter for none."""
    e = round(e, 1)
    return f"{'U' if e > 0 else 'D' if e < 0 else ''}{abs(e):.1f}"


def wind_hold(r, speed):
    return 0.25 * (r / 100) ** 1.2 * speed


def mil(size_mm, r):
    return size_mm / r


def holds_text(r):
    """Elevation, wind and gust holds as shown, or None where there are none to show (past the rifle's reach)."""
    e = elev(r)
    if e is None:
        return None
    return up_words(e), f"R{wind_hold(r, WIND[0]):.1f}", f"{wind_hold(r, WIND[1]):.1f}"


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
                   face_field="#f0c27a", load_art="claude_tablet.png", rail_art="claude_rail.jpg",
                   band_art="claude_band.jpg"),
    "deepseek": dict(colours=["#cbd9f3", "#f5f9ff", "#a9beff", "#4361f0", "#d9435f", "#1b2550", "#414e78", "#3651d6",
                              "#24305e", "#8fa2d8", "#8fa2d8", "#8fa2d8", "#b9c8f5", "#d6e0fb", "#3651d6", "#414e78",
                              "#2f3a66", "#dfe8ff", "#ffffff", "#f3f8ff", "#4d6bfe"],
                     face_field="#c8ecff", load_art="deepseek_tablet.png", rail_art="deepseek_rail.jpg",
                     band_art="deepseek_band.jpg"),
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
    trim = gb.THEMES[SKIN]["trims"]["action"]
    # the rail's buttons are 208 wide, narrower than the unit's: the trim smaller and tighter in its corner, clear
    # of the words
    return re.sub(r"right \d+px top \d+px / (\d+)px (\d+)px",
                  lambda m: f"right 6px top 6px / {round(int(m.group(1)) * 0.7)}px {round(int(m.group(2)) * 0.7)}px",
                  trim)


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

# The station's backdrop (ADR-035, 35.18): one picture under the whole screen behind a thick wash, the page's
# material; the rail a glass layer floating on it, the picture through it with more of its colour. Nothing moves
# under either, so the station keeps both baked into one picture and blurs nothing while it runs.
RAIL_GLASS = (1048, 8, 224, 704)         # x, y, w, h: the rail's glass, on the right
_BACKDROP = {}
RAIL_MOOD = ""                           # her rail as the stage stands (35.20): "", "sent", "worried"


def _stand_in_picture(w=1280, h=720):
    """A stand-in until the skin's own picture: a range at the end of the day, sky, far hills, near ground."""
    from PIL import Image, ImageDraw
    rnd = random.Random(4)
    img = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / h
        d.line([(0, y), (w, y)], fill=(int(178 + 50 * t), int(196 + 20 * t), int(214 - 30 * t)))
    for base, amp, col in ((330, 40, (150, 160, 150)), (420, 30, (176, 160, 118)), (520, 22, (196, 170, 120)),
                           (630, 14, (150, 120, 84))):
        ph = [rnd.random() * 6 for _ in range(4)]
        pts = [(0, h)] + [(x, base + sum(amp / (n + 1) * math.sin(x / (180 / (n + 1)) + ph[n]) for n in range(4)))
                          for x in range(0, w + 8, 8)] + [(w, h)]
        d.polygon(pts, fill=col)
    return img


def paper(alpha=1.0):
    """Her paper (the page's role colour), as rgba: left alone by skinned(), which maps only #rrggbb."""
    c = dict(zip(ROLES, SKINS[SKIN]["colours"]))["#f4f4f1"]
    return f"rgba({int(c[1:3], 16)},{int(c[3:5], 16)},{int(c[5:7], 16)},{alpha})"


def veil(x, y, w, h):
    """In her skin, her paper behind words that lie on her band, so they read on her picture; Standard needs none."""
    if SKIN == "standard":
        return ""
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;border-radius:22px;'
            f'background:{paper(0.82)}"></div>')


def glow(x, y, w, h):
    """The same behind a page's title, with no edge: words to read, not a button to press."""
    if SKIN == "standard":
        return ""
    return (f'<div style="position:absolute;left:{x + 8}px;top:{y + 20}px;width:{w - 16}px;height:{h - 40}px;'
            f'border-radius:28px;background:{paper(0.86)};filter:blur(12px)"></div>')


BAND_H = 128                             # her band: behind the top row, 1280 x 128 (35.21)
BAND_FADE = 56                           # its foot fades into the page: no edge for a button or a tile to meet
_BAND = {}


def band_uri():
    """Her band in her mood (35.20), as the boards carry it: her world in landscape, her face after the title."""
    import base64
    import io
    from PIL import Image
    key = (SKIN, RAIL_MOOD)
    if key not in _BAND:
        art = SKINS[SKIN]["band_art"].replace(".jpg", f"_{RAIL_MOOD}.jpg" if RAIL_MOOD else ".jpg")
        img = Image.open(EDITIONS / "art" / art).convert("RGB")
        img = img.resize((W, W * img.height // img.width), Image.LANCZOS).crop((0, 0, W, BAND_H))   # her head kept
        buf = io.BytesIO()
        img.save(buf, "JPEG", quality=88)
        _BAND[key] = "data:image/jpeg;base64," + base64.b64encode(buf.getvalue()).decode()
    return _BAND[key]


def _backdrop_made():
    """The page's material and the rail, each as the JPEG the boards carry and as its picture once read back."""
    key = (THEME, SKIN, RAIL_MOOD if SKIN != "standard" else "")
    if key not in _BACKDROP:
        import io
        from PIL import Image, ImageFilter

        def jpeg(im, q=90):
            buf = io.BytesIO()
            im.save(buf, "JPEG", quality=q)
            return buf.getvalue(), Image.open(io.BytesIO(buf.getvalue())).convert("RGB")
        wash = Image.new("RGB", (W, H), (247, 247, 244) if THEME == "light" else (18, 18, 20))
        x, y, w, h = RAIL_GLASS
        if SKIN == "standard":
            pic = _stand_in_picture()

            def material(blur, amount, crop, size):
                return jpeg(Image.blend(pic.filter(ImageFilter.GaussianBlur(blur)), wash, amount).crop(crop).resize(size))
            _BACKDROP[key] = (material(90, 0.80, (0, 0, W, H), (160, 90)),
                                      material(30, 0.50, (x, y, x + w, y + h), (56, 176)))
        else:
            art = SKINS[SKIN]["rail_art"].replace(".jpg", f"_{RAIL_MOOD}.jpg" if RAIL_MOOD else ".jpg")
            pic = Image.open(EDITIONS / "art" / art).convert("RGB")                 # make_girls.py --rail
            c = dict(zip(ROLES, SKINS[SKIN]["colours"]))["#f4f4f1"]
            under = Image.new("RGB", (W, H), tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)))
            page = Image.blend(pic.resize((W, H)).filter(ImageFilter.GaussianBlur(90)), under, 0.86).resize((160, 90))
            _BACKDROP[key] = (jpeg(page), jpeg(pic.resize((w * 2, h * 2)), 86))
    return _BACKDROP[key]


def backdrop():
    """The page's material and the rail, as pictures the screen stretches. On Standard the rail is glass on one
    picture under the whole screen; in a girl's skin it is her own picture, her face where the rail is most often
    empty (between the fourth action and the status lines), and the page takes its colours."""
    import base64
    return tuple("data:image/jpeg;base64," + base64.b64encode(made[0]).decode() for made in _backdrop_made())


def backdrop_pictures():
    """The same two pictures, as the screen shows them before stretching (for the firmware's art)."""
    return tuple(made[1] for made in _backdrop_made())


def glass_edge():
    """The glass's edge: light on Standard; in a girl's skin, her frame's ring (a role colour, so hers)."""
    if SKIN != "standard":
        return "3px solid #c8c8cc"
    return f"2px solid {'rgba(255,255,255,0.9)' if THEME == 'light' else 'rgba(255,255,255,0.14)'}"


def glass(extra=""):
    """Glass floating over the page (a dialog, a numpad, a drop-down): its blur made once, as it opens."""
    light = THEME == "light"
    return (f"background:{'rgba(250,250,247,0.72)' if light else 'rgba(30,30,32,0.72)'};backdrop-filter:blur(24px);"
            f"border:{glass_edge()};border-radius:22px;"
            f"box-sizing:border-box;box-shadow:0 8px 40px rgba(0,0,0,0.2);{extra}")


def raised():
    """A lighter shade of the page for a picture's surface: higher, as Android Auto shows height, never a box."""
    return "rgba(255,255,255,0.35)" if THEME == "light" else "rgba(255,255,255,0.06)"


def art_style():
    """Her band for a board's page, once: every screen on the board shows it."""
    return "" if SKIN == "standard" else f'<style>.band-art{{background:url({band_uri()}) 0 0/100% 100%}}</style>'


def screen(inner):
    """A screen without the rail (35.21): the page's material under everything; in her skin her band behind the top
    row, fading into the page at its foot."""
    SMALL.extend(int(n) for n in re.findall(r"font-size:(\d+)px", inner) if int(n) < CAP)
    page = backdrop()[0]
    page_ = (f'<div style="position:absolute;left:0;top:0;width:{W}px;height:{H}px;border-radius:inherit;'
             f'background:url({page}) 0 0/100% 100%"></div>')
    band = ""
    if SKIN != "standard":
        art = 'class="band-art" ' if not RAIL_MOOD else ""     # her band: once in the page (art_style); a screen
        # in one of her moods (35.20) carries its own
        band = (f'<div {art}style="position:absolute;left:0;top:0;width:{W}px;height:{BAND_H}px;'
                f'border-radius:6px 6px 0 0;{"" if art else f"background:url({band_uri()}) 0 0/100% 100%;"}'
                f'-webkit-mask:linear-gradient(#000 {BAND_H - BAND_FADE}px,transparent)"></div>')
    return themed(f'<div class="scr" data-bd="1" style="position:relative;padding:0;width:{W}px;height:{H}px;border-radius:6px;'
                  f'color:#fff">{page_}{band}{inner}</div>')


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
    }[kind]


CHECK_INLINE = CHECK.replace("<svg", '<svg style="display:inline;vertical-align:-3px"')
RAIL = [("match", "Match"), ("weather", "Weather"), ("rifles", "Rifles"), ("settings", "Settings")]


LIVE = "#8bc34a"                        # messages flowing on a link: the one use of green (light theme: #2e7d32)
OFF = CAPTION                           # a link not connected: the caption grey, dark enough in sun


def wifi_arcs(c, lit=3):
    """Wi-Fi's one symbol, its dot and three arcs (make_icons.py, wifi): as a network's strength, the arcs past `lit`
    faint."""
    arcs = ("M9 16 Q12 13 15 16", "M5.5 12.5 Q12 6.5 18.5 12.5", "M2 9 Q12 0 22 9")
    return "".join(f'<path d="{d}" fill="none" stroke="{c}" stroke-width="2.4" stroke-linecap="round" '
                   f'opacity="{1 if i < lit else 0.25}"></path>' for i, d in enumerate(arcs)) + (
        f'<circle cx="12" cy="19.5" r="2" fill="{c}" opacity="{1 if lit else 0.25}"></circle>')


def strength(n, lock=False):
    """How strongly a network is heard, one arc to three; a lock when it asks for a password."""
    padlock = ('<svg width="26" height="32" viewBox="0 0 26 32" style="display:block" aria-hidden="true">'
               '<rect x="3" y="14" width="20" height="15" rx="3" fill="#fff"></rect><path d="M7.5 14 L7.5 9 Q7.5 3 13 3 '
               'Q18.5 3 18.5 9 L18.5 14" fill="none" stroke="#fff" stroke-width="3"></path></svg>' if lock else
               '<div style="width:26px"></div>')
    return f'<div style="display:flex;align-items:center;gap:16px">{padlock}{_svg(40, wifi_arcs("#fff", n))}</div>'


def switch(on):
    """On or off, the one look for it (st_switch): where the knob stands, and its colour."""
    return (f'<svg width="104" height="56" viewBox="0 0 104 56" style="display:block" aria-hidden="true">'
            f'<rect width="104" height="56" rx="28" fill="{ORANGE if on else "#757575"}"></rect>'
            f'<circle cx="{76 if on else 28}" cy="28" r="22" fill="{ON}"></circle></svg>')


def switch_row(x, y, w, words, on, sub=""):
    """The whole row is touched, not only its switch (st_switch_row)."""
    left = stacked([(words, BODY, "#fff")] + ([(sub, CAP, CAPTION)] if sub else []), pad=0)
    return card(x, y, w, 96, f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;'
                             f'padding:0 20px;box-sizing:border-box"><div>{left}</div>{switch(on)}</div>')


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


def battery_icon(percent):
    """The battery as full as it is: its case, what is in it, its pole."""
    room = 38 - 4 - 12
    return (f'<div style="position:relative;flex:none;width:44px;height:22px">'
            f'<div style="position:absolute;left:0;top:0;width:34px;height:22px;box-sizing:border-box;border-radius:6px;'
            f'border:3px solid #fff"></div>'
            f'<div style="position:absolute;left:6px;top:6px;width:{max(2, room * percent // 100)}px;height:10px;'
            f'border-radius:1px;background:#fff"></div>'
            f'<div style="position:absolute;left:35px;top:7px;width:3px;height:8px;border-radius:1px;background:#fff"></div></div>')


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
             f'<div style="display:flex;align-items:center;gap:4px;height:36px">{battery_icon(battery)}'
             f'<div style="margin-left:8px">{shown}</div></div>')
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
    if state.startswith("?"):
        return tag(state[1:])                  # what a match file left the stage lacking, in the checks' words
    if state.startswith("="):
        return f'<span style="font-size:{CAP}px">{state[1:]}</span>'     # where it stands, in a match file's words
    if state == "drops":
        return f'<span style="font-size:{BODY}px">Drops ready</span>'
    return f'<span style="font-size:{BODY}px">Ready</span>'


def stage_card(x, y, w, h, s, far, step, current=False):
    n, name, ranges, state, time = s
    quiet = state == "sent"
    inner = (f'<div style="height:100%;display:flex;flex-direction:column;padding:14px 14px 14px 18px;'
             f'box-sizing:border-box;{"opacity:0.62;" if quiet else ""}">'
             f'<div style="flex:none;font-size:{BODY}px;line-height:34px;height:68px;overflow:hidden">'
             f'<span style="color:{CAPTION}">{n}</span>&nbsp; {name}</div>'
             f'<div style="flex:1;display:flex;align-items:center">{range_strip(w - 32, ranges, far, step)}</div>'
             f'<div style="flex:none;height:84px;display:flex;flex-direction:column;justify-content:flex-end;'
             f'align-items:flex-start;line-height:40px;white-space:nowrap">{state_words(state, time, ranges)}</div></div>')
    return card(x, y, w, h, inner, focus=current)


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
            out.append(text(cx + 16, y, w + dict(COLS)["Wind"] - 16, "Elevation and wind, mil", CAP, CAPTION, "left", 30))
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


# ---- 35.3 the stage's targets: the unit's resolver, at the station's size ---------------------------------------------

# Stage 9's racks, left to right: (target, range or None where the matchbook gave none, bearing or None, how the
# bearing was found: "aimed" or "typed", inclination when aimed). Bearings are magnetic, as the unit shows them.
KYL = [("T1", 110, 232, "aimed", 2), ("T2", 135, 244, "typed", None), ("T3", 160, None, None, None),
       ("T4", None, None, None, None)]
REF = 232                               # T1, the first aimed: down the range on From above, as on the unit
LW3 = 560
KX3, KW3 = X0 + LW3 + GAP, CW - LW3 - GAP
NORTH_WORDS = "rifle • 4 min ago"
# The one input box (st_input in the firmware). Open, what is typed goes into it: a box round it, its name in the box's
# colour, a cursor that blinks; a value it held is marked whole, as the first key typed replaces it
CURSOR = (f'<span style="display:inline-block;width:4px;height:1.15em;vertical-align:-0.2em;margin:0 3px;border-radius:2px;'
          f'background:{ORANGE}"></span>')
OPEN_LOOK = f"background:#fffffe;box-shadow:inset 0 0 0 4px {ORANGE};"


def kept(value):
    return f'<span style="background:{CURRENT}">{value}</span>{CURSOR}'


def typed_within(value, unit):
    """A value typed where it stands in a line of words: a target's range in its row."""
    return (f'<span style="display:inline-block;padding:0 8px;border-radius:10px;{OPEN_LOOK}">{value}{CURSOR}{unit}</span>')


def unit_clock(rel):
    """Where the wind is from against a target's line, as the unit says it: 0:30 steps, 12:00 down the range."""
    h, half = divmod(round((rel % 360) / 15) % 24, 2)
    return f"{12 if h == 0 else h}:{'30' if half else '00'}"


def target_holds(r, brg):
    """The drawn drop, and the wind hold for the wind across this target's line (on T1's line when not aimed)."""
    cross = math.sin(math.radians(WIND[2] - (brg if brg is not None else REF)))
    return up_words(elev(r)), f"{'R' if cross >= 0 else 'L'}{wind_hold(r, WIND[0] * abs(cross)):.1f}"


def target_row(x, y, w, h, t, current=False, typing=None, north=True):
    tid, r, brg, how, _ = t
    rng = typed_within(typing, " m") if typing is not None else f"{r} m" if r else tag("Range?", CAP)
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
             f'justify-content:space-between;gap:16px"><div style="font-size:{BODY}px;white-space:nowrap;'
             f'{f"color:{ORANGE}" if typing else ""}">{caption}'
             f'</div><div style="min-width:0">{right}</div></div>')
    if typing:
        return card(x, y, w, h, inner, "#fffffe", style=OPEN_LOOK)
    return card(x, y, w, h, inner, CURRENT if current else GREY, focus=current)


def input_box(x, y, w, caption, value, typing=False, refused=""):
    """An input box with its name over what is typed (st_input, over): the weather's values, a password, a name."""
    top = tag(refused, CAP, pad=6) if refused else caption
    lines = stacked([(top, CAP, ORANGE if typing else CAPTION), (f"{value}{CURSOR}" if typing else value or "&nbsp;",
                                                                 VALUE, "#fff")])
    return card(x, y, w, 96, lines, "#fffffe" if typing else GREY, style=OPEN_LOOK if typing else "")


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
    dots = sorted((*pt(r, brg), tid) for tid, r, brg, _, _ in known)
    for x, y, _ in dots:
        out.append(f'<line x1="{cx}" y1="{cy}" x2="{x:.1f}" y2="{y:.1f}" stroke="#303033" stroke-width="2"></line>'
                   f'<circle cx="{x:.1f}" cy="{y:.1f}" r="9" fill="#fff"></circle>')
    while dots:                             # each name beside its dot; dots that touch share a row of names
        row = [dots.pop(0)]
        for d in dots[:]:
            if any(abs(d[0] - r_[0]) <= 20 and abs(d[1] - r_[1]) <= 20 for r_ in row):
                row.append(d)
                dots.remove(d)
        y = (min(d[1] for d in row) + max(d[1] for d in row)) / 2
        out.append(f'<text x="{row[-1][0] + 16:.1f}" y="{y + 8:.1f}" fill="#fff" font-size="24">'
                   f'{" ".join(d[2] for d in row)}</text>')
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
    return box(x, y, w, h, draw(w - 4, h - 4), f"background:{raised()};border-radius:22px;box-sizing:border-box;"
                                               f"overflow:hidden")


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


def wind_clock(w, h, hour, line):
    """wind_ring with the hour picked as large as the ring: a disc under its number, joined to the arrow that comes in
    to the shooter. Between two hours the disc says the half, in the two numbers' place. The resolver's (35.29), and
    35.3's too once it is built."""
    cx, cy, ro, band = w / 2, h / 2, min(w, h) / 2 - 20, 96
    ri, rm, disc = ro - band, ro - band / 2, 40
    a = math.radians(hour * 30)
    hx, hy = math.sin(a), -math.cos(a)
    tip, back = 18, 54                       # the arrow's head, from the shooter
    left = hx > 0.1 and hy < -0.1            # the line's name on the side the arrow is not
    out = [f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block">'
           f'<circle cx="{cx}" cy="{cy}" r="{rm}" fill="none" stroke="{GREY}" stroke-width="{band}"></circle>'
           f'<line x1="{cx}" y1="{cy}" x2="{cx}" y2="{cy - ri + 8}" stroke="#fff" stroke-width="3" '
           f'stroke-dasharray="10 8"></line><text x="{cx + (-28 if left else 28)}" y="{cy - ri + 34}" fill="#fff" '
           f'font-size="24" text-anchor="{"end" if left else "start"}">{line}</text>']
    for hr in range(1, 13):
        if abs((hr - hour + 6) % 12 - 6) < 1:                # under the disc
            continue
        b = math.radians(hr * 30)
        out.append(f'<text x="{cx + rm * math.sin(b):.1f}" y="{cy - rm * math.cos(b) + 12:.1f}" fill="#fff" '
                   f'font-size="{VALUE}" text-anchor="middle">{hr}</text>')
    whole = hour == int(hour)
    words, size = (f"{int(hour) or 12}", 40) if whole else (f"{int(hour) or 12}:30", 27)
    out.append(f'<line x1="{cx + rm * hx:.1f}" y1="{cy + rm * hy:.1f}" x2="{cx + (back - 4) * hx:.1f}" '
               f'y2="{cy + (back - 4) * hy:.1f}" stroke="{ORANGE}" stroke-width="14"></line>'
               f'<path d="M{cx + tip * hx:.1f} {cy + tip * hy:.1f} L{cx + back * hx - 24 * hy:.1f} {cy + back * hy + 24 * hx:.1f} '
               f'L{cx + back * hx + 24 * hy:.1f} {cy + back * hy - 24 * hx:.1f} Z" fill="{ORANGE}"></path>'
               f'<circle cx="{cx + rm * hx:.1f}" cy="{cy + rm * hy:.1f}" r="{disc}" fill="{ORANGE}"></circle>'
               f'<text x="{cx + rm * hx:.1f}" y="{cy + rm * hy + size * 0.34:.1f}" fill="{ON}" font-size="{size}" '
               f'text-anchor="middle">{words}</text><circle cx="{cx}" cy="{cy}" r="11" fill="#fff"></circle></svg>')
    return "".join(out)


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


# ---- 35.5 rifles -----------------------------------------------------------------------------------------------------

# Any number of rifles, kept on the card. In use first, then the most recently used.
RIFLES = [(RIFLE, ".22 LR • used today"), ("6.5cm-140-24", "6.5 Creedmoor • 2 Dec"),
          ("6.5cm-147-24", "6.5 Creedmoor • 14 Nov"), ("6br-108-hnd", "6 BR • 9 Nov"),
          ("308-175-20", ".308 Win • 3 Oct")]
REMOVED = [("6.5cm-140-26 old barrel", "6.5 Creedmoor • removed 30 Nov"), ("22-ctx-std", ".22 LR • removed 2 Sep")]


def find_box(x, y, w, typed, count):
    words = f'{typed}{CURSOR}' if typed else f'{CURSOR}<span style="color:{CAPTION}">Find a rifle</span>'
    return card(x, y, w, 96, bg="#fffffe", style=OPEN_LOOK, inner=f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;'
                             f'padding:0 20px;font-size:{BODY}px"><div>{words}</div><div style="font-size:{CAP}px;'
                             f'color:{CAPTION}">{count}</div></div>')


RIFLE_LW = 440


# ---- 35.6 loading a match --------------------------------------------------------------------------------------------

def check_line(ok, words, detail):
    """What the file holds in plain words; what it lacks, a tag (look here). No mark for passed."""
    head_ = (f'<div style="font-size:{BODY}px;line-height:34px">{words}</div>' if ok else
             f'<div style="line-height:34px">{tag(words, CAP)}</div>')
    return (f'<div style="margin-bottom:18px">{head_}'
            f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{detail}</div></div>')


# ---- 35.7 changing a stage at the match ------------------------------------------------------------------------------

REASONS = ["Target damaged", "Shortened for time", "Match director's call", "Other"]


def change_chip(x, y, w, h, pos, tid, rounds, was=None, picked=False):
    cap = (tag(f"was {was}"), CAP, "#fff") if was else (pos, CAP, CAPTION)
    return card(x, y, w, h, stacked([cap, (f"{tid} ×{rounds}", BODY, "#fff")], pad=16), CURRENT if picked else GREY,
                focus=picked)


KEY_ROWS = [["Esc", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "+", "Del"],
            ["` ~", "! ?", "@", "#", "$", "%", "^", "&", "* /", "( <", ") >", "[ {", "] }", "\\ |"],
            ["Tab", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "; :", "' \"", "⌫"],
            ["Sym", "Aa", "a", "s", "d", "f", "g", "h", "j", "k", "l", "↑", "_ =", "Enter"],
            ["Ctrl", "Alt", "z", "x", "c", "v", "b", "n", "m", ". ,", "←", "↓", "→", "Space"]]
FIELD_KEYS = {"Esc", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "+", "⌫", "↑", "↓", "←", "→", "Enter",
              ". ,", "Tab"}
JUMP_KEYS = {"m": "Match", "w": "Weather", "r": "Rifles", "s": "Settings", "p": "Practice", "d": "Dope card",
             "o": "On, off"}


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


def _half(title_text, scr):
    return (f'<div style="width:620px;height:374px;overflow:hidden"><div style="font:600 14px Inter,sans-serif;'
            f'color:#55555a;height:24px">{title_text}</div><div style="transform:scale(0.48);transform-origin:0 0;'
            f'width:1280px;height:720px">{scr}</div></div>')


# ---- 35.10 how to shoot: the shooter's plan on the dope -------------------------------------------------------------

PRONE = [("T1", 89, 100), ("T2", 114, 75), ("T3", 143, 100), ("T4", 170, 150), ("T5", 202, 150)]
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
    return "dialled" if h == 0 else up_words(h)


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


def _frames(title_text, frames):
    cells = "".join(f'<div><div style="font:600 14px Inter,sans-serif;color:#6e6e73;margin-bottom:4px">{t}</div>'
                    f'{_mini(inner)}</div>' for t, inner in frames)
    return (f'<div style="margin-bottom:22px"><div style="font:600 15px Inter,sans-serif;color:#161616;'
            f'margin-bottom:8px">{title_text}</div><div style="display:flex;gap:14px">{cells}</div></div>')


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


BOARDS = []      # every board is in proposal_boards while the frame is a proposal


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
TALLEST = 16000                         # the measuring window: a board as tall fails, never cut quietly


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
