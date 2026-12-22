"""ADR-027's boards: the resolver's screens, drawn with the user manual's kit (docs/user_manual/tools) so they share its
parts, sizes and colours. Kept here, not in the manual, as published builds have no resolver.

    python docs/developments_plans/ADR-027-resolver_screens/boards/resolver_boards.py [--canvas DIR]

Renders into docs/user_manual/build (not tracked), as the manual's build.py does; --canvas also writes each board's
.dc.html for the boards' canvas, with sizes.json. Python from the venv at the repo root."""
import argparse
import json
import pathlib
import sys

TOOLS = pathlib.Path(__file__).resolve().parents[3] / "user_manual" / "tools"
sys.path.insert(0, str(TOOLS))

import build                                                                    # noqa: E402
import parts                                                                    # noqa: E402
from layout import col, head, note, row, title                             # noqa: E402
import re                                                                       # noqa: E402
import screens as kit                                                           # noqa: E402
from screens import (CARD_GREY, CHECK, CHEVRON, DANGER, GREY, ORANGE, box, button, icon,  # noqa: E402
                     status, text)

UNIT_FONTS = (18, 20, 24, 28, 32, 40, 48)       # Montserrat sizes in the firmware (sdkconfig.defaults.esp32s3)


def unit_font(px):
    """The unit's font nearest a size, the smaller on a tie."""
    return min(UNIT_FONTS, key=lambda f: (abs(f - px), f))


def screen(kind, inner, bg="#000"):
    """A screen of the unit, every text at a size the unit has."""
    inner = re.sub(r"font-size:(\d+)px", lambda m: f"font-size:{unit_font(int(m.group(1)))}px", inner)
    return kit.screen(kind, inner, bg)

MAIN = "#f57c00"            # the main action, and the one picked in a list (board 00)
CAPTION = "#bdbdbd"
SOFT = "#e0e0e0"

# As the Kestrel sends them (the emulator's guns): a name of at most 12 characters, its muzzle velocity, its zero
RIFLE = "6.5cm-140-24"
RIFLE_LINE = "863 m/s • zero 97 m"


# ---- parts -----------------------------------------------------------------------------------------------------------

def rows_at(x, y, w, h, items, gap=20):
    """Rows locked to the grid, top to bottom: each item is a function of (width, height) giving its HTML."""
    return "".join(box(x, y + i * (h + gap), w, h, f(w, h)) for i, f in enumerate(items))


def row_look(label, value=None, bg=GREY, left="", value_colour=ORANGE, label_size=23, frame=False):
    """A settings row's look (screens.setting_row), with the picked look of board 00: orange with a tick."""
    def draw(w, h):
        lead = f'<div style="flex:none;margin-right:12px">{left}</div>' if left else ""
        val = (f'<div style="font-size:18px;line-height:21px;color:{value_colour}">{value}</div>' if value else "")
        ring = "box-shadow:inset 0 0 0 3px #fff;" if frame else ""
        return (f'<div style="width:{w}px;height:{h}px;background:{bg};border-radius:22px;display:flex;{ring}'
                f'align-items:center;padding:0 16px 0 {16 if lead else 20}px;box-sizing:border-box">{lead}'
                f'<div style="flex:1;min-width:0"><div style="font-size:{label_size}px;line-height:26px">{label}</div>'
                f'{val}</div></div>')
    return draw


def picked(label, value):
    return row_look(label, value, MAIN, CHECK, "#fff")


def in_use(label, value):
    """The rifle in use: grey, outlined in white, with a tick, as the target card's current target."""
    return row_look(label, value, GREY, CHECK, ORANGE, frame=True)


def danger(label):
    def draw(w, h):
        return (f'<div style="width:{w}px;height:{h}px;background:{DANGER};border-radius:22px;display:flex;'
                f'align-items:center;justify-content:center;font-size:30px">{label}</div>')
    return draw


def tile_page(kind, title_text, items, back=False, scroll=0.0, title_size=27):
    """A page laid out as Settings' (screens.page_p, page_l): the title in orange, the rows locked to the grid."""
    if kind == "P":
        two = "<br>" in title_text
        head_ = (button(8, 8, 92, 92, CHEVRON) if back else "") + status(150, 14) + \
            (text(100, 44, 160, title_text, 24, ORANGE, "right", 28) if two else
             text(20, 52, 240, title_text, title_size, ORANGE, "right", 32))
        bar = box(270, 120 + int(scroll * 200), 4, 70, "", "background:#757575;border-radius:2px")
        return screen("P", head_ + rows_at(8, 120, 256, 96, items) + bar)
    head_ = (button(8, 8, 122, 96, CHEVRON) + status(8, 112) if back else status(14, 14)) + \
        text(4, 140, 136, title_text, 24, ORANGE, "center", 28)
    bar = box(450, 10 + int(scroll * 120), 4, 70, "", "background:#757575;border-radius:2px")
    return screen("L", head_ + rows_at(150, 8, 294, 122, items) + bar)


# ---- the target card --------------------------------------------------------------------------------------------------

def solved_with(lines):
    """The card's first row: what its holds are worked out with. Information, not a button."""
    def draw(w, h):
        body = "".join(f'<div style="font-size:{s}px;line-height:{round(s * 1.25)}px;color:{c}">{t}</div>'
                       for t, s, c in lines)
        return (f'<div style="width:{w}px;height:{h}px;display:flex;flex-direction:column;justify-content:center;'
                f'padding:0 16px;box-sizing:border-box;gap:4px">{body}</div>')
    return draw


IN_USE = [(RIFLE, 24, "#fff"), ("18 °C • 1009 hPa", 20, SOFT), ("Kestrel, 2 min ago", 18, CAPTION)]
NO_RIFLE = [("No rifle yet", 24, "#fff"), ("Swipe right for Rifles", 20, ORANGE)]


def stage_wind(speed="4.0 / 6.0", where="from 337°"):
    def draw(w, h):
        return (f'<div style="width:{w}px;height:{h}px;background:{GREY};border-radius:22px;display:flex;'
                f'align-items:center;padding:0 16px;box-sizing:border-box">'
                f'<div><div style="font-size:20px;line-height:24px;color:{CAPTION}">Wind</div>'
                f'<div style="font-size:28px;line-height:34px">{speed}<span style="font-size:18px;color:{SOFT}"> m/s'
                f'</span></div><div style="font-size:18px;line-height:22px;color:{ORANGE}">{where}</div></div></div>')
    return draw


def holds_cols(elev, wind, gust, wind_caption="Wind", top="", e_size=44, w_size=34):
    """The holds, one layout on every screen: an optional line on top, then two equal columns, each centred, its
    grey caption over its value: Elevation, then Wind (L or R, the gust after the slash)."""
    def draw(w, h):
        g = f'<span style="font-size:{round(w_size * 0.5)}px;color:{SOFT}">/{gust}</span>' if gust else ""
        col_ = ('<div style="flex:1;display:flex;flex-direction:column;align-items:center">'
                '<div style="font-size:18px;line-height:22px;color:' + CAPTION + '">{c}</div>'
                '<div style="font-size:{z}px;line-height:{l}px;white-space:nowrap">{v}</div></div>')
        cols = (col_.format(c="Elevation", z=e_size, l=e_size + 6, v=elev) +
                col_.format(c=wind_caption, z=w_size, l=e_size + 6, v=wind + g))
        return (f'<div style="width:{w}px;height:{h}px;display:flex;flex-direction:column;justify-content:center;'
                f'padding:0 16px;box-sizing:border-box;gap:4px">{top}'
                f'<div style="display:flex;gap:8px">{cols}</div></div>')
    return draw


