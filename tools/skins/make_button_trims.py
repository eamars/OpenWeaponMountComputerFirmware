"""The skins' button trims (ADR-026), from the user manual's editions.

    venv/Scripts/python.exe tools/skins/make_button_trims.py

Each trim is taken as its edition's boards draw it (girl_boards.THEMES: `trims`, an SVG and where it sits on the
button), rendered at its size by the same headless Chrome the boards are shot with, and written as LVGL RGB565A8 data
(the colours, then one alpha byte a pixel): devices/rifle/main/skins/<girl>_<meaning>.bin, embedded by the unit's main/CMakeLists.txt and
placed on the buttons by its skins/skin_trims.c. Regenerate; do not edit them.
"""
import pathlib
import re
import subprocess
import sys
import tempfile
import urllib.parse

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "docs" / "user_manual" / "editions"))
sys.path.insert(0, str(ROOT / "docs" / "user_manual" / "tools"))
import girl_boards  # noqa: E402
from build import find_chrome  # noqa: E402

OUT = ROOT / "devices" / "rifle" / "main" / "skins"
# Where skin_trims.c places each trim; the boards' CSS must say the same, or this stops
PLACES = {"right 10px top 8px / 24px 24px no-repeat": (24, 24),
          "right 10px top 10px / 34px 20px no-repeat": (34, 20),
          "left 0 bottom 5px / 20px 9px repeat-x": (20, 9)}
LAYER = re.compile(r"url\(data:image/svg\+xml,([^)]*)\) (.*)")


def trims():
    """(name, svg, size) for every trim the editions draw."""
    for girl in ("claude", "deepseek"):
        for meaning, layer in girl_boards.THEMES[girl]["trims"].items():
            if layer is None:
                continue
            m = LAYER.fullmatch(layer)
            if m is None or m.group(2) not in PLACES:
                sys.exit(f"{girl} {meaning}: the boards place it as '{layer[-60:]}', which skin_trims.c does not")
            yield f"{girl}_{meaning}", urllib.parse.unquote(m.group(1)), PLACES[m.group(2)]


def rgb565a8(img):
    """LVGL's RGB565A8: the colour plane (little-endian RGB565), then the alpha plane."""
    colours = bytearray()
    alphas = bytearray()
    for r, g, b, a in img.get_flattened_data():
        v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        colours += bytes((v & 0xFF, v >> 8))
        alphas.append(a)
    return bytes(colours + alphas)


def render(items):
    """Each (name, svg, (w, h)) drawn at its size by headless Chrome, one row 8 px apart: {name: RGBA image}."""
    x = 0
    cells = []
    html = ['<!doctype html><html><body style="margin:0;background:transparent">']
    for name, svg, (w, h) in items:
        uri = "data:image/svg+xml," + urllib.parse.quote(svg, safe="")
        html.append(f'<img src="{uri}" style="position:absolute;left:{x}px;top:0;width:{w}px;height:{h}px">')
        cells.append((name, x, w, h))
        x += w + 8
    html.append("</body></html>")

    with tempfile.TemporaryDirectory() as tmp:
        page = pathlib.Path(tmp) / "trims.html"
        shot = pathlib.Path(tmp) / "trims.png"
        page.write_text("".join(html), encoding="utf-8")
        subprocess.run([find_chrome(), "--headless=new", "--disable-gpu", "--hide-scrollbars",
                        "--default-background-color=00000000", "--force-device-scale-factor=1",
                        f"--screenshot={shot}", f"--window-size={max(x, 400)},200", page.as_uri()],
                       check=True, capture_output=True)
        sheet = Image.open(shot).convert("RGBA")
    return {name: sheet.crop((left, 0, left + w, h)) for name, left, w, h in cells}


def main():
    for name, img in render(list(trims())).items():
        path = OUT / f"{name}.bin"
        path.write_bytes(rgb565a8(img))
        print(path, img.size, path.stat().st_size)


if __name__ == "__main__":
    main()
