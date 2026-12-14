"""ADR-032's board: the boot screen, drawn with the user manual's kit (docs/user_manual/tools) so it shares its parts,
sizes and colours. The girls' skins draw it with docs/user_manual/editions/girl_boards.py --boot.

    python docs/developments_plans/ADR-032-boot_sequence/boards/boot_boards.py [--canvas DIR]

Renders into docs/user_manual/build (not tracked), as the manual's build.py does; --canvas also writes the board's
.dc.html for the boards' canvas, with sizes.json. Python from the venv at the repo root."""
import argparse
import json
import pathlib
import sys

TOOLS = pathlib.Path(__file__).resolve().parents[3] / "user_manual" / "tools"
sys.path.insert(0, str(TOOLS))

import build                                                                    # noqa: E402
import parts                                                                    # noqa: E402
from layout import col, head, note, row, table, title                          # noqa: E402
import screens as kit                                                           # noqa: E402
from screens import GREY, ORANGE, box, text                                     # noqa: E402

CAPTION = "#bdbdbd"
ALERT = "#ff5252"           # a failure, as the unit says one in words
VERSION = "v1.4.1"


def spinner(cx, cy, r=24, width=7, track=GREY, arc=ORANGE):
    """The ring that turns while the unit starts: a quarter of an arc on a grey track."""
    side = 2 * (r + width)
    c = 2 * 3.14159 * r
    return box(cx - side // 2, cy - side // 2, side, side,
               f'<svg width="{side}" height="{side}" viewBox="{-side / 2} {-side / 2} {side} {side}" '
               f'style="display:block" aria-hidden="true">'
               f'<circle r="{r}" fill="none" stroke="{track}" stroke-width="{width}"></circle>'
               f'<circle r="{r}" fill="none" stroke="{arc}" stroke-width="{width}" stroke-linecap="round" '
               f'stroke-dasharray="{c / 4:.1f} {c:.1f}" transform="rotate(-30)"></circle></svg>')


# The top half of the screen, as the level's picture in a girl's skin covers it (tools/skins/make_level_pictures.py):
# her boot screen shows that same picture, so it needs none of its own
TOP = {"P": (280, 228), "L": (456, 140)}


def boot(kind, caption, value, top=None, band="#000", failed=False, centre=None, dim=1.0):
    """The boot screen in the unit's rotation: the ring, what it is starting and the version, in the middle of the
    screen; with top (a girl's skin: her level's picture), that in the top half and the rest on band below it.
    failed: a part did not start; no ring, the lines in red. centre(cx, cy): drawn in the ring's place (ADR-034's
    battery). dim: the panel's brightness, 1 for the setting."""
    ring = centre or ((lambda *a: "") if failed else spinner)
    caption_colour, value_colour = (ALERT, ALERT) if failed else (CAPTION, "#fff")
    if kind == "P":
        if top is None:
            inner = (ring(140, 196) + text(8, 238, 264, caption, 20, caption_colour, "center", 24) +
                     text(8, 264, 264, value, 28, value_colour, "center", 34))
        else:
            inner = (box(0, 0, 280, 228, top) + box(0, 228, 280, 228, "", f"background:{band}") +
                     ring(140, 288) + text(8, 330, 264, caption, 20, caption_colour, "center", 24) +
                     text(8, 356, 264, value, 28, value_colour, "center", 34))
        return kit.screen("P", dimmed("P", inner + text(8, 418, 264, VERSION, 18, CAPTION, "center", 22), dim))
    if top is None:
        inner = (ring(228, 92) + text(8, 134, 440, caption, 20, caption_colour, "center", 24) +
                 text(8, 160, 440, value, 24, value_colour, "center", 29) +
                 text(8, 236, 440, VERSION, 18, CAPTION, "center", 22))
    else:
        inner = (box(0, 0, 456, 140, top) + box(0, 140, 456, 140, "", f"background:{band}") + ring(72, 204) +
                 text(120, 176, 312, caption, 20, caption_colour, "left", 24) +
                 text(120, 200, 312, value, 24, value_colour, "left", 29) +
                 text(120, 236, 296, VERSION, 18, CAPTION, "right", 22))
    return kit.screen("L", dimmed("L", inner, dim))