def target(name, where, elev, wind, gust, current=False, kind="P", clock="3:00"):
    """A target's row: its letter, range and compass bearing; then its holds, as every holds block is laid out."""
    def draw(w, h):
        frame = "box-shadow:inset 0 0 0 3px #fff;" if current else ""
        if kind == "P":
            top = (f'<div style="font-size:20px;line-height:28px"><span style="color:{ORANGE};font-size:28px">'
                   f'{name}</span>&nbsp; {where}</div>')
            inner = holds_cols(elev, wind, gust, f"Wind • {clock}", top, 44, 34)(w, h)
        else:
            left = (f'<div style="width:96px;flex:none;padding-left:16px"><div style="color:{ORANGE};font-size:32px;'
                    f'line-height:36px">{name}</div><div style="font-size:18px;line-height:22px">{where}</div></div>')
            inner = (f'<div style="display:flex;align-items:center;height:{h}px">{left}'
                     f'{holds_cols(elev, wind, gust, f"Wind • {clock}", "", 50, 40)(w - 112, h)}</div>')
        return (f'<div style="width:{w}px;height:{h}px;background:{GREY};border-radius:22px;{frame}'
                f'box-sizing:border-box;overflow:hidden">{inner}</div>')
    return draw


def action(label, bg=MAIN, size=30):
    def draw(w, h):
        return (f'<div style="width:{w}px;height:{h}px;background:{bg};border-radius:22px;display:flex;'
                f'align-items:center;justify-content:center;text-align:center;font-size:{size}px">{label}</div>')
    return draw


def stage_p(first=IN_USE):
    """Portrait: three rows to a screen, 133 px each."""
    return screen("P", rows_at(8, 8, 264, 133, [solved_with(first), stage_wind(),
                                                target("A", "520 m • 247°", "U3.5", "R0.9", "1.3", True)]))


def stage_l():
    """Landscape: two rows to a screen, 122 px each."""
    return screen("L", rows_at(8, 8, 440, 122, [solved_with(IN_USE[:2]), stage_wind()]))


def stage_l_targets():
    return screen("L", rows_at(8, 8, 440, 122, [target("A", "520 m<br>247°", "U3.5", "R0.9", "1.3", True, "L"),
                                                target("B", "410 m<br>262°", "U2.5", "R0.6", "0.9", False, "L", "2:30")]))


def stage_empty():
    return screen("P", rows_at(8, 8, 264, 133, [solved_with(NO_RIFLE), stage_wind("0.0", "")]) +
                  box(8, 314, 264, 96, row_look("Add target")(264, 96)))


def send_row(state="Not sent yet", colour=None):
    """Send: the card's action, a row of the card's height, where the dope card stands inside it."""
    def draw(w, h):
        c = colour or "#fff"
        return (f'<div style="width:{w}px;height:{h}px;background:{MAIN};border-radius:22px;display:flex;'
                f'flex-direction:column;align-items:center;justify-content:center;text-align:center;gap:6px">'
                f'<div style="font-size:28px;line-height:32px">Send to the<br>dope card</div>'
                f'<div style="font-size:20px;line-height:24px;color:{c}">{state}</div></div>')
    return draw


def stage_end():
    return screen("P", rows_at(8, 8, 264, 133, [row_look("Add target", "D, 300 m"), send_row(),
                                                danger("Clear all")]))


# ---- rifles and weather ----------------------------------------------------------------------------------------------

RIFLES = [in_use(RIFLE, RIFLE_LINE), row_look("TAC22-16", "319 m/s • zero 50 m")]
FETCH = "Fetch gun data"


def fetch_button(label, working=False):
    """A way to add a rifle, an action as the dope tile's Pull, a row of the list's height. While it runs it shows
    the work under way: grey, its words in orange."""
    def draw(w, h):
        bg, c = (GREY, ORANGE) if working else (MAIN, "#fff")
        return (f'<div style="width:{w}px;height:{h}px;background:{bg};border-radius:22px;display:flex;'
                f'align-items:center;justify-content:center;text-align:center;font-size:28px;line-height:32px;'
                f'color:{c}">{label}</div>')
    return draw

WEATHER = [row_look("Update", "Kestrel"), row_look("Read now", "read 2 min ago", left=icon("refresh")),
           row_look("Temperature", "18 °C • Kestrel"), row_look("Station pressure", "1009 hPa • Kestrel"),
           row_look("Humidity", "52 % • Kestrel")]


def rifles_p(rows, fetches, scroll=0.0):
    """The Rifles tile in portrait: its header pinned, the rifles kept, then the ways to add one, all on its grid."""
    return tile_page("P", "Rifles", rows + fetches, scroll=scroll)


def info_lines(pairs, y, w=256):
    out = "".join(f'<div style="display:flex;justify-content:space-between;align-items:baseline;height:40px">'
                  f'<span style="font-size:19px;color:{CAPTION}">{k}</span>'
                  f'<span style="font-size:23px">{v}</span></div>' for k, v in pairs)
    return box(20, y, w - 24, 40 * len(pairs), out)


def rifle_page():
    """A rifle's page: Back, its name, whether it is in use, its numbers as the Kestrel sent them; Delete last."""
    head_ = button(8, 8, 92, 92, CHEVRON) + status(150, 14) + text(60, 56, 200, RIFLE, 22, ORANGE,
                                                                  "right", 26)
    in_use_line = (f'<div style="display:flex;align-items:center;gap:12px;height:40px;font-size:24px">{CHECK}'
                   f'In use</div>')
    return screen("P", head_ + box(20, 120, 232, 40, in_use_line) +
                  info_lines([("Velocity", "863 m/s"), ("Zero", "97 m"), ("Sight height", "65 mm"),
                              ("Twist", "1:8 in, right"), ("Drag", "Custom curve")], 236) +
                  box(270, 120, 4, 70, "", "background:#757575;border-radius:2px"))


def rifle_page_end():
    bullet = (f'<div style="font-size:19px;line-height:24px;color:{CAPTION}">Bullet</div>'
              f'<div style="font-size:23px;line-height:30px">9.07 g • 6.71 mm</div>')
    return screen("P", box(20, 16, 232, 90, bullet) + info_lines([("From", "Kestrel 5700")], 112) +
                  box(8, 172, 264, 96, danger("Delete this rifle")(264, 96)) +
                  box(270, 300, 4, 70, "", "background:#757575;border-radius:2px"))


# ---- the board -------------------------------------------------------------------------------------------------------

def map_tile(label, hint="", kind="other"):
    style = {"centre": "background:#2c2c30;border:2px solid #fff;color:#fff;font-weight:600",
             "resolver": "background:#3a2a12;border:2px solid #ff9800;color:#fff;font-weight:600",
             "other": "background:#2c2c30;color:#d0d0d4",
             "none": "border:1px dashed #4a4a4e"}[kind]
    h = f"<br><span style='color:#8e8e93;font-weight:400'>{hint}</span>" if hint else ""
    return (f'<div style="border-radius:8px;font-size:13px;line-height:17px;display:flex;flex-direction:column;'
            f'align-items:center;justify-content:center;text-align:center;{style}">{label}{h}</div>')


