"""The unit's screens, drawn in HTML: the manual's boards are a design guide, not a record of one build.

Each screen is drawn at the panel's size (280 x 456 portrait, 456 x 280 landscape) with absolute positions, from the
look of firmware v1.4.1, in the settings' defaults. SCREENS maps a name to its HTML."""
import functools
import math
import pathlib
import re


ORANGE = "#ff9800"
GREY = "#424242"
RED = "#d32f2f"
DANGER = "#c62828"          # the one red: a row or a button whose action cannot be undone
LEFT, RIGHT, LEVEL = "#03a9f4", "#ffc107", "#8bc34a"     # the defaults: Light blue, Amber, Light green


def box(x, y, w, h, inner="", style=""):
    return f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;{style}">{inner}</div>'


def screen(kind, inner, bg="#000"):
    w, h = (280, 456) if kind == "P" else (456, 280)
    return (f'<div class="scr {kind}" style="position:relative;padding:0;background:{bg};width:{w}px;height:{h}px">'
            f'{inner}</div>')


def text(x, y, w, s, size=20, colour="#fff", align="left", lh=None, weight=400):
    lh = lh or round(size * 1.22)
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;font-size:{size}px;line-height:{lh}px;'
            f'color:{colour};text-align:{align};font-weight:{weight}">{s}</div>')


def button(x, y, w, h, label, bg=GREY, size=30, colour="#fff"):
    return box(x, y, w, h, label, f"background:{bg};border-radius:22px;display:flex;align-items:center;"
                                  f"justify-content:center;font-size:{size}px;color:{colour}")


# ---- icons, drawn as simple strokes --------------------------------------------------------------------------------

def _svg(w, h, body, vb=None):
    return (f'<svg width="{w}" height="{h}" viewBox="{vb or f"0 0 {w} {h}"}" aria-hidden="true" '
            f'style="display:block">{body}</svg>')


WIFI = _svg(24, 18, '<g fill="none" stroke="#fff" stroke-width="2.4" stroke-linecap="round">'
                    '<path d="M2 7 Q12 -1 22 7"></path><path d="M6 11 Q12 5.5 18 11"></path></g>'
                    '<circle cx="12" cy="15" r="2.2" fill="#fff"></circle>')
BATTERY = _svg(26, 14, '<rect x="1" y="1" width="21" height="12" rx="2" fill="none" stroke="#fff" stroke-width="2">'
                       '</rect><rect x="4" y="4" width="15" height="6" fill="#fff"></rect>'
                       '<rect x="23" y="4.5" width="2.5" height="5" fill="#fff"></rect>')
CHEVRON = _svg(30, 36, f'<path d="M22 4 L8 18 L22 32" fill="none" stroke="{ORANGE}" stroke-width="5" '
                       f'stroke-linecap="round" stroke-linejoin="round"></path>')
CHECK = _svg(26, 22, '<path d="M3 11 L10 18 L23 4" fill="none" stroke="#fff" stroke-width="4" '
                     'stroke-linecap="round" stroke-linejoin="round"></path>')


def icon(kind):
    o = ORANGE
    paths = {
        "bell": f'<path d="M5 17 L19 17 L17 14 L17 9 Q17 4 12 4 Q7 4 7 9 L7 14 Z" fill="{o}"></path>'
                f'<circle cx="12" cy="20" r="2" fill="{o}"></circle>',
        "list": "".join(f'<rect x="3" y="{y}" width="4" height="4" fill="{o}"></rect>'
                        f'<rect x="9" y="{y}" width="12" height="4" fill="{o}"></rect>' for y in (4, 10, 16)),
        "bluetooth": f'<path d="M7 7 L17 16 L12 21 L12 3 L17 8 L7 17" fill="none" stroke="{o}" stroke-width="2.4" '
                     f'stroke-linejoin="round"></path>',
        "level": f'<path d="M3 11 L21 3 L13 21 L11 13 Z" fill="{o}"></path>',
        "compass": f'<circle cx="12" cy="12" r="9.6" fill="none" stroke="{o}" stroke-width="2.4"></circle>'
                   f'<g transform="rotate(45 12 12)"><path d="M12 4.6 L14.8 12 L9.2 12 Z" fill="{o}"></path>'
                   f'<path d="M9.2 12 L14.8 12 L12 19.4 Z" fill="none" stroke="{o}" stroke-width="1.6" '
                   f'stroke-linejoin="round"></path></g>',
        "loop": f'<path d="M4 10 L4 7 L18 7 M15 4 L18 7 L15 10 M20 14 L20 17 L6 17 M9 20 L6 17 L9 14" fill="none" '
                f'stroke="{o}" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"></path>',
        "image": f'<rect x="3" y="5" width="18" height="14" rx="2" fill="none" stroke="{o}" stroke-width="2.4"></rect>'
                 f'<path d="M5 17 L10 11 L14 15 L16 13 L19 17 Z" fill="{o}"></path>',
        "wifi": f'<g fill="none" stroke="{o}" stroke-width="2.6" stroke-linecap="round"><path d="M2 9 Q12 0 22 9">'
                f'</path><path d="M6 13 Q12 8 18 13"></path></g><circle cx="12" cy="18" r="2.4" fill="{o}"></circle>',
        "battery": f'<rect x="2" y="7" width="18" height="10" rx="2" fill="none" stroke="{o}" stroke-width="2.4">'
                   f'</rect><rect x="5" y="10" width="12" height="4" fill="{o}"></rect>'
                   f'<rect x="21" y="10" width="2" height="4" fill="{o}"></rect>',
        "gear": f'<circle cx="12" cy="12" r="7" fill="none" stroke="{o}" stroke-width="5" stroke-dasharray="3.4 2">'
                f'</circle><circle cx="12" cy="12" r="5" fill="none" stroke="{o}" stroke-width="2.6"></circle>',
        "file": f'<path d="M5 3 L14 3 L19 8 L19 21 L5 21 Z" fill="{o}"></path>',
        "refresh": f'<path d="M19 8 A8 8 0 1 0 20 13" fill="none" stroke="{o}" stroke-width="2.6" '
                   f'stroke-linecap="round"></path><path d="M20 3 L20 9 L14 9" fill="none" stroke="{o}" '
                   f'stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"></path>',
        "warn": f'<path d="M12 3 L22 20 L2 20 Z" fill="none" stroke="#ffb300" stroke-width="2.4" '
                f'stroke-linejoin="round"></path><path d="M12 9 L12 14" stroke="#ffb300" stroke-width="2.4" '
                f'stroke-linecap="round"></path><circle cx="12" cy="17" r="1.4" fill="#ffb300"></circle>',
        "download": '<path d="M12 3 L12 15 M7 10 L12 15 L17 10 M4 20 L20 20" fill="none" stroke="#fff" '
                    'stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"></path>',
    }
    return _svg(24, 24, paths[kind])


