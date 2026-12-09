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
from screens import (CARD_GREY, CHECK, CHEVRON, DANGER, GREY, ORANGE, box, button, icon, screen,  # noqa: E402
                     status, text)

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


def row_look(label, value=None, bg=GREY, left="", value_colour=ORANGE, label_size=23):
    """A settings row's look (screens.setting_row), with the picked look of board 00: orange with a tick."""
    def draw(w, h):
        lead = f'<div style="flex:none;margin-right:12px">{left}</div>' if left else ""
        val = (f'<div style="font-size:18px;line-height:21px;color:{value_colour}">{value}</div>' if value else "")
        return (f'<div style="width:{w}px;height:{h}px;background:{bg};border-radius:22px;display:flex;'
                f'align-items:center;padding:0 16px 0 {16 if lead else 20}px;box-sizing:border-box">{lead}'
                f'<div style="flex:1;min-width:0"><div style="font-size:{label_size}px;line-height:26px">{label}</div>'
                f'{val}</div></div>')
    return draw


def picked(label, value):
    return row_look(label, value, MAIN, CHECK, "#fff")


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
            (text(100, 44, 160, title_text, 22, ORANGE, "right", 26) if two else
             text(20, 52, 240, title_text, title_size, ORANGE, "right", 32))
        bar = box(270, 120 + int(scroll * 200), 4, 70, "", "background:#757575;border-radius:2px")
        return screen("P", head_ + rows_at(8, 120, 256, 96, items) + bar)
    head_ = (button(8, 8, 122, 96, CHEVRON) + status(8, 112) if back else status(14, 14)) + \
        text(4, 140, 136, title_text, 24, ORANGE, "center", 28)
    bar = box(450, 10 + int(scroll * 120), 4, 70, "", "background:#757575;border-radius:2px")
    return screen("L", head_ + rows_at(150, 8, 294, 122, items) + bar)


def dial(size=56, hour=3):
    """The wind's clock: the bore up, in white; the wind's arrow in orange, from its hour, pointing in."""
    import math
    a = math.radians(hour * 30)
    r = size / 2 - 3
    cx = cy = size / 2
    ox, oy = cx + (r + 1) * math.sin(a), cy - (r + 1) * math.cos(a)
    ix, iy = cx + (r - 13) * math.sin(a), cy - (r - 13) * math.cos(a)
    return (f'<svg width="{size}" height="{size}" viewBox="0 0 {size} {size}" aria-hidden="true" style="display:block">'
            f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="none" stroke="#9e9e9e" stroke-width="3"></circle>'
            f'<line x1="{cx}" y1="{cy}" x2="{cx}" y2="{cy - r + 6}" stroke="#fff" stroke-width="4" '
            f'stroke-linecap="round"></line>'
            f'<line x1="{ox}" y1="{oy}" x2="{ix}" y2="{iy}" stroke="{ORANGE}" stroke-width="4" stroke-linecap="round">'
            f'</line><circle cx="{ix}" cy="{iy}" r="4" fill="{ORANGE}"></circle></svg>')


# ---- the stage card --------------------------------------------------------------------------------------------------

def solved_with(lines):
    """The card's first row: what its holds are worked out with. Information, not a button."""
    def draw(w, h):
        body = "".join(f'<div style="font-size:{s}px;line-height:{round(s * 1.25)}px;color:{c}">{t}</div>'
                       for t, s, c in lines)
        return (f'<div style="width:{w}px;height:{h}px;display:flex;flex-direction:column;justify-content:center;'
                f'padding:0 12px;box-sizing:border-box;gap:4px">{body}</div>')
    return draw


IN_USE = [(RIFLE, 22, ORANGE), ("18 °C • 1009 hPa", 20, SOFT), ("Kestrel, 2 min ago", 18, CAPTION)]
NO_RIFLE = [("No rifle yet", 24, "#fff"), ("Swipe right for Rifles", 20, ORANGE)]


def stage_wind(speed="4.0 / 6.0", where="from 3:00 at A"):
    def draw(w, h):
        return (f'<div style="width:{w}px;height:{h}px;background:{GREY};border-radius:22px;display:flex;'
                f'align-items:center;gap:14px;padding:0 16px;box-sizing:border-box">{dial()}'
                f'<div><div style="font-size:20px;line-height:24px;color:{CAPTION}">Stage wind</div>'
                f'<div style="font-size:28px;line-height:34px">{speed}<span style="font-size:18px;color:{SOFT}"> m/s'
                f'</span></div><div style="font-size:18px;line-height:22px;color:{ORANGE}">{where}</div></div></div>')
    return draw