MAP = ('<div style="display:grid;grid-template-columns:repeat(5,96px);grid-template-rows:repeat(3,64px);gap:10px">'
       + map_tile("", kind="none") * 3 + map_tile("Timer") + map_tile("", kind="none")
       + map_tile("Weather", "3 swipes", "resolver") + map_tile("Rifles", "2 swipes", "resolver")
       + map_tile("Target card", "swipe right", "resolver") + map_tile("Level", "", "centre") + map_tile("Settings")
       + map_tile("", kind="none") * 3 + map_tile("Dope card") + map_tile("", kind="none") + '</div>')


def shot(html, caption=None):
    cap = f'<div class="cap2">{caption}</div>' if caption else ""
    return f'<div>{html}{cap}</div>'


R1_TITLE = "The resolver: weather, rifles and the target card"
R1 = (title(R1_TITLE, "Works out the holds for every target of a stage, for the rifle in use and the weather, and "
                      "sends them to the dope card. Three tiles in a row, left of the level.") +
      row(col(560, head("WHERE THE TILES ARE"), MAP),
          col(668, head("&nbsp;"),
              note("<b>From the level, swipe right</b> for the target card. Keep swiping right for the rifles, then "
                   "the weather; swipe left to come back.", 0),
              note("<b>Up and down scroll the list on screen.</b> Each of the three tiles is a list; only a swipe "
                   "sideways moves to the next tile, wherever the list is scrolled."),
              note("<b>Set up once:</b> a rifle, then the weather. <b>Each stage:</b> the target card, nearest the "
                   "level."),
              note("<b>How many targets</b> the card holds is the dope card's own setting, Settings › Stage › Card "
                   "size: 1, 10, 12 or 15. With 1 the card has one target's row; it works the same (board 27.2)."))) +
      row(col(280, head("WEATHER"), shot(tile_page("P", "Weather", WEATHER[:3]))),
          col(280, head("RIFLES"), shot(rifles_p(RIFLES, [fetch_button(FETCH)]))),
          col(280, head("TARGET CARD"), shot(stage_p())),
          col(316, head("&nbsp;"),
              note("<b>Weather:</b> one set for the whole resolver. <b>Update</b> says where it comes from: the "
                   "Kestrel, read whenever the unit reads it, or typed here by hand.", 0),
              note("<b>Rifles:</b> the rifles kept on the unit, up to six. The one in use is outlined in white, "
                   "with a tick. Tap a rifle to see its numbers. Below them, in orange, <b>Fetch gun data</b>: "
                   "from a Kestrel 5700 or the Kestrel LiNK app (board 27.4)."),
              note("<b>Target card:</b> its first row says what the holds are worked out with: the rifle in use and "
                   "the weather. Then the wind, then a row per target, the current one outlined in white."))) +
      row(col(456, head("LANDSCAPE: TWO ROWS TO A SCREEN"), shot(tile_page("L", "Weather", WEATHER[:2]))),
          col(456, head("&nbsp;"), shot(tile_page("L", "Rifles", RIFLES[:2]))),
          col(280, head("&nbsp;"),
              note("Turned to landscape, each tile keeps its order and its rows; two rows fill a screen.", 0))) +
      row(col(456, shot(stage_l(), "The target card")),
          col(456, shot(stage_l_targets(), "The same, scrolled to its targets")),
          col(280, note("A target's row puts its name, range and angle on the left, then <b>Elevation</b> and "
                        "<b>Wind</b> (L or R, the gust after the slash), as the dope card reads.", 0)), top=24) +
      row(col(280, head("A RIFLE'S PAGE"), shot(rifle_page(), "Tap a rifle")),
          col(280, head("&nbsp;"), shot(rifle_page_end(), "Its page, at the end")),
          col(280, head("THE END OF THE CARD"), shot(stage_end())),
          col(316, head("&nbsp;"),
              note("<b>A rifle's page</b> shows its numbers as the Kestrel sent them; <b>Drag</b> reads G1 or G7 with its ballistic coefficient, or Custom curve for a bullet from the Kestrel's library. <b>In use</b> says the "
                   "rifle is the one in use; on another rifle the same place holds <b>Use this rifle</b>, an action. <b>Delete this rifle</b> is last "
                   "and asks first.", 0),
              note("<b>The end of the card:</b> <b>Add target</b> adds the next one. <b>Send to the dope card</b> "
                   "puts every target's holds on the dope card, target to target; under its words, where the "
                   "dope card stands. <b>Clear all</b> is last and asks first."))) +
      row(col(280, head("BEFORE THE FIRST RIFLE"), shot(stage_empty())),
          col(948, head("&nbsp;"),
              note("With no rifle in use, the card's first row says so and where to go. The wind and targets "
                   "can still be set; their holds show once a rifle is in use.", 0),
              note("<b>Reading from the Kestrel 5700</b> needs the Kestrel on: in HUD mode, in HUD Connect; in Phone "
                   "mode, in its normal Bluetooth mode with the phone app closed (Settings › Kestrel)."))))

# ---- more parts ------------------------------------------------------------------------------------------------------

BLUE = "#0288d1"            # confirm a value (board 00)


def at(x, y, w, h, f):
    return box(x, y, w, h, f(w, h))


def value_cell(caption, value, unit="", lead="", size=40, sub=""):
    """A grey cell that opens an editor: its caption over its value, and an optional line under it."""
    def draw(w, h):
        u = f'<span style="font-size:20px;color:{SOFT}"> {unit}</span>' if unit else ""
        under = f'<div style="font-size:20px;line-height:24px;color:{SOFT}">{sub}</div>' if sub else ""
        return (f'<div style="width:{w}px;height:{h}px;background:{GREY};border-radius:22px;display:flex;'
                f'flex-direction:column;align-items:center;justify-content:center;gap:2px">'
                f'<div style="font-size:20px;line-height:24px;color:{CAPTION}">{caption}</div>'
                f'<div style="display:flex;align-items:center;gap:8px">{lead}<span style="font-size:{size}px;'
                f'line-height:{size + 6}px">{value}{u}</span></div>{under}</div>')
    return draw


def holds_top(caption):
    return f'<div style="font-size:17px;line-height:22px;color:{ORANGE}">{caption}</div>'


def from_cell(caption="From", value="3:00", size=40):
    return value_cell(caption, value, "", "", size)


def editor_screen(title_text, value, minus, plus):
    from screens import editor
    return editor(title_text, value, minus, plus)


def confirm_screen(question, action_label):
    from screens import confirm
    return confirm("P", question, action_label)


# ---- 27.2 the target card ---------------------------------------------------------------------------------------------

def card_one_p():
    """Card size 1: the same card, with one target's row; Add target is gone, as on any full card."""
    return screen("P", rows_at(8, 8, 264, 133, [solved_with(IN_USE), stage_wind("4.0", "from 337°"),
                                                target("A", "520 m • 247°", "U3.5", "R0.9", None, True)]))