def status(x, y, power="battery"):
    p = (f'{BATTERY}<span style="font-size:17px;margin-left:4px">96%</span>' if power == "battery" else "")
    return box(x, y, 120, 24, f'<div style="display:flex;align-items:center;gap:8px;justify-content:flex-end">'
                              f'{WIFI}{p}</div>', "")


# ---- settings ------------------------------------------------------------------------------------------------------

def toggle(on):
    track = ORANGE if on else "#9e9e9e"
    knob = "right:4px" if on else "left:4px"
    return (f'<div style="position:relative;width:58px;height:34px;border-radius:17px;background:{track};flex:none">'
            f'<div style="position:absolute;top:4px;{knob};width:26px;height:26px;border-radius:13px;background:#fff">'
            f'</div></div>')


def swatch(colour):
    return (f'<div style="width:34px;height:34px;border-radius:17px;background:{colour};border:2px solid #fff;'
            f'flex:none"></div>')


# A row's words keep out of the band a skin's trim may take along the button's top and bottom, in every skin
# (ADR-028, UI_TRIM_INSET_PX): the label at the largest of 24, 20 and 18 px at which it and its value fit between the
# bands (18 when none does). Measured as the unit measures: LVGL's own Montserrat, its line heights, the row's widths in settings_ui.c
FONT_FILE = (pathlib.Path(__file__).resolve().parents[3] / "devices" / "rifle" / "managed_components" / "lvgl__lvgl" / "scripts" /
             "generators" / "built_in_font" / "Montserrat-Medium.ttf")
LINE_PX = {18: 21, 20: 22, 24: 27}
TRIM_INSET_PX = 14


@functools.lru_cache(maxsize=None)
def _font(size):
    from PIL import ImageFont
    if not FONT_FILE.exists():
        raise SystemExit(f"{FONT_FILE} not found: build the unit's firmware once (idf.py -C devices/rifle reconfigure) to fetch LVGL")
    return ImageFont.truetype(str(FONT_FILE), size)


def text_lines(text, size, width):
    """Lines the text takes at `size` px in `width`, wrapped at spaces and after hyphens as LVGL wraps."""
    text = re.sub(r"<[^>]+>", " ", text).replace("&nbsp;", " ").replace("&amp;", "&")
    words = re.findall(r"[^ -]+-?|-", text)
    lines, line = 1, ""
    for word in words:
        trial = (line + (" " if line and not line.endswith("-") else "") + word) if line else word
        if line and _font(size).getlength(trial) > width:
            lines, line = lines + 1, word
        else:
            line = trial
    return lines


def row_label_px(label, value, width, height):
    """The label's size on the unit: the largest of 24, 20 and 18 px at which the words keep out of the trims' bands."""
    under = 4 + text_lines(value, 18, width) * LINE_PX[18] if value else 0
    for size in (24, 20):
        if text_lines(label, size, width) * LINE_PX[size] + under <= height - 2 * TRIM_INSET_PX:
            return size
    return 18


def setting_row(r, w, h):
    """A row: (label, value) or a dict with toggle / swatch / icon / reset / info."""
    if isinstance(r, tuple):
        r = {"label": r[0], "value": r[1] if len(r) > 1 else None}
    if r.get("info"):
        return (f'<div style="width:{w}px;min-height:{h}px;display:flex;align-items:center;padding:0 20px;'
                f'box-sizing:border-box;font-size:19px;line-height:22px;color:#fff">{r["info"]}</div>')
    bg = DANGER if r.get("reset") else GREY      # one red for whatever cannot be undone
    left = f'<div style="flex:none;margin-right:12px">{icon(r["icon"])}</div>' if r.get("icon") else ""
    value = (f'<div style="font-size:18px;line-height:21px;color:{ORANGE}">{r["value"]}</div>'
             if r.get("value") else "")
    right = toggle(r["toggle"]) if "toggle" in r else (swatch(r["swatch"]) if r.get("swatch") else "")
    # The words' width as settings_ui.c lays the row out: its padding, the icon and the switch or swatch with their gaps
    room = (w - (16 if right else 20) - (16 if left else 20) - (20 + 12 if left else 0) -
            (60 + 12 if "toggle" in r else 44 + 12 if r.get("swatch") else 0))
    size = row_label_px(r["label"], r.get("value"), room, h)
    label_css = {24: "font-size:23px;line-height:26px", 20: "font-size:19px;line-height:22px",
                 18: "font-size:17px;line-height:21px"}[size]
    return (f'<div style="width:{w}px;height:{h}px;background:{bg};border-radius:22px;display:flex;align-items:center;'
            f'padding:0 {16 if right else 20}px 0 {16 if left else 20}px;box-sizing:border-box;flex:none">{left}'
            f'<div style="flex:1;min-width:0"><div style="{label_css}">{r["label"]}</div>{value}'
            f'</div>{right}</div>')


def page_p(title, rows, back=True, scroll=0.0):
    two = "<br>" in title     # a long title takes two lines under the status, in a smaller font
    head = (button(8, 8, 92, 92, CHEVRON) if back else "") + status(150, 14) + \
        (text(100, 44, 160, title, 22, ORANGE, "right", 26) if two else text(20, 52, 240, title, 27, ORANGE, "right", 32))
    body = "".join(setting_row(r, 256, 96) for r in rows)
    bar = box(270, 120 + int(scroll * 200), 4, 70, "", "background:#757575;border-radius:2px")
    return screen("P", head + box(8, 120, 256, 336, f'<div style="display:flex;flex-direction:column;gap:20px">'
                                                     f'{body}</div>', "overflow:hidden") + bar)


def page_l(title, rows, back=True):
    head = (button(8, 8, 122, 96, CHEVRON) if back else "") + status(8, 112) + \
        text(4, 140, 136, title, 24, ORANGE, "center", 28)
    body = "".join(setting_row(r, 294, 122) for r in rows)
    bar = box(450, 10, 4, 70, "", "background:#757575;border-radius:2px")
    return screen("L", head + box(150, 8, 294, 272, f'<div style="display:flex;flex-direction:column;gap:20px">'
                                                     f'{body}</div>', "overflow:hidden") + bar)


