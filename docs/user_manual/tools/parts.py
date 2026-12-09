"""The board's frame and its CSS, and the compass routine's pictograms and ring (boards 2.1 to 2.4)."""
import math

FONTS = ('<link href="https://fonts.googleapis.com/css2?family=Montserrat:wght@400;500'
         '&amp;family=Inter:wght@400;500;600&amp;display=swap" rel="stylesheet">')

CSS = """body{margin:0}
.scr{background:#000;border-radius:30px;box-sizing:border-box;padding:8px;font-family:Montserrat,sans-serif;color:#fff;box-shadow:0 0 0 3px #303033;overflow:hidden;flex:none}
.L{width:456px;height:280px}.P{width:280px;height:456px}
.row{background:#424242;border:0;border-radius:22px;color:#fff;font-family:Montserrat,sans-serif;display:flex;flex-direction:column;justify-content:center;align-items:flex-start;box-sizing:border-box;padding:0 20px;text-align:left;flex:none}
.cell{background:#424242;border:0;border-radius:22px;color:#fff;font-family:Montserrat,sans-serif;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:2px;box-sizing:border-box;padding:0 8px;text-align:center}
.btn{width:264px;height:122px;border:0;border-radius:22px;color:#fff;font-family:Montserrat,sans-serif;font-size:32px;flex:none}
.go{background:#f57c00}.no{background:#424242}.red{background:#c62828}
.lab{font-size:24px;line-height:29px}
.val{font-size:20px;line-height:25px;color:#ff9800}
.cap{font-size:20px;line-height:25px;color:#bdbdbd}
.t{font-size:28px;line-height:34px;font-weight:500;text-align:center}
.body{font-size:20px;line-height:23px;color:#bdbdbd;text-align:center;padding:0 12px}
.body b{color:#fff;font-weight:400}
.note{font-family:Inter,sans-serif;font-size:14px;line-height:20px;color:#b8b8bc;margin:12px 0 0}
.note b{color:#f0f0f0;font-weight:600}
.h{font-size:13px;font-weight:600;color:#d0d0d4;letter-spacing:.5px;margin-bottom:10px}
.open{border:1px dashed #ff9800;border-radius:10px;padding:10px 14px;margin-top:12px;font-family:Inter,sans-serif;font-size:14px;line-height:20px;color:#ffcc80}
.open b{color:#ffe0b2;font-weight:600}
table{border-collapse:collapse;font-size:14px;line-height:20px;color:#d8d8dc}
td,th{padding:7px 12px;border-bottom:1px solid #2e2e32;text-align:left;vertical-align:top}
th{color:#8e8e93;font-weight:500}
a{color:#ffb74d}a:hover{color:#ffe0b2}"""

# The unit as a pictogram, upright, screen towards you, centred on 0,0
UNIT = ('<rect x="-18" y="-30" width="36" height="60" rx="8" fill="#1c1c1e" stroke="#fff" stroke-width="3"></rect>'
        '<rect x="-10" y="-3" width="20" height="6" rx="3" fill="#ff9800"></rect>')

_n = [0]


def _marker(colour):
    _n[0] += 1
    mid = f"m{_n[0]}"
    return mid, (f'<defs><marker id="{mid}" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="4" markerHeight="4" '
                 f'orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="{colour}"></path></marker></defs>')


def move_glyph(kind, colour="#ff9800"):
    """The inside of a pictogram, in a -80..80 box: the unit and how it turns."""
    if kind == "still":
        return ('<line x1="-72" y1="30" x2="72" y2="30" stroke="#9e9e9e" stroke-width="4" stroke-linecap="round"></line>'
                '<path d="M-58,26 L-30,-2 L58,-2 L30,26 z" fill="#1c1c1e" stroke="#fff" stroke-width="4" '
                'stroke-linejoin="round"></path>'
                '<path d="M-6,15 L0,9 L22,9 L16,15 z" fill="#ff9800"></path>')
    mid, defs = _marker(colour)
    axis = 'stroke="#8e8e93" stroke-width="2" stroke-dasharray="4 5"'

    def cycle(cx, cy, rx, ry, start, width=5):
        """Two arrows chasing each other round an ellipse: keep turning, one way, all the way round."""
        out = ""
        for half in (0, 180):
            pts = " ".join(f"{cx + rx * math.cos(math.radians(start + half + i * 6)):.1f},"
                           f"{cy + ry * math.sin(math.radians(start + half + i * 6)):.1f}" for i in range(24))
            out += (f'<polyline points="{pts}" fill="none" stroke="{colour}" stroke-width="{width}" '
                    f'stroke-linecap="round" stroke-linejoin="round" marker-end="url(#{mid})"></polyline>')
        return out

    if kind == "roll":      # about the screen's normal, which points at you: a steering wheel, round the unit
        return defs + UNIT + cycle(0, 0, 50, 50, -60)
    # The unit and its arrows together are centred, the unit off the centre
    if kind == "tip":       # about the left-right axis: the arrows on the axis, beside the unit
        return (defs + f'<line x1="-72" y1="0" x2="60" y2="0" {axis}></line>' +
                f'<g transform="translate(-20 0)">{UNIT}</g>' + cycle(30, 0, 13, 30, -110, 4))
    if kind == "turn":      # about the long axis: the arrows on the axis, under the unit
        return (defs + f'<line x1="0" y1="-72" x2="0" y2="60" {axis}></line>' +
                f'<g transform="translate(0 -15)">{UNIT}</g>' + cycle(0, 35, 36, 11, 160, 4))
    raise ValueError(kind)


