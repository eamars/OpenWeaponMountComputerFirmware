"""The skins' pictures on the levelled screen (ADR-026), from the user manual's editions.

    venv/Scripts/python.exe tools/skins/make_level_pictures.py

For each girl, her flat picture (docs/user_manual/editions/art/<girl>_flat.png) cut as her edition's boards cut it
(girl_boards.THEMES: `crop` in portrait, `land` in landscape) to the top half of the screen: 280 x 228 in portrait,
456 x 140 in landscape. Written as LVGL RGB565A8 data (the colours, then one alpha byte a pixel), her white paper
made clear so she sits on whatever levelled colour the user picks: devices/rifle/main/skins/<girl>_level_<portrait|landscape>.bin,
embedded by the unit's main/CMakeLists.txt and described in its skins/skin_pictures.c. Regenerate; do not edit them.
"""
import pathlib
import sys

from PIL import Image, ImageChops, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "docs" / "user_manual" / "editions"))
import girl_boards  # noqa: E402

OUT = ROOT / "devices" / "rifle" / "main" / "skins"
SCREEN = (280, 456)         # portrait, as the level view is laid out


def picture(art, region, size):
    """`region` (x, y, w, h; past the art's edges is paper) of the art at `size`, RGBA, its paper clear."""
    x, y, w, h = region
    img = Image.new("RGB", (round(w), round(h)), (255, 255, 255))
    img.paste(art, (-x, -y))
    img = img.resize(size, Image.LANCZOS)
    paper = None
    for ch in img.split():
        cut = ch.point(lambda v: 255 if v > 236 else 0)
        paper = cut if paper is None else ImageChops.multiply(paper, cut)
    paper = paper.filter(ImageFilter.GaussianBlur(0.6))
    alpha = ImageChops.invert(paper)
    out = img.convert("RGBA")
    out.putalpha(alpha)
    return out


def rgb565a8(img):
    """LVGL's RGB565A8: the colour plane (little-endian RGB565), then the alpha plane."""
    colours = bytearray()
    alphas = bytearray()
    for r, g, b, a in img.get_flattened_data():
        v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        colours += bytes((v & 0xFF, v >> 8))
        alphas.append(a)
    return bytes(colours + alphas)


def main():
    OUT.mkdir(exist_ok=True)
    w, h = SCREEN
    for girl in ("claude", "deepseek"):
        lv = girl_boards.THEMES[girl]["level"]
        art = Image.open(girl_boards.ART / lv["art"]).convert("RGB")
        x, y, side = lv["crop"]
        portrait = picture(art, (x, y, side, side * (h // 2) / w), (w, h // 2))
        x, y, rh = lv["land"]
        landscape = picture(art, (x, y, rh * h / (w // 2), rh), (h, w // 2))
        for name, img in (("portrait", portrait), ("landscape", landscape)):
            path = OUT / f"{girl}_level_{name}.bin"
            path.write_bytes(rgb565a8(img))
            print(path, img.size, path.stat().st_size)


if __name__ == "__main__":
    main()
