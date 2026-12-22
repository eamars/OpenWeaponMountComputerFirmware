"""Makes IBM Plex Sans Condensed Medium (plex/, SIL Open Font Licence) as LVGL C fonts, with lv_font_conv, at the sizes
the devices' boards use: the planning station's (ADR-035, station_boards.py) and the shot timer's (ADR-036,
timer_boards.py). Shared by both (AGENTS.md: a part is shared once a second device uses it).

    python components/plex_fonts/make_fonts.py

The .c files are generated: regenerate, do not edit. Python from the venv at the repo root; lv_font_conv through npx.
"""
import pathlib
import subprocess

HERE = pathlib.Path(__file__).resolve().parent
TTF = HERE / "plex" / "IBMPlexSansCondensed-Medium.ttf"
# Every character beyond ASCII the boards draw, and the station's units and quotes
SYMBOLS = "°·×–—•…›←↑→↓−≈‘’“”±"
TEXT = ["-r", "0x20-0x7E", "-r", "0xA0-0xFF", "--symbols", SYMBOLS]
WORDS = ["-r", "0x20-0x7E"]                 # the timer's large words (Standby, Ready): ASCII
FIGURES = ["--symbols", "0123456789:.-+"]   # the timer's number: figures only
HOLDS = ["--symbols", "0123456789:.-+UDRL–"]     # and the station's holds: U2.2, R0.6, – for none
SIGNS = ["--symbols", "−+"]                # the number editor's minus and plus
# The station's CAP 24, BODY 32, VALUE 36, HOLD 48 and the sizes between that its boards draw; the timer's CAP 24,
# BODY 32, VALUE 48, Standby 64, Ready 96, its number at 140, and its number editor's value at 84 and signs at 56
SIZES = {24: TEXT, 28: TEXT, 30: TEXT, 32: TEXT, 36: TEXT, 40: TEXT, 48: TEXT, 56: SIGNS, 64: WORDS, 84: FIGURES,
         96: WORDS, 140: HOLDS}


def main():
    for size, ranges in SIZES.items():
        name = f"plex_{size}"
        subprocess.run(["npx", "--no-install", "lv_font_conv", "--font", str(TTF), *ranges, "--size", str(size),
                        "--bpp", "4", "--format", "lvgl", "--no-compress", "--lv-include", "lvgl.h",
                        "--lv-font-name", name, "-o", str(HERE / f"{name}.c")], check=True, shell=True)
        print(name)


if __name__ == "__main__":
    main()