def dimmed(kind, inner, dim):
    """The screen's content at the panel's brightness dim (1: as set)."""
    if dim == 1.0:
        return inner
    w, h = (280, 456) if kind == "P" else (456, 280)
    return box(0, 0, w, h, inner, f"background:inherit;filter:brightness({dim})")   # the panel dims its black too


# What the boot screen says, in order. The screens are built last: their count is the build's own
STEPS = [("Starting", "Motion sensor"), ("Starting", "Compass"), ("Starting", "Wi-Fi"), ("Starting", "Kestrel link"),
         ("Preparing screens", "6 of 10")]
SHOWN = {"sensor": STEPS[0], "wifi": STEPS[2], "screens": STEPS[4]}


def shot(html, caption=None):
    cap = f'<div class="cap2">{caption}</div>' if caption else ""
    return f'<div>{html}{cap}</div>'


B1_TITLE = "Starting up"
B1 = (title(B1_TITLE, "From the moment the screen comes on until the level shows: what the unit is starting.") +
      row(col(280, head("PORTRAIT"), shot(boot("P", *SHOWN["sensor"]), "As the screen comes on")),
          col(280, head("&nbsp;"), shot(boot("P", *SHOWN["wifi"]), "Starting Wi-Fi")),
          col(280, head("&nbsp;"), shot(boot("P", *SHOWN["screens"]), "Preparing the screens")),
          col(280, head("READY"), shot(kit.level("P", "level_level", "match", "0"), "The level fades in"))) +
      row(col(456, head("LANDSCAPE"), shot(boot("L", *SHOWN["wifi"]), "Starting Wi-Fi")),
          col(456, head("&nbsp;"), shot(boot("L", *SHOWN["screens"]), "Preparing the screens")),
          col(280, head("&nbsp;"),
              note("<b>The boot screen</b> comes on in the screen's rotation (Settings › Screen) and fades in, "
                   "with the firmware's version.", 0),
              note("<b>The ring</b> turns while the unit starts. <b>The line under it</b> says what it is starting; "
                   "the screens count up to the last."),
              note("<b>When it is ready,</b> the screen fades to dark and the level fades in."))) +
      row(col(1264, head("WHAT THE LINE SAYS, IN ORDER"),
              table(["The line", "What the unit is doing"],
                    [["Starting<br>Motion sensor", "Waking the sensor the level and the compass read"],
                     ["Starting<br>Compass", "Loading the compass's calibration"],
                     ["Starting<br>Wi-Fi", "Starting Wi-Fi, for updates and the remote control"],
                     ["Starting<br>Kestrel link", "Getting the Kestrel's link ready (Bluetooth stays off until it "
                                                  "is used)"],
                     ["Preparing screens<br>1 of 10 … 10 of 10", "Building the tiles and the settings, one at a "
                                                                 "time"]],
                    widths=[300, None]))))

# A part the unit cannot run without that did not start: the unit says which, then restarts as it always has
FAILED = ("Did not start", "Motion sensor")

B2_TITLE = "A part did not start"
B2 = (title(B2_TITLE, "When a part the unit cannot run without does not start, the boot screen says which, then "
                      "the unit starts again.") +
      row(col(280, head("PORTRAIT"), shot(boot("P", *FAILED, failed=True), "The motion sensor did not start")),
          col(456, head("LANDSCAPE"), shot(boot("L", *FAILED, failed=True), "The same, in landscape")),
          col(500, head("&nbsp;"),
              note("<b>The ring stops</b> and the line turns red: what did not start, for four seconds.", 0),
              note("<b>Then the unit starts again</b> by itself, as it always has after such a failure. If the "
                   "same line comes back each time, that part needs looking at."))) +
      row(col(1264, head("THE PARTS IT CAN NAME"),
              table(["The line", "The part"],
                    [["Did not start<br>Motion sensor", "The sensor the level, the compass and the resolver read"],
                     ["Did not start<br>Wi-Fi", "Wi-Fi's own start (not finding a network: that is not a failure; "
                                                "the unit starts without it)"],
                     ["Did not start<br>Kestrel link", "The Kestrel link's task"]],
                    widths=[300, None]))))

BOARDS = [("32.1_starting_up", "BootStarting", B1_TITLE, B1), ("32.2_did_not_start", "BootFailed", B2_TITLE, B2)]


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
