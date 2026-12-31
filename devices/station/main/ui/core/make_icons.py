"""Makes the station's icons (st_icons.c) from the boards' own drawings (ADR-035, station_boards.py and the manual's
screens.py): each drawn by Chrome at its size, white on black, kept as an 8-bit alpha image the screens colour.

    python devices/station/main/ui/core/make_icons.py

st_icons.c is generated: regenerate, do not edit. Python from the venv at the repo root; Chrome as the boards use it.
"""
import pathlib
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[4]
sys.path.insert(0, str(ROOT / "docs" / "user_manual" / "tools"))
import build                                                                    # noqa: E402
from PIL import Image                                                           # noqa: E402

C = "#fff"


def wifi(lit=3):
    """Wi-Fi's one symbol: its dot and three arcs. As a network's strength, the arcs past `lit` faint."""
    arcs = ("M9 16 Q12 13 15 16", "M5.5 12.5 Q12 6.5 18.5 12.5", "M2 9 Q12 0 22 9")
    return "".join(f'<path d="{d}" fill="none" stroke="{C}" stroke-width="2.4" stroke-linecap="round" '
                   f'opacity="{1 if i < lit else 0.25}"/>' for i, d in enumerate(arcs)) + (
        f'<circle cx="12" cy="19.5" r="2" fill="{C}" opacity="{1 if lit else 0.25}"/>')


def satellite():
    """A satellite: its body and its two panels."""
    return (f'<g transform="rotate(-45 12 12)" fill="none" stroke="{C}" stroke-width="2.4" stroke-linejoin="round">'
            f'<rect x="9" y="8" width="6" height="8" rx="1"/><rect x="1.5" y="9" width="5" height="6"/>'
            f'<rect x="17.5" y="9" width="5" height="6"/><path d="M6.5 12 L9 12 M15 12 L17.5 12"/></g>')


# name: (width, height, viewBox, body), as the boards draw them
ICONS = {
    "resolver": (40, 40, "0 0 24 24",
              f'<circle cx="12" cy="12" r="8.5" fill="none" stroke="{C}" stroke-width="2.4"/>'
              f'<circle cx="12" cy="12" r="3" fill="{C}"/>'
              f'<path d="M12 1 L12 6 M12 18 L12 23 M1 12 L6 12 M18 12 L23 12" stroke="{C}" stroke-width="2.4" '
              f'stroke-linecap="round"/>'),
    "weather": (40, 40, "0 0 24 24",
                f'<path d="M3 8 L14 8 Q18 8 18 5 Q18 2.5 15.5 2.5 M3 13 L19 13 Q22.5 13 22.5 16.5 Q22.5 19.5 19.5 '
                f'19.5 M3 18 L11 18" fill="none" stroke="{C}" stroke-width="2.4" stroke-linecap="round"/>'),
    "rifles": (40, 40, "0 0 24 24",
               f'<path d="M4 19 L4 9 Q4 3 8 1.5 Q12 3 12 9 L12 19 Z" fill="none" stroke="{C}" stroke-width="2.4" '
               f'stroke-linejoin="round"/><path d="M3 19 L13 19 L13 22.5 L3 22.5 Z" fill="{C}"/>'
               f'<path d="M15 19 L15 13 Q15 9 17.5 8 Q20 9 20 13 L20 19 Z" fill="{C}"/>'),
    "settings": (40, 40, "0 0 24 24",
                 f'<circle cx="12" cy="12" r="7" fill="none" stroke="{C}" stroke-width="5" stroke-dasharray="3.4 2"/>'
                 f'<circle cx="12" cy="12" r="5" fill="none" stroke="{C}" stroke-width="2.6"/>'),
    "targets": (40, 40, "0 0 24 24",
                 f'<circle cx="12" cy="12" r="9.5" fill="none" stroke="{C}" stroke-width="2.4"/><circle cx="12" cy="12" '
                 f'r="5" fill="none" stroke="{C}" stroke-width="2.4"/><circle cx="12" cy="12" r="1.6" fill="{C}"/>'),
    "dope": (40, 40, "0 0 24 24",
             f'<rect x="3" y="2.5" width="18" height="19" rx="2.5" fill="none" stroke="{C}" stroke-width="2.4"/>'
             f'<path d="M7 8 L17 8 M7 12 L17 12 M7 16 L13 16" stroke="{C}" stroke-width="2.4" stroke-linecap="round"/>'),
    "bluetooth": (26, 26, "0 0 24 24",
                  f'<path d="M7 7 L17 16 L12 21 L12 3 L17 8 L7 17" fill="none" stroke="{C}" stroke-width="2.4" '
                  f'stroke-linejoin="round"/>'),
    "bluetooth_off": (26, 26, "0 0 24 24",
                      f'<path d="M7 7 L17 16 L12 21 L12 3 L17 8 L7 17" fill="none" stroke="{C}" stroke-width="2.4" '
                      f'stroke-linejoin="round"/><path d="M3 3 L21 21" stroke="{C}" stroke-width="2.6" '
                      f'stroke-linecap="round"/>'),
    "waves": (14, 26, "0 0 14 26",
              f'<path d="M2 8 Q6 13 2 18 M7 5 Q13 13 7 21" fill="none" stroke="{C}" stroke-width="2.4" '
              f'stroke-linecap="round"/>'),
    "chevron": (30, 36, "0 0 30 36",
                f'<path d="M22 4 L8 18 L22 32" fill="none" stroke="{C}" stroke-width="5" stroke-linecap="round" '
                f'stroke-linejoin="round"/>'),
    "check": (26, 22, "0 0 26 22",
              f'<path d="M3 11 L10 18 L23 4" fill="none" stroke="{C}" stroke-width="4" stroke-linecap="round" '
              f'stroke-linejoin="round"/>'),
    # 35.18's frame: a status line's Wi-Fi and the keyboard not answering
    "wifi": (26, 26, "0 0 24 24", wifi()),
    # 35.25: a network's strength (0: not heard now), its lock, and the way to its page
    **{f"signal_{n}": (40, 40, "0 0 24 24", wifi(n)) for n in range(4)},
    "lock": (26, 32, "0 0 26 32",
             f'<rect x="3" y="14" width="20" height="15" rx="3" fill="{C}"/><path d="M7.5 14 L7.5 9 Q7.5 3 13 3 Q18.5 3 '
             f'18.5 9 L18.5 14" fill="none" stroke="{C}" stroke-width="3"/>'),
    "info": (44, 44, "0 0 24 24",
             f'<circle cx="12" cy="12" r="9.5" fill="none" stroke="{C}" stroke-width="2.2"/><path d="M12 11 L12 17" '
             f'stroke="{C}" stroke-width="2.6" stroke-linecap="round"/><circle cx="12" cy="7.4" r="1.6" fill="{C}"/>'),
    # 35.35: the satellite receiver, on and off
    "gnss": (26, 26, "0 0 24 24", satellite()),
    "gnss_off": (26, 26, "0 0 24 24", satellite() + f'<path d="M3 3 L21 21" stroke="{C}" stroke-width="2.6" '
                                                    f'stroke-linecap="round"/>'),
    "keys_off": (26, 26, "0 0 24 24",
                 f'<rect x="1.5" y="5" width="21" height="14" rx="2.5" fill="none" stroke="{C}" stroke-width="2.2"/>'
                 f'<path d="M5 9 L7 9 M10 9 L12 9 M15 9 L17 9 M7 15 L17 15" stroke="{C}" stroke-width="2.2" '
                 f'stroke-linecap="round"/><path d="M3 3 L21 21" stroke="{C}" stroke-width="2.6" '
                 f'stroke-linecap="round"/>'),
}
# The first page's places (35.0), at 72 px: drawn once as above, kept only at this size
for _name in ("resolver", "targets", "dope", "weather", "rifles", "settings"):
    ICONS["place_" + _name] = (72, 72) + ICONS.pop(_name)[2:]



