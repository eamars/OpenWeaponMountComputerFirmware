"""Makes the station's fonts: IBM Plex Sans Condensed Medium (plex/, SIL Open Font Licence) at the sizes the boards
use (ADR-035, station_boards.py), as LVGL C fonts, with lv_font_conv.

    python devices/station/main/fonts/make_fonts.py

The .c files are generated: regenerate, do not edit. Python from the venv at the repo root; lv_font_conv through npx.
"""
import pathlib
import subprocess

HERE = pathlib.Path(__file__).resolve().parent
TTF = HERE / "plex" / "IBMPlexSansCondensed-Medium.ttf"
# CAP 24, BODY 32, VALUE 36, HOLD 48, and the few sizes between that the boards draw
SIZES = (24, 28, 30, 32, 36, 40, 48)
# Every character beyond ASCII the boards draw, and the station's units and quotes
SYMBOLS = "°·×–—•…›←↑→↓−≈‘’“”±"


def main():
    for size in SIZES:
        name = f"plex_{size}"
        subprocess.run(["npx", "--no-install", "lv_font_conv", "--font", str(TTF), "-r", "0x20-0x7E", "-r", "0xA0-0xFF",
                        "--symbols", SYMBOLS, "--size", str(size), "--bpp", "4", "--format", "lvgl", "--no-compress",
                        "--lv-include", "lvgl.h", "--lv-font-name", name, "-o", str(HERE / f"{name}.c")],
                       check=True, shell=True)
        print(name)


if __name__ == "__main__":
    main()