def ring(frac, colour, kind, size=150, label=""):
    """The factory routine's ring (ADR-011): grey track, filling; the pictogram inside."""
    r = 68
    c = 2 * 3.14159 * r
    lab = (f'<text x="0" y="66" text-anchor="middle" font-family="Montserrat" font-size="18" fill="#bdbdbd">{label}</text>'
           if label else "")
    return (f'<svg width="{size}" height="{size}" viewBox="-80 -80 160 160" aria-hidden="true">'
            f'<circle r="{r}" fill="none" stroke="#424242" stroke-width="11"></circle>'
            + (f'<circle r="{r}" fill="none" stroke="{colour}" stroke-width="11" stroke-linecap="round" '
               f'stroke-dasharray="{frac * c:.1f} {c:.1f}" transform="rotate(-90)"></circle>' if frac > 0 else '') +
            
            f'<g transform="scale(0.78)">{move_glyph(kind)}</g>{lab}</svg>')


def glyph(kind, size=150, colour="#ff9800"):
    return (f'<svg width="{size}" height="{size}" viewBox="-80 -80 160 160" style="flex:none" aria-hidden="true">'
            f'{move_glyph(kind, colour)}</svg>')


# The field gauge: how strong the field is where the unit is, against the Earth's (25 to 65 uT anywhere on it)
GAUGE_MAX_UT = 120
GAUGE_ZONES = [(0, 20, "#ffb300"), (20, 65, "#8bc34a"), (65, 80, "#ffb300"), (80, GAUGE_MAX_UT, "#ff5722")]


def gauge_word(ut):
    return ("Strong", "#ff5722") if ut > 80 else ("Clear", "#8bc34a") if 20 <= ut <= 65 else ("Some", "#ffb300")


def gauge(ut, label="Field here", width=248):
    """A word for the field (Clear, Some, Strong) over a bar of the Earth's range, a white mark where it reads."""
    word, colour = gauge_word(ut)
    bars = "".join(f'<span style="position:absolute;left:{a / GAUGE_MAX_UT * 100:.2f}%;width:'
                   f'{(b - a) / GAUGE_MAX_UT * 100:.2f}%;top:0;bottom:0;background:{c};opacity:.85"></span>'
                   for a, b, c in GAUGE_ZONES)
    x = min(ut, GAUGE_MAX_UT - 2) / GAUGE_MAX_UT * 100
    return (f'<div style="width:{width}px;display:flex;flex-direction:column;gap:6px">'
            f'<div style="display:flex;justify-content:space-between;align-items:baseline">'
            f'<span class="cap">{label} <span style="font-size:16px">{ut} uT</span></span>'
            f'<span style="font-size:24px;line-height:29px;color:{colour}">{word}</span></div>'
            f'<div style="position:relative;height:16px"><div style="position:absolute;left:0;right:0;top:4px;'
            f'height:8px;border-radius:4px;overflow:hidden">{bars}</div>'
            f'<span style="position:absolute;left:calc({x:.2f}% - 3px);top:0;width:6px;height:16px;border-radius:3px;'
            f'background:#fff;box-shadow:0 0 0 2px #000"></span></div></div>')


def portrait(title, caption, middle, body, buttons, title_colour="#fff", caption_colour="#bdbdbd"):
    """A screen of the routine, in rotation 0 as the factory routine. A button is (words, look), or a list of two
    for a pair side by side (122 x 122 each)."""
    cap = (f'<div class="cap" style="text-align:center;color:{caption_colour};height:25px">{caption}</div>'
           if caption is not None else "")
    def btn(b, style=""):
        return f'<button class="btn {b[1]}"{style}>{b[0]}</button>'
    btns = "".join(btn(b) if isinstance(b, tuple) else
                   '<div style="display:flex;gap:20px">' +
                   "".join(btn(x, ' style="width:122px;font-size:28px"') for x in b) + '</div>' for b in buttons)
    return (f'<div class="scr P" style="display:flex;flex-direction:column;align-items:center;padding-top:16px">'
            f'<div class="t" style="color:{title_colour}">{title}</div>{cap}'
            f'<div style="flex:1;display:flex;flex-direction:column;align-items:center;justify-content:center;'
            f'gap:8px;width:100%;padding:4px 0">{middle}'
            f'<div class="body">{body}</div></div>'
            f'<div style="display:flex;flex-direction:column;gap:20px">{btns}</div></div>')


def page(title, height, inner):
    return (f'<div style="width:1360px;height:{height};box-sizing:border-box;padding:44px 48px;background:#161618;'
            f'font-family:Inter,sans-serif;color:#f0f0f0">{inner}</div>')