def target(name, where, elev, wind, gust, current=False, kind="P"):
    def draw(w, h):
        frame = "box-shadow:inset 0 0 0 3px #fff;" if current else ""
        g = f'<span style="font-size:20px;color:{SOFT}">/{gust}</span>'
        if kind == "P":
            inner = (f'<div style="font-size:20px;line-height:26px"><span style="color:{ORANGE};font-size:28px">'
                     f'{name}</span>&nbsp; {where}</div>'
                     f'<div style="display:flex;justify-content:space-between;align-items:baseline;margin-top:6px">'
                     f'<span style="font-size:48px;line-height:52px">{elev}</span>'
                     f'<span style="font-size:38px;line-height:44px">{wind}{g}</span></div>')
            pad = "padding:10px 16px"
        else:
            inner = (f'<div style="display:flex;align-items:center;height:100%;gap:16px">'
                     f'<div style="width:96px;flex:none"><div style="color:{ORANGE};font-size:32px;line-height:36px">'
                     f'{name}</div><div style="font-size:18px;line-height:22px">{where}</div></div>'
                     f'<div style="flex:1;text-align:center"><div style="font-size:18px;color:{CAPTION}">Elevation'
                     f'</div><div style="font-size:52px;line-height:58px">{elev}</div></div>'
                     f'<div style="flex:1;text-align:center"><div style="font-size:18px;color:{CAPTION}">Wind</div>'
                     f'<div style="font-size:44px;line-height:58px">{wind}{g}</div></div></div>')
            pad = "padding:0 16px"
        return (f'<div style="width:{w}px;height:{h}px;background:{GREY};border-radius:22px;{frame}{pad};'
                f'box-sizing:border-box">{inner}</div>')
    return draw


def action(label, bg=MAIN, size=30):
    def draw(w, h):
        return (f'<div style="width:{w}px;height:{h}px;background:{bg};border-radius:22px;display:flex;'
                f'align-items:center;justify-content:center;font-size:{size}px">{label}</div>')
    return draw


def stage_p(first=IN_USE):
    """Portrait: three rows to a screen, 133 px each."""
    return screen("P", rows_at(8, 8, 264, 133, [solved_with(first), stage_wind(),
                                                target("A", "520 m • ref.", "3.5", "R0.9", "1.3", True)]))


def stage_l():
    """Landscape: two rows to a screen, 122 px each."""
    return screen("L", rows_at(8, 8, 440, 122, [solved_with(IN_USE[:2]), stage_wind()]))


def stage_l_targets():
    return screen("L", rows_at(8, 8, 440, 122, [target("A", "520 m<br>ref.", "3.5", "R0.9", "1.3", True, "L"),
                                                target("B", "410 m<br>15° R", "2.5", "R0.6", "0.9", False, "L")]))


def stage_empty():
    return screen("P", rows_at(8, 8, 264, 133, [solved_with(NO_RIFLE), stage_wind("0.0", "from 12:00 at A")]) +
                  box(8, 314, 264, 96, row_look("Add target")(264, 96)))


def stage_end():
    return screen("P", box(8, 8, 264, 96, row_look("Add target", "D, 300 m")(264, 96)) +
                  text(20, 124, 240, "The dope card: not sent", 18, SOFT) +
                  box(8, 156, 264, 122, action("Send to the<br>dope card", MAIN, 26)(264, 122)) +
                  box(8, 298, 264, 96, danger("Clear the stage")(264, 96)))


# ---- rifles and weather ----------------------------------------------------------------------------------------------

BT = icon("bluetooth")
RIFLES = [picked(RIFLE, RIFLE_LINE), row_look("TAC22-16", "319 m/s • zero 50 m"),
          row_look("Kestrel 5700", "Its selected gun", left=BT),
          row_look("Kestrel app", "Receive a rifle from it", left=BT)]
WEATHER = [row_look("Update", "Kestrel"), row_look("Read now", "read 2 min ago", left=icon("refresh")),
           row_look("Temperature", "18 °C • Kestrel"), row_look("Station pressure", "1009 hPa • Kestrel"),
           row_look("Humidity", "52 % • Kestrel")]


def info_lines(pairs, y, w=256):
    out = "".join(f'<div style="display:flex;justify-content:space-between;align-items:baseline;height:40px">'
                  f'<span style="font-size:19px;color:{CAPTION}">{k}</span>'
                  f'<span style="font-size:23px">{v}</span></div>' for k, v in pairs)
    return box(20, y, w - 24, 40 * len(pairs), out)


def rifle_page():
    """A rifle's page: Back, its name, whether it is in use, its numbers as the Kestrel sent them; Delete last."""
    head_ = button(8, 8, 92, 92, CHEVRON) + status(150, 14) + text(60, 56, 200, RIFLE, 22, ORANGE,
                                                                  "right", 26)
    return screen("P", head_ + box(8, 120, 256, 96, picked("In use", None)(256, 96)) +
                  info_lines([("Velocity", "863 m/s"), ("Zero", "97 m"), ("Sight height", "65 mm"),
                              ("Twist", "1:8 in, right"), ("Drag", "Custom curve")], 236) +
                  box(270, 120, 4, 70, "", "background:#757575;border-radius:2px"))