def main():
    chrome = build.find_chrome()
    pitch = 80
    cells = "".join(f'<div style="position:absolute;left:{i * pitch}px;top:0"><svg width="{w}" height="{h}" '
                    f'viewBox="{vb}" style="display:block">{body}</svg></div>'
                    for i, (w, h, vb, body) in enumerate(ICONS.values()))
    page = f'<html><body style="margin:0;background:#000">{cells}</body></html>'
    with tempfile.TemporaryDirectory() as tmp:
        html = pathlib.Path(tmp) / "icons.html"
        png = pathlib.Path(tmp) / "icons.png"
        html.write_text(page, encoding="utf-8")
        build.shoot(chrome, html, png, 80, width=pitch * len(ICONS))
        sheet = Image.open(png).convert("L")
        out = ['/* The station\'s icons, from the boards\' drawings: made by make_icons.py; regenerate, do not edit. */',
               '#include "st_icons.h"', '']
        for i, (name, (w, h, _, _)) in enumerate(ICONS.items()):
            px = sheet.crop((i * pitch, 0, i * pitch + w, h)).tobytes()
            rows = [", ".join(f"0x{b:02x}" for b in px[r * w:(r + 1) * w]) for r in range(h)]
            out.append(f"static const uint8_t {name}_px[] = {{\n    " + ",\n    ".join(rows) + "\n};")
            out.append(f"const lv_image_dsc_t st_icon_{name} = {{\n"
                       f"    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = {w}, .h = {h}, "
                       f".stride = {w}}},\n    .data_size = sizeof({name}_px),\n    .data = {name}_px,\n}};\n")
        (HERE / "st_icons.c").write_text("\n".join(out), encoding="utf-8", newline="\n")
        decl = "\n".join(f"extern const lv_image_dsc_t st_icon_{n};" for n in ICONS)
        (HERE / "st_icons.h").write_text(
            "/* The station's icons (make_icons.py): 8-bit alpha, drawn in the colour a screen gives them. */\n"
            "#pragma once\n\n#include \"lvgl.h\"\n\n" + decl + "\n", encoding="utf-8", newline="\n")
    print(len(ICONS), "icons")


if __name__ == "__main__":
    main()