def choice_p(title, options, picked):
    head = button(8, 8, 92, 92, CHEVRON) + status(150, 14) + text(100, 44, 160, title, 22, ORANGE, "right", 26)
    rows = ""
    for i, o in enumerate(options):
        bg = "#f57c00" if o == picked else GREY
        mark = f'<div style="margin-right:12px">{CHECK}</div>' if o == picked else ""
        rows += box(8, 120 + i * 116, 256, 96, f'{mark}{o}', f"background:{bg};border-radius:22px;display:flex;"
                                                            f"align-items:center;padding:0 20px;box-sizing:border-box;"
                                                            f"font-size:23px")
    return screen("P", head + rows + box(270, 200, 4, 70, "", "background:#757575;border-radius:2px"))


def choice_l(title, options, picked):
    head = button(8, 8, 122, 96, CHEVRON) + status(8, 112) + text(4, 140, 136, title, 22, ORANGE, "center", 26)
    rows = ""
    for i, o in enumerate(options):
        bg = "#f57c00" if o == picked else GREY
        mark = f'<div style="margin-right:12px">{CHECK}</div>' if o == picked else ""
        rows += box(150, 8 + i * 142, 294, 122, f'{mark}{o}', f"background:{bg};border-radius:22px;display:flex;"
                                                             f"align-items:center;padding:0 20px;"
                                                             f"box-sizing:border-box;font-size:23px")
    return screen("L", head + rows + box(450, 150, 4, 70, "", "background:#757575;border-radius:2px"))


# ---- the level -----------------------------------------------------------------------------------------------------

def level_marks(w, h):
    """The Level background's two white marks, 20 x 8 px at each edge at mid-height, level or not: the cue for pitch
    (digital_level_view_type_1.c; they move with pitch, drawn here at none). White written as rgb() so no skin's
    colour map changes it: the unit draws them white in every skin."""
    y = h / 2 - 4
    return (f'<rect x="0" y="{y}" width="20" height="8" fill="rgb(255,255,255)"></rect>'
            f'<rect x="{w - 20}" y="{y}" width="20" height="8" fill="rgb(255,255,255)"></rect>')


def background(kind, w, h, angle=0.0):
    mid = h / 2
    if kind == "off":
        return ""
    if kind == "level_level":
        return _svg(w, h, f'<rect width="{w}" height="{h}" fill="{LEVEL}"></rect>' + level_marks(w, h))
    if kind == "level_right":           # top leaning right: the tilt colour above, the edge rising to the right
        dy = min(math.tan(math.radians(abs(angle))) * w / 2, mid - 20)     # as the view: roll gain 1.0
        return _svg(w, h, f'<rect width="{w}" height="{h}" fill="{RIGHT}"></rect>'
                          f'<polygon points="{w},{mid - dy} {w},{h} 0,{h} 0,{mid + dy}" fill="#000"></polygon>' +
                          level_marks(w, h))
    if kind.startswith("block"):
        cols = {"block_level": [None, LEVEL, None], "block_right": [None, RIGHT, RIGHT],
                "block_far": [None, None, RIGHT], "block_left": [LEFT, LEFT, None]}[kind]
        if w > h:   # landscape: the blocks still split the screen across, left to right
            pass
        third = w / 3
        return _svg(w, h, "".join(f'<rect x="{i * third}" y="0" width="{third + 0.5}" height="{h}" fill="{c}" shape-rendering="crispEdges"></rect>'
                                  for i, c in enumerate(cols) if c))
    if kind == "chevrons_left":         # top leaning right: the chevrons point left, the way to turn
        p = int(h * 0.6)                # one stripe and one gap: 0.6 of the view's height (digital_level_view_type_3.c)
        polys = ""
        c = -h
        while c < w + p:
            a = c + p / 2
            polys += (f'<polygon points="{c},{mid} {c + mid},0 {a + mid},0 {a},{mid} {a + mid},{h} {c + mid},{h}" '
                      f'fill="{RIGHT}"></polygon>')
            c += p
        return _svg(w, h, polys)
    raise ValueError(kind)


def angle_box(w, value):
    return box(w / 2 - 40, 8, 80, 48, value, "border:2px solid #fff;border-radius:8px;background:#000;"
                                             "box-sizing:border-box;display:flex;align-items:center;"
                                             "justify-content:center;font-size:32px")


def band_line(target="A", rng="440 m", nxt="next B", size=18):
    return (f'<span style="color:{ORANGE};font-size:{size + 8}px">{target}</span>'
            f'<span style="font-size:{size}px;margin-left:10px">{rng}</span>'
            f'<span style="font-size:{size}px;margin-left:14px">{nxt}</span>')


def holds(elev="2.2", ud="U", wind="R0.6", gust="0.9", big=72, small=44, colour="#fff"):
    return (f'<div style="color:{colour};line-height:1"><span style="font-size:{big}px">{elev}</span>'
            f'<span style="font-size:{round(big / 3.4)}px;margin-left:4px">{ud}</span></div>'
            f'<div style="color:{colour};line-height:1;margin-top:6px"><span style="font-size:{small}px">{wind}</span>'
            f'<span style="font-size:{round(small / 1.8)}px;margin-left:4px">/ {gust}</span></div>')


TIMER_COLOURS = {"armed": ORANGE, "running": ORANGE, "last": "#f44336", "paused": "#9e9e9e", "end": "#f44336"}


def timer_bar(x, y, w, timer):
    """The band's timer bar: a faint white track, the time left in its state's colour (level_band.c)."""
    state, frac, time = timer
    return (box(x, y, w, 6, "", "background:rgba(255,255,255,.2);border-radius:3px") +
            (box(x, y, round(w * frac), 6, "", f"background:{TIMER_COLOURS[state]};border-radius:3px") if frac > 0
             else ""), time)


def fg_match(kind, timer=None):
    """timer: (state, fraction left, time shown), or True for armed at 1:30."""
    if timer is True:
        timer = ("armed", 1.0, "1:30")
    if kind == "P":
        bar = ""
        if timer:
            track, time = timer_bar(12, 260, 210, timer)
            bar = track + text(206, 276, 64, time, 22, "#fff", "right")
        return bar + band(kind, band_line())
    bar = ""
    if timer:
        track, time = timer_bar(16, 156, 424, timer)
        bar = track + text(360, 168, 80, time, 22, "#fff", "right")
    return bar + band(kind, band_line())


