"""ADR-034's boards: a nearly flat unit charging before it starts, and one too flat to start. Both are the boot screen
(ADR-032) with the battery in the ring's place, drawn by that ADR's own board script, so the layout is one and the
start from charging is seamless. Drawn with the user manual's kit (docs/user_manual/tools). The girls' skins draw them
with docs/user_manual/editions/girl_boards.py --charging.

    python docs/developments_plans/ADR-034-low_battery_start/boards/charging_boards.py [--canvas DIR]

Renders into docs/user_manual/build (not tracked), as the manual's build.py does; --canvas also writes the boards'
.dc.html for the boards' canvas, with sizes.json. Python from the venv at the repo root."""
import argparse
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
TOOLS = HERE.parents[2] / "user_manual" / "tools"
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(HERE.parents[1] / "ADR-032-boot_sequence" / "boards"))

import boot_boards as bb                                                        # noqa: E402
import build                                                                    # noqa: E402
import parts                                                                    # noqa: E402
from layout import col, head, note, row, table, title                          # noqa: E402
from screens import ORANGE, box                                                 # noqa: E402

# The unit's colours, as the boards draw them (the editions map each to hers)
CAPTION = "#bdbdbd"
OUTLINE = "#757575"
WHITE = "#fff"

PRESS_PCT = 10          # from this charge a press starts the unit
AUTO_PCT = 30           # at this charge it starts by itself, on a charger
DIM = 0.5               # the panel at the menu's lowest brightness, 50%, while it waits


def battery(pct, fill, bolt=True, w=76, h=36):
    """The battery, centred where the boot screen's ring turns: an outline with its terminal, filled to pct from the
    left, the mark where it starts by itself (AUTO_PCT) above and below it, and a bolt while it charges."""
    def draw(cx, cy):
        stroke, pad, nub_w, nub_h = 4, 5, 8, 16
        inner_w = w - 2 * pad
        fill_w = max(4, round(inner_w * pct / 100))
        mark_x = pad + inner_w * AUTO_PCT / 100
        bolt_svg = (f'<path d="M{w / 2 + 3} {h / 2 - 12} L{w / 2 - 7} {h / 2 + 2} L{w / 2 - 0.5} {h / 2 + 2} '
                    f'L{w / 2 - 3} {h / 2 + 12} L{w / 2 + 7} {h / 2 - 2} L{w / 2 + 0.5} {h / 2 - 2} Z" '
                    f'fill="{WHITE}"></path>') if bolt else ""
        sw, sh = w + nub_w, h + 16
        return box(round(cx - w / 2), round(cy - sh / 2), sw, sh,
                   f'<svg width="{sw}" height="{sh}" viewBox="0 -8 {sw} {sh}" style="display:block" '
                   f'aria-hidden="true">'
                   f'<rect x="{stroke / 2}" y="{stroke / 2}" width="{w - stroke}" height="{h - stroke}" rx="7" '
                   f'fill="none" stroke="{OUTLINE}" stroke-width="{stroke}"></rect>'
                   f'<rect x="{w}" y="{(h - nub_h) / 2}" width="{nub_w - 2}" height="{nub_h}" rx="2" '
                   f'fill="{OUTLINE}"></rect>'
                   f'<rect x="{pad}" y="{pad}" width="{fill_w}" height="{h - 2 * pad}" rx="3" fill="{fill}"></rect>'
                   f'<line x1="{mark_x}" y1="-7" x2="{mark_x}" y2="-1" stroke="{CAPTION}" stroke-width="2.5"></line>'
                   f'<line x1="{mark_x}" y1="{h + 1}" x2="{mark_x}" y2="{h + 7}" stroke="{CAPTION}" '
                   f'stroke-width="2.5"></line>{bolt_svg}</svg>')
    return draw


def charging(kind, pct, caption, top=None, band="#000", low=False, bolt=True):
    """The boot screen at the menu's lowest brightness, the battery in the ring's place, what it is doing and the
    charge. low: too flat to start: the lines and the fill in the alert colour. bolt: it is charging."""
    return bb.boot(kind, caption, f"{pct}%", top, band, failed=low,
                   centre=battery(pct, bb.ALERT if low else ORANGE, bolt=bolt), dim=DIM)


WAIT = "Charging · starts at 30%"
READY = "Press to start, or at 30%"
LOW = "Too low to start"


def shot(html, caption=None):
    cap = f'<div class="cap2">{caption}</div>' if caption else ""
    return f'<div>{html}{cap}</div>'


B1_TITLE = "Charging before it starts"
B1 = (title(B1_TITLE, "Plugged in with less than 30% left, the unit charges first on its boot screen. From 10% a "
                      "press starts it; at 30% it starts by itself.") +
      row(col(280, head("UNDER 10%"), shot(charging("P", 6, WAIT), "Plugged in at 6%")),
          col(280, head("&nbsp;"), shot(charging("P", 6, LOW, low=True), "A press: too low, for three seconds")),
          col(280, head("FROM 10%"), shot(charging("P", 18, READY), "A press starts it")),
          col(280, head("A PRESS, OR AT 30%"), shot(bb.boot("P", *bb.SHOWN["sensor"]), "It starts"))) +
      row(col(456, head("LANDSCAPE"), shot(charging("L", 18, READY), "In the screen's rotation")),
          col(720, head("&nbsp;"),
              note("<b>The boot screen, waiting:</b> the battery sits where the ring will turn, at the lowest "
                   "brightness the menu offers. Wi-Fi, Bluetooth and the sensor wait, so the charger's power goes "
                   "into the battery.", 0),
              note("<b>Under 10%</b> it only charges: a press says it is too low to start."),
              note("<b>From 10%</b> a press starts it. <b>At 30%</b>, the mark on the battery, it starts by "
                   "itself."),
              note("<b>When it starts</b> the ring takes the battery's place and the screen brightens to its "
                   "setting: the start goes on from there."),
              note("<b>The screen goes dark after 30 seconds.</b> Touch it or press the button to see the charge "
                   "again."))))

B2_TITLE = "Too flat to start"
B2 = (title(B2_TITLE, "With less than 10% left and no charger, a press of the button shows the charge for three "
                      "seconds, and the unit stays off.") +
      row(col(280, head("PORTRAIT"), shot(charging("P", 7, LOW, low=True, bolt=False), "A press at 7%")),
          col(456, head("LANDSCAPE"), shot(charging("L", 7, LOW, low=True, bolt=False), "The same, in landscape")),
          col(456, head("&nbsp;"),
              note("<b>The battery is too flat to start:</b> the unit would switch itself off again at 5%, a few "
                   "minutes later.", 0),
              note("<b>Plug it in</b> and it charges: from 10% a press starts it, and at 30% it starts by "
                   "itself."))) +
      row(col(1264, head("THE CHARGE AND WHAT THE UNIT DOES"),
              table(["Charge", "On a charger", "On its battery"],
                    [["Under 10%", "Charges; a press says it is too low. Starts by itself at 30%",
                      "A press shows the charge for three seconds; it stays off"],
                     ["10% to 29%", "Charges; a press starts it. Starts by itself at 30%", "A press starts it"],
                     ["30% or more", "Starts when plugged in", "A press starts it"],
                     ["Falls to 5% while running", "Keeps running if the charger gives enough; switches off if the "
                                                   "battery still runs down", "Switches itself off"]],
                    widths=[260, None, None]))))

BOARDS = [("34.1_charging_before_start", "ChargingBeforeStart", B1_TITLE, B1),
          ("34.2_too_flat_to_start", "TooFlatToStart", B2_TITLE, B2)]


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