def target_a_page_p():
    """Target A's page: as any target's; the last target has no Next."""
    back = action(f'<span style="color:{ORANGE};font-size:40px">‹ A</span>', GREY)
    return screen("P", at(8, 8, 122, 96, back) +
                  at(8, 116, 264, 172, holds_cols("U3.5", "R0.9", None, "Wind • 3:00",
                                                  holds_top("520 m • 247° • 3° up"), 56, 42)) +
                  at(8, 306, 122, 142, value_cell("Range", "520", "m", size=36)) +
                  at(150, 306, 122, 142, value_cell("Aimed", "247°", "", size=30, sub="3° up")))


def target_page_p():
    """A target's page: back to the card with its letter, the next target, its holds, its range and its aim."""
    back = action(f'<span style="color:{ORANGE};font-size:40px">‹ B</span>', GREY)
    nxt = action(f'<span style="font-size:22px;color:{CAPTION}">Next</span>&nbsp;'
                 f'<span style="color:{ORANGE};font-size:40px">C</span>', GREY)
    return screen("P", at(8, 8, 122, 96, back) + at(150, 8, 122, 96, nxt) +
                  at(8, 116, 264, 172, holds_cols("U2.5", "R0.6", "0.9", "Wind • 2:30", holds_top("410 m • 262° • 3° up"), 56, 32)) +
                  at(8, 306, 122, 142, value_cell("Range", "410", "m", size=36)) +
                  at(150, 306, 122, 142, value_cell("Aimed", "262°", "", size=30, sub="3° up")))


def target_page_l():
    back = action(f'<span style="color:{ORANGE};font-size:40px">‹ B</span>', GREY)
    return screen("L", at(8, 8, 133, 122, back) +
                  at(150, 8, 298, 122, holds_cols("U2.5", "R0.6", "0.9", "Wind • 2:30", "", 50, 32)) +
                  at(8, 150, 133, 122, value_cell("Range", "410", "m", size=34)) +
                  at(161, 150, 134, 122, value_cell("Aimed", "262°", "", size=28, sub="3° up")) +
                  at(315, 150, 133, 122, action(f'<span style="font-size:20px;color:{CAPTION}">Next</span>&nbsp;'
                                               f'<span style="color:{ORANGE};font-size:36px">C ›</span>', GREY)))


def aim_dial(size, turn):
    """The rifle's compass bearing: north an orange mark on top, the bore a white line."""
    import math
    c = size / 2
    r = c - 3
    a = math.radians(turn)
    return (f'<svg width="{size}" height="{size}" viewBox="0 0 {size} {size}" aria-hidden="true" style="display:block">'
            f'<circle cx="{c}" cy="{c}" r="{r}" fill="none" stroke="#9e9e9e" stroke-width="3"></circle>'
            f'<line x1="{c}" y1="{c - r - 1}" x2="{c}" y2="{c - r + 12}" stroke="{ORANGE}" stroke-width="5" '
            f'stroke-linecap="round"></line>'
            f'<line x1="{c}" y1="{c}" x2="{c + 0.58 * r * math.sin(a):.1f}" y2="{c - 0.58 * r * math.cos(a):.1f}" '
            f'stroke="#fff" stroke-width="4" stroke-linecap="round"></line>'
            f'<circle cx="{c}" cy="{c}" r="4" fill="#fff"></circle></svg>')


def aim_values(x, y, w, cap=16, size=36, gap=52, direction="262°"):
    return (text(x, y, w, "Direction", cap, CAPTION) +
            text(x, y + 18, w, direction, size, "#fff", "left", size + 4) +
            text(x, y + gap + 18, w, "Inclination", cap, CAPTION) +
            text(x, y + gap + 36, w, "3° up", size, "#fff", "left", size + 4))


def aim_p(name="B", turn=262, direction="262°"):
    """Aim at a target: the rifle's compass bearing and its inclination, live; Set keeps both."""
    return screen("P", text(8, 10, 264, f"Aim at {name}", 22, CAPTION, "center") +
                  box(16, 52, 100, 100, aim_dial(100, turn)) + aim_values(132, 44, 136, direction=direction) +
                  at(8, 184, 264, 122, action("Set", BLUE, 32)) +
                  at(8, 326, 122, 122, action("Clear", DANGER, 28)) +
                  at(150, 326, 122, 122, action("Cancel", GREY, 28)))


def aim_l():
    return screen("L", text(28, 12, 280, "Aim at B", 20, CAPTION) +
                  box(16, 38, 88, 88, aim_dial(88, 262)) + aim_values(120, 30, 180, 15, 32, 46) +
                  at(318, 8, 130, 122, action("Clear", DANGER, 28)) +
                  at(8, 150, 290, 122, action("Set", BLUE, 32)) +
                  at(318, 150, 130, 122, action("Cancel", GREY, 28)))


def card_middle_p():
    return screen("P", rows_at(8, 8, 264, 133, [target("B", "410 m • 262°", "U2.5", "R0.6", "0.9", clock="2:30"),
                                                target("C", "640 m • not aimed", "U4.9", "R1.2", "1.8"),
                                                target("D", "300 m • 237°", "U1.0", "R0.4", "0.6", clock="3:30")]))


CARD = [("A", "520", "U3.5", "R0.9", "1.3"), ("B", "410", "U2.5", "R0.6", "0.9"), ("C", "640", "U4.9", "R1.2", "1.8"),
        ("D", "300", "U1.0", "R0.4", "0.6"), ("E", "700", "U5.6", "R1.3", "1.9")]


def dope_level():
    """The level with the Dope foreground, holding what the target card sent."""
    import screens
    kept = screens.CARD
    screens.CARD = CARD
    try:
        return screens.level("P", "level_right", "dope", "2")
    finally:
        screens.CARD = kept


def dope_tile_sent():
    from screens import dope_target
    return screen("P", dope_target(8, "A", "520 m", "U3.5", "R0.9", "1.3") +
                  dope_target(238, "B", "410 m", "U2.5", "R0.6", "0.9"))


def sent_end(state="sent"):
    line = "Changed since sent" if state == "changed" else "Sent just now"
    return screen("P", rows_at(8, 8, 264, 133, [row_look("Add target", "F, 700 m"), send_row(line),
                                                danger("Clear all")]))


# The stage from above: the targets aimed and the wind, around the shooter
STAGE = [("A", 520, 247), ("B", 410, 262), ("D", 300, 237)]     # aimed: letter, range m, bearing; C is not aimed
WIND_FROM = 337