def band(kind, header, values=("2.2", "U", "R0.6", "0.9"), colour="#fff", top=278):
    """The band under the level (level_band.c: from 252 px in portrait, its bar at 260 and its header at 278), shared
    by Match and Stream: a header line, then the elevation and
    the wind, in two rows in portrait and one in landscape. The timer's bar sits above it, its place kept; Stream,
    with no timer, starts its two-line header in the bar's place (top=260), its numbers where Match's are."""
    elev, ud, wind, gust = values
    if kind == "P":
        return box(12, top, 260, 210, header + f'<div style="margin-top:8px">'
                                               f'{holds(elev, ud, wind, gust, colour=colour)}</div>')
    line2 = (f'<div style="display:flex;align-items:baseline;gap:28px;margin-top:6px;line-height:1;color:{colour}">'
             f'<div><span style="font-size:60px">{elev}</span>'
             f'<span style="font-size:18px;margin-left:4px">{ud}</span></div>'
             f'<div><span style="font-size:40px">{wind}</span>'
             f'<span style="font-size:24px;margin-left:4px">/ {gust}</span></div></div>')
    return box(16, 168, 430, 108, header + line2)


CARD = [("A", "440", "2.2", "R0.6", "0.9"), ("B", "520", "3.0", "R0.7", "1.1"), ("C", "600", "3.8", "R0.9", "1.3"),
        ("D", "680", "4.8", "R1.0", "1.6"), ("E", "760", "5.8", "R1.1", "1.8")]


CARD_GREY = "#e0e0e0"                   # lv_palette_lighten(GREY, 3): the unit and the gust


def _card_text(s, size, lh, colour="#fff"):
    return f'<div style="font-size:{size}px;line-height:{lh}px;color:{colour};white-space:nowrap">{s}</div>'


def _card_range(r):
    return (f'<div style="display:flex;align-items:flex-end;gap:3px">{_card_text(r, 28, 30)}'
            f'{_card_text("m", 20, 22, CARD_GREY)}</div>')


def fg_dope(kind):
    """The dope card (level_card.c): the targets' cells from y 86 to the margin, 6 px in from the sides; the current
    target outlined. Fonts as the unit's: name 20, range 28, elevation 48, wind 28, gust 20."""
    centre = "position:absolute;top:50%;transform:translateY(-50%);display:flex;flex-direction:column"
    out = ""
    if kind == "P":     # five rows of 72 px; range at the left, the elevation's right edge 60 px in from the wind's
        for i, (t, r, e, wd, g) in enumerate(CARD):
            frame = "border-color:#fff" if i == 0 else "border-color:transparent"
            out += box(6, 86 + i * 72, 268, 72,
                       f'<div style="{centre};left:8px;align-items:flex-start">{_card_text(t, 20, 22, ORANGE)}'
                       f'{_card_range(r)}</div>'
                       f'<div style="{centre};right:68px">{_card_text(e, 48, 52)}</div>'
                       f'<div style="{centre};right:8px;align-items:flex-end">{_card_text(wd, 28, 30)}'
                       f'{_card_text("/ " + g, 20, 22, CARD_GREY)}</div>',
                       f"border:2px solid;{frame};border-radius:24px;box-sizing:border-box")
        return out      # five targets fit: no mark of where they are in the card
    for i, (t, r, e, wd, g) in enumerate(CARD[:4]):     # four columns of 111 px, each one centred stack
        frame = "border-color:#fff" if i == 0 else "border-color:transparent"
        out += box(6 + i * 111, 86, 111, 180,
                   f'<div style="{centre};left:0;right:0;align-items:center">{_card_text(t, 20, 22, ORANGE)}'
                   f'{_card_range(r)}{_card_text(e, 48, 52)}{_card_text(wd, 28, 30)}'
                   f'{_card_text("/ " + g, 20, 22, CARD_GREY)}</div>',
                   f"border:2px solid;{frame};border-radius:24px;box-sizing:border-box")
    # Where the four shown are among the five: a line along the bottom, clear of the panel's corners
    return out + box(30, 269, round(396 * 4 / len(CARD)), 3, "", "background:#fff;border-radius:1px")


STREAM_HOLDS = ("3.8", "U", "R0.9", "1.3")
STREAM_DIM = "#9e9e9e"                  # UI_COLOUR_DIM: an old hold's numbers
STREAM_STATE = "#e0e0e0"                # UI_COLOUR_TEXT_SOFT: the state while not live


def stream_header(kind, first, second, first_colour=ORANGE):
    """Live: the gun's name in orange (cut with an ellipsis where the line ends; the Kestrel sends at most 12
    characters), then the range. Portrait: two lines, the range under the name. Landscape: one line."""
    cut = "white-space:nowrap;overflow:hidden;text-overflow:ellipsis"
    if kind == "P":
        return (f'<div style="width:248px;line-height:30px;font-size:26px;color:{first_colour};{cut}">{first}</div>'
                f'<div style="line-height:20px;font-size:18px;color:{STREAM_STATE}">{second}</div>')
    return (f'<div style="display:flex;align-items:baseline;white-space:nowrap;width:424px">'
            f'<span style="color:{first_colour};font-size:26px;overflow:hidden;text-overflow:ellipsis;min-width:0">'
            f'{first}</span><span style="color:{STREAM_STATE};font-size:18px;margin-left:10px;flex:none">{second}'
            f'</span></div>')


STREAM_TOP_P = 260      # portrait: the header starts in the timer bar's place, so the numbers sit where Match's do


def fg_stream(kind, state="live"):
    """Stream in Match's band (ADR-026): the gun's name, then the range, then the holds in Match's rows. An old hold:
    the state in a word and its age in the header, the numbers grey. No hold: the state alone in the header's
    place, on up to two lines."""
    if state == "waiting":
        words = "Waiting for the Kestrel<br>(HUD-8626470)" if kind == "P" else "Waiting for the Kestrel (HUD-8626470)"
        x, y, w = (12, STREAM_TOP_P, 256) if kind == "P" else (16, 168, 424)
        return text(x, y, w, words, 20, STREAM_STATE)
    if state == "stale":
        return band(kind, stream_header(kind, "Not answering", "12 s ago", STREAM_STATE), STREAM_HOLDS, STREAM_DIM,
                    STREAM_TOP_P)
    return band(kind, stream_header(kind, "6.5cm-140-24", "603 m"), STREAM_HOLDS, top=STREAM_TOP_P)