def rifle_page_end():
    bullet = (f'<div style="font-size:19px;line-height:24px;color:{CAPTION}">Bullet</div>'
              f'<div style="font-size:23px;line-height:30px">Hornady ELD Match</div>'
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
       + map_tile("Stage card", "swipe right", "resolver") + map_tile("Level", "", "centre") + map_tile("Settings")
       + map_tile("", kind="none") * 3 + map_tile("Dope card") + map_tile("", kind="none") + '</div>')


def shot(html, caption=None):
    cap = f'<div class="cap2">{caption}</div>' if caption else ""
    return f'<div>{html}{cap}</div>'


R1_TITLE = "The resolver: weather, rifles and the stage card"
R1 = (title(R1_TITLE, "Works out the holds for every target of a stage, for the rifle in use and the weather, and "
                      "sends them to the dope card. Three tiles in a row, left of the level.") +
      row(col(560, head("WHERE THE TILES ARE"), MAP),
          col(668, head("&nbsp;"),
              note("<b>From the level, swipe right</b> for the stage card. Keep swiping right for the rifles, then "
                   "the weather; swipe left to come back.", 0),
              note("<b>Up and down scroll the list on screen.</b> Each of the three tiles is a list; only a swipe "
                   "sideways moves to the next tile, wherever the list is scrolled."),
              note("<b>Set up once:</b> a rifle, then the weather. <b>Each stage:</b> the stage card, nearest the "
                   "level."))) +
      row(col(280, head("WEATHER"), shot(tile_page("P", "Weather", WEATHER[:3]))),
          col(280, head("RIFLES"), shot(tile_page("P", "Rifles", RIFLES[:3]))),
          col(280, head("STAGE CARD"), shot(stage_p())),
          col(316, head("&nbsp;"),
              note("<b>Weather:</b> one set for the whole resolver. <b>Update</b> says where it comes from: the "
                   "Kestrel, read whenever the unit reads it, or typed here by hand.", 0),
              note("<b>Rifles:</b> the rifles kept on the unit, up to six. The one in use is orange with a tick. Tap a "
                   "rifle to see its numbers. The last rows add one: <b>Kestrel 5700</b> reads the gun selected on "
                   "the Kestrel; <b>Kestrel app</b> receives one sent from the phone."),
              note("<b>Stage card:</b> its first row says what the holds are worked out with: the rifle in use and "
                   "the weather. Then the stage wind, then a row per target, the current one outlined in white."))) +
      row(col(456, head("LANDSCAPE: TWO ROWS TO A SCREEN"), shot(tile_page("L", "Weather", WEATHER[:2]))),
          col(456, head("&nbsp;"), shot(tile_page("L", "Rifles", RIFLES[:2]))),
          col(280, head("&nbsp;"),
              note("Turned to landscape, each tile keeps its order and its rows; two rows fill a screen.", 0))) +
      row(col(456, shot(stage_l(), "The stage card")),
          col(456, shot(stage_l_targets(), "The same, scrolled to its targets")),
          col(280, note("A target's row puts its name, range and angle on the left, then <b>Elevation</b> and "
                        "<b>Wind</b> (L or R, the gust after the slash), as the dope card reads.", 0)), top=24) +
      row(col(280, head("A RIFLE'S PAGE"), shot(rifle_page(), "Tap a rifle")),
          col(280, head("&nbsp;"), shot(rifle_page_end(), "Its page, at the end")),
          col(280, head("THE END OF THE CARD"), shot(stage_end())),
          col(316, head("&nbsp;"),
              note("<b>A rifle's page</b> shows its numbers as the Kestrel sent them; <b>Drag</b> reads G1 or G7 with its ballistic coefficient, or Custom curve for a bullet from the Kestrel's library. <b>In use</b> is orange with a "
                   "tick; on another rifle the same row reads <b>Use this rifle</b>. <b>Delete this rifle</b> is last "
                   "and asks first.", 0),
              note("<b>The end of the card:</b> <b>Add target</b> adds the next one. <b>Send to the dope card</b> "
                   "puts every target's holds on the dope card, target to target; the line above it says where the "
                   "dope card stands. <b>Clear the stage</b> is last and asks first."))) +
      row(col(280, head("BEFORE THE FIRST RIFLE"), shot(stage_empty())),
          col(948, head("&nbsp;"),
              note("With no rifle in use, the card's first row says so and where to go. The stage wind and targets "
                   "can still be set; their holds show once a rifle is in use.", 0),
              note("<b>Reading from the Kestrel 5700</b> needs the Kestrel on: in HUD mode, in HUD Connect; in Phone "
                   "mode, in its normal Bluetooth mode with the phone app closed (Settings › Kestrel)."))))

BOARDS = [("27.1_resolver_tiles", "ResolverTiles", R1_TITLE, R1)]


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
        build.shoot(chrome, html, png, 4200)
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