def overview_svg(w, h, up=0, by_range=False):
    """You in the middle, a dot per target aimed at its bearing, the wind's arrow coming in from where it blows.
    up: the bearing drawn at the top (0, north up; or the stage's middle, downrange up). by_range: a target's distance
    from you is its range, to the farthest; otherwise every target on one circle."""
    import math
    far = max(rng for _, rng, _ in STAGE)
    if by_range:
        # As the unit: scaled to hold you, every target and the wind's arrow (its tail at 0.45 of the farthest
        # range), centred in the picture
        pts = [(rng / far, brg) for _, rng, brg in STAGE] + [(0.45, WIND_FROM)]
        xs = [0] + [d * math.sin(math.radians(b - up)) for d, b in pts]
        ys = [0] + [d * math.cos(math.radians(b - up)) for d, b in pts]
        r = min((w - 44) / max(max(xs) - min(xs), 1e-3), (h - 44) / max(max(ys) - min(ys), 1e-3))
        cx, cy = w / 2 - r * (min(xs) + max(xs)) / 2, h / 2 + r * (min(ys) + max(ys)) / 2
    else:
        cx, cy = w / 2, h / 2
        r = min(w, h) / 2 - 22
    def at_(bearing, dist):
        a = math.radians(bearing - up)
        return cx + dist * math.sin(a), cy - dist * math.cos(a)
    out = [f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block">']
    if not by_range:
        out.append(f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="none" stroke="#616161" stroke-width="2" '
                   f'stroke-dasharray="4 6"></circle>')
    nx, ny = at_(0, r + 10 if not by_range else 0)
    if by_range:            # north as a small arrow in the corner
        a = math.radians(-up)
        bx, by = w - 30, 30
        out.append(f'<line x1="{bx - 14 * math.sin(a):.1f}" y1="{by + 14 * math.cos(a):.1f}" '
                   f'x2="{bx + 14 * math.sin(a):.1f}" y2="{by - 14 * math.cos(a):.1f}" stroke="{ORANGE}" '
                   f'stroke-width="4" stroke-linecap="round"></line>'
                   f'<text x="{bx + 26 * math.sin(a):.1f}" y="{by - 26 * math.cos(a) + 6:.1f}" fill="{ORANGE}" '
                   f'font-size="18" text-anchor="middle">N</text>')
    else:
        out.append(f'<line x1="{nx:.1f}" y1="{ny - 2:.1f}" x2="{nx:.1f}" y2="{ny + 14:.1f}" stroke="{ORANGE}" '
                   f'stroke-width="5" stroke-linecap="round"></line>')
    for name, rng, brg in STAGE:
        x, y = at_(brg, r * rng / far if by_range else r)
        out.append(f'<line x1="{cx}" y1="{cy}" x2="{x:.1f}" y2="{y:.1f}" stroke="#9e9e9e" stroke-width="2" '
                   f'stroke-dasharray="5 5"></line>'
                   f'<circle cx="{x:.1f}" cy="{y:.1f}" r="15" fill="{GREY}"></circle>'
                   f'<text x="{x:.1f}" y="{y + 7:.1f}" fill="{ORANGE}" font-size="20" text-anchor="middle">{name}'
                   f'</text>')
    tx, ty = at_(WIND_FROM, r * 0.45 if by_range else r + 8)
    hx, hy = at_(WIND_FROM, max(24, r * 0.45 * 0.25) if by_range else 30)
    out.append(f'<line x1="{tx:.1f}" y1="{ty:.1f}" x2="{hx:.1f}" y2="{hy:.1f}" stroke="#fff" stroke-width="4" '
               f'stroke-linecap="round"></line>')
    a = math.atan2(hy - ty, hx - tx)
    for s in (-1, 1):
        out.append(f'<line x1="{hx:.1f}" y1="{hy:.1f}" x2="{hx - 14 * math.cos(a + s * 0.5):.1f}" '
                   f'y2="{hy - 14 * math.sin(a + s * 0.5):.1f}" stroke="#fff" stroke-width="4" '
                   f'stroke-linecap="round"></line>')
    out.append(f'<circle cx="{cx}" cy="{cy}" r="6" fill="#fff"></circle></svg>')
    return "".join(out)


STAGE_UP = 249     # the middle of the targets aimed, drawn at the top: downrange


def overview_p():
    """Overview, from the card's end: the stage from above, downrange up; what it is drawn with, under it."""
    return screen("P", button(8, 8, 92, 92, CHEVRON) + status(150, 14) +
                  text(20, 52, 240, "Overview", 27, ORANGE, "right", 32) +
                  box(8, 112, 264, 264, overview_svg(264, 264, STAGE_UP, True)) +
                  text(8, 384, 264, "Wind 4.0 m/s from 337°", 20, "#fff", "center", 24) +
                  text(8, 412, 264, "C not aimed", 18, CAPTION, "center", 22))


def overview_l():
    """Landscape: Back, the status and the title in the column on the left, the wind and the targets not aimed under
    them; the picture on the right."""
    return screen("L", button(8, 8, 122, 96, CHEVRON) + status(8, 112) +
                  text(4, 140, 136, "Overview", 24, ORANGE, "center", 28) +
                  text(4, 180, 136, "Wind 4.0 m/s<br>from 337°", 18, "#fff", "center", 22) +
                  text(4, 230, 136, "C not aimed", 18, CAPTION, "center", 22) +
                  box(162, 8, 286, 264, overview_svg(286, 264, STAGE_UP, True)))


def card_end_overview():
    return screen("P", rows_at(8, 8, 264, 133, [send_row("Sent just now"), row_look("Overview", "From above"),
                                                danger("Clear all")]))


R2_TITLE = "The target card: one target or a whole stage"
R2 = (title(R2_TITLE, "How many targets the card holds is the dope card's Card size (Settings › Stage): 1 for a "
                      "single target, as on a Kestrel's front screen; 10, 12 or 15 for a match stage, named A, B, "
                      "C… or 1, 2, 3… as the dope card is. The card works the same at any size.") +
      row(col(280, head("ONE TARGET (CARD SIZE 1)"), shot(card_one_p())),
          col(280, head("&nbsp;"), shot(target_a_page_p(), "Tap its row")),
          col(280, head("&nbsp;"), shot(aim_p("A", 247, "247°"), "Tap Aimed")),
          col(316, head("&nbsp;"),
              note("<b>One target is the same card with one row:</b> the rifle and weather, the wind, target A. "
                   "Once the card is full, Add target is gone; the last target's page has no Next.", 0),
              note("<b>The holds</b>, read only: elevation and wind in mil, signed as the dope card writes them, "
                   "each in its column under its grey caption. <b>Wind • 3:00</b> is the wind on this target's "
                   "line as a clock: where it comes from as you face the target."),
              note("<b>Aimed</b> keeps the target's direction and inclination. A direction is a compass "
                   "bearing, from magnetic north."))) +
      row(col(280, head("A STAGE: A TARGET'S PAGE"), shot(target_page_p(), "Tap a target's row")),
          col(456, head("&nbsp;"), shot(target_page_l(), "Landscape")),
          col(456, head("&nbsp;"),
              note("<b>Back</b> (with the target's letter) returns to the card. <b>Range</b> opens the editor; "
                   "below 25 m it reads Off, which takes the target off the card. <b>Aimed</b> opens the aim "
                   "screen. <b>Next</b> goes straight to the next target, so a stage is entered A, B, C… without "
                   "going back.", 0),
              note("A target <b>not aimed</b> is taken on A's line, with A's wind direction."))) +
      row(col(280, head("AIMING AT A TARGET"), shot(aim_p())),
          col(456, head("&nbsp;"), shot(aim_l(), "Landscape")),
          col(456, head("&nbsp;"),
              note("<b>Aim at the target and tap Set.</b> The screen shows, live, the rifle's <b>direction</b> "
                   "as a compass bearing (the dial: north the orange mark, the bore the white line) and its "
                   "<b>inclination</b> up or down. Set keeps both, so each target gets its own wind direction and "
                   "angle.", 0),
              note("<b>Clear</b> forgets the aim; <b>Cancel</b> leaves it as it was."))) +
      row(col(280, head("A STAGE, SCROLLED"), shot(card_middle_p())),
          col(280, head("RANGE"), shot(editor_screen("B • Range", "410 m", "-1 m", "+1 m"))),
          col(280, head("&nbsp;"), shot(editor_screen("B • Range", "450 m", "-1 m", "+10 m"), "Held")),
          col(316, head("&nbsp;"),
              note("<b>A stage:</b> a row per target with a range, three to a screen; the current target is "
                   "outlined in white.", 0),
              note("<b>Range:</b> a press, 1 m; hold, and after a second the held button reads <b>+10 m</b> "
                   "(or <b>-10 m</b>) and steps 10 m while held. Done keeps it."))) +
      row(col(280, head("SENDING"), shot(sent_end()), ),
          col(280, head("THE LEVEL, AFTER SEND"), shot(dope_level(), "The Dope foreground")),
          col(280, head("THE DOPE CARD, AFTER SEND"), shot(dope_tile_sent(), "Below the level")),
          col(316, head("&nbsp;"),
              note("<b>Send to the dope card</b> puts each target's holds on the dope card, target to target. The "
                   "level shows them at once with the Match or Dope foreground (board 3.2), and the dope card "
                   "below the level holds them as a pull from the Kestrel would.", 0),
              note("Under Send's words, where the dope card stands: <b>not sent yet</b>, <b>sent</b> (and how "
                   "long ago), or <b>changed since sent</b>."))) +
      row(col(280, head("THE OVERVIEW"), shot(card_end_overview(), "The card's end")),
          col(280, head("&nbsp;"), shot(overview_p(), "Tap Overview")),
          col(632, head("&nbsp;"),
              note("<b>Overview</b>, under Send, draws the stage from above: you, each target aimed as its letter "
                   "at its bearing, and the wind's arrow coming in from where it blows. It is drawn from what the "
                   "card holds and changes nothing; Back returns to the card.", 0),
              note("<b>Downrange up</b> (the owner, 2026-12-12): the middle of the targets aimed at the top, each "
                   "target as far from you as its range; north is the small orange arrow. The picture is scaled to "
                   "hold you, every target and the wind's arrow: a narrow stage puts you near the bottom, a wide one "
                   "or the wind from behind moves you up. A target not aimed is listed under the picture."))) +
      row(col(456, head("&nbsp;"), shot(overview_l(), "Landscape"))) +
      row(col(280, head("CHANGED SINCE SENT"), shot(sent_end("changed"))),
          col(280, head("CLEARING"), shot(confirm_screen("Clear all?<br>5 targets, their aims and the wind",
                                                         "Clear"))),
          col(632, head("&nbsp;"),
              note("<b>Changed since sent:</b> a target, the wind, the weather or the rifle changed after Send; the "
                   "dope card still holds the old holds until Send is tapped again.", 0),
              note("<b>Clear all</b>, last on the card, asks first; Cancel keeps everything."))))


# ---- 27.3 the wind ----------------------------------------------------------------------------------------------------

def wind_page_p():
    return screen("P", at(8, 8, 122, 133, value_cell("Wind", "4.0", "m/s", size=36)) +
                  at(150, 8, 122, 133, value_cell("Gust", "6.0", "m/s", size=36)) +
                  at(8, 161, 122, 133, from_cell("From", "337°", 36)) +
                  at(150, 161, 122, 133, value_cell("Read from", "Kestrel", "", size=28)) +
                  at(8, 314, 264, 133, action("Done", GREY, 32)))


def wind_page_l():
    return screen("L", at(8, 8, 133, 122, value_cell("Wind", "4.0", "m/s", size=34)) +
                  at(161, 8, 134, 122, value_cell("Gust", "6.0", "m/s", size=34)) +
                  at(315, 8, 133, 122, from_cell("From", "337°", 34)) +
                  at(8, 150, 287, 122, action("Done", GREY, 32)) +
                  at(315, 150, 133, 122, value_cell("Read from", "Kestrel", "", size=24)))


def wind_values(x, y, w, cap=16, size=36, gap=52):
    """Beside the dial: where the wind comes from as a compass bearing, and the clock that is on A's line."""
    return (text(x, y, w, "From", cap, CAPTION) +
            text(x, y + 18, w, "337°", size, "#fff", "left", size + 4) +
            text(x, y + gap + 18, w, "At A", cap, CAPTION) +
            text(x, y + gap + 36, w, "3:00", size, "#fff", "left", size + 4))


def wind_aim_p():
    """Aim into the wind: the aim screen of a target, the wind's bearing and its clock on A's line, live."""
    return screen("P", text(8, 10, 264, "Aim into the wind", 22, CAPTION, "center") +
                  box(16, 52, 100, 100, aim_dial(100, 337)) + wind_values(132, 44, 136) +
                  at(8, 184, 264, 122, action("Set", BLUE, 32)) +
                  at(8, 326, 122, 122, action("By hand", GREY, 24)) +
                  at(150, 326, 122, 122, action("Cancel", GREY, 28)))


def wind_aim_l():
    return screen("L", text(28, 12, 280, "Aim into the wind", 20, CAPTION) +
                  box(16, 38, 88, 88, aim_dial(88, 337)) + wind_values(120, 44, 180, 15, 28, 38) +
                  at(318, 8, 130, 122, action("By hand", GREY, 24)) +
                  at(8, 150, 290, 122, action("Set", BLUE, 32)) +
                  at(318, 150, 130, 122, action("Cancel", GREY, 28)))


def wind_reading_p():
    return screen("P", at(8, 8, 122, 133, value_cell("Wind", "4.0", "m/s", size=36)) +
                  at(150, 8, 122, 133, value_cell("Gust", "6.0", "m/s", size=36)) +
                  at(8, 161, 122, 133, from_cell("From", "337°", 36)) +
                  box(150, 161, 122, 133, f'<div style="width:122px;height:133px;background:{GREY};border-radius:22px;'
                                          f'display:flex;align-items:center;justify-content:center;text-align:center;'
                                          f'font-size:20px;line-height:24px;color:{ORANGE};padding:0 8px;'
                                          f'box-sizing:border-box">Reading the Kestrel...</div>') +
                  at(8, 314, 264, 133, action("Done", GREY, 32)))


R3_TITLE = "The wind: one for the whole card"
R3 = (title(R3_TITLE, "The wind is one on the ground for every target: its speed, its gust and where it comes "
                      "from, a compass bearing as the targets' are. Each target's row gives the wind on its own line "
                      "as a clock, the way a shooter reads its value (board 27.2).") +
      row(col(280, head("THE WIND'S PAGE"), shot(wind_page_p(), "Tap the card's Wind row")),
          col(456, head("&nbsp;"), shot(wind_page_l(), "Landscape")),
          col(456, head("&nbsp;"),
              note("<b>Wind</b> and <b>Gust</b> open the editor, 0.5 m/s a press; Gust 0 means none, and the "
                   "holds show one wind. <b>From</b> opens the aim into the wind. <b>Read from Kestrel</b> "
                   "reads the Kestrel's wind and its direction. <b>Done</b> returns to the card.", 0))) +
      row(col(280, head("AIMING INTO THE WIND"), shot(wind_aim_p())),
          col(456, head("&nbsp;"), shot(wind_aim_l(), "Landscape")),
          col(456, head("&nbsp;"),
              note("<b>Aim into the wind and tap Set:</b> the same screen as aiming at a target. The dial and "
                   "<b>From</b> follow the rifle as a compass bearing; <b>At A</b> is the clock that gives on "
                   "target A's line.", 0),
              note("<b>By hand</b>, for a wind the rifle cannot point into (from behind): the editor, as a clock "
                   "on A's line, half an hour a press. <b>Cancel</b> leaves the wind as it was."))) +
      row(col(280, head("BY HAND"), shot(editor_screen("From, at A", "3:00", "-0:30", "+0:30"))),
          col(280, head("FROM THE KESTREL"), shot(wind_reading_p())),
          col(280, head("WIND SPEED"), shot(editor_screen("Wind", "4.0 m/s", "-0.5", "+0.5"))),
          col(316, head("&nbsp;"),
              note("<b>By hand:</b> the clock on A's line; Done keeps it, and the wind's page shows the bearing "
                   "it makes.", 0),
              note("<b>Read from Kestrel:</b> while it reads, the cell says how it goes; the values arrive in Wind, "
                   "Gust and From."))))


# ---- 27.4 rifles ------------------------------------------------------------------------------------------------------

def rifles_end():
    """The end of the list, scrolled: the last rifle, then the one way to add one."""
    return rifles_p([row_look("TAC22-16", "319 m/s • zero 50 m")], [fetch_button(FETCH)], scroll=1.0)


def source(name, needs, state="ready"):
    """A source of gun data on the Fetch page: an orange action, its name over what it needs (as the unit is set up).
    Reading: grey, the step under way in orange. Failed: as ready, with why in place of what it needs. Waiting: grey,
    as another source is reading."""
    def draw(w, h):
        bg, top, sub = {"ready": (MAIN, "#fff", "#fff"), "reading": (GREY, ORANGE, ORANGE),
                        "failed": (MAIN, "#fff", "#fff"), "waiting": (GREY, "#9e9e9e", "#9e9e9e")}[state]
        return (f'<div style="width:{w}px;height:{h}px;background:{bg};border-radius:22px;display:flex;'
                f'flex-direction:column;justify-content:center;padding:0 20px;box-sizing:border-box">'
                f'<div style="font-size:24px;line-height:28px;color:{top}">{name}</div>'
                f'<div style="font-size:18px;line-height:22px;color:{sub}">{needs}</div></div>')
    return draw


K5700_NEEDS = "In HUD Connect"
APP_NEEDS = "Sent from the phone"


def fetch_page(state=None):
    """Fetch gun data: Back to the list, the two sources, each saying what it needs."""
    if state == "failed":
        rows = [source("Kestrel 5700", "Kestrel not found: on, in HUD Connect, this unit paired?", "failed"),
                source("Kestrel LiNK", APP_NEEDS)]
    else:
        rows = [source("Kestrel 5700", K5700_NEEDS), source("Kestrel LiNK", APP_NEEDS)]
    return tile_page("P", "Fetch gun<br>data", rows, back=True)


# The guns on the Kestrel 5700, as it lists them; the first is the one selected on it
GUNS = [(RIFLE, RIFLE_LINE), ("TAC22-16", "319 m/s • zero 50 m"), ("6br-108-hnd", "861 m/s • zero 97 m"),
        ("223-55-FMJ", "924 m/s • zero 97 m")]


def pick_line(lines):
    """The Kestrel 5700 page's first row: what to do, and how the read goes. Information, not a button."""
    return solved_with(lines)


def pick_page(state):
    """Kestrel 5700: what to do on the Kestrel, then its guns as they arrive; tap to tick, up to six, then Keep."""
    gun = lambda i, ticked: (picked if ticked else row_look)(*GUNS[i])
    if state == "waiting":
        rows = [pick_line([("In HUD Connect, pick", 18, CAPTION), ("HUD-8626470", 22, "#fff"),
                           ("Waiting for the Kestrel...", 18, ORANGE)])]
        return tile_page("P", "Kestrel<br>5700", rows, back=True)
    if state == "reading":
        rows = [pick_line([("Reading the guns...", 20, ORANGE), ("2 read", 18, CAPTION)]), gun(0, True), gun(1, False)]
        return tile_page("P", "Kestrel<br>5700", rows, back=True)
    if state == "read":
        rows = [pick_line([("Tap the guns to keep", 22, "#fff"), ("4 guns • up to six", 18, CAPTION)]),
                gun(0, True), gun(1, False)]
        return tile_page("P", "Kestrel<br>5700", rows, back=True)
    rows = [gun(2, False), gun(3, True), action("Keep 2", MAIN, 30)]
    return tile_page("P", "Kestrel<br>5700", rows, back=True, scroll=1.0)


def receive_waiting():
    return screen("P", text(8, 60, 264, "In Kestrel LiNK,<br>connect to", 22, CAPTION, "center", 28) +
                  text(8, 128, 264, "ELITE - 8626470", 30, "#fff", "center", 36) +
                  text(8, 176, 264, "Waiting for the phone...", 20, ORANGE, "center") +
                  at(8, 326, 264, 122, action("Stop", GREY, 32)))


def receive_done(how="Received and in use", name="6.5cm-147-24", line="838 m/s • zero 97 m"):
    return screen("P", text(8, 60, 264, how, 22, CAPTION, "center") +
                  text(8, 98, 264, name, 30, "#fff", "center", 36) +
                  text(8, 146, 264, line, 20, SOFT, "center") +
                  at(8, 326, 264, 122, action("Done", GREY, 32)))


def rifle_other_page():
    head_ = button(8, 8, 92, 92, CHEVRON) + status(150, 14) + text(60, 56, 200, "TAC22-16", 22, ORANGE, "right", 26)
    return screen("P", head_ + box(8, 120, 256, 122, action("Use this rifle", MAIN, 28)(256, 122)) +
                  info_lines([("Velocity", "319 m/s"), ("Zero", "50 m"), ("Sight height", "70 mm"),
                              ("Twist", "1:16 in, right")], 262) +
                  box(270, 120, 4, 70, "", "background:#757575;border-radius:2px"))


R4_TITLE = "Rifles: the ones kept, and adding them"
R4 = (title(R4_TITLE, "Up to six rifles are kept on the unit; one is in use for every hold. New ones come from "
                      "the Kestrel: picked from a Kestrel 5700's guns, or sent from the Kestrel LiNK app.") +
      row(col(280, head("THE END OF THE LIST"), shot(rifles_end())),
          col(280, head("FETCH GUN DATA"), shot(fetch_page(), "Tap Fetch gun data")),
          col(280, head("KESTREL 5700"), shot(pick_page("waiting"), "Tap Kestrel 5700")),
          col(316, head("&nbsp;"),
              note("<b>Fetch gun data</b>, last in the list, opens the ways to get rifles. Each says what it "
                   "needs, as the unit is set up (Settings › Kestrel): the Kestrel 5700 <b>in HUD Connect</b> in "
                   "HUD mode, <b>with the phone app closed</b> in Phone mode.", 0),
              note("<b>Kestrel 5700</b> opens its page: what to do on the Kestrel, then how the read goes. In HUD "
                   "mode the Kestrel connects by itself once it is in HUD Connect with this unit's name; in Phone "
                   "mode the unit finds it."))) +
      row(col(280, head("READING"), shot(pick_page("reading"), "The guns arrive")),
          col(280, head("THE KESTREL'S GUNS"), shot(pick_page("read"), "All read")),
          col(280, head("&nbsp;"), shot(pick_page("end"), "Tap the guns, then Keep")),
          col(316, head("&nbsp;"),
              note("<b>The guns arrive</b> one by one, about 3 s each, in the Kestrel's order. The one selected on "
                   "the Kestrel comes first, ticked.", 0),
              note("<b>Tap a gun</b> to tick it or untick it, up to six. <b>Keep</b>, after the last gun, keeps "
                   "the ticked ones. One with the name of a rifle kept replaces it; with six kept, the one kept "
                   "longest ago goes."),
              note("The Kestrel is left on the gun it had."))) +
      row(col(280, head("KEPT"), shot(receive_done("2 kept, in use", RIFLE, RIFLE_LINE), "Keep")),
          col(280, head("IT FAILED"), shot(fetch_page("failed"))),
          col(280, head("&nbsp;"), shot(rifles_p(RIFLES, [fetch_button(FETCH)]), "Done: the rifle in use")),
          col(316, head("&nbsp;"),
              note("<b>Kept and in use:</b> how many were kept, and the one in use with its speed and zero: the "
                   "gun selected on the Kestrel, if it was ticked. <b>Done</b> goes back to the list, the rifle "
                   "in use outlined.", 0),
              note("<b>It failed:</b> back on Fetch gun data, the button says why in place of what it needs, on "
                   "up to three lines, until the next tap."))) +
      row(col(280, head("FROM KESTREL LINK"), shot(receive_waiting(), "Tap Kestrel LiNK")),
          col(280, head("&nbsp;"), shot(receive_done(), "A rifle arrived")),
          col(632, head("&nbsp;"),
              note("<b>Kestrel LiNK</b> shows the unit to the phone as a Kestrel. In the app, connect to the name "
                   "shown and send guns, adding to the rifles kept (Append) or in their place (Override); the "
                   "line follows: <b>Waiting for the phone</b>, <b>Connected</b>, <b>Receiving</b>. Each gun "
                   "shows as it arrives: <b>Received and in use</b>, and Done.", 0),
              note("<b>Stop</b> ends the wait; the unit then no longer shows itself as a Kestrel."))) +
      row(col(280, head("ANOTHER RIFLE'S PAGE"), shot(rifle_other_page())),
          col(280, head("DELETING"), shot(confirm_screen("Delete TAC22-16?", "Delete"))),
          col(632, head("&nbsp;"),
              note("<b>Use this rifle</b> puts it in use at once; every hold on the target card is worked out "
                   "again, and the dope card reads changed since sent.", 0),
              note("<b>Delete this rifle</b>, last on its page, asks first. Deleting the one in use leaves none in "
                   "use until another is picked."))))


# ---- 27.5 weather -----------------------------------------------------------------------------------------------------

def weather_kestrel_more():
    return tile_page("P", "Weather", [row_look("Humidity", "52 % • Kestrel"), row_look("Latitude", "40.0° N • Kestrel"),
                                      dict_row("Density altitude", "400 m")], scroll=1.0)


def dict_row(label, value):
    """Information: no background, a tap does nothing."""
    def draw(w, h):
        return (f'<div style="width:{w}px;height:{h}px;display:flex;flex-direction:column;justify-content:center;'
                f'padding:0 20px;box-sizing:border-box"><div style="font-size:23px;line-height:26px">{label}</div>'
                f'<div style="font-size:18px;line-height:21px;color:#fff">{value}</div></div>')
    return draw


def weather_hand():
    return tile_page("P", "Weather", [row_look("Update", "Hand"), row_look("Temperature", "15 °C"),
                                      row_look("Pressure given as", "Station pressure")])


def choice(title_text, options, picked_i):
    head_ = button(8, 8, 92, 92, CHEVRON) + status(150, 14) + text(100, 44, 160, title_text, 22, ORANGE, "right", 26)
    rows = [picked(o, s) if i == picked_i else row_look(o, s, value_colour=SOFT) for i, (o, s) in enumerate(options)]
    return screen("P", head_ + rows_at(8, 120, 256, 96, rows))


R5_TITLE = "Weather: one set for the whole resolver"
R5 = (title(R5_TITLE, "The air every hold is worked out in: from the Kestrel, read whenever the unit reads it, or "
                      "typed here by hand.") +
      row(col(280, head("FROM THE KESTREL"), shot(tile_page("P", "Weather", WEATHER[:3]))),
          col(280, head("&nbsp;"), shot(tile_page("P", "Weather", WEATHER[3:5] + [row_look("Latitude", "40.0° N • Kestrel")],
                                                  scroll=0.5))),
          col(280, head("&nbsp;"), shot(weather_kestrel_more(), "The end: density altitude")),
          col(316, head("&nbsp;"),
              note("<b>Update: Kestrel.</b> Each value comes from the Kestrel and says so, with how old the read "
                   "is. <b>Read now</b> reads it at once; a rifle read or a pull reads it too.", 0),
              note("<b>Density altitude</b> is worked out from the "
                   "rest, for information."))) +
      row(col(280, head("BY HAND"), shot(weather_hand())),
          col(280, head("UPDATE"), shot(choice("Update", [("Kestrel", "Its values, whenever the unit reads it"),
                                                          ("Hand", "Typed here")], 1))),
          col(280, head("PRESSURE GIVEN AS"), shot(choice("Pressure<br>given as",
                                                          [("Station pressure", "a Kestrel, a phone's barometer"),
                                                           ("Altitude, sea level", "a weather report")], 0))),
          col(316, head("&nbsp;"),
              note("<b>Update: Hand.</b> Each value is a row; tap it to change it. A read of the Kestrel then "
                   "changes nothing.", 0),
              note("<b>Pressure given as:</b> the station pressure, as a Kestrel or a phone reads it, or the "
                   "altitude and the sea-level pressure, as a weather report gives them; then the station pressure "
                   "worked out shows under Density altitude."))) +
      row(col(280, head("A VALUE"), shot(editor_screen("Temperature", "15 °C", "-1", "+1"))),
          col(948, head("&nbsp;"),
              note("Temperature 1 °C a press, pressure 1 hPa, humidity 5 %, latitude 0.1°; hold to repeat. Done "
                   "keeps it.", 0))))

BOARDS = [("27.1_resolver_tiles", "ResolverTiles", R1_TITLE, R1),
          ("27.2_target_card", "ResolverCard", R2_TITLE, R2),
          ("27.3_wind", "ResolverWind", R3_TITLE, R3),
          ("27.4_rifles", "ResolverRifles", R4_TITLE, R4),
          ("27.5_weather", "ResolverWeatherPage", R5_TITLE, R5)]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--canvas", type=pathlib.Path, help="also write the canvas's .dc.html files here")
    args = ap.parse_args()
    chrome = build.find_chrome()
    build.OUT.mkdir(exist_ok=True)
    sizes = {}
    for file, canvas_name, title_text, inner in BOARDS:
        html = build.OUT / f"{file}.html"
        png = build.OUT / f"{file}.png"
        html.write_text(build.page_html(title_text, parts.page(title_text, "auto", inner)), encoding="utf-8")
        build.shoot(chrome, html, png, 6000)
        height = build.measure(png)
        root = parts.page(title_text, f"{height}px", inner)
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