def level(kind, bg, fg=None, angle="0", **kw):
    w, h = (280, 456) if kind == "P" else (456, 280)
    inner = background(bg, w, h, float(angle) if angle.lstrip("-").replace(".", "").isdigit() else 0.0)
    if fg == "match":
        inner += fg_match(kind, kw.get("timer", False))
    elif fg == "dope":
        inner += fg_dope(kind)
    elif fg == "stream":
        inner += fg_stream(kind, kw.get("state", "live"))
    return screen(kind, box(0, 0, w, h, inner) + angle_box(w, angle))


# ---- the other screens ---------------------------------------------------------------------------------------------

def dope_top(status, pulling=False):
    """The top of the dope tile in portrait: rows of 210 px whatever the state; the Kestrel's row is the status over
    Pull (an action: 122 px), a target's row its name line (40) over its cells. While a pull runs, Pull keeps its size
    and shows the work under way: grey, its words in orange; a tap does nothing then."""
    pull = button(8, 96, 264, 122, "Pulling…", GREY, 30, ORANGE) if pulling else \
        button(8, 96, 264, 122, "Pull", "#f57c00", 34)
    return screen("P", text(20, 38, 240, status, 18, "#e0e0e0") + pull +
                  dope_target(238, "A", "440 m", "2.2", "R0.6", "0.9"))


def dope_tile(kind, status="No pull yet", pulling=False):
    if kind == "P":
        return dope_top(status, pulling)
    pull = button(298, 8, 150, 122, "Pulling…", GREY, 26, ORANGE) if pulling else \
        button(298, 8, 150, 122, "Pull", "#f57c00", 34)
    return screen("L", text(20, 54, 260, status, 18, "#e0e0e0") + pull +
                  box(8, 176, 90, 90, f'<div style="text-align:center"><div style="color:{ORANGE};font-size:32px">A'
                                      f'</div><div style="font-size:18px">440 m</div></div>') +
                  cell(104, 148, 166, 124, "Elevation", "2.2") + cell(282, 148, 166, 124, "Wind / 0.9", "R0.6"))


def cell(x, y, w, h, label, value):
    return box(x, y, w, h, f'<div style="font-size:18px;color:#bdbdbd">{label}</div>'
                           f'<div style="font-size:38px;margin-top:4px">{value}</div>',
               f"background:{GREY};border-radius:22px;display:flex;flex-direction:column;align-items:center;"
               f"justify-content:center")


def value_editor(kind="P"):
    """value_editor.c: portrait, the value over minus and plus over Done; landscape, the value over Done in two thirds
    of the width, plus over minus in the last third."""
    title = f'<span style="color:{ORANGE}">A</span>&nbsp; Elevation'
    if kind == "L":
        return screen("L", text(8, 34, 280, title, 18, "#fff", "center") +
                      text(8, 58, 280, "2.2 U", 40, "#fff", "center") +
                      button(8, 150, 280, 122, "Done", "#0288d1", 30) +
                      button(308, 8, 140, 122, "+0.1", GREY, 30) + button(308, 150, 140, 122, "-0.1", GREY, 30))
    return screen("P", text(8, 18, 264, title, 18, "#fff", "center") +
                  text(8, 42, 264, "2.2 U", 40, "#fff", "center") +
                  button(8, 112, 122, 194, "-0.1", GREY, 30) + button(150, 112, 122, 194, "+0.1", GREY, 30) +
                  button(8, 326, 264, 122, "Done", "#0288d1", 30))


def timer_tile(armed=None):
    out = ""
    for i, t in enumerate(["1:30", "2:00", "1:00"]):
        out += button(8, 8 + i * 152, 264, 136, (f'<span style="margin-right:12px">{CHECK}</span>{t}' if t == armed else t),
                      "#f57c00" if t == armed else GREY, 42)
    return screen("P", out)


def power_menu(kind):
    if kind == "P":
        # Three actions of 122 px fill the screen: no title
        return screen("P", button(8, 42, 264, 122, "Reboot", "#f57c00", 30) +
                      button(8, 184, 264, 122, "Power off", DANGER, 30) + button(8, 326, 264, 122, "Cancel", GREY, 30))
    return screen("L", text(8, 56, 440, "Power", 22, "#fff", "center") +
                  button(8, 150, 133, 122, "Cancel", GREY, 26) + button(161, 150, 134, 122, "Reboot", "#f57c00", 26) +
                  button(315, 150, 133, 122, "Power off", DANGER, 26))


def ota_offer():
    return screen("P", text(20, 16, 240, "Important<br>update", 26, ORANGE, "left", 28) +
                  text(20, 84, 244, "Firmware v1.4.2", 17, "#fff") +
                  text(20, 124, 244, "The release's note.", 17, "#bdbdbd") +
                  button(8, 184, 264, 122, "Install", "#f57c00", 30) + button(8, 326, 264, 122, "Cancel", GREY, 30))


def ota_installed():
    return screen("P", text(8, 82, 264, "Update installed", 24, ORANGE, "center") +
                  box(8, 126, 264, 14, "", f"background:{ORANGE};border-radius:7px") +
                  text(8, 156, 264, "1910 K of 1910 K", 19, "#fff", "center") +
                  text(8, 192, 264, "Restart to run it.", 16, "#fff", "center") +
                  button(8, 326, 264, 122, "Restart", "#f57c00", 30))


def editor(title, value, minus, plus):
    """The value editor (value_editor.c): an optional grey title, the value, minus and plus, Done."""
    t = text(8, 22, 264, title, 20, "#bdbdbd", "center") if title else ""
    v = text(8, 44 if title else 34, 264, value, 46, "#fff", "center")
    return screen("P", t + v + button(8, 112, 122, 194, minus, GREY, 30) + button(150, 112, 122, 194, plus, GREY, 30) +
                  button(8, 326, 264, 122, "Done", "#0288d1", 30))


def confirm(kind, question, action, cancel="Cancel", colour=DANGER):
    """A question on its own screen, the one layout for every confirmation: the question, then the red action and
    Cancel as actions (122 px); Cancel at the bottom in portrait, on the left in landscape."""
    if kind == "P":
        return screen("P", box(16, 8, 248, 168, question, "display:flex;align-items:center;justify-content:center;"
                                                          "text-align:center;font-size:24px;line-height:30px") +
                      button(8, 184, 264, 122, action, colour, 32) + button(8, 326, 264, 122, cancel, GREY, 32))
    return screen("L", box(16, 8, 424, 134, question, "display:flex;align-items:center;justify-content:center;"
                                                      "text-align:center;font-size:24px;line-height:30px") +
                  button(8, 150, 210, 122, cancel, GREY, 32) + button(238, 150, 210, 122, action, colour, 32))


def dope_target(y, name, rng, elev, wind, gust, cells_h=162):
    """A target's row: its name line (40 px), 8 px, then its two cells (122 wide, 20 apart)."""
    head = (f'<span style="color:{ORANGE};font-size:30px">{name}</span>'
            f'<span style="font-size:20px;margin-left:12px">{rng}</span>')
    cap = f"Wind / {gust}" if gust else "Wind"
    return box(20, y, 240, 40, head) + cell(8, y + 48, 122, cells_h, "Elevation", elev) + \
        cell(150, y + 48, 122, cells_h, cap, wind)


def dope_station(first, second, pull, kind="P"):
    """The dope tile's top: what Pull would take, over Pull (dope_view.c's Kestrel row)."""
    look = ("#f57c00", "Pull") if pull else (GREY, f'<span style="margin-right:10px">{CHECK}</span>On the card') \
        if pull is None else (GREY, '<span style="color:#9e9e9e">Pull</span>')
    words = f'{first}<br><span style="color:#bdbdbd">{second}</span>' if second else first
    size = 34 if pull else 28
    if kind == "P":
        return screen("P", text(20, 28 if second else 40, 244, words, 19, "#fff", lh=25) +
                           button(8, 96, 264, 122, look[1], look[0], size) +
                           dope_target(238, "A", "113 m", "1.3", "R0.6", "0.9"))
    return screen("L", text(20, 44, 270, words, 19, "#fff", lh=25) +
                       button(298, 8, 150, 122, look[1], look[0], size) +
                       box(8, 176, 90, 90, f'<div style="text-align:center"><div style="color:{ORANGE};'
                                                f'font-size:32px">A</div><div style="font-size:18px">113 m</div></div>') +
                       cell(104, 148, 166, 124, "Elevation", "1.3") + cell(282, 148, 166, 124, "Wind / 0.9", "R0.6"))


def timer_stage(armed=False, kind="P"):
    """The timer tile with a pulled stage's time first, then the shooter's three."""
    tick = f'<span style="margin-right:12px">{CHECK}</span>'
    first = (f'<div style="text-align:center"><div style="font-size:20px;line-height:22px;'
             f'color:{"#fff" if armed else ORANGE}">Stage 4</div><div style="font-size:40px;line-height:44px;'
             f'white-space:nowrap;display:flex;align-items:center;justify-content:center">{tick if armed else ""}2:00</div></div>')
    faces = [first, "1:30", "2:00", "1:00"]
    w, h = (264, 95) if kind == "P" else (210, 122)
    return screen(kind, "".join(
        button(*((8, 8 + i * 115) if kind == "P" else (8 + i % 2 * 230, 8 + i // 2 * 142)), w, h, f,
                    "#f57c00" if armed and i == 0 else GREY, 40) for i, f in enumerate(faces)))


def station_page(linked):
    """Settings › Station (ADR-035): how to link with none linked, the unit found only while it shows; else which one."""
    if linked:
        return page_p("Station", [dict(info=f'<div style="white-space:nowrap;line-height:28px">Station-7654321<br>'
                                            f'<span style="color:{ORANGE}">Connected</span></div>'),
                                  dict(label="Forget", reset=True)])
    return page_body("Station", f'<div style="font-size:21px;line-height:28px;padding:6px 12px 0"><span style="color:{ORANGE}">'
                                f'Ready to link</span><br><br>On the station: Settings, Links, Rifle, then pick<br>'
                                f'HUD-1234567.<br><br>Keep this page open.</div>')


def station_asks():
    return confirm("P", "Link to<br>Station-7654321?<br>Pull puts its stages on your card.", "Link", "Not now", "#f57c00")


def dope_pulling():
    return dope_top("Reading target 3/5", pulling=True)


def dope_card_end():
    return screen("P", dope_target(8, "L", "", "-", "-", None) +
                  button(8, 238, 264, 96, "Clear all", DANGER, 30))


def hub_update():
    row = box(8, 120, 256, 96, f'<div style="flex:none;margin-right:12px">{icon("download")}</div>'
                               f'<div style="font-size:23px;line-height:26px">Update<br>available</div>',
              "background:#f57c00;border-radius:22px;display:flex;align-items:center;padding:0 16px;"
              "box-sizing:border-box")
    rest = box(8, 236, 256, 212, '<div style="display:flex;flex-direction:column;gap:20px">' +
               "".join(setting_row(r, 256, 96) for r in HUB[0:2]) + '</div>', "overflow:hidden")
    return screen("P", status(150, 14) + text(20, 52, 240, "Settings", 27, ORANGE, "right", 32) + row + rest +
                  box(270, 120, 4, 70, "", "background:#757575;border-radius:2px"))


def ota_offer_normal():
    return screen("P", text(20, 16, 240, "Update<br>available", 26, ORANGE, "left", 28) +
                  text(20, 84, 244, "Firmware v1.4.2", 17, "#fff") +
                  text(20, 124, 244, "The release's note.", 17, "#bdbdbd") +
                  button(8, 184, 264, 122, "Install", "#f57c00", 30) + button(8, 326, 264, 122, "Cancel", GREY, 30))


def ota_progress():
    return screen("P", text(8, 150, 264, "Downloading", 28, ORANGE, "center") +
                  box(8, 200, 264, 14, f'<div style="width:43%;height:14px;background:{ORANGE};border-radius:7px">'
                                       '</div>', "background:rgba(255,255,255,.15);border-radius:7px") +
                  text(8, 230, 264, "812 K of 1910 K", 22, "#fff", "center"))


def ota_failed():
    return screen("P", text(8, 70, 264, "Update failed", 28, "#f44336", "center") +
                  box(8, 112, 264, 14, f'<div style="width:43%;height:14px;background:{ORANGE};border-radius:7px">'
                                       '</div>', "background:rgba(255,255,255,.15);border-radius:7px") +
                  text(8, 140, 264, "812 K of 1910 K", 22, "#fff", "center") +
                  text(16, 176, 248, "The download stopped.<br>ESP_FAIL<br>The unit keeps its firmware.", 17,
                       "#fff", "center") +
                  button(8, 326, 264, 122, "Restart", "#f57c00", 30))


def qr_code(side):
    """A QR-like pattern, for the drawing only: the unit draws the real code for the set-up app."""
    import random
    rnd = random.Random(7)
    n = 29
    cell_px = side / n
    cells = set((x, y) for x in range(n) for y in range(n) if rnd.random() < 0.48)
    for fx, fy in ((0, 0), (n - 7, 0), (0, n - 7)):     # the three finder squares
        for x in range(-1, 8):
            for y in range(-1, 8):
                cells.discard((fx + x, fy + y))
        for x in range(7):
            for y in range(7):
                if x in (0, 6) or y in (0, 6) or (2 <= x <= 4 and 2 <= y <= 4):
                    cells.add((fx + x, fy + y))
    rects = "".join(f'<rect x="{x * cell_px:.2f}" y="{y * cell_px:.2f}" width="{cell_px + 0.3:.2f}" '
                    f'height="{cell_px + 0.3:.2f}" fill="#000"></rect>' for x, y in sorted(cells))
    return _svg(side, side, f'<rect width="{side}" height="{side}" fill="#fff"></rect>{rects}')


def page_body(title, body, back=True, title_size=27):
    head = (button(8, 8, 92, 92, CHEVRON) if back else "") + status(150, 14) + \
        text(100, 52 if title_size > 24 else 46, 160, title, title_size, ORANGE, "right", round(title_size * 1.15))
    return screen("P", head + box(8, 112, 264, 336, body, "overflow:hidden"))


def wifi_qr():
    return page_body("Set-up QR<br>code", f'<div style="display:flex;justify-content:center;padding-top:20px">'
                                          f'{qr_code(240)}</div>', title_size=22)


def how_to_pair():
    return page_body("How to pair", '<div style="font-size:21px;line-height:27px;padding:4px 12px 0">Once, on the '
                     'Kestrel:<br>Bluetooth &gt; Conct = Device &gt; HUD Connect &gt; Name &gt; New, then pick this '
                     'unit\'s HUD name.<br><br>The Kestrel finds this unit only while a pull is running or the level\'s '
                     'Stream foreground is on.</div>', title_size=24)


def cal_ring(frac, colour, label=""):
    r = 48
    c = 2 * 3.14159 * r
    arc = (f'<circle cx="55" cy="55" r="{r}" fill="none" stroke="{colour}" stroke-width="10" stroke-linecap="round" '
           f'stroke-dasharray="{frac * c:.1f} {c:.1f}" transform="rotate(-90 55 55)"></circle>' if frac > 0 else "")
    lab = (f'<text x="55" y="62" text-anchor="middle" font-family="Montserrat" font-size="20" fill="#fff">{label}'
           f'</text>' if label else "")
    return box(85, 186, 110, 110, _svg(110, 110, f'<circle cx="55" cy="55" r="{r}" fill="none" stroke="#424242" '
                                                 f'stroke-width="10"></circle>{arc}{lab}'))


def factory_cal(step):
    """The factory's sensor calibration (sensor_calibration_view.c), in rotation 0."""
    edge = box(30, 446, 220, 10, "", f"background:{ORANGE}")
    title_colour = "#8bc34a" if step == "pass" else "#fff"
    titles = {"intro": "Sensor calibration", "place": "Stand it on this edge", "turn": "Turn it around",
              "pass": "Pass"}
    bodies = {"intro": "About a minute, on a flat, firm surface.<br>Not calibrated",
              "place": "Screen towards you. Hands off until it beeps.",
              "turn": "Same edge down, same spot, until the ring shows 0°. Two beeps when done.",
              "pass": "Offset 0.4°<br>Surface 0.2°<br>Repeat 0.03°<br>Saving also clears the rifle zero."}
    out = text(20, 24, 240, titles[step], 27, title_colour, "center", 32) + \
        text(20, {"pass": 66, "intro": 100}.get(step, 84), 240, bodies[step], 19, "#bdbdbd", "center", 23)
    if step == "intro":
        out += button(8, 184, 264, 122, "Start", "#f57c00", 30) + button(8, 326, 264, 122, "Cancel", GREY, 30)
    elif step == "pass":
        out += button(8, 184, 264, 122, "Save", "#f57c00", 30) + button(8, 326, 264, 122, "Redo", GREY, 30)
    else:
        ring = cal_ring(0.6, ORANGE) if step == "place" else cal_ring(60 / 180, "#bdbdbd", "120°")
        out += ring + button(8, 316, 264, 122, "Cancel", GREY, 30) + edge    # above the orange edge bar
    return screen("P", out)


def level_hint(say="Hold to set zero", bg="level_right", angle="2"):
    base = level("P", bg, "match", angle)
    hint = box(40, 208, 200, 44, say, "background:rgba(0,0,0,.8);border-radius:8px;display:flex;"
                                                     "align-items:center;justify-content:center;font-size:22px")
    return base[:-len("</div>")] + hint + "</div>"


# ---- the pages, in the settings' defaults --------------------------------------------------------------------------

HUB = [dict(label="Screen", value="Match, 100%", icon="image"),
       dict(label="Stage", value="Timer 5 s, 12 targets", icon="bell"),
       dict(label="Kestrel", value="HUD-8626470", icon="bluetooth"),
       dict(label="Station", value="Not linked", icon="list"),
       dict(label="Calibrate", value="Compass not done", icon="compass"),
       dict(label="Unit", value="Connected, v1.4.1", icon="gear")]

def update_page(check, fellback=None):
    """Unit › Version and update, its Check for update row saying where the check stands, and after a fallback the
    line saying which update did not start."""
    rows = [dict(label="Check for update", value=check, icon="refresh")]
    if fellback:
        rows.append(dict(info=f"The update to {fellback} did not start: back on v1.4.1"))
    return page_p("Version and<br>update", rows + [dict(info="Version v1.4.1"),
                                                   dict(info="Built Dec  7 2026<br>ESP-IDF v6.1.1")])


SCREENS = {
    # the level and its layers
    "r2_tile_level": lambda: level("P", "level_right", "match", "2"),
    "r2_layer_bg0": lambda: level("P", "level_right", "match", "8"),
    "r2_layer_bg1": lambda: level("P", "block_left", "match", "-2"),
    "r2_layer_bg2": lambda: level("P", "chevrons_left", "match", "6"),
    "r2_layer_bg3": lambda: level("P", "off", "match", "0"),
    "r3_layer_bg1": lambda: level("L", "block_far", "match", "4"),
    "r3_layer_bg2": lambda: level("L", "chevrons_left", "match", "6"),
    "r2_layer_fg0": lambda: level("P", "level_right", "match", "2"),
    "r2_layer_fg1": lambda: level("P", "level_right", None, "2"),
    "r2_layer_fg2": lambda: level("P", "level_right", "dope", "2"),
    "r3_layer_fg0": lambda: level("L", "level_right", "match", "2"),
    "r3_layer_fg2": lambda: level("L", "level_right", "dope", "2"),
    # Stream
    "r2_stream_live": lambda: level("P", "level_right", "stream", "2"),
    "r3_stream_live": lambda: level("L", "level_right", "stream", "2"),
    "r2_stream_stale": lambda: level("P", "level_right", "stream", "2", state="stale"),
    "r2_stream_lost": lambda: level("P", "level_right", "stream", "2", state="waiting"),
    # the timer
    "r2_tile_timer": lambda: timer_tile(),
    "r2_timer_tile_armed": lambda: timer_tile("1:30"),
    "r2_timer_armed": lambda: level("P", "level_right", "match", "2", timer=True),
    "r3_timer_armed": lambda: level("L", "level_right", "match", "2", timer=True),
    # the dope card
    "r2_tile_dope": lambda: dope_tile("P"),
    "r3_tile_dope": lambda: dope_tile("L"),
    "r2_value_editor": value_editor,
    "r3_value_editor": lambda: value_editor("L"),
    "r3_dope_pulling": lambda: dope_tile("L", "Reading target 3/5", pulling=True),
    "r3_confirm_clear": lambda: confirm("L", "Clear target A?", "Clear"),
    # power and updates
    "r2_power_menu": lambda: power_menu("P"),
    "r3_power_menu": lambda: power_menu("L"),
    "r2_ota_offer": ota_offer,
    "r2_ota_installed": ota_installed,
    # settings
    "r2_tile_settings": lambda: page_p("Settings", HUB[0:3], back=False),
    # added: the everyday states
    "r2_timer_running": lambda: level("P", "level_right", "match", "2", timer=("running", 0.69, "1:02")),
    "r2_timer_paused": lambda: level("P", "level_right", "match", "2", timer=("paused", 0.52, "0:47")),
    "r2_timer_last": lambda: level("P", "level_right", "match", "2", timer=("last", 0.08, "0:07")),
    "r2_timer_end": lambda: level("P", "level_right", "match", "2", timer=("end", 0.0, "0:00")),
    "r2_timer_editor": lambda: editor(None, "1:30", "-5 s", "+5 s"),
    "r2_dope_station": lambda: dope_station("Stage 4, Port holes", "2 targets, 2:00", True),
    "r2_dope_station_on": lambda: dope_station("Stage 4, Port holes", "from the station", None),
    "r2_timer_stage": lambda: timer_stage(),
    "r2_station": lambda: station_page(False),
    "r2_station_asks": lambda: station_asks(),
    "r2_pull_editor": lambda: editor("Targets to pull", "A to E", "-1", "+1"),
    "r2_dope_pulling": dope_pulling,
    "r2_dope_end": dope_card_end,
    "r2_confirm_clear": lambda: confirm("P", "Clear target A?", "Clear"),
    "r2_hub_update": hub_update,
    "r2_ota_offer_normal": ota_offer_normal,
    "r2_ota_progress": ota_progress,
    "r2_ota_failed": ota_failed,
    # the rest
    "r2_level_first": lambda: level("P", "level_level", "match", "--"),
    "r2_level_levelled": lambda: level("P", "level_level", "match", "0"),
    "r2_level_hint": level_hint,
    "r2_level_zero_set": lambda: level_hint("Zero set", "level_level", "0"),
    "r2_rotation": lambda: choice_p("Rotation", ["0°", "90°", "180°", "270°"], "180°"),
    "r2_calibrate_zero": lambda: page_p("Calibrate", [dict(info="Level zero +0.4°<br>Hold the angle box on the "
                                                                "level to set it"), ("Compass", "Calibrated, 52 uT")]),
    "r2_developer": lambda: page_p("Developer", [("Log level", "Info"), dict(label="USB remote control", toggle=True),
                                                dict(label="Wi-Fi remote control", toggle=False, icon="warn")]),
    "r2_developer_more": lambda: page_p("Developer", [dict(label="Rotation vector", toggle=True, icon="warn"),
                                                     ("Factory calibration", "Calibrated"),
                                                     dict(label="Reset Developer", reset=True)], scroll=1.0),
    "r2_wifi_setup": lambda: page_p("Wi-Fi", [dict(label="Wi-Fi", toggle=True), ("Set-up QR code",),
                                              dict(info="Status: provisioning")]),
    "r2_wifi_qr": wifi_qr,
    "r2_kestrel_phone": lambda: page_p("Kestrel", [("Kestrel", "Phone mode"),
                                                   dict(label="Find Kestrels nearby", value="2 found last time",
                                                        icon="refresh"),
                                                   dict(info="Your Kestrel<br>[its name]")]),
    "r2_kestrel_nearby": lambda: page_p("Kestrels<br>nearby", [dict(info="Searching: 2 found"),
                                                               ("[Kestrel name]", "Picked, -61 dBm"),
                                                               ("[Kestrel name]", "-78 dBm")]),
    "r2_how_to_pair": how_to_pair,
    "r2_cal_intro": lambda: factory_cal("intro"),
    "r2_cal_place": lambda: factory_cal("place"),
    "r2_cal_turn": lambda: factory_cal("turn"),
    "r2_cal_pass": lambda: factory_cal("pass"),
    # Check for update, and a careful row's question
    "r2_check_none": lambda: update_page("Up to date"),
    "r2_check_running": lambda: update_page("Checking… 12 s"),
    "r2_check_failed": lambda: update_page("No answer: try again"),
    "r2_fell_back": lambda: update_page("Up to date", fellback="v1.4.2"),
    "r2_power_careful": lambda: page_p("Power", [("Sleep timeout", "5 h"),
                                                 dict(label="USB current limit", value="1000 mA", icon="warn"),
                                                 dict(label="Charge current", value="500 mA", icon="warn")],
                                       scroll=0.55),
    "r2_careful_voltage": lambda: confirm("P", "Charge to 4.35 V? Only for a cell made for it: more can damage it.",
                                          "Change"),
    "r2_careful_remote": lambda: confirm("P", "Wi-Fi remote control on? Anyone on the network can then control "
                                              "the unit.", "Turn on"),
}
